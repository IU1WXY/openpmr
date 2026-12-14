# osc-own: the Si5351 entry points rewritten as ours (kept-parts job 1, H5; work plan phase 2, beside phase 1)

Agent: pmr171-dev, Opus high (it sets the LO for receive and TX). Call budget 35, hard: 10 for reading and tracing, 13 for the code and host tests, 10 for checks (mostly waiting), 2 for the report. Builds 3-6 min (`tools/build-uhsdr.sh` waits on a lock while other jobs build), `make test check` about 17 min, panelsim over 10 min: run them in one detached script with a summary file, waiting in calls of at most 280 s; keep 3 calls to stop everything by its process group if the budget runs out, and name what didn't finish. Never guess (a hard rule since 8 Dec 2026): every claim with its source. No device. Written 14 Dec 2026 by the coordinator.

## Why
The owner, 9 and 14 Dec 2026: purge or rewrite every piece of the old UHSDR code. `docs/reports/kept-parts.md` (row H5, job 1, guard entry 1): UHSDR's `osc_si5351a.c` (348 B, 9 entry points) still drives the Si5351 over our `firmware/si5351` plans and `Pmr171Si5351_Write` (`pmr171_expander_glue.c:207`).

## Start
Worktrees `/home/user/Work/pmr171-wt/osc-own` and its `uhsdr/`, branch `osc-own` in both (main 018f7573, fork 08566dd3). Read the plan's H5 row and its § The 12 kHz shift, `docs/legacy-purge-plan.md` §2 (the guard), `tools/legacy-symbols.txt`, then by search: the 9 entry points and every caller (`osc_interface.c`), `firmware/si5351/`, what the Si5351 clocks on this radio (`docs/hardware-reference.md`) next to the LO's PLL (`Pmr171Pll_Tune`).

## What to do
1. The 9 entry points, each with its callers and what it does on this radio (some may be dead on the PMR-171: then removed, not rewritten).
2. Our glue over `firmware/si5351` in their place, the same behaviour bit for bit where the radio uses it (frequencies, PPM, the next-frequency step, the outputs on and off); `osc_si5351a.c` out of the PMR-171 build; the guard gets `Si5351a_Init`, `Si5351a_SetPPM`, `Si5351a_PrepareNextFrequency`.
3. Host tests: each entry point's register writes before and after are the same for a set of frequencies across every band the radio tunes, the PPM limits, and the guard catching the old names.
4. Checks on the final commit: `make -C firmware test check`, `tools/build-uhsdr.sh firmware-pmr171` then `firmware-pmr171-rx` (rc 0, warnings at most 36, layout ok, bank 1 free, and its size against merge 28's), panelsim, `tools/capped.sh python3 -I -m pytest -q tools/swd`.

## Leave alone
The frequency path, band path and start-up (`bandpath-fix`: `radio_management.c`, `pmr171_rfpath_glue.c`, the PLL glue), the scope (`scope-blank`), the screen (`screen-diffs`), the Mode row (`mode-row-push`); TX rules and protections, calibration and the serial EEPROM (if the PPM comes from calibration, read it the same way, never change where it is stored), `STATUS.md`, `README.md`, `CHANGELOG.md`, `docs/public/`, `vendor/`, `swd/`. A new fork call the panel can reach gets a stub in `tools/panelsim/main/stubs.c`. Scratch under `$CLAUDE_JOB_DIR/tmp/oo-*`.

## Report
`docs/reports/osc-own.md`, at most 20 lines: the 9 entry points and what became of each, tests and checks, bytes, and the radio rows for the coordinator (each band tuned, the LO read back). Commit and push after each item, in both repositories (`git push -u origin osc-own` the first time in each). No process of yours left running. Hand back at most 3 lines, naming every check not run.
