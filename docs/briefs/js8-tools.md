# js8-tools: CommSat, JS8Spotter, js8-tactical and JS8Call's subspace edition, for our JS8 app (research and design)

Agent: general-purpose, Opus high, with web fetch and search. Call budget 40, hard: 30 for research, 10 for the write-up. Read only, apart from the docs below: no code change, no device, no account, nothing posted, starred, forked or cloned to any service. Never guess (a hard rule since 8 Dec 2026): every claim with the page or file it came from; what you can't find is "not found". Send outside services nothing about this project or its owner beyond the names you search for. Written 15 Dec 2026 by the coordinator.

## Why
The owner, 15 Dec 2026: "we need to include commsat and js8spotter features as standard to our js8 app on the phone and laptop. Look also at js8-tactical on github. By possibly mirroring it and checking it for updates to keep it updated. Crediting s2 of course. Also look at supporting js8call subspace edition as well." Our JS8 today: on the radio (`firmware/js8/`, `firmware/third_party/js8call`) and in the web app (`web/js8.js`, `web/js8-ui.js`); the app is GPLv3 or later (`LICENSE`).

## Start
Worktree `/home/user/Work/pmr171-wt/js8-tools` (branch `js8-tools`, main only). Read `docs/coverage.md`'s JS8 rows, the JS8 reports in `docs/reports/` (search `js8`), and `web/js8*.js` and `firmware/js8/` by search, so you know what we have.

## What to find, for each of CommSat, JS8Spotter, js8-tactical (on GitHub; "s2" is who the owner credits: confirm who that is from the repository) and JS8Call's subspace edition
1. What it is, who makes it, where its source is, its licence and whether that licence lets its code or its ideas into our GPLv3 app; its latest release and commit dates.
2. Its features, each in a line, and how it talks to JS8Call (the JS8Call API over TCP/UDP, the log files, its own messages on air).
3. For subspace edition: what it changes on air (new frame types, speeds, message formats) and whether a station running plain JS8Call or ours can still talk to it; what supporting it in our JS8 (radio and app) would take.

## Write
`docs/js8-tools.md` (at most 100 lines): the four, side by side; the features our JS8 app should carry as standard on the phone and laptop, each mapped to where it goes (the app's Digital views, the radio, both); how js8-tactical could be kept current: a mirror (a fork under the owner's GitHub, which is public and needs the owner's word, with the exact steps) or a pinned copy in our tree with a check for new upstream releases run by a script, with credit text; a job list in order, each with its model and a call budget. `docs/reports/js8-tools.md` (at most 15 lines): the findings and the questions only the owner can answer, one line each with a recommendation. Commit identity trashphyer <trashphyer@pm.me>; commit and push branch `js8-tools` (`git push -u origin js8-tools`). Hand back at most 4 lines.
