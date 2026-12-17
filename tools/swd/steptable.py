#!/usr/bin/env python3
"""The step table on one band (pa-safety §3 A), the owner at the radio reading their meter.
Usage: LINK_PORT=<port> steptable.py FREQ_HZ STEP [STEP ...]
       (env KEY_S=5, GAP_S=35; ELF, default build/uhsdr/fw-i40h7-pmr171.elf in this repository;
       STEPTABLE_LOG, default steptable.log in the current folder)
Per step: set the step over the link (link.py), check the state (FM, RX = TX = FREQ, the step), key KEY_S by the
link's PTT (it drops within 1 s if the repeats stop), read pmr171_txlast over SWD, log one record, then wait at
least GAP_S from the key-up.
Each key-up's record in the log holds link.py's whole output (every PTT_STATE with its time and reason) and says
plainly when the PTT request got no key-up.
Stops on: state wrong, no new key-up, TX frequency or step wrong, a trip flag, PA peak 60 C or more."""
import os
import re
import subprocess
import sys
import time

S = os.path.dirname(os.path.abspath(__file__))
W = os.path.normpath(os.path.join(S, "..", ".."))
LINK_TIMEOUT_S = 60
log = None


def say(*a):
    line = time.strftime("%H:%M:%S", time.gmtime()) + " " + " ".join(map(str, a))
    print(line, flush=True)
    log.write(line + "\n")
    log.flush()


def link(*args):
    """(exit code, whole output); exit code None when link.py had to be stopped."""
    try:
        r = subprocess.run([sys.executable, os.path.join(S, "link.py")] + [str(a) for a in args],
                           capture_output=True, text=True, timeout=LINK_TIMEOUT_S, stdin=subprocess.DEVNULL)
        return r.returncode, r.stdout + r.stderr
    except subprocess.TimeoutExpired as e:
        part = "".join(x.decode(errors="replace") if isinstance(x, bytes) else x for x in (e.stdout, e.stderr) if x)
        return None, part + "link.py did not end within %d s and was stopped\n" % LINK_TIMEOUT_S


def txlast(elf):
    r = subprocess.run([sys.executable, "tools/swd/run.py", "symbol", elf, "--sym", "pmr171_txlast", "--words", "14"],
                       cwd=W, capture_output=True, text=True, timeout=90, stdin=subprocess.DEVNULL)
    words = []
    for line in r.stdout.splitlines():
        m = re.match(r"^\+0[0-9a-f]+: (.*)$", line)
        if m:
            words += [int(x, 16) for x in m.group(1).split()]
    if len(words) < 14 or words[0] != 0x54584C32:
        return None
    s16 = lambda v: v - 0x10000 if v & 0x8000 else v
    return dict(keyups=words[1], tx_hz=words[2], keyed_ms=words[3], fwd=words[4] / 1000, rev=words[5] / 1000,
                swr=words[6] / 100, step=words[7], flags=words[11], t_key=s16(words[12] & 0xFFFF),
                t_peak=s16(words[12] >> 16), t_un=s16(words[13] & 0xFFFF))


def ptt_record(step, key_s):
    """Key by link.py and log its whole output as this key-up's record. Returns True when the radio reported on."""
    code, out = link("ptt", key_s)
    say("step %d: link.py ptt %s, its output:" % (step, "exit %d" % code if code is not None else "stopped"))
    for line in out.rstrip("\n").splitlines():
        say("  | " + line)
    if any(line.startswith("PTT_STATE on") for line in out.splitlines()):
        return True
    why = [line for line in out.splitlines() if line.startswith(("radio reports PTT off", "no PTT_STATE",
                                                                  "no HELLO_ACK", "port closed", "link.py did not"))]
    say("step %d: the PTT request got NO key-up (%s)" % (step, why[-1] if why else "the radio never reported PTT on"))
    return False


def main(argv):
    global log
    freq = int(argv[1])
    steps = [int(x) for x in argv[2:]]
    key_s, gap_s = float(os.environ.get("KEY_S", "5")), float(os.environ.get("GAP_S", "35"))
    elf = os.environ.get("ELF", os.path.join(W, "build", "uhsdr", "fw-i40h7-pmr171.elf"))
    log = open(os.environ.get("STEPTABLE_LOG", "steptable.log"), "a")
    first = txlast(elf)
    if not first:
        sys.exit("txlast not read")
    t0_temp, last_keyups = first["t_un"], first["keyups"]
    say("band at %d Hz, steps %s, PA %d C, key-ups so far %d" % (freq, steps, t0_temp, last_keyups))
    for step in steps:
        _, out = link("step", step)
        m = re.search(r"'rx_hz': (\d+), 'tx_hz': (\d+), 'mode': (\d+).*'power_step': (\d+)", out)
        if not m or int(m.group(1)) != freq or int(m.group(2)) != freq or m.group(3) != "5" \
                or int(m.group(4)) != step:
            say("state wrong before step %d, stopping: %s" % (step, out.strip()[-200:]))
            sys.exit(2)
        t_key = time.time()
        say("step %d: keying %.0f s" % (step, key_s))
        ptt_record(step, key_s)
        r = txlast(elf)
        if not r or r["keyups"] != last_keyups + 1:
            say("step %d: no new key-up read, stopping (%s)" % (step, r))
            sys.exit(3)
        last_keyups = r["keyups"]
        say("step %d: keyed %d ms at %d Hz, ours %.2f W fwd %.2f W ref SWR %.2f, step at peak %d, flags 0x%x, "
            "PA %d/%d/%d C" % (step, r["keyed_ms"], r["tx_hz"], r["fwd"], r["rev"], r["swr"], r["step"], r["flags"],
                               r["t_key"], r["t_peak"], r["t_un"]))
        if r["tx_hz"] != freq or r["step"] != step or r["flags"] & 0x16 or r["t_peak"] >= 60 \
                or (r["fwd"] >= 0.08 and r["rev"] >= 0.5 * r["fwd"]):   # reflected half the forward or more: SWR 5.8+
            say("stop rule met at step %d" % step)
            sys.exit(4)
        waited = time.time() - t_key
        if waited < gap_s:
            time.sleep(gap_s - waited)
    say("band done")


if __name__ == "__main__":
    main(sys.argv)
