# Power steps 26 to 30 (steps-30)

Brief: `steps-30.md` (21 Dec 2026). Branch `steps-30`, from master `55747a5f`. No radio was used; the step 26-30 figures are untested on a radio and wait on a harmonics check before they ship in 1.0.

## What changed

- `bcfef158` Steps 1-30. `PMR171_POWER_STEPS` and `TXPR_POWER_STEPS` are 30; the level is still `steps - step`, so step 30 is level 0, step 1 level 29, and "as TX power" for tune is 30 (`PA_LEVEL_TUNE_KEEP_CURRENT`). The levels table has 30 entries. The power key, the PA panel's Power step row (1-30) and the Tune power rows (PA panel and Settings, 30 to 1 and "as TX power") all reach 30.
- Drive (`eepromcal.c`): new `eepromcal_hfp_top(range, variant)` and `eepromcal_hfp_step_v`, a table keyed by variant A. On A 2 the stock's rule goes on past 25 by the same formula, row / 100 x 0.55 x step / 25, still capped at 0.55, so step 30 is 1.2 times step 25's drive where the cap allows. On A 0 and 1 the drive is the row alone (the step never changed it), and on A 3 and up table B's columns end at the stock's top: those variants hold 26-30 at 25, and the screen shows the held step as "PA H 25 (30)" with the power marked modified. A step past 30 is refused, as past 25 was before. The glue (`Pmr171EepromCal_StepInEffect`, `Pmr171EepromCal_HfFactor`) passes the board's variant.
- FM power loop on 10 m and 6 m (`txcarrier.c`): steps 26-30 take step 25's target (20 W, the end of the stock's 0-20 W setting) and cap (100 %, the band's full level). Before, a step above 25 had no target and the loop lowered the drive.
- Red: `mv_pstep_red(step)` (`mainview.c`), above 25. The main screen's PA item, the PA panel's Power step and Tune power values, and the Settings Tune power value draw red above 25; 1-25 keep their colours.
- Saved settings: marker `EEPROM_PMR171_PWR_STEPS` 3 means steps 1-30. A store from the 1-25 builds (marker 2) loads with the same steps: each level 5 up, its 25 (step 1, or tune "as TX power") becomes 30. The older stores (markers 0 and 1) land on the same steps as before. A fresh store is still step 5.
- `fd2bae0b` Host tests: checks that held the old top at 25 (the drive rule refusing 26, the FM loop's cap at 26, the PA panel holding at 25, the tune lists) now name 30 and 31.
- `2ac51342` The link's STATE_SET step is held to 1-25 by `OPROTO_CHAN_STEP_MAX`, the protocol's own range.

## Choices (defaults I picked)

- CAT 0x28 (`cat_power_step`) stays 1-25, unchanged: it maps the stock's drive scale, whose top is step 25. Hamlib's driver sets no power.
- The link (oproto STATE_SET) stayed 1-25 here; steps-usb (`docs/reports/steps-usb.md`) changed it to 1-30, with the app's value drawn red above 25.
- Channels keep steps 1-30 since the fix round below (they held 1-25 before it, and a channel saved at 26-30 came back at 25).
- Tune power goes to 30 too (its list is indexed by level, so it had to change), drawn red above 25.
- The watts table (`pwrtab`, "Point step") stays 1-25: its points and the watts mode end at the stock's top, so the watts mode never picks a step above 25. The meter's watts reading does not depend on the step.
- Variants A 0, 1 and 3 and up hold at 25 (above). Any band on A 2 whose row is 100 or more is already at the 0.55 cap at step 25, so 26-30 add nothing there; whether this radio's rows are under 100 is not known here.

## Protections at 26-30

The SWR trip, the watt protection, the PA temperature limit and its fold-back, the TX timer, TX lock and TX range read no step (the fold-back goes to `RadioManagement_PowerLevelMin()`, now level 29, step 1). New host test `test_step30`: step 30 folds back to step 1 and returns, and the SWR trip and the watt protection trip at step 30. The watt protection's default is 25 W; step 25 on 40 m read about 24 W at the sitting, so steps above 25 there may trip it until the user raises the limit (not measured).

## Tests (host, on `2ac51342`)

test_txprotect ok (0 failed), test_eepromcal ok, test_mainview 0 failed, test_txcarrier ok, test_settings 6433349 checks 0 failed, test_uikeys 11143 checks 0 failed, test_cat passed, test_oproto 0 failed, test_pwrtab ok, test_chanui 0 failed, test_vupower ok, test_setstate_glue ok, test_tune_glue 0 failed, test_txc_glue ok. The new checks were not run against the base commit, so whether each failed before the change is not checked. No full suite (merge-check queue).

Firmware build: ok, see Build below.

## Build

`tools/build-uhsdr.sh firmware-pmr171` on `2ac51342`, 02:07-02:23 UTC (13 min waiting on a merge check's lock): rc=0, 129 s, 36 warnings, 0 errors; flash guard 59 checks 0 failed, layout ok (bank 1 98136 B free), legacy, EEPROM, pins, NOR and bool order checks ok. Warnings not compared with the base.

## Docs made out of date

Name steps 1-25 (by a search for "1-25", not read through): `docs/manual/03-keys-and-screens.md`, `docs/manual/04-settings.md`, `docs/settings-app.md`, `docs/stock-firmware.md` (the stock, likely right as is), `docs/reports/power-steps.md`. `docs/protocol.md`'s 1-25 for the link stays right.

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

## Fix round 3 (steps-30-fix-3, Aram's review of d8396bb7, points 1-3)

- 1 (408e6dd3): the drive holds to the mode's top. `eepromcal_step_in_effect(step, model, range, variant, fm)` is
  `eepromcal_hfp_step_v` held to `eepromcal_step_top(.., fm)`; `Pmr171EepromCal_StepInEffect(step, fm)` uses it, and
  `SetPowerLevel` passes `ts.dmod_mode == DEMOD_FM`, so FM at a kept 26-30 drives at 25 from a mode switch, a channel,
  CAT, the link or the bulk edit (the key-up calls `SetPowerLevel` again). The saved step is kept.
- 2 (408e6dd3): `rfp_board_steps_model`: an own-risk radio (a saved model 0-7 other than 6) takes its saved model's
  steps, so every model but the PMR-171 stays at 25 (the Q900 row, or the family's for the TBR-119, whose id is not
  known); a yes-PMR-171 answer keeps the board's 30. Its tables stay the PMR-171 row's.
- 3 (408e6dd3): a failed or out-of-range read of `EEPROM_TX_POWER_LEVEL` loads `TXPR_LEVEL_NOT_READ` (0xFF), which
  `txpr_level_held` makes step 1 (UHSDR's level 2 when not in steps). A fresh store stays step 5.
- Tests (f573e299, head's behaviour, then 408e6dd3): test_eepromcal 6 failed then 0, test_board 7 then 0,
  test_txprotect 2 then 0 (step 28; 23 from a 1-25 store). On 408e6dd3 also test_chanui, test_txcarrier, test_txc_glue,
  test_oproto, test_mainview and the 17 other tests that link eepromcal, txprotect or rfp_board: 0 failed. Web not
  changed. Panelsim not built (its stub's signature changed). Points 4-8 of the review: not in this round.
- Build on 408e6dd3: `tools/build-uhsdr.sh firmware-pmr171` rc=0, 162 s, 36 warnings, 0 errors; flash guard 59 checks 0 failed; layout ok, bank 1 85604 B free; bool order check 0 failing.

## Next

Harmonics check (Aram) at steps 26-30 before 1.0; a radio run of steps 26-30 on 40 m and 20 m with the owner watching.
