# txrows-followup: PR #34's review follow-ups (16 Dec 2026)

Branch `txrows-followup`, stacked on `tx-rows` (PR #34, which holds #30) and `feat-swd-jlink` (PR #45, merged in at 6561aaf7 for `--probe-type`: one conflict, `tools/swd/test_run.py`, where both add tests at the end; both blocks kept). It holds #34, #30 and #45 until they merge. Nothing under `uhsdr/` changed, so no firmware build.

## The four follow-ups (aramder's first review of #34), code in d02ced60, docs in 05af31ea
1. Antenna and SWR before the higher steps. A key-up row above step 1 now refuses, before any SWD session, until the newest step-1 key-up (row 2, 3 or 4) into the same `--antenna` text on the same band has a valid SWR (flag 8 clear, not 0), no failed check, and SWR at most 2.0. The row prints that reading before the key-up line. Each key-up row's file now holds `antenna: TEXT` and `SWR valid: yes|no`. Test: `test_tx_row_higher_step_needs_swr_at_step_1` (fails on the old txrows.py).
2. Row 8's scale with one already saved. The key-up record's peak forward is the meter's, times the meter scale saved then (word 10's high half, `meter scale %`). The ratio was owner / that, so with a scale saved the "scale" printed was relative to the old one: the fixture's own record had 2300 % saved and the row printed 2300, where the right figure is 52900. Each row file now holds `meter scale %: N`; `--owner-watts` adds `ratio owner / forward at x1 (meter scale N %)`; rows 5-8's ratios and the scale use that, and a scale outside setting 876's 50-5000 % says "not saved". Test: `test_tx_row_ratios_at_x1_with_a_saved_scale` (scales 200 and 2300; fails on the old code).
3. `--probe-type` / `--probe-serial` to the nested rows. tx-row takes both, sets the probe for its own sessions and passes them to every nested `run.py` row. `run.set_probe` (from #45) replaced `OPENOCD_CFG[0:2]` on every call, so a second call (each nested row calls it) left the J-Link's `transport select swd` doubled, or, with the ST-Link default, stlink.cfg in front of it. It now replaces the words the last call put there (`PROBE_N`). Test: `test_tx_row_probe_type_reaches_the_nested_rows` (every openocd argv starts with the J-Link's words once; fails on the old code). This `set_probe` change touches #45's lines: whichever of #45 and this merges second keeps it.
4. CODEOWNERS: `txrows.py` beside `run.py` is the maintainers' call (brief): proposed in the pull request, not made.

## Test changes (fixture, no assertion weakened)
- `tx_rig` gained `scale` (default 2300, as before) and `confirm` (default on: writes a step-1 row file with SWR 1.10 into "dummy load", which rows above step 1 now need).
- `test_tx_row_owner_watts_and_ratios` now runs at `scale=100`: its expected 2300 is right only with no scale saved (item 2). Its row-file count went from 5 to 6 (tx_rig's step-1 file).

## Defaults chosen
- SWR limit 2.0 before steps above 1 (`SWR_CONFIRM_MAX`); confirming rows 2, 3, 4 (`CONFIRM_ROWS`); no age limit on that reading (it is printed with its file name, so the person sees its time). The owner may want other figures.

## Tests on d02ced60
`tools/swd/test_run.py -k "tx_row or txlast or probe"`: 45 passed (the tx-row tests, `test_diag_txlast`, #45's probe tests, the 4 new ones). Full host suite left to the merge-check queue.

## Not in this job (aramder's second review, not in the brief)
- "still keyed" prints at the row's time plus 60 s; XIT is not a guard; row 10's setting name if #61 merges. Left for a next job.

## Next
Draft pull request open; the coordinator's merge check runs the full suite.
