# nav-shell: the app's views, side list and bottom bar (app-nav build job 1; work plan phase 5, beside)

Agent: pmr171-dev, Opus high (the app holds Hold to transmit; its PTT rules must not change). Call budget 55, hard: 10 for reading, 32 for the code and tests, 9 for checks and screenshots, 4 for the report. Web only: no firmware change, no build, no device. Never guess (a hard rule since 8 Dec 2026): every claim with its source or a screenshot you took. Written 14 Dec 2026 by the coordinator.

## Why
`docs/app-nav-design.md` (on master, 14 Dec 2026) § 6 job 1, with § 3 (the design) and § 7 (what stays the same). The owner's three questions in `docs/reports/app-nav.md` are open; each defaults to "build it" if they say nothing, so build to the recommendations (Settings and Radio together on the phone's fifth tab named Radio; the scope beside the view on a laptop) and keep each easy to change. The design found today's phone Hold to transmit off screen at 24 px text (y=1107-1163 of 844): the layout check makes that a failure.

## Start
Worktree `/home/user/Work/pmr171-wt/nav-shell` (branch `nav-shell`, main only). Read `docs/app-nav-design.md` in full, the mock-ups in `docs/design/app-nav/`, `~/claude-guides/claude-style-guide/STYLE.md` (before designing anything), then `web/index.html`, `web/app.js`, `web/strip.js` by search, and `tools/page-load.js`.

## What to do
1. The shell as § 3 and § 6 job 1 describe: views and addresses (a reload and the back button keep the view), the side list on the laptop, the bottom bar on the phone, every section moved into its view with its ids unchanged, capability hiding kept, the demo working.
2. `tools/layout-check.js` (from `page-load.js`): each view at 1366x768 and 390x844, light and dark, 16 and 24 px text; no sideways scroll of the page or a panel; Hold to transmit in view in every one. Today's failures it finds, written down; the 24 px phone one fixed in this job.
3. `web/test/nav.test.js`: address to view, capability hiding kept, every section id in exactly one view. `node --test web/test/`, `node tools/page-load.js` and the layout check pass; added to `tools/merge-check.sh` beside page-load.
4. Screenshots of each view at both sizes (outside the repository, under `$CLAUDE_JOB_DIR/tmp/ns-*`), looked at before you call it done.

## Leave alone
The PTT code, its refusals and release rules (`web/index.html` around :435), the protocol, the firmware, `STATUS.md`, `README.md`, `docs/public/`, `vendor/`, `swd/`.

## Report
`docs/reports/nav-shell.md`, at most 20 lines: what moved where, the checks, the layout check's list, the screenshots' paths. Commit and push after each item (`git push -u origin nav-shell` the first time). No process of yours left running (check by session). Hand back at most 3 lines, naming every check not run.
