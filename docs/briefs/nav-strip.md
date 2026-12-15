# nav-strip: the operating strip, laptop and phone (app-nav build job 2; phase 5, beside)

Agent: pmr171-dev, Opus high (the strip holds Hold to transmit; its PTT rules must not change). Call budget 50, hard: 8 for reading, 30 for the code and tests, 8 for checks and screenshots, 4 for the report. Web only: no firmware change, no build, no device. Never guess (a hard rule since 8 Dec 2026). Written 14 Dec 2026 by the coordinator.

## Why
`docs/app-nav-design.md` § 6 job 2 and § 3 (the strip), on the shell `nav-shell` built (branch base f8a6ba56; `docs/reports/nav-shell.md`). Today on a laptop the strip sits inside the middle column, not across the top as the design has it; on a 24 px phone the strip's meters fail the layout check in 38 cases (the shell's known-failure list).

## Start
Worktree `/home/user/Work/pmr171-wt/nav-strip` (branch `nav-strip`, made from `nav-shell`). Read `docs/app-nav-design.md` § 3 and § 6, the mock-ups in `docs/design/app-nav/`, `docs/reports/nav-shell.md`, `~/claude-guides/claude-style-guide/STYLE.md`, then `web/strip.js`, `web/strip.test.js` (or `web/test/strip.test.js`), `tools/layout-check.js` and the strip's markup by search.

## What to do
1. The one-row laptop strip across the top (frequency, step, Mode, Sideband, Filter, Power, the meters, Hold to transmit), the three-row phone strip above the bottom bar, as the mock-ups show; the docking CSS `strip.test.js` checks is replaced with what the design needs, the test changed with it, saying why.
2. The Mode, Filter, Power and frequency sheets on the phone (above the strip, closing on Esc and outside taps), TX state in the meters while keyed, the notices in one line.
3. Tests: `strip.test.js` additions for each sheet and the TX state; layout-check: the strip at most 90 px (laptop) and 170 px (phone) at 16 px, sheets ending above the strip, Hold to transmit in view; the 38 strip failures gone from the known list (any left, each with its reason).
4. `node --test web/test/`, `node tools/page-load.js`, `node tools/layout-check.js` pass. Screenshots of every view at both sizes and both text sizes, under `$CLAUDE_JOB_DIR/tmp/nst-*`, looked at.

## Leave alone
The PTT code, its refusals and release rules, the protocol, the firmware, `STATUS.md`, `README.md`, `docs/public/`, `vendor/`, `swd/`.

## Report
`docs/reports/nav-strip.md`, at most 20 lines. Commit and push after each item (`git push -u origin nav-strip` the first time). No process of yours left running (check by session). Hand back at most 3 lines, naming every check not run.
