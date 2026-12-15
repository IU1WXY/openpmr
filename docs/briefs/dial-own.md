# dial-own: the radio's own knob, measured and made quick, its read rewritten as ours (kept-parts job 2, K2)

Agent: pmr171-dev, Opus high (the dial sets the frequency, and the band path follows it). Call budget 40, hard: 12 for reading and tracing, 18 for the code and host tests, 7 for checks, 3 for the report. Checks: the host tests for the files you change and one `tools/build-uhsdr.sh firmware-pmr171` build (rc 0, warnings at most 36, layout ok, bank 1 free); the coordinator's merge check runs the full set. The machine is shared by several jobs: wait in calls of at most 280 s. Never guess (a hard rule since 8 Dec 2026): every claim with its source. No device. Written 14 Dec 2026 by the coordinator.

## Why
The owner asked on 11 Dec 2026 why the knob responds slowly. What was measured then was the app's knob (`linked-off`: the first link turn 137-141 ms, now 6-11 ms); the radio's own knob was never measured. `linked-off`'s report (`docs/reports/linked-off.md` line 7-9): `Pmr171UiKeys_Uncover` takes 95 ms in one pass, `max_pass_ms` 95; the unfinished branch `linked-off-2` works on that pass (read it: `git log origin/linked-off-2`, don't redo it). `docs/reports/kept-parts.md` row K2: `ui_rotary.c` (`UiDriverEncoderRead`) and `CheckFrequencyEncoder` (inlined in `ui_driver.c`) are UHSDR's; the speed curve is ours (`firmware/uitime`).

## Start
Worktrees `/home/user/Work/pmr171-wt/dial-own` and its `uhsdr/`, branch `dial-own` in both (main c2ace307, fork 08566dd3). Read by search: the encoder's timer and pins, `UiDriverEncoderRead`, `CheckFrequencyEncoder` and where the main loop calls it, how a detent becomes `df.tune_new` and then the LO, what can run between them (the redraws, the app, the decoders), `firmware/uitime`, `firmware/keys`, the link knob path linked-off changed (tune first, draw after).

## What to do
1. **The path and its delays**, file:line: from a detent to the LO, every step and what can hold it (a long main-loop pass, a redraw, a poll period, the speed curve's dead time). What off-radio evidence shows the knob slow or not; what only the radio can show.
2. **Counters** the coordinator reads by SWD on the radio: detents counted, the longest and the last time from a detent to its LO write, the main loop's longest pass since boot (reuse `pmr171_linkdiag` or `pmr171_diag` words if room; `tools/swd/run.py diag` prints them, with a host test).
3. **The fix** for what the path shows: a detent tunes before any redraw (as the link knob does), the main loop never waits a redraw before reading the encoder; the detent read moved into `firmware/keys` as ours with host tests (one detent one step, a bounce never counts back, a fast spin keeps every step, the speed curve unchanged unless it is the cause); the guard gets `UiRotaryEncoderInit`.
4. Radio rows for the coordinator: the owner turns the knob slowly, then fast, while the tool reads the counters.

## Leave alone
The band path, the frequency apply and the follower (`bandpath-fix`), the scope (`scope-blank`), the main screen (`screen-diffs`), the Si5351 (`osc-own`), `linked-off-2`'s branch; TX, calibration and the serial EEPROM, `STATUS.md`, `README.md`, `CHANGELOG.md`, `docs/public/`, `vendor/`, `swd/`. A new fork call the panel can reach gets a stub in `tools/panelsim/main/stubs.c`. Scratch under `$CLAUDE_JOB_DIR/tmp/do-*`.

## Report
`docs/reports/dial-own.md`, at most 25 lines: the path and its delays, the counters, the fix and tests, the build, the radio rows. Commit and push after each item, in both repositories (`git push -u origin dial-own` the first time in each). No process of yours left running. Hand back at most 3 lines, naming every check not run.
