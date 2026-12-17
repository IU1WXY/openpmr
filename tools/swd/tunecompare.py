"""tune-compare: the stock's tuner search against ours, on one band and one load (tuner-gap job J2).

Reached as `run.py tune-compare ELF --owner-watching --write --antenna TEXT`. For each search in turn (the
stock's, then ours) it puts the glue's RAM byte `pmr171_tuner_search` to that search, waits for the owner's
long TUNE press (the row never keys), polls the tuner's state by SWD, and records the readings count, the
time, the end SWR and result and the match's relay bits. Then it puts the byte back as it was: nothing is
saved as the default (the byte is RAM; the settings row, id 877, is never written). The owner's meter SWR
goes in afterwards, no radio: `run.py tune-compare --owner-swr-stock X --owner-swr-long Y --row-file FILE`.
Refuses unless the image drives the tuner relays (#113: the static `grp` table exists only then) and
--owner-watching is given. Every line goes to one file under build/tx-rows/.
"""

import argparse
import hashlib
import importlib.util
import json
import os
import re
import shutil
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
_spec = importlib.util.spec_from_file_location("pmr171_swd_run", os.path.join(HERE, "run.py"))
run = sys.modules.get("pmr171_swd_run")
if run is None:
    run = importlib.util.module_from_spec(_spec)
    sys.modules["pmr171_swd_run"] = run
    _spec.loader.exec_module(run)

DEFAULT_ROWS_DIR = os.path.join(run.REPO_ROOT, "build", "tx-rows")
SEARCH_SYM = "pmr171_tuner_search"
SEARCHES = (("stock", 0), ("long", 1))                  # TUN_SEARCH_STOCK, TUN_SEARCH_LONG
FIELDS = {"search": SEARCH_SYM, "state": "tn.state", "reads": "tn.reads", "result": "tn.result",
          "relays": "tn.relays", "swr": "last_swr", "txrx": "ts.txrx_mode", "dial": "df.tune_new",
          "step": "ts.power_level"}
TUN_TUNING = 2                                          # firmware/tuner/tuner.h: the state byte
SWR_INF = 0xFFFF
RESULTS = ("running or never", "matched", "recalled", "no match, bypassed", "step limit, bypassed",
           "time limit, bypassed", "policy refused", "protect trip", "stop key", "PTT", "not the lowest step",
           "unkeyed", "no reading", "no tuner", "out of range", "busy", "bad config", "bypass within the limit")
TX_BANDS = ((7000000, 7200000, "40 m"), (14000000, 14350000, "20 m"), (144000000, 146000000, "2 m"))
POLL_S = float(os.environ.get("PMR171_TXROW_POLL_S", "0.5"))
WRITE_RE = re.compile(r"mwb 0x[0-9a-f]{8} 0x0[01]")


class Refused(Exception):
    pass


def relays_on(elf):
    """True when the image holds #113's relay table: the glue's static `grp` (24 bytes), built only with
    -DPMR171_TUNER_RELAYS. Not checked against a relays-on ELF yet (none built when this was written)."""
    nm = shutil.which("arm-none-eabi-nm")
    if not nm:
        raise Refused("arm-none-eabi-nm not found on PATH")
    run.elf_symbols(elf)
    p = subprocess.run([nm, "-S", "--defined-only", elf], stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                       stderr=subprocess.STDOUT, text=True, timeout=60)
    return any(len(f) == 4 and re.fullmatch(r"grp(\.lto_priv\.\d+)?", f[3]) and int(f[1], 16) == 24
               for f in (l.split() for l in p.stdout.splitlines()))


def resolve(elf, rows_dir):
    """FIELDS' (address, size) from the ELF's debug info by gdb, cached by the ELF's hash."""
    h = hashlib.sha256(open(elf, "rb").read()).hexdigest()[:16]
    cache = os.path.join(rows_dir, "tune-fields-%s.json" % h)
    if os.path.exists(cache):
        c = json.load(open(cache))
        if set(FIELDS) <= set(c):
            return {k: tuple(v) if v else None for k, v in c.items()}
    exe = next((shutil.which(n) for n in ("arm-none-eabi-gdb", "gdb-multiarch", "gdb") if shutil.which(n)), None)
    if not exe:
        raise Refused("no gdb on PATH to find the fields %s" % ", ".join(FIELDS.values()))
    argv = [exe, "-batch", "-nx", "-iex", "set debuginfod enabled off"]
    for i, (k, e) in enumerate(FIELDS.items()):
        argv += ["-ex", "echo @@%d\\n" % i, "-ex", "print/x &(%s)" % e, "-ex", "print sizeof(%s)" % e]
    try:
        p = subprocess.run(argv + [elf], stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                           text=True, timeout=300, env=dict(os.environ, DEBUGINFOD_URLS=""))
    except subprocess.TimeoutExpired:
        raise Refused("gdb took longer than 300 s on %s" % elf)
    parts = re.split(r"^@@(\d+)$", p.stdout, flags=re.M)
    got = {int(parts[i]): parts[i + 1] for i in range(1, len(parts) - 1, 2)}
    out = {}
    for i, k in enumerate(FIELDS):
        a = re.search(r"= (?:\([^)]*\) )?0x([0-9a-f]+)", got.get(i, ""))
        s = re.search(r"= ([0-9]+)\s*$", got.get(i, ""), flags=re.M)
        ok = a and s and 1 <= int(s.group(1)) <= 4 and any(lo <= int(a.group(1), 16) < hi for lo, hi in run.RAM_SPANS)
        out[k] = (int(a.group(1), 16), int(s.group(1))) if ok else None
    os.makedirs(rows_dir, exist_ok=True)
    json.dump(out, open(cache, "w"))
    return out


def val(reads, f):
    for a, w, v in reads:
        if a == f[0] and w == 1 and len(v) >= f[1]:
            return sum(b << 8 * i for i, b in enumerate(v[:f[1]]))
    return None


class Row:
    def __init__(self, a):
        self.a, self.lines, self.summary, self.fails = a, [], [], []
        os.makedirs(a.rows_dir, exist_ok=True)
        stamp = run.utc("%Y%m%dT%H%M%SZ")
        self.path, k = os.path.join(a.rows_dir, "tune-compare-%s.txt" % stamp), 2
        while os.path.exists(self.path):
            self.path = os.path.join(a.rows_dir, "tune-compare-%s.%d.txt" % (stamp, k))
            k += 1
        self.rec = run.Record(a.runs_dir, "tune-compare")

    def add(self, *lines, show=False):
        self.lines.extend(lines)
        if show:
            self.summary.extend(lines)
            print("\n".join(lines), flush=True)
        open(self.path, "w").write("\n".join(self.lines) + "\n")

    def fail(self, line):
        self.fails.append(line)
        self.add(line, show=True)

    def session(self, title, cmds):
        for c in cmds:
            if not (run.READ_FORMS.fullmatch(c) or WRITE_RE.fullmatch(c)):
                raise Refused("internal: %r is not a read or the search byte's write" % c)
        pids = run.other_openocd()
        if pids:
            raise Refused("another openocd started (pid %s)" % ", ".join(pids))
        rc, out = run.openocd(cmds, 60, self.rec, title)
        if rc != 0:
            raise run.RunError("openocd failed: %s" % run.first_error(out))
        return run.parse_reads(out)


def read_cmds(f, names):
    return ["init"] + ["mdb 0x%08x %d" % f[k] for k in names] + ["shutdown"]


def set_search(row, f, v):
    """Write the RAM byte, wait for the glue's idle tick to take it, read it back. Returns the byte before."""
    a = f["search"][0]
    rd = row.session("set search %d" % v, ["init", "mdb 0x%08x 1" % a, "mwb 0x%08x 0x%02x" % (a, v),
                                           "sleep 500", "mdb 0x%08x 1" % a, "shutdown"])
    vals = [r[2][0] for r in rd if r[0] == a]
    if len(vals) != 2:
        raise run.RunError("%d reads of %s" % (len(vals), SEARCH_SYM))
    if vals[1] != v:
        raise run.RunError("%s reads %d after writing %d" % (SEARCH_SYM, vals[1], v))
    return vals[0]


def one_tune(row, f, name):
    a = row.a
    base = ["state", "reads", "result", "relays", "swr", "txrx"]
    poll = read_cmds(f, base)
    row.add("the owner long-presses TUNE now on %s (one key-up, the lowest step, antenna: %s); search: %s; this call "
            "waits %d s" % (row.band, a.antenna, name, a.wait), show=True)
    t0 = time.monotonic()
    t_start = t_end = None
    polls, last = 0, {}
    while time.monotonic() - t0 < a.wait:
        rd = row.session("poll", poll)
        polls += 1
        last = {k: val(rd, f[k]) for k in base}
        if None in last.values():
            raise run.RunError("a tuner field read back empty: %s" % ", ".join(k for k, v in last.items() if v is None))
        now = time.monotonic()
        if t_start is None and (last["state"] == TUN_TUNING or last["txrx"] != 0):
            t_start = now
        if t_start is not None and last["state"] != TUN_TUNING and last["txrx"] == 0:
            t_end = now
            break
        time.sleep(POLL_S)
    if t_start is None:
        row.fail("%s: no tune started in %d s: did the long TUNE press register?" % (name, a.wait))
        return
    if t_end is None:
        row.fail("%s: the tune did not end in %d s (state %s): press TUNE to stop it" % (name, a.wait, last["state"]))
        return
    swr, res = last["swr"], last["result"]
    row.add("%s: readings %d, time %.1f s (to the poll that saw it end; %d polls about %.1f s apart at most), end SWR %s, "
            "result %s (%d), relay bits 0x%08x, state %d" % (
                name, last["reads"], t_end - t_start, polls, (t_end - t0) / polls,
                "none" if swr == SWR_INF else "%.2f" % (swr / 100), RESULTS[res] if res < len(RESULTS) else "?", res,
                last["relays"], last["state"]), show=True)
    row.add("%s: the owner's meter SWR: not given yet: run.py tune-compare --owner-swr-%s X --row-file %s" % (
        name, name, row.path), show=True)


def do_row(row):
    a = row.a
    if not relays_on(a.elf):
        raise Refused("%s does not drive the tuner relays (no `grp` table: built without -DPMR171_TUNER_RELAYS, "
                      "#113): no tune would start" % a.elf)
    f = resolve(a.elf, a.rows_dir)
    missing = [FIELDS[k] for k, v in f.items() if v is None]
    if missing:
        raise Refused("the ELF has no usable %s" % ", ".join(missing))
    st = row.session("state", read_cmds(f, ["search", "state", "txrx", "dial", "step"]))
    cur = {k: val(st, f[k]) for k in ("search", "state", "txrx", "dial", "step")}
    if None in cur.values():
        raise Refused("a field could not be read: %s" % ", ".join(k for k, v in cur.items() if v is None))
    if cur["txrx"] != 0:
        raise Refused("the radio is not in receive (ts.txrx_mode = %d)" % cur["txrx"])
    if cur["state"] == TUN_TUNING:
        raise Refused("a tune is running")
    if cur["search"] not in (0, 1):
        raise Refused("%s reads %d: is the running image the ELF's?" % (SEARCH_SYM, cur["search"]))
    band = [n for lo, hi, n in TX_BANDS if lo <= cur["dial"] <= hi]
    if not band:
        raise Refused("dial %d Hz is outside the bands these rows use" % cur["dial"])
    row.band = "%d Hz (%s)" % (cur["dial"], band[0])
    row.add("start: dial %s, power step %d, search byte %d (%s), the owner watching; never saved: the byte is RAM, "
            "put back at the end" % (row.band, 25 - cur["step"], cur["search"], SEARCHES[cur["search"]][0]), show=True)
    try:
        for name, v in SEARCHES:
            set_search(row, f, v)
            one_tune(row, f, name)
            if row.fails:
                break
    finally:
        back = set_search(row, f, cur["search"])
        row.add("the search byte put back to %d (it read %d before)" % (cur["search"], back), show=True)
    return 3 if row.fails else 0


def owner_swr(a):
    if not a.row_file or not os.path.exists(a.row_file):
        raise Refused("--row-file: the row file to add to")
    out = []
    with open(a.row_file, "a") as fh:
        for name, x in (("stock", a.owner_swr_stock), ("long", a.owner_swr_long)):
            if x is not None:
                if not 1.0 <= x <= 99:
                    raise Refused("the owner's SWR %s is not 1.0 or more" % x)
                line = "%s: the owner's meter SWR %.2f" % (name, x)
                fh.write(line + "\n")
                out.append(line)
    return 0, out + ["added to %s" % a.row_file]


def main(argv):
    ap = argparse.ArgumentParser(prog="run.py tune-compare", description="The stock's tuner search against ours on "
                                 "one band and load; never keys, writes only the RAM byte %s and puts it back" % SEARCH_SYM)
    ap.add_argument("elf", nargs="?", help="the running image's ELF (relays on, #113)")
    ap.add_argument("--owner-watching", action="store_true", help="the owner is at the radio and OK'd the two key-ups")
    ap.add_argument("--write", action="store_true", help="allow the RAM write of %s" % SEARCH_SYM)
    ap.add_argument("--antenna", help="what the tunes key into, shown with each key-up line")
    ap.add_argument("--wait", type=int, default=120, help="seconds to wait for each tune (at most 600)")
    ap.add_argument("--owner-swr-stock", type=float, help="no radio: the owner's meter SWR for the stock search")
    ap.add_argument("--owner-swr-long", type=float, help="no radio: the owner's meter SWR for our search")
    ap.add_argument("--row-file")
    ap.add_argument("--rows-dir", default=DEFAULT_ROWS_DIR)
    ap.add_argument("--runs-dir", default=os.path.expanduser(run.DEFAULT_RUNS))
    ap.add_argument("--backup", help=argparse.SUPPRESS)
    ap.add_argument("--swd-khz", type=int)
    ap.add_argument("--dry-run", action="store_true", help="check the image and cache its fields, nothing sent")
    a = ap.parse_args(argv)
    a.runs_dir = os.path.expanduser(a.runs_dir)
    if not 1 <= a.wait <= 600:
        ap.error("--wait: 1-600")
    try:
        if a.owner_swr_stock is not None or a.owner_swr_long is not None:
            code, out = owner_swr(a)
            print("\n".join(out))
            return code
        if not a.elf:
            raise Refused("tune-compare needs the running image's ELF")
        if not a.owner_watching:
            raise Refused("every key-up needs the owner there and their OK: give --owner-watching once they said so")
        if not relays_on(a.elf):
            raise Refused("%s does not drive the tuner relays (no `grp` table: built without "
                          "-DPMR171_TUNER_RELAYS, #113): no tune would start" % a.elf)
        if a.dry_run:
            f = resolve(a.elf, a.rows_dir)
            print("dry run, nothing sent; relays on; fields: " + ", ".join(
                "%s %s" % (k, "0x%08x/%d" % v if v else "not found") for k, v in f.items()))
            return 0
        if not a.write:
            raise Refused("tune-compare writes the RAM byte %s: it needs --write" % SEARCH_SYM)
        if not a.antenna:
            raise Refused("--antenna: what the tunes key into")
    except (Refused, run.Refused) as e:
        print("refused: %s" % e)
        return 2
    row = Row(a)
    try:
        code = do_row(row)
    except (Refused, run.Refused) as e:
        row.add("refused: %s" % e, show=True)
        code = 2
    except run.RunError as e:
        row.add("error: %s" % e, show=True)
        code = 1
    row.rec.write(row.summary)
    print("row file: %s" % row.path)
    return code
