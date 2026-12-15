# keys-ind-2: the PA panel's rows overlap, and the two notice scenes fail

Agent: pmr171-dev, Opus high. Call budget 40, hard: 8 for reading, 14 for the fixes and tests, 14 for checks (panelsim's full run takes over 10 minutes: start it detached with a summary file and wait in calls of at most 280 s; build once), 4 for the report. Never guess (a hard rule since 8 Dec 2026): every claim with its source. No device. Written 15 Dec 2026 by the coordinator.

## Why
`keys-ind` (merged; `docs/reports/keys-ind.md`) handed back panelsim not run. The full run on the merge (`/home/user/.claude/jobs/8d7d82b5/tmp/ttf-trace/panelsim-full-369e44c3.log`, read by search) fails three of its scenes:
- papanel: "text 'Power step' at 32,74 (226x15) covered in part at 108,88 by the text 'Watt limit'", and the same for VHF/UHF limit by TX range and TX range by Tune power: the six rows are 14 px apart with text 15-16 px tall.
- txoffnote: "sim failed: TX lock 0, notice Muted: hold AF to unmute".
- mutenote: "sim failed: volume 0, notice TX off: hold PA. Muted: hold AF".

## Start
Worktrees `/home/user/Work/pmr171-wt/keys-ind-2` and its `uhsdr/` (branch `keys-ind-2` in both, at the merge). Read by search: the Power panel's row layout (the fork's panel draw for UK_PA, its row pitch and font), the two scenes in `tools/panelsim/main/sim_main.c`, the stubs they lean on (`tools/panelsim/main/stubs.c`: the TX lock row, the speaker volume) and `uk_notice` in `firmware/uikeys/`.

## What to do
1. papanel: the six rows fit with no overlap on the radio's 320x240 screen, the panel's frame and its selected-row mark still right; a host or panelsim check that fails with the overlap back.
2. txoffnote and mutenote: say whether each is a scene or stub fault or a firmware fault (the notice wrong for the state), with the evidence; fix the right one. Each scene shows its one notice; a third scene with TX off and muted at once shows the combined notice and checks it fits the screen's width.
3. Checks: the host tests you change (`test_uikeys`, `test_uikeys_rxonly`, `test_uiapps`), one `tools/build-uhsdr.sh firmware-pmr171` (rc 0, warnings at most 36), then panelsim in full in your worktree: every scene ok (129 or more). Hand back no check as not run.

## Leave alone
TX behaviour, the protections, calibration and the serial EEPROM, `STATUS.md`, `README.md`, `docs/public/`, `vendor/`, `swd/`. Never run a script of the main checkout (`~/Work/pmr171-open-source`). Scratch under `$CLAUDE_JOB_DIR/tmp/ki2-*`.

## Report
`docs/reports/keys-ind-2.md`, at most 12 lines. Commit identity trashphyer <trashphyer@pm.me>; plain one-line commit messages, no trailers; commit and push after each item in both repositories (`git push -u origin keys-ind-2` the first time in each). No process of yours left running. Hand back at most 3 lines.
