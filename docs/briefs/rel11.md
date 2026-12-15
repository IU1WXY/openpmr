# rel11: test.11's public text

Agent: pmr171-dev, Opus high (public text that speaks about transmit and safety). Call budget 50, hard: 22 for reading, 20 for writing, 8 for checks, the commit and the report. Never guess (a hard rule since 8 Dec 2026): every feature claim traced to a report or a radio row; what no row has run is "not yet tried". No device, no build. Written 15 Dec 2026 by the coordinator.

## Why
The owner, 15 Dec 2026: "compile a release with everything we have completed up to that point, with the usual write-ups for me to post." The build is `1.0-beta1-test.11`, a test build like test.10 (`docs/public/release-notes-test10.md`, `CHANGELOG.md` § test.10). 85 merges since test.10 (`git log --merges --first-parent f3058a20..HEAD --format=%s`).

## Start
Worktree `/home/user/Work/pmr171-wt/rel11` (branch `rel11`). Read in full: `~/claude-guides/claude-style-guide/STYLE.md` (before writing anything), `docs/release-checklist.md` § 6 and § 8.0. Then `CHANGELOG.md`'s test.10 entry and `docs/public/release-notes-test10.md` as the form to follow, and README.md's works, doesn't, not tested and known bugs parts. Then, by search, the reports of the merged jobs (`docs/reports/<job>.md`, each one's summary and radio rows only), `docs/device-runs.md` (what ran on the radio since 10 Dec) and `docs/test-record.md`. STATUS.md's Pick up here, by search, for the owner's 15 Dec test session.

## What to write
1. `CHANGELOG.md`: a `## 1.0-beta1-test.11 - 2026-12-15` entry, grouped (receive and screen, keys and knob, transmit and protection, digital modes, the app, tools), each line a user-visible change, plain words.
2. `docs/public/release-notes-test11.md` in test.10's form: what changed, where it runs (the PMR-171 only; the TBR-119 and Q900 model tables not yet shipped), how to install and check it (the SHA256SUMS lines are left as `<sha256 of FW-NEW.bin>` and the archive names as `<archive>`: the coordinator fills them after the build), each feature marked tried on the radio (with its row) or not yet tried, known issues, the way back to stock (`docs/install.md`), and What to test.
3. Known issues must include, plainly: the radio's power meter reads far below the real output (23-25 W read as about 1 W on 40 m, 15 Dec), so the watt limit and the SWR trip act on that low reading until the new Power meter scale setting is set against an external meter, and how to set it; CW gave about 10 W where FM gave 23-25 W (cause not found yet); anything else open in the reports.
4. `README.md`: works, doesn't, not tested and known bugs brought up to test.11; the version number everywhere it appears.
5. `docs/public/facebook-post.md`: test.11's post at the top, short (what it fixes and brings), ending with the three links § 8.0 names.
6. Rules for all public text (CLAUDE.md): OpenPMR by name; nothing about TX outside the ham bands; no tester or owner named, no personal details; no legal commentary; Canadian spelling; credit Aram (aramder) for the TX findings as README.md does.

## Leave alone
Code, `pmr171_release.h` and the version commit (the coordinator's), `STATUS.md`, `vendor/`, `swd/`. Never run a script of the main checkout (`~/Work/pmr171-open-source`). Scratch under `$CLAUDE_JOB_DIR/tmp/r11-*`.

## Report
`docs/reports/rel11.md`, at most 15 lines: files written, every claim you couldn't trace (left out or marked), and the placeholders the coordinator fills. Checks: `grep -n "TODO\|XXX" ` on the files you wrote, and that each "tried on the radio" names its row. Commit identity trashphyer <trashphyer@pm.me>; plain one-line commit messages, no trailers; docs only; commit and push after each file (`git push -u origin rel11` the first time). Hand back at most 3 lines.
