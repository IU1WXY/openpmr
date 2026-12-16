# watt-protect: one watt protection on every band, always on (16 Dec 2026)

Brief: `docs/briefs/watt-protect.md`. Design: `docs/reports/power-watts.md` §2 and §5 job 3 (branch `power-watts`), the owner's answers Q4-Q6.

## Start
- Branched from `origin/pa-temp-limit` (2a5d1bd6), then merged `origin/meter-users` (c3afc6b3): 82b830bd, no conflicts.

## Done (code: b8c083eb)
1. One setting, 1-50 W, default 21 W, every band: settings row 673 "Watt protection" (the old HF limit's id, so an old store loads with its HF value). Rows 672 (on/off) and 674 (VHF/UHF limit) removed from the settings table, the store (`ui_configuration.[ch]`), the glue and the PA key panel (`uikeys`: 6 rows to 4). Recorded in `development/hidden-settings.md` §2.
2. Always on: the trip runs on every SWR result, no on/off and no frequency needed. 25 results in a row over: PA off and unkey, the SWR trip's latch, never a cut-back (`firmware/txprotect`).
3. Message: "WATT PROTECTION: 24.3 W > 21 W" / "TX OFF: LOWER POWER OR LIMIT" (the V/UHF cap: "TX OFF: V/UHF CAP, LOWER POWER"); short text "TX OFF: WATT PROTECTION".
4. K in the model table: `meters_board_t.limit_x100` (1412 on the PMR-171) and `limit_measured` (0: not measured, until tx-plan rows 5-9). The reading stays meter-users' larger of K x F and the shown watts.
5. Q6: `txpr_board_t.vu_watt_cap_w` = 6 on the PMR-171; `txpr_watt_limit()` gives the setting, at or under the cap from 100 MHz. The link's `tx_state.watt_limit` uses it too.

## Defaults I chose (not in the brief)
- Frequency unknown (0) while keyed: the V/UHF cap applies too (acts sooner, never later).
- A setting out of range while keyed (key-up is refused with it, as before): the protection acts at 1 W.
- No model row: the limit is 1 W (key-up is refused there anyway).
- 672 and 674 are left unused in the store, never reused.

## Tests (host, on b8c083eb; each new check fails with its edit taken out)
- test_txprotect: one figure on 160-6 m (11 bands), always on; V/UHF at or under 6 W for every setting 1-50 and at an unknown frequency; NaN trips; out-of-range while keyed acts at 1 W. Edit out: cap 46 FAIL lines, every band 6, NaN 1.
- test_meters: K from the row (1412, not measured); at scale 50 the limit reads K x F, above the shown watts. Edit out (shown only): 4 FAIL lines.
- test_settings: one row on id 673 beside the SWR trip, 672 and 674 no row's; TX row count 14 to 12. Edit out (674): 3 FAIL lines.
- test_uikeys, test_rtsrule, test_hop: pass. test_rtsrule's fixture now sets the store's default 21 W (a zero setting is refused, as a store never holds).
- Results: txprotect 0 failed, meters 0 failures, settings 6426289 checks 0 failed, uikeys 11045 checks 0 failed, rtsrule 0 failed, hop 77 checks 0 failed.
- Full host suite: not run (the coordinator's change of brief: the merge-check queue runs it).
- `tools/build-uhsdr.sh firmware-pmr171`: NOT run. Started 07:12 UTC, it waited on the shared build lock for about 7 minutes without starting; I stopped it (the coordinator: leave nothing waiting on the lock), so the firmware build of this branch is not known.

## Docs made out of date
- `docs/settings-app.md`: updated (one row). Older reports and briefs (power-limit, keys-ind, tx-plan) describe the old three settings; left as history.
- CHANGELOG and release notes: not changed.

## Radio for the owner
1. tx-plan row 10: watt protection at 10 W, step 25: it must unkey within 25 results, with the message above. Needs the owner there (TX).

## Not known
- The real K: 14.12 is the stock's figure; 15 Dec's reading puts the real ratio near 23 (power-watts.md §2). Rows 5-9 settle it.

## Next
- `git merge origin/master` on d0d9c7f0: already up to date. Draft PR opened.
- Next step: `tools/build-uhsdr.sh firmware-pmr171` on this branch, then the full host suite (merge-check queue).
