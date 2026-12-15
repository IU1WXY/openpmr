# tiletext-fix: panelsim's tiletext scene fails after merge 32

Agent: pmr171-dev, Opus high. Call budget 35, hard: 10 for reading and tracing, 12 for the fix and tests, 10 for checks (panelsim's full run takes over 10 minutes: start it detached with a summary file and wait in calls of at most 280 s), 3 for the report. Never guess (a hard rule since 8 Dec 2026): every claim with its source. No device. Written 15 Dec 2026 by the coordinator.

## Why
The merge check on merge 32 (main 341218ac, fork 15d50bfad, 15 Dec 04:31 UTC) failed one panelsim scene, `build/mc-panelsim.log` in the main checkout (read it, don't run anything there): `tiletext: ... FAIL`, "text 'DMR' at 25,37 (31x17) covered in part at 26,39 by a draw in x 0-319 y 0-39, colour 0x0000". It passed at merge 30 (`build/mc-panelsim-recheck.log`). Merged since, touching the screen: linked-off-3 (with linked-off-2: the staged uncover clears in 40-row bands), keys-ind (lasting notices on the main screen), enc-step (the step underline), vhf-ui (the big frequency's digits), bw-cycle, sideband-free, screen-read.

## Start
Worktrees `/home/user/Work/pmr171-wt/tiletext-fix` and its `uhsdr/` (branch `tiletext-fix` in both, at the merge). Read by search: the tiletext scene in `tools/panelsim/main/sim_main.c` (what it presses and when), `tools/panelsim/check.py` (how covers are found), and the draws of a 320x40 black band at y 0 in the changes above.

## What to do
1. The draw's source with file:line, which merge brought it, and whether the radio would show the same (a real fault: a screen's top cleared after it opened) or only the scene's timing.
2. Fix the cause (not the scene, unless the scene is wrong, with the reason); a host test where the code allows one, failing with the fix taken out.
3. Checks: the host tests you change, `tools/build-uhsdr.sh firmware-pmr171` (rc 0, warnings at most 36), then panelsim in full in your worktree (every scene ok). The coordinator's merge check runs the rest.

## Leave alone
TX, calibration and the serial EEPROM, `STATUS.md`, `README.md`, `docs/public/`, `vendor/`, `swd/`. Never run a script of the main checkout (`~/Work/pmr171-open-source`). Scratch under `$CLAUDE_JOB_DIR/tmp/ttf-*`.

## Report
`docs/reports/tiletext-fix.md`, at most 12 lines. Commit identity trashphyer <trashphyer@pm.me>; plain one-line commit messages, no trailers; commit and push after each item in both repositories (`git push -u origin tiletext-fix` the first time in each). No process of yours left running. Hand back at most 3 lines, naming every check not run.
