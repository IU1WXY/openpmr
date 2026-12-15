# vhf-ui: FM by default on VHF and UHF, and the big frequency's 1 Hz digit above 100 MHz

Agent: pmr171-dev, Opus high. Call budget 35, hard: 10 for reading and tracing, 15 for the fixes and tests, 6 for checks, 4 for the report. Never guess (a hard rule since 8 Dec 2026): every claim with its source; what you can't settle is "not known" with what would settle it. No device: the coordinator runs the rows. Written 15 Dec 2026 by the coordinator.

## Why
The owner's test, 15 Dec 2026, merge 30: "digi mode is not the good default mode for those bands" (VHF and UHF). The digital mode there came from the coordinator setting mode 6 (digital LSB) over the link at 146.520 MHz, which the band memory then kept; the owner wants FM to be what those bands start in. Also seen: from 100 MHz up the big frequency drops its 1 Hz digit.

## Start
Worktrees `/home/user/Work/pmr171-wt/vhf-ui` and its `uhsdr/` (branch `vhf-ui` in both). Read by search: the band memories' defaults (each band's first mode and frequency, where a fresh or reset store gets them, the model and board tables they key on), how a band memory keeps the last mode, the main view's frequency draw (`firmware/mainview/`, the fork's frequency display) and how it lays out 9 or more digits, and `docs/reports/enc-step.md` (the step underline per digit, merged in this base).

## What to do
1. The default mode per band, as a table: today's value and its source, for every band the PMR-171 row covers. VHF and UHF bands (2 m, 1.25 m where present, 70 cm, and any service band in that range) start in FM; HF keeps what it has unless it's wrong for the band's use (say so; don't change HF without cause). A band memory still keeps the user's last mode: this is the default only.
2. The 1 Hz digit: the cause with file:line, and the fix so every frequency from 0 to the top of the range shows the same digits as below 100 MHz, with the step underline still under the right digit. Host test or panelsim scene at 146.520.001 MHz and 446.000.005 MHz, failing with the fix taken out.
3. Checks: the host tests you add or change, then one `tools/build-uhsdr.sh firmware-pmr171` (rc 0, warnings at most 36, layout ok, bank 1 free; it waits on a lock while another build runs: start it and wait in calls of at most 280 s). Panelsim scenes you add are run by the coordinator's merge check.

## Leave alone
The band path and filters, TX, calibration and the serial EEPROM, the knob and its step (`enc-step`), `STATUS.md`, `README.md`, `docs/public/`, `vendor/`, `swd/`. Never run a script of the main checkout (`~/Work/pmr171-open-source`). A new fork call the panel can reach gets a stub in `tools/panelsim/main/stubs.c`. Scratch under `$CLAUDE_JOB_DIR/tmp/vui-*`.

## Report
`docs/reports/vhf-ui.md`, at most 20 lines: the table, the digit's cause and fix, tests and checks, the radio rows (receive only: a band reset to 2 m shows FM; 146.520.001 MHz shows every digit). Commit identity trashphyer <trashphyer@pm.me>; plain one-line commit messages, no trailers; commit and push after each item in both repositories (`git push -u origin vhf-ui` the first time in each). No process of yours left running. Hand back at most 3 lines, naming every check not run.
