# cw-drive: CW gives 10 W where FM gives 23-25 W

Agent: pmr171-dev, Opus high (TX drive). Call budget 40, hard: 15 for reading and tracing, 15 for the fix and tests, 6 for checks, 4 for the report. Never guess (a hard rule since 8 Dec 2026): every claim with its source; what you can't settle is "not known" with what would settle it. No device: TX needs the owner, so you write the rows and the coordinator runs them. Written 15 Dec 2026 by the coordinator.

## Why
The owner's test, 15 Dec 2026 about 03:15 UTC, merge 30, 40 m into the antenna through the ATU, power step 25, watt limit 50 W: FM 23-25 W on the owner's tuner, CW 10 W ("Cw only does 10w"). Our own meter reads low at every power (`tx-meter`, merged in this base), so the tuner is the reference.

## Start
Worktrees `/home/user/Work/pmr171-wt/cw-drive` and its `uhsdr/` (branch `cw-drive` in both). Read `docs/reports/tx-meter.md` (the drive record: step, DAC1, factor, trims). Then by search: how the TX drive is set per mode in the fork (power step to DAC and the IQ or audio amplitude; UHSDR's CW generation, its amplitude and envelope, any per-mode scale such as the CW TX gain or the power factor; FM's path for comparison), and the stock's per-mode drive (`docs/stock-firmware.md`, then `tools/stock-ana.sh`: disassembly only, nothing copied).

## What to do
1. The cause, with file:line: what differs between CW and FM at the same step (DAC values, IQ amplitude, a CW-only scale, the keyer's envelope). Say how much each difference should cost in watts, and whether it matches 10 W against 23-25 W.
2. Fix so CW at a given step gives what FM gives at that step, unless the stock sets CW lower on purpose (then report it with its source and make no change; the owner decides). The protections, the watt limit and the TX range hold as they are. Host tests: CW and FM drive equal per step, failing with the fix taken out.
3. Radio rows for the coordinator and the owner: CW key-down 3 s at steps 5, 15 and 25 at 7.030 MHz into the ATU, the tuner's watts against `run.py diag`'s last key-up record each time.
4. Checks: the host tests you add or change, then one `tools/build-uhsdr.sh firmware-pmr171` (rc 0, warnings at most 36, layout ok, bank 1 free; it waits on a lock while another build runs: start it and wait in calls of at most 280 s). The coordinator's merge check runs the full set.

## Leave alone
The meter and its scale (`tx-meter`), the protections, the TX range and lock, calibration and the serial EEPROM, `STATUS.md`, `README.md`, `docs/public/`, `vendor/`, `swd/`. Never run a script of the main checkout (`~/Work/pmr171-open-source`). Scratch under `$CLAUDE_JOB_DIR/tmp/cwd-*`.

## Report
`docs/reports/cw-drive.md`, at most 20 lines: the cause, the fix or why none, tests and checks, the radio rows. Commit identity trashphyer <trashphyer@pm.me>; plain one-line commit messages, no trailers; commit and push after each item in both repositories (`git push -u origin cw-drive` the first time in each). No process of yours left running. Hand back at most 3 lines, naming every check not run.
