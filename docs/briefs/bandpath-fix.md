# bandpath-fix: the filters follow the frequency on every way in, start-up included (work plan phase 1, item 1)

Agent: pmr171-dev, Opus high (the band path feeds the TX filters too). Call budget 60, hard: 15 for reading and tracing, 25 for the code and host tests, 15 for checks (mostly waiting), 5 for the report. Builds 3-6 min, `make test check` about 17 min, panelsim over 10 min: run them in one detached script with a summary file, one build at a time, waiting in calls of at most 280 s; keep 3 calls to stop everything by its process group if the budget runs out, and name what didn't finish. Never guess (a hard rule since 8 Dec 2026): every claim with its source. No device: the radio is in use for phase 0. Written 14 Dec 2026 by the coordinator.

## Why
The owner, 14 Dec 2026: "Well obviously if we change the band over USB the filters need to change too ... Don't leave loose ends like that ever." On the radio (merge 28's fork image), `diag` read the band path last applied at 6,991,000 Hz (7.003 MHz less the 12 kHz shift) while the dial was at 3.503-3.504 MHz after a restart; 14 calls since boot. Then three link jumps (3.505, 7.003, 3.503 MHz by STATE_SET) each applied it correctly (last_hz 3,493,000, 6,991,000, 3,491,000). So some way into a frequency skips `RadioManagement_SetHWFiltersForFrequency` (`radio_management.c:1089`, `:1803`; `Pmr171RfPath_SetFrequency` in `pmr171_rfpath_glue.c`); start-up is the first suspect (`uitime_dial_load`, the model answer before the dial loads, review-fixes-2). `docs/work-plan.md` phase 1 item 1 and its rules.

## Start
Worktrees `/home/user/Work/pmr171-wt/bandpath-fix` and its `uhsdr/`, branch `bandpath-fix` in both (master 0539ed24, fork 08566dd3). Read by search: `RadioManagement_ChangeFrequency` and every caller; `RadioManagement_SetHWFiltersForFrequency` and `hop_holds`; `Pmr171RfPath_SetFrequency`; the start-up order in `ui_configuration.c` and `uhsdr_main.c` (where the dial is loaded and when the first frequency is applied); `Pmr171Pll_Tune` and `pmr171_pll_glue.c:136-138` (a retune that may set the LO without the filters); the mode change paths and where each sets the mode's filter width.

## What to do
1. **Every way in**, listed with file:line: start-up, knob, keys and the band key, keypad entry, the band list, memory recall, scan, VFO A/B and swap, split, RIT/XIT, the app (STATE_SET, KEY), CAT (0x09 and every frequency or VFO command), the mode tiles' tune (FT8 and the decoders' usual frequencies), hop, satellite Doppler, the PLL retune. For each: does it apply the band path for the frequency in use, and the mode's filter for the mode in use? The table goes in the report.
2. **Fix** so all of them do, at one place if that's sound (the frequency actually set on the LO and the band path can't differ, and the TX key-up checks the band path against the TX frequency before keying and refuses with a reason if they differ, with its text). Start-up applies the band path for the loaded dial.
3. **Tests**: one host test per way in, the band path and mode filter after it; start-up's order; the TX check refusing a mismatch. Each fails with its line taken out.
4. **`diag` flags it**: `tools/swd/run.py diag` reports a problem when the band path's last frequency isn't the LO for the dial in use (read both), with host tests.
5. Checks on the final commit: `make -C firmware test check`, `tools/build-uhsdr.sh firmware-pmr171` then `firmware-pmr171-rx` (rc 0, warnings at most 36, layout ok, bank 1 free), panelsim, `tools/capped.sh python3 -I -m pytest -q tools/swd`, `node --test web/test/`, `node tools/page-load.js`.

## Leave alone
The protections' thresholds, the TX range and lock, calibration and the serial EEPROM, `STATUS.md`, `README.md`, `CHANGELOG.md`, `docs/public/`, `vendor/`, `swd/`. A new fork call the panel can reach gets a stub in `tools/panelsim/main/stubs.c`. Scratch under `$CLAUDE_JOB_DIR/tmp/bpf-*`.

## Report
`docs/reports/bandpath-fix.md`, at most 30 lines: the table of ways in (before and after), the cause of the 14 Dec reading, the fix, the tests and checks, and the radio rows the coordinator must run. Commit and push after each item, in both repositories (`git push -u origin bandpath-fix` the first time in each). No process of yours left running. Hand back at most 3 lines, naming every check not run.
