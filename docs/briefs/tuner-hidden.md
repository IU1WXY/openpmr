# tuner-hidden: the tuner's "auto" setting row hidden

Agent: pmr171-dev, Sonnet. Call budget 25, hard: keep the last 10 for the checks, the report and the PR. Written WHEN by the coordinator.

## Why
The owner (16 Dec 2026) said yes to hiding the tuner's "auto" row, which the stock doesn't have, and keeping its "time" and "readings" rows.

## Read only
- `~/Work/pmr171-wt/tuner-plan/docs/reports/tuner-plan.md` (draft PR #16, read-only for you): § 3 job 6 and question 4.
- `development/hidden-settings.md` (how a hidden row is recorded, and why), and how earlier rows were hidden there (follow the same way exactly).

## What to do
1. Hide settings row 567 (the tuner's "auto") the same way earlier rows were hidden: its stored value and id stay, it no longer shows on the radio or in the apps. Rows 569 ("time") and 570 ("readings") stay.
2. Record it in `development/hidden-settings.md` with the owner's reason (the stock has no such row; 16 Dec 2026).
3. The tests that list settings rows, updated. Report `docs/reports/tuner-hidden.md`.

## Checks (from `tools/merge-check.sh`)
- `tools/capped.sh make -s -C firmware check test` (host tests).
- If code under `uhsdr/` changes: `tools/build-uhsdr.sh firmware-pmr171` (heavy, one at a time; run detached, `setsid -w nohup tools/build-uhsdr.sh firmware-pmr171 > build/tuner-hidden-build.log 2>&1 &`, wait with `timeout 280 tail --pid=<pid> -f /dev/null` calls) and `tools/capped.sh python3 -I -m pytest -q -p no:cacheprovider tools/txtick`.
- Search each file you change across the build files and check scripts (the panel simulator, the web app and its tests included), and run any harness that includes it.

## Rules for this job
- Work only in your worktree `~/Work/pmr171-wt/tuner-hidden` on branch `tuner-hidden` (made from `origin/master` by `tools/wt-new.sh`). Commit identity `trashphyer <trashphyer@pm.me>` (already set). Plain one-line messages, no trailers. Push after each commit.
- Commit this brief first as `docs/briefs/tuner-hidden.md` (fill in Written WHEN with `date -u`). Your report is `docs/reports/tuner-hidden.md`, at most 80 lines, pushed as it grows so a cut-off loses nothing.
- At the end: `git merge origin/master` (resolve nothing you do not own; if it conflicts outside your files, stop and say so), push, and open a DRAFT pull request with `gh pr create --draft` (title in plain words, body: what it does, how it was checked, what needs the owner at the radio). Never merge, approve or mark it ready.
- No TX: never key the radio, never run anything that writes the radio. No radio runs at all in this job. Never commit anything under `vendor/` or `swd/`. The stock image may be read only through `tools/stock-ana.sh` (the stock analysis tool); never read the calibration sectors, the EEPROM or TX IF values, and never commit calibration values. Public repository: no personal details.
- Heavy builds only through `tools/build-uhsdr.sh` (one at a time on this machine; it waits its turn). Host tests through `tools/capped.sh`.
- Stock means Guohetec's firmware. What we take from the stock is checked against measurement and guarded by our own protections.
- Reply to the coordinator in at most 15 lines: result, branch, last commit, PR number, tests in one line, what needs the owner.
