#!/usr/bin/env python3
"""Fills a settings page of the radio for the page-roll radio steps, by the radio's own saves only (receive only).

Over USB with Hamlib's rigctl it moves the dial inside 20 m and changes the volume and squelch, then waits for the
autosave (10 s after the last change), again and again until --saves is reached, and puts the start values back. It
writes nothing to flash itself and never keys: the only commands it can send are in ALLOWED. How full the page is: the
word pmr171_tab_next over SWD (the next free slot, of 4096), or stop when pmr171_autoroll or pmr171_startroll counts up.

  tools/usbctl/pagefill.py /dev/ttyACM0 --saves 700        (12 s a save)
  tools/usbctl/pagefill.py --dry-run x --saves 3           (prints the commands, opens nothing)
"""
import argparse
import subprocess
import sys
import time

ALLOWED = {"f", "F", "l", "L"}          # read and set the dial, read and set a level
LEVELS = {"AF": (0.10, 0.12), "SQL": (0.0, 0.02)}


def rigctl(a, *cmd):
    if cmd[0] not in ALLOWED:
        raise SystemExit(f"not allowed: {cmd[0]}")
    line = ["rigctl", "-m", str(a.model), "-r", a.path, *cmd]
    if a.dry_run:
        print(" ".join(line))
        return "0"
    r = subprocess.run(line, capture_output=True, text=True, timeout=20, stdin=subprocess.DEVNULL)
    if r.returncode or "RPRT -" in r.stdout + r.stderr:
        raise RuntimeError(f"{' '.join(cmd)}: {(r.stdout + r.stderr).strip()[:120]}")
    return r.stdout.strip()


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("path")
    p.add_argument("--saves", type=int, default=100)
    p.add_argument("--model", type=int, default=40001, help="Hamlib's number for the PMR-171 driver")
    p.add_argument("--dry-run", action="store_true")
    a = p.parse_args()
    start = {"F": rigctl(a, "f")}
    levels = []
    for name in LEVELS:
        try:
            start[name] = rigctl(a, "l", name)
            levels.append(name)
        except RuntimeError as e:
            print(f"left out: {e}")
    done = failed = 0
    try:
        for n in range(a.saves):
            try:
                # 14.010 to 14.139 MHz, then 131,072 Hz up: both halves of the stored frequency change
                rigctl(a, "F", str(14_010_000 + n * 97 % 129_000 + 131_072 * (n % 2)))
                for name in levels:
                    rigctl(a, "L", name, str(LEVELS[name][n % 2]))
                done += 1
                failed = 0
            except (RuntimeError, subprocess.TimeoutExpired) as e:
                failed += 1                 # a turn-over holds CAT for a few seconds: noted, tried again, 5 in a row at most
                print(f"{time.strftime('%H:%M:%SZ', time.gmtime())} no answer at change {n}: {e}", flush=True)
                if failed == 5:
                    print("gave up: 5 changes in a row unanswered")
                    return 1
            if not a.dry_run:
                time.sleep(12)
    finally:
        rigctl(a, "F", start["F"])
        for name in levels:
            rigctl(a, "L", name, start[name])
        print(f"{done} changes left for the autosave, start values put back")
    return 0


if __name__ == "__main__":
    sys.exit(main())
