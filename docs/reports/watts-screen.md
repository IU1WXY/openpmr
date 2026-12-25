# watts-screen: what the user sees when power is in watts (25 Dec 2026)

Job 3 of setting power in watts, **part done**. The power rules, the warning line and the Low power row are finished. The screens still show steps: see Next. No radio was used, nothing was keyed, and no firmware or panel simulator has been built. There are no pictures yet.

Paths: `P/` is `uhsdr/mchf-eclipse/drivers/pmr171/`, `ui/` is `uhsdr/mchf-eclipse/drivers/ui/`.

## Done (bc0269f65; item 5 is 4c7f00055)
1. **The power set is the power keyed**, steps too. `pwr_form` (`P/pmr171_eepromcal_glue.c`), which every set by hand, app or CAT goes through, stores id 996 as 1. That ends the floor here, and an older build reads it as Low power on. `RadioManagement_SetPowerStep` keeps the step as asked, and the power key goes down to step 1.
2. **The row is gone** from Settings, the PA panel and the link's list. `Pmr171Tuner_LowPowerNote` and `Pmr171Tuner_RaisedSaid` are gone too. `RadioManagement_PowerStepUse` and `PowerStepShown` stay: item 3 needs them.
3. **First start after the update.** The store has 0 (Low power off, the old default): each band's power stays raised as before, to the bit, until the power is next set. With 1, or no value, it is keyed as set, as before. Setting the power anywhere ends the raise on every band and channel.
4. **The line**, `Pmr171Tuner_PowerNote`, said when the PA panel sets a power: "Under 0.9 W: no SWR trip or auto tune", or "Under 5.0 W: no auto tune". It asks `Pmr171EepromCal_KeyedDw`, which works out what a key-up would give from the same sum as the drive.
   - SWR trip: txprotect's own 0.25 W floor (`swr_time_fwd_mw`), on the stock's scale, through the meter's curve and the band's forward trim. That is 1.14 W shown at trim 80, 0.86 W at 100 and 0.68 W at 120. No radio was asked for its trims.
   - Auto tune: the band's `tune_dw`, the watts at which the tuner was seen to read a match. A band not measured takes the highest one measured.
   - In AM both are four times as high, because the meters see the carrier.
5. **The radio's own tuner.** With the built-in table it already kept its own power. With a table the user filled, a 1 W setting with Low power on brought the tune down to 1 W, too low to read. Now that every set stores "on", that would have been everyone's case. `Pmr171Tuner_TuneFloor` holds the tuner's own tune at its step's watts. On power range 1 with a filled table the tune still follows a lower figure, as before: an existing test asks for that, and I left it.

## Look at first
- Auto tune's trigger itself starts from 0.25 W on the stock's scale (`TUN_MIN_CALC_W`), the same floor as the trip. The higher `tune_dw` is where a match was read, and the old note used it too.
- A channel saved as a low step on an older build was raised there. Once the power is set on this build, that channel is keyed at its own step, which is less.
- A channel saved as a step on this build before any power is set is still raised, because 996 is still 0.
- `test_pwrfloor_glue` never set `ts.band` before its step tests, so `SetPowerStep` did nothing in them and watts-power's claim for every step was only partly tested. It is set now, and all steps pass.
- The panel's line does not show for a power set in Settings › Power in watts, the power key, the app or CAT.
- `tools/swd/lowpower.py` turns the row on over the link for the test tools. It treats an image without the row as having no floor. That holds only once a power has been set on this build.

## Tests
- On 4c7f00055: 8 test programs, 0 failures: `test_pwrfloor_glue`, `test_pwr_b11`, `test_tuner_glue`, `test_tuneoff`, `test_meters_glue`, `test_uiapps`, `test_vfoctl_glue`, `test_banddrive`. `armsyn.sh` since a1dab6d76: 50 files, 0 errors.
- On bc0269f65: 23 test programs that use the changed files, those 8 among them, 0 failures.
- New: `KeyedDw` against the drive for 10 bands, the modes that test covers, steps 1 to 30 and six figures; the line at each 0.1 W from 0 to 20 W, in USB and AM; the meter's floor at trims 40 to 160.
- Ten rules were undone one at a time, and a test failed for each. The store's default of 1 has no test.
- Checks changed because the rule changed: the power key's wrap, STATE's step put back, the row counts, the tune with Low power on, and the old note's checks.

## Next
1. **PA panel.** Row 0 (`firmware/uikeys/uikeys.c`, `UK_SRC_PWR`) in watts by `wattset_next`. It needs a setter in the glue that fills `wset_in`. `panel_set`, `panel_load`, `pwr_poll` and `panel_row` in `P/pmr171_uikeys_glue.c` are the four places. A step shows as "~3W". Where the band has no table, say why.
2. **Main screen** (`P/pmr171_mainview_glue.c` 347): "PA 5W", "15W MAX", "~3W" and "5W (10)" under a hold. `KeyedDw` gives the figure and whether it is the band's most.
3. **"Power set by: Watts / Steps"** in Settings › Transmit. Id 1015 is the next free in `codes.md`; it is not taken yet.
4. **Channel editor** (`firmware/chanui/chanui.c` 298, `chanui_ext_watts`), and **Tune power** in watts.
5. A new radio starts at 5 W (design, section 2): `txpr_power_fresh` in `ui/ui_configuration.c` still gives step 5.
6. Show the line for a power set in the other places too.
7. Manual and docs that name Low power: `docs/manual/05-transmitting.md` 47, 64, 89 and 192, `docs/manual/09-troubleshooting.md` 25, `docs/known-issues.md` 10, `docs/tester-guide.md` 46, 52 and 171, `README.md` 189, `docs/rigctld.md` 54.
8. `tools/panelsim/main/sim_main.c`: the `palow` and `pafloor` checks were edited, not built. Then three pictures.
9. The firmware build, and a TX review of items 1, 3 and 5.
