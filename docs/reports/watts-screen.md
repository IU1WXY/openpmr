# watts-screen: what the user sees when power is in watts (25 Dec 2026)

Job 3 of setting power in watts. The code and the docs are written. **Not done: the three pictures, tests for two hooks and the rule-by-rule undo check (see Next).** No radio was used, nothing was keyed, and neither the firmware nor the panel simulator has been built.

Paths: `P/` is `uhsdr/mchf-eclipse/drivers/pmr171/`.

## Part 1 (bc0269f65, 4c7f00055)
1. **The power set is the power keyed**, steps too. `pwr_form` (`P/pmr171_eepromcal_glue.c`) stores id 996 as 1 at every set, so the floor ends here and an older build reads Low power on. The Low power row is gone.
2. **First start after the update:** the store has 0, and each band's power stays raised as before until the power is next set. With 1, or no value, it is keyed as set.
3. **The warning line**, `Pmr171Tuner_PowerNote`: "Under 0.9 W: no SWR trip or auto tune", or "Under 5.0 W: no auto tune".

## Part 2 (cf63f98a9, 8648bb55f; docs f1c6055c2)
4. **One set of words** for every screen, `wattset_text`: "5W", "15W MAX", "~3W", "5W (10)". The "MAX" and "~" figures are rounded to whole watts from 2 W up. `Pmr171EepromCal_PwrShow` picks the form from `Pmr171EepromCal_KeyedDw`, the sum the drive comes from.
5. **PA panel, row 0**: a turn goes to the next stop (`Pmr171EepromCal_PwrNext`, by `wattset_next`). A band with no table shows "5, not measured" and stays in steps. `wattset_next` now has stops on a band with the user's own table too, from 1 W. Before, it had none there.
6. **Stops passed over:** 0.5 to 3 W on 17 m (#411), and under 15 W for FM on 10 m.
7. **Main screen**: "PA 5W" and so on. The POWER key goes down one stop a press, and from the lowest round to the most, as it does in steps.
8. **"Power set by"**, id 1015, Settings › Transmit: 0 Watts (default), 1 Steps. It changes the screens and the knob, not the drive. `EEPROM_FIRST_UNUSED` is now 1016.
9. **Channel editor**: the same stops on the channel's own band and mode, through two hooks in `firmware/chanui/chanui.c`. The step kept beside the watts is at or under them on both power ranges.
10. **Tune power** shows what its step gives on this band, "~3W". It is still stored as a step: a figure in watts would need a new store id and a change to the drive.
11. **A new radio** starts at 5 W (`Pmr171EepromCal_FreshW`), or at step 5 on a board with no table.
12. **The warning line** also shows for the POWER key, CAT 0x28 and Settings › Power in watts. The link doesn't call it.
13. **The two limits, for the app job:** `void Pmr171Tuner_PowerLimits(uint32_t hz, uint16_t *trip_dw, uint16_t *tune_dw)` in `P/pmr171_tuner_glue.h`. In 0.1 W, for the mode now, 0 not known. Under the first the SWR trip can't act, and under the second an auto tune can't read a match.
14. **Hold TUNE on power range 1** now keeps its own power, as on range 0. The test that asked otherwise (from fa31c1c34) carried over the old floor's rule: no floor on another range, "as in steps". It protected nothing: in steps the same tune already ran at that step on range 1, and the table's watts are still checked against the Watt protection. The test now checks that a tune with 1 W set is no more than the same tune in steps.

## Look at first
- The brief says hold TUNE uses "the Tune power". The code uses the band's own tune step, not the Tune power row. I left that.
- On a board variant other than 2 with a filled table, hold TUNE still follows a lower figure.
- While the Power panel is open, each main-loop pass works out the watts (`pwr_poll`). What that costs on the radio is not known.
- "5W (10)" shows only for a power set in watts. A held step shows as "~" and the step in use.
- The POWER key's wrap from 0.1 W goes to the most, up to 20 W, in one press.

## Tests
- 22 test programs, built and run on the code that became 8648bb55f. 21 passed. `test_fmapp` failed on `first_unused == 1015`, a count each new id raises. I changed it to 1016 and it passed.
- `test_pwrfloor_glue`, 541,426 checks. New: 10 bands, 5 modes and both ranges for what is shown against `KeyedDw`, each stop up and down against the drive, a hold, the channel editor's round, and a channel's words against the VFO's. Also the user's own table, 2 m, and a new store.
- `armsyn.sh` since 7d2c2fff8, on the same firmware code: 81 files, 0 errors.
- I stopped a wider run part-way because it had grown to 230 programs. In it `test_chs2` hit my 120 s limit. I did not run it again, so whether it passes is not known.

## Next
1. `tools/panelsim`: stand-ins (`sim_watts` in `main/stubs.c`) and `wattset.c` and `wattstab.c` in `mainbuild.py` are written, **not built**. In `sim_main.c` the `palow` scene expects the line when the panel opens, but the panel says it only when a power is set: turn the knob first. Then a scene with `sim_watts = 1` for three pictures (panel, main screen, channel editor), and the whole check once.
2. Tests for the hooks: `uk_pwr_watts` and `uk_pwr_next` in `test_uikeys`, `chanui_watts_turn` and `chanui_watts_text` in `test_chanui`.
3. Undo each rule of part 2 in a copy and see a test fail. Run `test_chs2` with a longer limit.
4. `web/settings-table.js`: this branch did not add id 1015. `web/` is the app job's.
5. The build: `fw watts-screen test_wattset test_pwrfloor_glue test_settings test_uikeys test_chanui test_chanui_keyed test_tuner_glue test_meters_glue test_mainview test_rmsteps_glue test_banddrive test_uiapps test_fmapp test_menuwalk`. Not queued, because items 1 to 3 still edit this worktree.
6. A TX review of items 1, 2, 5, 7, 11 and 14.
