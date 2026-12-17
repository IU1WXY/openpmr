#!/usr/bin/env python3
"""The step table on one band (pa-safety §3 A), the owner at the radio reading their meter.
Usage: LINK_PORT=<port> steptable.py --owner-watching FREQ_HZ STEP [STEP ...]
       (env KEY_S=5, GAP_S=35; ELF, default build/uhsdr/fw-i40h7-pmr171.elf in this repository;
       STEPTABLE_LOG, default steptable.log in the current folder)
--owner-watching is required: the owner is at the radio watching and agreed to these key-ups. Without it nothing
is keyed. FREQ_HZ must be inside a Region 2 ham band.
Per step: set the step over the link (link.py), check the state (FM, RX = TX = FREQ, the step), key KEY_S by the
link's PTT (it drops within 1 s if the repeats stop), read pmr171_txlast over SWD, log one record, then rest GAP_S
from the end of the key-up before the next step.
Each key-up's record in the log holds link.py's whole output (every PTT_STATE with its time and reason) and says
plainly when the PTT request got no key-up.
Only a key-up that ended as the script asked lets the next step go. Any other end stops the whole run at once, no
later step keyed, with the reason in the log: link.py ending other than cleanly (a PTT off from the radio, the owner
pressing PTT, a refusal, a trip, no reply, the port closing, a time-out), the state wrong, no new key-up, TX frequency
or step wrong, any trip flag or trip reason in the record (flags & 0xFF1E), PA peak 60 C or more or a PA temperature
not known, our peak SWR up more than 0.3 on the run's first step, or reflected a ninth of forward or more (SWR 2) from
0.08 W forward.
link.py gets SIGTERM if this script dies, and ends its hold with a PTT off."""
import ctypes
import os
import re
import signal
import subprocess
import sys
import time

S = os.path.dirname(os.path.abspath(__file__))
W = os.path.normpath(os.path.join(S, "..", ".."))
LINK_TIMEOUT_S = 60
TRIP_MASK = 0xFF1E      # meters.h METERS_TXL_*: watt, SWR, invalid SWR, heat; bits 8-15 the trip's reason
TEMP_NONE = -32768      # METERS_TXL_TEMP_NONE
# txprotect.h txpr_reason_t, in order from TXPR_OK = 0
TRIP_REASONS = ("none", "VSWR_HIGH", "TOT", "HIGH_TEMP", "LOW_VOLTAGE", "HIGH_VOLTAGE", "NO_MODEL", "NO_BAND",
                "NO_TEMP", "NO_VOLTAGE", "BAD_SETTING", "NO_CLOCK", "NO_SWR", "TX_NOT_KNOWN", "TX_PATH_UNKNOWN",
                "WATT_HIGH")
HAM_HZ = ((1800000, 2000000), (3500000, 4000000), (5330500, 5406500), (7000000, 7300000), (10100000, 10150000),
          (14000000, 14350000), (18068000, 18168000), (21000000, 21450000), (24890000, 24990000),
          (28000000, 29700000), (50000000, 54000000), (144000000, 148000000), (222000000, 225000000),
          (420000000, 450000000))   # Region 2, as tools/rx-trial.py
log = None


def say(*a):
    line = time.strftime("%H:%M:%S", time.gmtime()) + " " + " ".join(map(str, a))
    print(line, flush=True)
    log.write(line + "\n")
    log.flush()


def _die_with_parent():
    """In link.py's process before it starts: SIGTERM when this script ends, so a kill here ends the hold."""
    try:
        ctypes.CDLL(None, use_errno=True).prctl(1, signal.SIGTERM)   # PR_SET_PDEATHSIG
    except (OSError, AttributeError):
        pass


def link(*args):
    """(exit code, whole output); exit code None when link.py had to be stopped."""
    try:
        r = subprocess.run([sys.executable, os.path.join(S, "link.py")] + [str(a) for a in args],
                           capture_output=True, text=True, timeout=LINK_TIMEOUT_S, stdin=subprocess.DEVNULL,
                           preexec_fn=_die_with_parent)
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
    """Key by link.py and log its whole output as this key-up's record.
    Returns (keyed, why): keyed True when the radio reported on; why None when the hold ended as asked
    (link.py exit 0), else why it didn't."""
    code, out = link("ptt", key_s)
    say("step %d: link.py ptt %s, its output:" % (step, "exit %d" % code if code is not None else "stopped"))
    for line in out.rstrip("\n").splitlines():
        say("  | " + line)
    off = [line for line in out.splitlines() if line.startswith(("radio reports PTT off", "no PTT_STATE",
                                                                  "no HELLO_ACK", "port closed", "link.py did not"))]
    why = None if code == 0 else "link.py ptt %s (%s)" % ("exit %d" % code if code is not None else "stopped",
                                                           off[-1] if off else "not a clean end of the hold")
    if any(line.startswith("PTT_STATE on") for line in out.splitlines()):
        return True, why
    say("step %d: the PTT request got NO key-up (%s)" % (step, off[-1] if off else "the radio never reported PTT on"))
    return False, why or "the radio never reported PTT on"


def stop_reasons(r, freq, step, base_swr):
    why = []
    if r["tx_hz"] != freq:
        why.append("TX at %d Hz, not %d" % (r["tx_hz"], freq))
    if r["step"] != step:
        why.append("step at peak %d, not %d" % (r["step"], step))
    if r["flags"] & TRIP_MASK:
        reason = (r["flags"] >> 8) & 0xFF
        why.append("trip flags 0x%x, reason %d (%s)" % (r["flags"], reason, TRIP_REASONS[reason]
                                                         if reason < len(TRIP_REASONS) else "unknown"))
    if TEMP_NONE in (r["t_key"], r["t_peak"], r["t_un"]):
        why.append("PA temperature not known")
    elif r["t_peak"] >= 60:
        why.append("PA peak %d C" % r["t_peak"])
    if base_swr is not None and r["swr"] > base_swr + 0.3:
        why.append("peak SWR %.2f, up more than 0.3 on the first step's %.2f" % (r["swr"], base_swr))
    if r["fwd"] >= 0.08 and r["rev"] * 9 >= r["fwd"]:
        why.append("reflected %.2f W of %.2f W forward: SWR 2 or more" % (r["rev"], r["fwd"]))
    return why


def main(argv):
    global log
    args = [a for a in argv[1:] if a != "--owner-watching"]
    if len(args) == len(argv) - 1:
        sys.exit("steptable.py keys the radio: it needs --owner-watching, the owner at the radio watching")
    freq = int(args[0])
    steps = [int(x) for x in args[1:]]
    if not any(lo <= freq <= hi for lo, hi in HAM_HZ):
        sys.exit("%d Hz is outside the Region 2 ham bands: nothing keyed" % freq)
    key_s, gap_s = float(os.environ.get("KEY_S", "5")), float(os.environ.get("GAP_S", "35"))
    elf = os.environ.get("ELF", os.path.join(W, "build", "uhsdr", "fw-i40h7-pmr171.elf"))
    log = open(os.environ.get("STEPTABLE_LOG", "steptable.log"), "a")
    first = txlast(elf)
    if not first:
        sys.exit("txlast not read")
    t0_temp, last_keyups = first["t_un"], first["keyups"]
    say("band at %d Hz, steps %s, PA %d C, key-ups so far %d" % (freq, steps, t0_temp, last_keyups))
    base_swr = None
    for i, step in enumerate(steps):
        code, out = link("step", step)
        m = re.search(r"'rx_hz': (\d+), 'tx_hz': (\d+), 'mode': (\d+).*'power_step': (\d+)", out)
        if code != 0 or not m or int(m.group(1)) != freq or int(m.group(2)) != freq or m.group(3) != "5" \
                or int(m.group(4)) != step:
            say("state wrong before step %d (link.py step %s), stopping: %s" % (
                step, "exit %d" % code if code is not None else "stopped", out.strip()[-200:]))
            sys.exit(2)
        say("step %d: keying %.0f s" % (step, key_s))
        keyed, ended = ptt_record(step, key_s)
        t_end = time.time()
        r = txlast(elf)
        if not r or r["keyups"] != last_keyups + 1:
            say("step %d: no new key-up read, stopping, no later step keyed (%s)" % (step, r))
            sys.exit(3)
        last_keyups = r["keyups"]
        say("step %d: keyed %d ms at %d Hz, ours %.2f W fwd %.2f W ref SWR %.2f, step at peak %d, flags 0x%x, "
            "PA %d/%d/%d C" % (step, r["keyed_ms"], r["tx_hz"], r["fwd"], r["rev"], r["swr"], r["step"], r["flags"],
                               r["t_key"], r["t_peak"], r["t_un"]))
        why = stop_reasons(r, freq, step, base_swr)
        if why:
            say("stop rule met at step %d, stopping, no later step keyed: %s" % (step, "; ".join(why)))
            sys.exit(4)
        if ended:
            say("step %d: the key-up did not end as asked, stopping, no later step keyed: %s" % (step, ended))
            sys.exit(5)
        if base_swr is None:
            base_swr = r["swr"]
        if i + 1 < len(steps):
            waited = time.time() - t_end
            if waited < gap_s:
                time.sleep(gap_s - waited)
    say("band done")


if __name__ == "__main__":
    main(sys.argv)
