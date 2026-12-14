# screen-diffs: the main screen's other faults in the owner's 14 Dec photo (work plan phase 1, item 2)

Agent: pmr171-dev, Opus high. Call budget 50, hard: 18 for reading and tracing, 18 for the fixes and tests, 11 for checks (mostly waiting), 3 for the report. Builds 3-6 min (`tools/build-uhsdr.sh` waits on a lock if another job builds), `make test check` about 17 min, panelsim over 10 min: run them in one detached script with a summary file, waiting in calls of at most 280 s; keep 3 calls to stop everything by its process group if the budget runs out, and name what didn't finish. Never guess (a hard rule since 8 Dec 2026): every claim with its source. No device. Written 14 Dec 2026 by the coordinator.

## Why
The owner's photo, 14 Dec 2026 21:21 UTC, merge 28's image (main fa938dc4, fork 08566dd3): VFO A LSB with the filter at 300 Hz, 3.504 MHz; VFO B 0.875.750 MHz; two 13.1 V readouts on the main screen. The owner: "We literally went backwards from the last release" (test.10: main f3058a20, fork 43334864).

## Start
Worktrees `/home/user/Work/pmr171-wt/screen-diffs` and its `uhsdr/`, branch `screen-diffs` in both (main d7d9bedf, fork 08566dd3). Read by search: where the main screen draws the supply voltage (every caller), the reports `main-screen.md`, `main-screen-2.md`, `screen-fixes-1.md`, `screen-fixes-2.md`, `app-strip.md`; the VFO B value's history in `docs/status-archive.md` (search "0.875" and "divide"); the per-mode filter defaults and where a filter width is stored per mode.

## What to do
1. **Two voltage readouts**: each draw site with file:line, which change added the second (commit), and since when. One readout, where the screen design (`docs/reports/main-screen*.md`) puts it; a panelsim scene or host test that counts voltage readouts and fails with two.
2. **VFO B at 0.875750 MHz**: a quarter of 3.503 MHz. Find the divide-by-four fault's fix (commit) and prove no path left can still produce it (every writer of VFO B: swap, A=B, split, band memories, the app, CAT, the store's load). If a stored value from before the fix is all it is, say so; the coordinator resets the radio's settings with the owner. If a path still divides, fix it with a test.
3. **300 Hz on LSB**: the LSB filter default in today's code and in test.10's; every way a filter width gets stored per mode (filter key, the app's Filter, STATE_SET, CAT). If 300 Hz is a default or a path that stores a CW width for a voice mode, fix it with a test; if it was set from outside (the coordinator's radio checks set filters by the link), say so with the evidence.
4. Checks on the final commit: `make -C firmware test check`, `tools/build-uhsdr.sh firmware-pmr171` then `firmware-pmr171-rx` (rc 0, warnings at most 36, layout ok, bank 1 free), panelsim, `tools/capped.sh python3 -I -m pytest -q tools/swd`, `node --test web/test/`.

## Leave alone
The band path and the start-up frequency apply (`bandpath-fix`), the scope and waterfall (`scope-blank`), the Mode row's push (`mode-row-push`); TX and its protections, calibration and the serial EEPROM, `STATUS.md`, `README.md`, `CHANGELOG.md`, `docs/public/`, `vendor/`, `swd/`. A new fork call the panel can reach gets a stub in `tools/panelsim/main/stubs.c`. Scratch under `$CLAUDE_JOB_DIR/tmp/sd-*`.

## Report
`docs/reports/screen-diffs.md`, at most 25 lines: each fault's cause, fix and test, the checks, and the radio rows for the coordinator. Commit and push after each item, in both repositories (`git push -u origin screen-diffs` the first time in each). No process of yours left running. Hand back at most 3 lines, naming every check not run.

## Part 2 (14 Dec 2026, the coordinator, after the report at 54e112ea)
The path you found is a loose end (the owner, 14 Dec: "Don't leave loose ends like that ever"): with SSB's remembered path 0 the chain takes the next applicable path after the current one (`audio_filter.c:1046-1083`), so CW at 300 Hz, then LSB, can leave LSB at 300 Hz. Fix: a mode with no remembered path (or one not applicable to it) gets that mode's own default width, never a width carried from the mode before; the same for every mode (SSB, CW, AM, FM, DIGI). Host tests: each mode entered from each other mode with no memory gets its default; a remembered path is kept. Call budget 22 more, hard: 14 for the fix and tests, 6 for checks (the host tests for your files and one `tools/build-uhsdr.sh firmware-pmr171` build; the coordinator's merge check runs the full set), 2 for a `## Part 2` in your report (at most 5 lines). The PWR short cycle's supply step: keep your default (dropped); the owner is asked.
