# radio-check-16: why the scope went blank on merge 28, and can the screen be read back (receive only)

Agent: pmr171-dev, Sonnet (a scripted device run). Call budget 25, hard. Each runner call does a whole row. The radio over SWD (ST-Link, `openocd`) and its USB link. Never guess (a hard rule since 8 Dec 2026): report each value read beside what it should be. Written 15 Dec 2026 by the coordinator.

## Rules for this run (the owner's standing rule, 15 Dec 2026: "You always have permission to run tests on the radio. Just not tx or changes to the firmware that cannot be recovered from")
- Receive only: never key, never send PTT, TUNE, a TX key or a CAT TX command; no write to flash sectors 0, 10-15 or the serial EEPROM. The only flash write is the install below (sectors 1-9 through `flash-boot-test --write`, which reads back).
- Audio muted from the radio: after the install and after any restart, `python3 -I $CLAUDE_JOB_DIR/tmp/rc14/mute.py` (job 8d7d82b5's tmp: `/home/user/.claude/jobs/8d7d82b5/tmp/rc14/`), and say if it failed.
- Stop if the radio shows use you didn't cause (keys or a frequency you didn't set): note it and end.

## Rows
1. Install `build/flash/merge28-08566dd3.elf` (main checkout `~/Work/pmr171-open-source`): `python3 -I tools/swd/run.py flash-boot-test build/flash/merge28-08566dd3.elf --write`; wait for the link; mute; set 3.503 MHz LSB (`/home/user/.claude/jobs/8d7d82b5/tmp/bp/t10.py <elf> 3503000 0`, it also reads the band path); wait 30 s.
2. The scope reads in `docs/reports/scope-blank.md` § "SWD reads that settle it" (on branch `scope-blank`: `git -C ~/Work/pmr171-open-source show origin/scope-blank:docs/reports/scope-blank.md`), reads 1-4, then reads 2-3 again 5 s later; `run.py diag`. Say which case it is: tables right or erased, the averaging NaN or finite, `codec_gain_calc` 0 or not.
3. The same at 14.074 MHz USB and at 146.520 MHz FM (t10.py's mode ids: LSB 0, USB 1; FM from `rc11.py` by search), `diag` at each.
4. Screen read, ID only: from `/home/user/Work/pmr171-wt/screen-read` (branch `screen-read`), `python3 -I tools/swd/run.py screen --write` (its report `docs/reports/screen-read.md`, row 2). Pass: "85 85 52" on one line. If a line reads, row 3 of that report: `screen --write --region 0,0,16,16` and keep the PNG under `$CLAUDE_JOB_DIR/tmp/rc16/`.
5. End: leave merge 28 on the radio, muted, at 3.503 MHz LSB; `diag` last.

## Report
`docs/reports/radio-check-16.md` on branch `radio-check-16`, at most 25 lines: each row's values against what they should be, the scope's cause if settled, the screen read's answer. Raw output under `$CLAUDE_JOB_DIR/tmp/rc16/`, never in the repository. Commit identity trashphyer <trashphyer@pm.me>; commit and push (`git push -u origin radio-check-16`). No process of yours left running (check by session). Hand back at most 3 lines.
