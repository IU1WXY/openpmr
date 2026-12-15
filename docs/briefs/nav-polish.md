# nav-polish: the strip's open items and the Receive view's form, to the mock-ups (app-nav, after job 2)

Agent: pmr171-dev, Opus high (Hold to transmit is in the strip; its PTT rules must not change). Call budget 40, hard: 6 for reading, 24 for the code and tests, 7 for checks and screenshots, 3 for the report. Web only. Never guess (a hard rule since 8 Dec 2026). Written 14 Dec 2026 by the coordinator.

## Why
The owner wants the app "world class, to compete with $1000's of dollar professional software" (9 Dec 2026). `docs/reports/nav-strip.md` leaves open: on the laptop Hold to transmit is narrow and its label wraps; at 24 px on the phone the strip takes four rows. The coordinator's look at `nst-1366-16-operate-receive.png` (under `$CLAUDE_JOB_DIR/tmp/nst-shots/`): the Receive view's DSP form runs labels and inputs together in a wrapped line ("800 Hz Width 80 Hz LMS gain 50 NB time 0 ms"), where the mock-up (`docs/design/app-nav/`, "Noise and notch") has one row per control, label left, control right; the control notice line is cut off ("You have contro…", "The demo ra…").

## Start
Worktree `/home/user/Work/pmr171-wt/nav-polish` (branch `nav-polish`, made from `nav-strip`). Read `docs/reports/nav-strip.md`, `docs/app-nav-design.md` § 3, the mock-ups, `~/claude-guides/claude-style-guide/STYLE.md`; then look at today's screenshots in `$CLAUDE_JOB_DIR/tmp/nst-shots/` for every view at both sizes (dark too) and list every place that doesn't match the design's look, before changing anything.

## What to do
1. Hold to transmit: one line, at least the mock-up's width on the laptop, never wrapping at 16 or 24 px; the phone strip at 24 px in three rows or a reason why not with the owner's choice set out.
2. Every view's forms as rows, label left and control right (as the mock-up's Noise and notch), units beside their inputs, groups with headings; checkboxes as switches only if the style guide says so. The notice line not cut off at either size.
3. Your list from Start, each fixed or left with its reason.
4. Layout-check rules for what you fix (Hold to transmit one line and its minimum width; no form row wrapping a label from its control), `node --test web/test/`, `node tools/page-load.js`, `node tools/layout-check.js` (about 5 min: run it detached) pass. Screenshots of every view, both sizes, both text sizes, light and dark, under `$CLAUDE_JOB_DIR/tmp/np-*`, looked at.

## Leave alone
The PTT code, its refusals and release rules, the protocol, the firmware, `STATUS.md`, `README.md`, `docs/public/`, `vendor/`, `swd/`.

## Report
`docs/reports/nav-polish.md`, at most 20 lines, with two before-and-after screenshot paths. Commit and push after each item (`git push -u origin nav-polish` the first time). No process of yours left running (check by session). Hand back at most 3 lines.
