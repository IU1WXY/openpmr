# scope-blank: why the scope pane shows no trace on today's build (work plan phase 1, item 2)

Agent: pmr171-dev, Opus high. Call budget 60, hard: 25 for reading and tracing, 20 for the fix and tests, 12 for checks (mostly waiting), 3 for the report. Builds 3-6 min (`tools/build-uhsdr.sh` waits on a lock if another job builds), `make test check` about 17 min, panelsim over 10 min: run them in one detached script with a summary file, waiting in calls of at most 280 s; keep 3 calls to stop everything by its process group if the budget runs out, and name what didn't finish. Never guess (a hard rule since 8 Dec 2026): every claim with its source; what you can't settle is "not known" with what would settle it. No device: the coordinator runs radio rows with the owner. Written 14 Dec 2026 by the coordinator.

## Why
The owner's photo, 14 Dec 2026 21:21 UTC, merge 28's image (main fa938dc4, fork 08566dd3) at 3.504 MHz LSB: the scope pane plain blue with no trace, the waterfall pale with a few lines. The last release the owner saw, test.10 (main f3058a20, fork 43334864), is the comparison; whether test.10 shows a trace at the same frequency on this radio is being checked with the owner (phase 0), so don't assume it. At the time the band path was set for 7 MHz (another job, `bandpath-fix`, owns that): a wrong filter lowers the signal, but a scope normally still draws a noise trace.

## Start
Worktrees `/home/user/Work/pmr171-wt/scope-blank` and its `uhsdr/`, branch `scope-blank` in both (main d7d9bedf, fork 08566dd3). Read first `docs/reports/scope-draw.md`, `scope-fix.md`, `scope-model.md`, `scope-out.md` (heads), `docs/reports/bank1-room.md` and `bank2-code.md` (what moved to sectors 8-9 and the MPU region 3 change on 11 Dec), `docs/reports/linked-off.md` and `app-strip.md` (screen and redraw changes since test.10).

## What to do
1. Every change since test.10 that touches the scope's data or drawing: `git -C uhsdr diff 43334864 08566dd3` and `git diff f3058a20 fa938dc4 -- firmware/ tools/` by search (the FFT and bins, the pane layout and its colours, its reference level and range settings, the redraw scheduling, the tables moved to `.bank2_ro`, the MPU and cache set-up for 0x08100000, the main loop's order). Each with file:line and whether it can blank the trace.
2. The installs: does `tools/swd/run.py flash-boot-test --write` write sectors 8-9 when the ELF has `.bank2_ro`/`.bank2_text`, and check them after? Was merge 28's image on the radio installed that way (`docs/reports/radio-check-14.md`, `-15.md` by search)? A read-only table at the wrong address or in an erased sector would read as 0xFF or 0.
3. Reproduce off the radio where you can: panelsim's scope scenes and the host tests on today's tree and on test.10's; say what panelsim can't show (it may not run the real FFT).
4. Fix the cause you prove, with a test that fails with the fix taken out. If the cause needs the radio to settle, write the exact SWD reads the coordinator should take (symbol, offset, words, what each value should be) and stop there.
5. Checks on the final commit if code changed: `make -C firmware test check`, `tools/build-uhsdr.sh firmware-pmr171` then `firmware-pmr171-rx` (rc 0, warnings at most 36, layout ok, bank 1 free), panelsim, `tools/capped.sh python3 -I -m pytest -q tools/swd`.

## Leave alone
The band path and the start-up frequency apply (`bandpath-fix`'s files: `radio_management.c`'s frequency and filter functions, `pmr171_rfpath_glue.c`, the start-up order); the main screen's voltage, VFO B and filter defaults (`screen-diffs`); TX and its protections, calibration and the serial EEPROM, `STATUS.md`, `README.md`, `CHANGELOG.md`, `docs/public/`, `vendor/`, `swd/`. A new fork call the panel can reach gets a stub in `tools/panelsim/main/stubs.c`. Scratch under `$CLAUDE_JOB_DIR/tmp/sb-*`.

## Report
`docs/reports/scope-blank.md`, at most 30 lines: the changes listed with their verdicts, the cause (or the reads that settle it), the fix, tests and checks, the radio rows for the coordinator. Commit and push after each item, in both repositories (`git push -u origin scope-blank` the first time in each). No process of yours left running. Hand back at most 3 lines, naming every check not run.

## Part 2 (14 Dec 2026, the coordinator, after the report at a43fcf22)
A NaN latch is a fault whatever its source: one bad frame must never blank the scope for good. Call budget 35 more, hard: 20 for the fix and tests, 12 for checks (mostly waiting), 3 for the report.
1. The guard: a non-finite value never enters `FFT_AVGData` (`ui_spectrum.c` case 3: the clamp as `!(x >= 1)` or `isfinite`), nor `scope_columns`, `scope_agc`, `display_offset`; a frame with any non-finite bin or sample is dropped whole and counted. Don't touch `radio_management.c` (bandpath-fix's file); say in the report what guards `1/ads.codec_gain_calc` would need.
2. The count where `diag` reads it (a field in an existing diag record, or a new one the tool reads by symbol); `tools/swd/run.py diag` names a problem when it is non-zero, with host tests.
3. Tests: the model's one-NaN-frame case as a host test (fails with the guard taken out), an inf case, and the trace back within a few frames after the bad one.
4. Checks on the final commit: `make -C firmware test check`, `tools/build-uhsdr.sh firmware-pmr171` then `firmware-pmr171-rx` (rc 0, warnings at most 36, layout ok, bank 1 free), panelsim, `tools/capped.sh python3 -I -m pytest -q tools/swd`.
5. A `## Part 2` section in `docs/reports/scope-blank.md`, at most 10 lines.
