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
- Protections at 26-30: the SWR trip, the watt protection, the PA temperature limit and its fold-back, the TX timer, TX lock and TX range read no step (the fold-back goes to `RadioManagement_PowerLevelMin()`, now level 29, step 1). New host test `test_step30`: step 30 folds back to step 1 and returns, and the SWR trip and the watt protection trip at step 30. The watt protection's default is 20 W (`TXPR_WATT_HF_DEFAULT`; 25 W when this round ran); step 25 on 40 m read about 24 W at the sitting, so steps above 25 there may trip it until the user raises the limit (not measured).

## Tests (host, on `2ac51342`)

test_txprotect ok (0 failed), test_eepromcal ok, test_mainview 0 failed, test_txcarrier ok, test_settings 6433349 checks 0 failed, test_uikeys 11143 checks 0 failed, test_cat passed, test_oproto 0 failed, test_pwrtab ok, test_chanui 0 failed, test_vupower ok, test_setstate_glue ok, test_tune_glue 0 failed, test_txc_glue ok. The new checks were not run against the base commit, so whether each failed before the change is not checked. No full suite (merge-check queue).

`tools/build-uhsdr.sh firmware-pmr171` on `2ac51342`, 02:07-02:23 UTC (13 min waiting on a merge check's lock): rc=0, 129 s, 36 warnings, 0 errors; flash guard 59 checks 0 failed, layout ok (bank 1 98136 B free), legacy, EEPROM, pins, NOR and bool order checks ok. Warnings not compared with the base.

## Docs made out of date

Name steps 1-25 (by a search for "1-25", not read through): `docs/manual/03-keys-and-screens.md`, `docs/manual/04-settings.md`, `docs/settings-app.md`, `docs/stock-firmware.md` (the stock, likely right as is), `docs/reports/power-steps.md`. `docs/protocol.md`'s 1-25 for the link stays right.

Fix rounds 1 and 2: `docs/reports/steps-30-history.md`.

## Fix round 3 (steps-30-fix-3, Aram's review of d8396bb7, points 1-3; all in 408e6dd3)

- 1: the drive holds to the mode's top: `eepromcal_step_in_effect(.., fm)` is `eepromcal_hfp_step_v` held to
  `eepromcal_step_top(.., fm)`; `SetPowerLevel` passes `ts.dmod_mode == DEMOD_FM` (and runs again at each key-up), so
  FM at a kept 26-30 (mode switch, channel, CAT, link, bulk edit) drives at 25. The saved step is kept.
- 2: `rfp_board_steps_model`: an own-risk radio (saved model 0-7 but 6) takes its saved model's steps, 25 (the Q900
  row, or the family's for the TBR-119, id not known); a yes-PMR-171 keeps 30. Its tables stay the PMR-171 row's.
- 3: a failed or out-of-range `EEPROM_TX_POWER_LEVEL` read loads `TXPR_LEVEL_NOT_READ` (0xFF): step 1 (`txpr_level_held`).
- Tests: on f573e299 (head's behaviour) test_eepromcal 6, test_board 7, test_txprotect 2 failed; on 408e6dd3 those, the
  brief's five and 17 more that link eepromcal, txprotect or rfp_board: 0 failed. Web unchanged; panelsim not built.
- Build on 408e6dd3: `tools/build-uhsdr.sh firmware-pmr171` rc=0, 162 s, 36 warnings, 0 errors; flash guard 59 checks 0 failed; layout ok, bank 1 85604 B free; bool order check 0 failing. Review points 4-8: not in this round.

## Fix round 4 (steps-30-fix-4, Aram's review points 4-8 and its test gaps)

- 4 (6d8000b9): `RadioManagement_PowerIsHigh()`: H is a step set at or above the board's top for its variant and mode
  (`RadioManagement_PowerStepTop`: 30 on A 2, 25 on the others and in FM); UHSDR's levels keep `PA_LEVEL_FULL`. The
  main view's H, CAT `high_power` and CAT calibration id 1's `pwr_adj` table use it. Choice: H reads the set step, not
  the step in effect, so AM at a set top shows H as before. CAT 0x28 at 90 % or more still sets step 30 (held by the drive).
- 5 (6d8000b9): test_eepromcal asserts every model at variant 3 and up has a step top and HF top (ranges 0-3) of 25 or
  less. It passes now: a guard.
- 6 (6d8000b9): the PA panel's step row and Tune power (PA panel and Settings) stop at the board's top for the mode:
  weak hooks `uk_step_top()`, `st_step_top()` (0: the rows' own 30), defined in the uikeys glue. A stored tune level
  above the top shows as the top and is rewritten only when the user turns the row.
- 7 (6d8000b9): `OPROTO_STATE_MAX` 21 for the glue's STATE room (was 16). The review says 23; the encoder writes at most
  21 (14, the step, RIT and XIT 4, the tops 2), and test_oproto checks a full STATE frames to header + 2 + 21.
- 8: manual 05 (a channel's step 1-30, 25 in FM and on 25-top boards; the panel's top; H), protocol.md 0x0D (above 30
  refused, `OPROTO_CHAN_STEP_MAX`), the watt default above; web (19fddfa8) `O.stepStock(state)`: red above the
  radio's stock top, sent as `step_fm_top`, 25 when not sent.
- Test gaps: new test_rmsteps_glue takes radio_management.c's step functions from the source (awk, as
  test_setstate_glue) on the real txprotect and eepromcal: the setter's top clamp, FM's hold on the drive path (a kept
  28 drives at 25, marked modified), AM's step 2, H, own-risk model 0 at 25. Round 3 covers the defaulted level
  (test_txprotect) and the own-risk step count (test_board, test_eepromcal).
- Failing before, passing after: test_rmsteps_glue with the old H rule 3 failed; test_uikeys at the old uikeys.c 2,
  test_settings at the old settings.c 1; web power-step 1; all 0 after. Web 350 of 350 on 19fddfa8.
- Tests on the tree committed as 6d8000b9 (run just before the commit): test_rmsteps_glue, test_uikeys, test_settings, test_oproto, test_eepromcal, test_setstate_glue,
  test_mainview, test_txprotect: 0 failed. panelsim: 140 of 140 scenes, 0 warnings, on 19fddfa8. Build: not completed: the job's own 280 s timeout stopped `tools/build-uhsdr.sh firmware-pmr171` on 19fddfa8 during its image checks, so the build is still owed.
- Left for review: pmr171_chanui_glue.c:132's comment still says "the stored step 1-25"; panelsim's sim_main.c:942
  still tests `ts.power_level == PA_LEVEL_FULL` (its step 10 is L either way).

## Next

Harmonics check (Aram) at steps 26-30 before 1.0; a radio run of steps 26-30 on 40 m and 20 m with the owner watching.

## Carry for the batch (steps-30-carry, 22 Dec 2026)
- Base 3155ab50 (master 9dbee000 merged with #287's head). Before: #214 conflicted with #287 itself and with #169 #168 #232 #266 #112 #264 #251 #73 #116 #260 #277 #208 (firmware/Makefile, the CAT glue, chanui.h).
- af393f49: merged #287 (batch-1, 5aa0250e, Aram's approval at that head). Makefile: both test lists (our test_rmsteps_glue, its test_tuner_glue). CAT glue: our high_power from RadioManagement_PowerIsHigh, its tuner_on bit.
- 4cc592e4: merged #208 (tune-fix, 1155b5d1, Aram's approval at that head), which holds #169 #264 #251 #73 #260 #277. Makefile: its list plus test_rmsteps_glue. chanui.h: our 1..30 step comment, its CHANUI_ON_NONE.
- d87cb116: three test harnesses failed to build on 4cc592e4 and now pass: test_rmsteps_glue stubs the band-drive hold and factor cap (held off), test_chanui_keyed stubs Pmr171EepromCal_StepTop, test_tuner_glue stubs the channel and refusal calls and links txrefuse.c.
- Dry run on 3155ab50, batches 2 and 3, then 260 277 208 214: all 42 in, none left out (#214 at d87cb116).
- Tests on d87cb116: 28 host binaries pass (the brief's list and every test file either side changed), web 350 of 350. Firmware build (firmware-pmr171) ok: 0 errors, 36 warnings, bank 1 74816 B free; layout and EEPROM checks ok.
- Not covered: SetPowerLevel's hot-PA hold with 30 steps (test_rmsteps_glue stubs it off).
