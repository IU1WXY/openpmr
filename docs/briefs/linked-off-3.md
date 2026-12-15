# linked-off-3: finish linked-off-2: no main-loop pass over 20 ms when the main screen comes back

Agent: pmr171-dev, Opus high. Call budget 45, hard: 8 for reading, 25 for the merge, code and host tests, 9 for checks, 3 for the report. Checks: the host tests for the files you change, panelsim (the uncover is drawn), and one `tools/build-uhsdr.sh firmware-pmr171` build (rc 0, warnings at most 36, layout ok, bank 1 free); the coordinator's merge check runs the rest. No device (the coordinator runs the radio rows). Never guess. Written 15 Dec 2026 by the coordinator.

## Why
`git show origin/linked-off-2:docs/reports/linked-off-2.md` (11 Dec, partial): the uncover now runs in parts, but `UiSpectrum_Init` takes 53 ms and `DrawFrame` 25 ms in one pass each (`max_pass_ms` 53); a new warning in the rx build (37 against 36); `test_uiapps` and panelsim not run. A long pass delays the knob and the link (`dial-own`, merged, tunes before redraws).

## Start
Worktrees `/home/user/Work/pmr171-wt/linked-off-3` and its `uhsdr/`, branch `linked-off-3` in both (master df1c5c91, fork bdbb13ef). Merge `origin/linked-off-2` into each first (main 131679df, fork 462954e5) and resolve against today's master (scope-blank's NaN guard in `ui_spectrum.c`, dial-own's 10 ms block, screen-diffs' main view).

## What to do
1. `UiSpectrum_Init` and `DrawFrame` split into steps under 20 ms each, stepped by the uncover stage; the scope's NaN guard and its counters kept.
2. The 37th warning found and fixed.
3. Host tests for the new steps (order, cancel, a key or knob between steps), `test_uikeys`, `test_uiapps`; panelsim's scenes that close an app onto the main screen.
4. Radio rows for the coordinator: the linked-off-2 report's rows (the runner `lo2.py`; the key codes for MENU, BAND and digits it lacked, found), `max_pass_ms` under 20.

## Leave alone
The band path, TX, calibration and the serial EEPROM, `STATUS.md`, `README.md`, `docs/public/`, `vendor/`, `swd/`. A new fork call the panel can reach gets a stub in `tools/panelsim/main/stubs.c`.

## Report
`docs/reports/linked-off-3.md`, at most 20 lines. Commit identity trashphyer <trashphyer@pm.me>; commit and push after each item in both repositories (`git push -u origin linked-off-3`). No process of yours left running. Hand back at most 3 lines.
