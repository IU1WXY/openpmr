# nav-merge: the app's new layout brought up to master, with Sideband free again

Agent: pmr171-dev, Opus high (the strip holds Hold to transmit). Call budget 30, hard: 5 for reading, 17 for the merge and fixes, 6 for checks, 2 for the report. Web only. Never guess. Written 15 Dec 2026 by the coordinator.

## Why
Branch `nav-merge` starts at `nav-polish` (5e3528c9: nav-shell, nav-strip, nav-polish; reports in `docs/reports/nav-*.md`). Master (df1c5c91) has since merged `mode-row-push`, whose `web/strip.js` and `web/app.js` changes conflict with the new strip. Its Sideband lock on FT8, FT4, JS8, WSPR and Olivia is wrong (`CLAUDE.md`, the owner, 15 Dec 2026: "people need the ability to change the sideband if they choose to. I've said this already, USB as default is perfect though").

## What to do
1. `git merge origin/master` in `/home/user/Work/pmr171-wt/nav-merge`; resolve `web/strip.js`, `web/app.js` and any other conflict keeping both sides' behaviour: mode-row-push's pushed-SETTING handling and the Mode row, inside the new strip and its sheets.
2. Sideband: never locked; picking a digital mode sets USB once, and the user's pick after that holds (per mode, kept like the other strip choices); the Mode row stays on the mode when the sideband changes (the radio side is job `sideband-free`); `strip.test.js` cases for both.
3. `node --test web/test/`, `node tools/page-load.js`, `node tools/layout-check.js` (detached, about 5 min) pass; screenshots of Operate and the Mode sheet at both sizes under `$CLAUDE_JOB_DIR/tmp/nm-*`, looked at.

## Leave alone
The PTT code, its refusals and release rules, the firmware, `STATUS.md`, `README.md`, `docs/public/`, `vendor/`, `swd/`.

## Report
`docs/reports/nav-merge.md`, at most 12 lines. Commit identity trashphyer <trashphyer@pm.me>; commit and push (`git push -u origin nav-merge`). Hand back at most 3 lines.
