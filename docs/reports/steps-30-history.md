# Power steps 26 to 30 (steps-30): fix rounds 1 and 2

Moved from `docs/reports/steps-30.md` to keep it within 80 lines.

## Fix round (steps-30-fix, 22 Dec 2026: tune-steps-review M2, L2, L3, L4)

- M2 (05e73e13): a channel keeps 26-30. Byte 5 of the channel extension holds the step as a byte, so the record is
  unchanged: `OPROTO_CHAN_STEP_MAX` (`CHANUI_STEPS`) and web `CHAN_STEP_MAX` go to 30. A 1-25 build reads 26-30 as
  byte 2's level 5, step 25. Test: test_chanui's 26-30 store and set (11 failed before, 0 after); the bounds move to 31.
- L2, L3 (e314995d): `eepromcal_steps(model, variant)` rows {stock top, step top}: PMR-171 A 2 {25, 30}, other
  PMR-171 {25, 25}, Q900 not known {25, 25}, TBR-119 (id not known) no row: the family's {25, 25}. The store keeps level
  30 - step on every row (`TXPR_POWER_STEPS`, `PMR171_POWER_STEPS` asserted equal to `EEPROMCAL_STEPS_TOP`).
- L3 choice: the picker's top is the row's step top, its stock top in FM (`eepromcal_step_top`), through
  `RadioManagement_PowerStepTop()`. The power key's picker wraps between step 1 and that top; `SetPowerStep` (the
  link, the PA panel) holds to it. A step set above the top (a channel, or a mode change to FM) is kept as it is
  and shown as the top (`RadioManagement_PowerStepShown`: the main view's red, the PA panel). The drive did not
  hold it there in FM, as this round said: fixed in round 3 (the programmer and the web app: round 2). Test: test_eepromcal's new rows (no build before: the old
  `eepromcal_hfp_top` had no model), 0 failed after.
- L4 (0d7b6c05): the stubs at 30 (test_tune_glue `PMR171_POWER_STEPS`, test_txc_glue `PA_LEVEL_TUNE_KEEP_CURRENT`),
  each with a `_Static_assert` against txprotect.h: with the old 25 both fail to build, with 30 both pass.
- Tests and build on e314995d: the touched host tests 0 failed, web 349 of 349; the build rc=0, bank 1 86200 B free.

## Fix round 2 (a9cb22e2)

- The link: STATE adds two bytes after RIT and XIT, the step top outside FM and in FM (`RadioManagement_PowerStepTopIn`),
  sent by a radio in steps; an older radio sends none and the web app offers 1-25 (`O.stepTop`). No version bump.
  The web app's VFO step, channel step list and bulk edit stop at the top for the mode (FM 5, WFM 8); the CSV import
  still takes 0-30 (kept as data, used as the top). The radio's channel programmer (`chanui_step_tops`, set each tick
  by the glue, 25 until set) wraps to the top for the channel's mode; a step above it is kept and the next turn goes
  on from the top. Tests: test_oproto, test_chanui and web chan-steps (each failed before: 2 builds, 1 of 5 tests).
- `mv_pstep_red(step, stock)` takes the board's stock top (`RadioManagement_PowerStepStock`); test_mainview (did not
  build before). `TXC_FMPL_TOP` stays 30, the store's bound; test_txcarrier asserts it equals `EEPROMCAL_STEPS_TOP`.
- On a9cb22e2: 10 touched host tests 0 failed, web 350 of 350; build rc=0, 0 errors, bank 1 85780 B free.
