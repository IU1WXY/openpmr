# usbctl-levels: runner rows for the remote-control plan's top gaps (21 Dec 2026)

Branch `usbctl-levels`, stacked on `usb-run` (draft #215). No radio, no firmware build, nothing keyed. Brief: `~/.local/state/openpmr/briefs/usbctl-levels.md`.

## Done
- `4d430e3c`: rows R10-R12 in `tools/usbctl/usbctl.py`, their guards, the fake radio's new answers and the host tests.
  - Guards: `rig_guard` takes `l` (STRENGTH, RAWSTR, RFPOWER, RFPOWER_METER, SWR only), `L RFPOWER` (above 0, at most 1), `u TUNER`, `U TUNER 0/1`; never `G`, never another level. `cat_guard` takes 0x11, 0x12 as setters, 0x27, 0x53, 0x66, 0xF0 as queries with no data, and broadcast FM 0x02 d0 0-2, 0x03, 0x04, 0x05 d0 1; 0x21 d0 2 stays `--tx` only.
  - R10: `l STRENGTH RAWSTR RFPOWER_METER SWR` and `t` three times, CAT 0x2D d0 beside them (no TX bit, 0-33), probe TX off; `L RFPOWER` 0.05, 0.5, 1.0 read back by `l RFPOWER` and the radio's step (link STATE, probe) against `cat_power_step` (either range); start step put back.
  - R11: needs 0xF0 "OPMR" layout 1 or later (tuner-bit, #261); else it fails as "not run". `u TUNER` against 0x0B d21 bit 6; `U TUNER` to the state it has (must not press), the other state, and back; each read by the bit and a fresh rigctl, TX off after each (0x0B d0, probe).
  - R12: 0x0F mic, 0x10 compression, 0x11 bass, 0x12 treble swept by 0x2E bytes 2-5 and restored; 0x19 NR, 0x1A NB by 0x0B d12 and restored (NB's own state under NR on can't be read: left off, noted); 0x18 put back on its own filter path (0x0B d15); 0x27 replies 00; 0x53's byte equals 0x66's first; 0xF0 logged; broadcast FM answers as `cat_dispatch.c` says, 0x0B d0-d16 unchanged.
  - Fakes: the fake radio answers 0x2D, 0x27, 0x53, 0x66, 0xF0, drops 0x02 d0 1-2 and 0x04, keeps NR, NB, filter and a tuner that 0x21 d0 0/1 toggles; its 0x28 now follows `cat_power_step` (was `1 + d0 x 24 / 100`); `rigctl_rx` stands in for the patched driver, `blind_tuner` for the old one.
- Plan copy: `docs/reports/remote-ctl-plan.md` from `origin/remote-ctl-plan` (#268 is not merged), Runner column and gap items 1 and 3 updated. It will conflict with #268 when both merge: take this copy's rows.

## Skipped CAT commands, and why
- 0x1D band: needs a band-to-frequency table (the plan says so); not written here.
- 0x22 span: the wire-to-code order (cat_dispatch.h:164) was not traced; 0x0B d16 now carries the span (5 - code), so a row can restore it once the order is read.
- 0x39 spectrum: its 512-byte reply is not a CAT frame the runner's parser takes.
- None in the gap list is keyed or writes calibration in our firmware: 0x02-0x05 only echo or drop.

## The tuner inversion (radio-hamlib-1 row 8)
Cause: the Hamlib driver of that run (c62b57a99). CAT 0x21 d0 0 and 1 are both a short TUNE press that toggles (cat_dispatch.h, `CAT_CTL_TUNE`), and that driver didn't know the radio's state, so `U TUNER 1` with the tuner already on turned it off and the driver reported its own 1. The "runner" read in that review was the hand run's probe word, not usbctl (usbctl had no tuner read); it moved as a toggle predicts. Fixed in the driver on `pmr171-levels`: ac831395f refuses a set until the state is known, 08f351a5d reads 0x0B d21 bit 6 on OpenPMR firmware (the bit is #261, open). Nothing to fix in the runner; R11's first step (a set to the current state) fails on the old behaviour (test `blind_tuner`).

## Tests (`tools/usbctl/test_usbctl.py`, run alone)
- Before, on ef8408ae: 98 passed, 8 skipped.
- After: not run. Merge checks ran back to back from 22:24 to past 22:37 UTC and the job ran out of calls waiting; the coordinator runs this file (one command: `python3 -m pytest -q tools/usbctl/test_usbctl.py`).
- New: `test_level_and_tuner_guards`, `test_level_rows_pass` (R10, R11, R12), `test_level_rows_catch_faults` (TX bit in 0x2D, the old driver's blind press, no tuner bit, a broadcast FM command that moves the dial).

## Record
- The baseline run started while a merge check was running (the brief says wait): an 11 s run of this one file, my mistake; later runs waited.

## Next
- Device steps (need the radio, tuner-bit firmware for R11): 1. `usbctl.py R10 --paths cat,link,rig`; 2. `R11`; 3. `R12`; each restores what it changed.
- Left: 0x1D, 0x22, 0x39 rows; keyed `l RFPOWER_METER`/`SWR`; link SET_STEP, TUNER_*, HOP, CRYPT, MEM writes (plan gaps 2, 4-7).
