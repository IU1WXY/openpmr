# mode-row-push: the app's Mode and Sideband follow the radio on every way the mode changes (work plan phase 1, item 4)

Agent: pmr171-dev, Opus high. Call budget 45, hard: 12 for reading and tracing, 18 for the fix and tests, 12 for checks (mostly waiting), 3 for the report. Builds 3-6 min (`tools/build-uhsdr.sh` waits on a lock if another job builds), `make test check` about 17 min, panelsim over 10 min: run them in one detached script with a summary file, waiting in calls of at most 280 s; keep 3 calls to stop everything by its process group if the budget runs out, and name what didn't finish. Never guess (a hard rule since 8 Dec 2026): every claim with its source. No device. Written 14 Dec 2026 by the coordinator.

## Why
`docs/reports/app-strip.md` line 11: the app shows the radio's Mode row (SETTING 0x1031 by its search) and reads it again when STATE's mode changes or a SETTING is pushed. Open since 11 Dec: whether the radio pushes SETTING for the Mode row when the MODE key (or any other way) changes the mode, and what Sideband does on a digital row (FT8 then LSB: does the row stay, move to DIGI or "other"?). The radio checks after it (`docs/reports/radio-check-14.md`, `-15.md`, search "Mode row", "0x1031", "Sideband") hold what was seen. The owner, 14 Dec: "Don't leave loose ends like that ever": the app must show what the radio is on, after every way in.

## Start
Worktrees `/home/user/Work/pmr171-wt/mode-row-push` and its `uhsdr/`, branch `mode-row-push` in both (main d7d9bedf, fork 08566dd3). Read by search: the Mode row's set and get (`settings.c:29` area), where the firmware pushes SETTING frames and for which rows, every mode change path (MODE key, the mode tiles, the app's STATE_SET and SET_VALUE, CAT, memory recall, band memories, the decoders' tune), and `web/strip.js`'s Mode and Sideband handling.

## What to do
1. The table: each way the mode changes, file:line, and whether the app learns the new Mode row and sideband after it (pushed SETTING, STATE, or neither).
2. Fix so every way pushes the Mode row's new value (one place if sound, e.g. where the mode is applied), with host tests per way; the push rate-limited the way other pushed rows are.
3. Sideband on a digital row: decide from the code what the radio does and make the app match it (the row stays on FT8 and the sideband flips, or the app disables Sideband where the row fixes it); `node --test web/test/` cases for each.
4. Checks on the final commit: `make -C firmware test check`, `tools/build-uhsdr.sh firmware-pmr171` then `firmware-pmr171-rx` (rc 0, warnings at most 36, layout ok, bank 1 free), panelsim, `node --test web/test/`, `node tools/page-load.js`, `tools/capped.sh python3 -I -m pytest -q tools/swd`.

## Leave alone
The band path, the frequency paths and start-up (`bandpath-fix`), the scope (`scope-blank`), the voltage, VFO B and filter defaults (`screen-diffs`); TX, calibration and the serial EEPROM, `STATUS.md`, `README.md`, `CHANGELOG.md`, `docs/public/`, `vendor/`, `swd/`. If the mode's apply point is inside `bandpath-fix`'s files, add only the push call and say so in the report. Scratch under `$CLAUDE_JOB_DIR/tmp/mrp-*`.

## Report
`docs/reports/mode-row-push.md`, at most 25 lines: the table before and after, the fix, tests and checks, the radio rows for the coordinator. Commit and push after each item, in both repositories (`git push -u origin mode-row-push` the first time in each). No process of yours left running. Hand back at most 3 lines, naming every check not run.

## Part 2 (14 Dec 2026, the coordinator, after the report at 36418e0b)
The gap you found is a loose end (the owner, 14 Dec: "Don't leave loose ends like that ever"): a SET_VALUE over one link must reach every other connected link as a pushed SETTING, the same way a change from the radio's own keys does, whichever links are up (USB, Bluetooth, the other app). Call budget 25 more, hard: 15 for the fork fix and its host test (a two-link case: the change from link A pushed to link B, not echoed back to A unless that's how A already learns it; check what the code does today for the radio's own changes and match it), 7 for checks, 3 for a `## Part 2` in your report (at most 6 lines). Checks: only the host tests for the files you change, then `tools/build-uhsdr.sh firmware-pmr171` (the machine is busy: start it and wait in calls of at most 280 s). The coordinator's merge check runs the full set (make test check, panelsim, the other build, pytest), so don't run those.
