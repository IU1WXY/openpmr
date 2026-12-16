# Report: integration-1 (16 Dec 2026)

A trial merge of the 14 approved pull requests onto `master` f8288b8e, in the brief's order, with `git merge --no-edit origin/<branch>`. Not for merging. Branch `integration-1`; no pull request.

## Merges

| # | Branch (PR) | Result | Commit |
|---|---|---|---|
| 1 | train-1 (#63) | fast-forward | 2396b7de |
| 2 | flash-room-3 (#64) | clean | 60d76fd0 |
| 3 | pa-temp-limit (#48) | clean | 154c21af |
| 4 | fm-10m (#36) | clean | 61f09bf6 |
| 5 | meter-users (#30) | clean | 5eecb4e7 |
| 6 | cap-80m (#50) | clean | 78fa9d03 |
| 7 | pwr-table (#53) | 4 files in conflict | 8109bee8 |
| 8 | tuner-stock-search (#38) | 2 files in conflict | 91782631 |
| 9 | tx-rows (#34) | 1 file in conflict | e25f9d5b |
| 10 | tuner-app (#35) | clean | e0b5d66b |
| 11 | tuner-cw-carrier (#27) | clean | 3193cc31 |
| 12 | tuner-relay-image (#26) | 1 file in conflict | 1ab3074c |
| 13 | link-keyed (#25) | 1 file in conflict | 0dd10865 |
| 14 | watt-protect (#61) | 3 files in conflict | b0a2554a |

The repository has `rerere.enabled` and `rerere.autoupdate` on. At tx-rows, rerere applied a resolution recorded earlier (not by this job) and left no file marked unmerged; I aborted and redid that merge and every later one with `-c rerere.enabled=false`, so each conflict below was resolved by hand.

## Conflicts and resolutions

1. pwr-table (#53), after pa-temp-limit (#48): both add store ids and TX rows.
   - `uhsdr/mchf-eclipse/drivers/ui/ui_configuration.h`: kept `EEPROM_PMR171_PA_TEMP_LIMIT 878` and `EEPROM_PMR171_PWRTAB 880` (880-963); `EEPROM_FIRST_UNUSED` 964.
   - `firmware/settings/settings.h`: row enum holds both, `... ST_R_WATT_VU, ST_R_PA_TEMP, ST_R_METER_SCALE, ST_R_PT_SLOT .. ST_R_PT_WATTS, ST_R_TOT ...`.
   - `firmware/test/test_fmapp.c`: `first_unused == 964`, both comments kept.
   - `firmware/test/test_settings.c`: the TX-group exception list keeps both `ST_R_PA_TEMP` and the `ST_R_PT_*` range; TX row count 14 (pa-temp-limit) + 4 (pwr-table) = 18.
2. tuner-stock-search (#38): its id 877 sits in the gap pa-temp-limit left for it.
   - `ui_configuration.h`: added `EEPROM_PMR171_TUNER_SEARCH 877` before 878 and 880; `EEPROM_FIRST_UNUSED` stays 964 (it had set 878).
   - `firmware/test/test_settings.c`: store-id bound stays `e->key < 879u`, comment names 877 too. `test_fmapp.c` merged clean at 964.
3. tx-rows (#34): `tools/swd/test_run.py`, both it and train-1's J-Link probe tests append at the end; kept both (J-Link tests, then the tx_row tests). No duplicate names.
4. tuner-relay-image (#26): `tools/swd/test_run.py`, same kind: kept the tx_row tests, then the tuner relay tests.
5. link-keyed (#25): `firmware/Makefile`, the `test:` prerequisite line: union, pwr-table's `build/test_pwrtab` and link-keyed's `$(STRG_T)`. Both recipe lines had merged clean.
6. watt-protect (#61): it folds the three watt rows into one, `ST_R_WATT`.
   - `firmware/settings/settings.h`: `ST_R_WATT, ST_R_PA_TEMP, ST_R_METER_SCALE, ST_R_PT_SLOT .. ST_R_PT_WATTS, ST_R_TOT ...`.
   - `firmware/test/test_settings.c`: TX row count 12 (watt-protect, with PA temp) + 4 (pwr-table) = 16.
   - `firmware/test/test_meters.c`: both added blocks kept, watt-protect's first (it uses `m` as the code before it left it), then fm-10m's (it calls `meters_init` on each pass).

## Build and tests, on b0a2554a

- `tools/build-uhsdr.sh firmware-pmr171`: rc 0, 36 warnings, 0 errors, layout ok; **bank 1: 808292 B used, 109212 B free**.
- Host test binaries the merged branches touch, each built and run alone under the build lock: 14 of 15 pass (eepromcal, fmapp, hop, meters, rtsrule, settings, streams_glue, tuner, txc_glue, txcarrier, txp_glue, txprotect, txsweep, uikeys).
- `tools/swd/test_run.py -k "tx_row or txlast or probe or diag"`: 64 passed, 276 deselected.
- Settings rows check (coordinator, on ddcee352, `python3 -I ../tools/settings-rows-check.py` from `firmware/`, as the Makefile runs it): 114 rows of §1, 278 table rows, 0 failing.

## Failures

1. `test_pwrtab`: FAIL, 3 checks, all on the drive factor: `test/test_pwrtab.c:102`, `:106` and `:217` (`near(d.factor, ... * 0.55f ...)`). Line 217 is one combined check; which of its parts fails was not checked.
   - Cause (coordinator, from the code): cap-80m (#50) multiplies `eepromcal_hfp_factor`'s result by `eepromcal_drive_cap()` (below 1 on 80 m only), and test_pwrtab's expected factors, looping over every slot, don't. #66 (pwr-watts, which holds #50 and #53) already has the fix: b4b45dde multiplies the three expected factors by `eepromcal_drive_cap(P6, variant, slot)`.
   - Fix: when master (with #50) is merged into pwr-table (#53), take b4b45dde's three lines into `test_pwrtab.c`.

## Next

Done by the coordinator: the cause above and the rows check. Logs: `~/.local/state/openpmr/integration-1/` (build1.log, pytest.out, mk-*.mk).
