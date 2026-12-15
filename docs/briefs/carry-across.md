# carry-across: ft2-radio and store-v3-fix-3 carried into the one repository (issue #2)

Agent: pmr171-dev, Opus high (firmware branches, merges with conflicts). Call budget 60, hard: 8 for reading, 20 a branch for the carry and its checks, 12 for the pull requests and report. Never guess (a hard rule since 8 Dec 2026). No device. Written 15 Dec 2026 by the coordinator.

## Why
Issue #2 folded pmr171-uhsdr into this repository as `uhsdr/` (PR #4, the import 56c20eee of fork eaf48bce4) and archived the fork. Two branches were in progress in both repositories and are carried across, as Aram's plan says: `ft2-radio` (main e33da0f8, fork 0c7b8d6c3: FT2 on the radio, part 1) and `store-v3-fix-3` (main d0977f09, fork 2a4ff909a: the channel store). Nothing is merged to master here: each becomes a branch with a draft pull request for its own next job.

## Start
Two worktrees from origin/master, made by `tools/wt-new.sh feat-ft2-radio` and `tools/wt-new.sh fix-store-v3` (one repository now). The fork's clone is `/home/user/Work/pmr171-uhsdr-old` (archived on GitHub, read only for you: `git -C` it for `show`, `diff`, `merge-base`). Read `docs/reports/fold-uhsdr.md`, and each branch's own report (`docs/reports/ft2-radio.md`, `docs/reports/store-v3-fix-3.md` or the nearest by search on its branch) for what it was doing and what was left.

## What to do, for each branch
1. Merge the main side (`git merge --no-ff origin/<old branch>`). Resolve conflicts keeping both sides' intent: master's later work wins where they truly clash, and say each one in the report.
2. Port the fork side into `uhsdr/`: for each file the fork branch changed since `git merge-base origin/pmr171 origin/<old branch>` in the fork clone, a three-way `git merge-file` of `uhsdr/<file>` (ours) with the base and the branch's versions (adds and deletes as such). One commit: "Carry fork branch <name> (<hash>) into uhsdr/". Conflicts as in 1.
3. Checks: the branch's host tests and one `tools/build-uhsdr.sh firmware-pmr171` (rc 0, warnings at most 36, layout ok, bank 1 free); a failure the old branch already had (ft2-radio's build failed on its old base: `filtsel.h` missing) is reported, not fixed beyond the merge. One heavy build at a time: start it and wait in calls of at most 280 s.
4. Push (`git push -u origin <new branch>`) and open a draft pull request: what the branch was for, where it stands, the old branches' hashes, "Part of #2", no AI tool named. Stop there.

## Leave alone
The old branches (they stay as they are), master, `STATUS.md`, `CLAUDE.md`, `.github/`, `docs/maintainers/`, `vendor/`, `swd/`. Never run a script of the main checkout. Scratch under `$CLAUDE_JOB_DIR/tmp/carry-*`.

## Report
`docs/reports/carry-across.md` on the `feat-ft2-radio` branch, at most 25 lines: per branch, the merge and its conflicts, the port and its conflicts, checks, the pull request. Commit identity trashphyer <trashphyer@pm.me>; plain one-line commit messages, no trailers; commit and push after each step. No process of yours left running. Hand back at most 3 lines: both pull requests' links and every check not run.
