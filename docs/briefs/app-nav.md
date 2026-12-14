# app-nav: the app's navigation and layout, designed (app review job 4, design half; work plan phase 5, beside)

Agent: pmr171-dev, Opus xhigh (design of the app the owner wants "world class, to compete with $1000's of dollar professional software", 9 Dec 2026). Call budget 40, hard: 25 for reading the app and the guides, 12 for the design and its mock-ups, 3 for the report. No firmware change, no build, no device. Past about 150k tokens of context with work left: write what you have and what's left, commit, push, stop. Never guess (a hard rule since 8 Dec 2026): every claim about today's app with file:line or a screenshot you took. Written 14 Dec 2026 by the coordinator.

## Why
`docs/app-review.md` job 4: the app is one page of about 20 sections; views grouped (Operate, Digital, Channels and memories, Log, Settings, Radio), a side list on the laptop with the scope beside the view, a bottom bar on the phone; "L: design first (Opus xhigh), then build". Jobs 1-3 are done (`docs/reports/app-strip.md`: the operating strip and one mode list). The owner, 29 Nov: "completely control the radio and settings 100% from either a phone or laptop's extension application".

## Start
Worktree `/home/user/Work/pmr171-wt/app-nav` (branch `app-nav`; main only). Read in full `~/claude-guides/claude-style-guide/STYLE.md` (CORE §5.6: read before designing anything). Then `docs/app-review.md`, `docs/reports/app-design.md` (3 Dec: web app first, Tauri 2 for the native rows), `docs/reports/app-strip.md`, `docs/coverage.md`'s app rows, and `web/index.html`, `web/app.js`, `web/strip.js` by search (every section, how each is shown, the demo mode). Screenshots of today's app in the demo with headless Chromium (as app-strip did; keep them outside the repository, under `$CLAUDE_JOB_DIR/tmp/an-*`).

## What to do
1. Today's sections, each with what it does and who reaches for it how often (operating, digital modes, channels, logging, settings, radio upkeep).
2. The design: the groups, the laptop layout (side list, scope beside the view, the strip), the phone layout (bottom bar, the strip, sheets), how each of today's sections maps into it, keyboard use on the laptop, what stays one tap away while keyed (Hold to transmit, power, SWR), dark and light, large text. Compare it with what operators of professional programs expect, naming the features, not copying any program's look.
3. Static mock-ups of the laptop and phone layouts as HTML pages under `docs/design/app-nav/` (no images taken from other programs; our own markup and the app's own styles), each opened in headless Chromium at 1366x768 and 390x844 and checked for overflow.
4. The build plan: jobs in order, each small enough for one Opus high job of 40-60 calls, with the tests each adds (`node --test web/test/`, `tools/page-load.js`, a layout check), and what stays the same so nothing the app does today is lost.

## Leave alone
`web/` itself (design only), the firmware, `STATUS.md`, `README.md`, `docs/public/`, `vendor/`, `swd/`.

## Report
`docs/app-nav-design.md` (the design, at most 120 lines) and `docs/reports/app-nav.md` (at most 20 lines: what was decided, the build jobs, the questions only the owner can answer, one line each with a recommendation). Commit and push branch `app-nav` (`git push -u origin app-nav`). Hand back at most 4 lines.
