# Power steps 26 to 30 (steps-30): history

Moved from `steps-30.md` to keep it within 80 lines (steps-30-fix-5).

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
