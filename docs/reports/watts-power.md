# watts-power: what keys when power is set in watts (24 Dec 2026)

Job 2 of setting power in watts, second part. **The HF drive works by watts now; channels, CAT percent and the link are still to do.** No radio was used, nothing was keyed, and no firmware has been built from it.

Paths: `P/` is `uhsdr/mchf-eclipse/drivers/pmr171/`, `ui/` is `uhsdr/mchf-eclipse/drivers/ui/`.

## Done (b9c70b649, 6292bff2d; a test in 34ed8f93b)
1. **Store.** Id 989 loads into `pmr171_pwr_store`; `Pmr171EepromCal_PwrStoreRead` splits it into the figure and its mark after each settings load.
2. **One setter each.** Watts: `Pmr171EepromCal_SetPwrW` (`P/pmr171_eepromcal_glue.c` 339), which the "Power in watts" row calls. It takes 0.1 W up, keeps the step at or under the figure in `ts.power_level`, and refuses figures over the hold or the watt protection, under 15 W for FM on 10 m, and any set during a tune on its own step. A step: `Pmr171EepromCal_StepForm`, called by `RadioManagement_SetPowerStep` (link, PA panel, CAT 0x28) and by the UHSDR power key.
3. **Drive.** `tx_factor` (219) goes through `wattset_tx_factor`. A tune or a sweep on its own step runs in positions. A band with neither table (27 MHz) runs on the step beside the watts. If the built-in table fails, that step is used. With the calibration not read, the range passed is 0xFF. It is worked out in the main loop only: the audio interrupt reads `ts.tx_power_factor`, and the 1 ms interrupt calls none of this.
4. **Volts.** `firmware/wattset/rxvolts.c`, fed by `Pmr171Meters_Tick`: the highest average read wholly in receive over the last 10 s of receiving; none, or under 9.0 V, is the 13.8 V row. Time spent keyed isn't counted: by the clock, a long key-up would leave only the low readings after it.
5. **10 m FM.** The key-up is refused too when the figure was set on another band or mode. The strip says why.
6. **Question 152.** Watts on the built-in table are never raised to the tuner's lowest step, whatever Low power says.

## Tests, all on 34ed8f93b
- 0 failures in `test_wattset`, `test_pwrfloor_glue` (129,628 checks through the three glue files), `test_meters_glue`, `test_tuner_glue`, `test_tuneoff`, `test_tune_glue`, `test_rmsteps_glue`, `test_banddrive`, `test_pwrtab`, `test_wattstab`, and nine others over the changed files.
- Steps set last give batch 11's drive to the bit: 15 frequencies, 6 modes, 30 steps, both ranges, with and without a heat hold. Tunes on a step of their own do too, with watts set.
- 34 rules were undone one at a time in a copy, and a test failed for each.
- `armsyn.sh` since 1ab6e3a03: 0 errors in 33 files. The dev receive-only image was checked the same way with one test file uncommitted. The panel simulator was not built; its stand-ins were edited.
- **`test_fmapp` fails, and not from this job:** line 114 wants `EEPROM_FIRST_UNUSED` 1013, and this job didn't touch the header's 1014. Left as it is.

## Look at first
1. **An older build may key more than the watts set.** It reads the step beside the figure, and with Low power off it raises that step to the tuner's lowest, as it does any step. So 1 W here can be the tuner's lowest there, on the bands that have one. The same happens in this build when "steps" is picked, or an app sends STATE's step back. It comes with point 6 above: before that, the watts were raised too. Storing Low power on (id 996) when its row goes would end it; not done here, as it changes what steps do.
2. **Where the tuner's floor sits today:** `floor_on`, `P/pmr171_tuner_glue.c` 567, used by `RadioManagement_PowerStepUse` (`ui/radio_management.c` 755) and `keyup_step` (tuner glue 635). It still holds for steps and for a band with the user's own table.
3. **The low power note would show too often.** `Pmr171Tuner_LowPowerNote` (tuner glue 571) compares the figure with the floor step's watts by the built-in table. In the test, on 20 m, range 0, 13.8 V row, that is 12 W at step 14. The screen job should pick its own limit.
4. `tune-outside` still picks its step as in batch 11, so it has no carrier on bands where batch 11 has none, though the design let it ask the table. It never goes over the watts set.
5. Filling a band's own table after watts were set doesn't work the step beside them out again. An older build could then drive that band by a step over the new table's figure.
6. A user's own table still refuses watts under 1 W at the key-up.
7. How fast the supply recovers after an unkey is not known. The volts rule doesn't depend on it.

## Next, in order
1. **Merge `watts-table`** once its 60 m fix is in (the coordinator does it), then run `test_wattset` and `test_pwrfloor_glue` again. This job's tests hold no 60 m figure.
2. **Channels.** Until this is done a channel's step does nothing on a band that runs on watts. `firmware/chanui/chanui.c`: `chanui_ext_step` (198), `chanui_ext_next` (215), the check near 239, the save near 123. `P/pmr171_chanui_glue.c`: the recall (179-183), `read_vfo` (197), `vfo_own.power` (496, 738), `rem_apply` (783). The VFO's own form must come back after a channel, and the store must keep the VFO's, never the channel's. `wattset_chan_byte` and `wattset_chan_dw` are ready; the lower level goes in byte 2.
3. **CAT percent.** Setting id 1014 and key 63 (`codes.md`), off by default: `CAT_POWER_LEVEL` (`P/pmr171_cat_glue.c` 907) then calls `Pmr171EepromCal_SetPwrW` with `wattset_percent_dw`. Off, it stays as it is.
4. **The link.** `fill_state`'s `power_dw` (`P/pmr171_oproto_glue.c` 414) and `OPROTO_SET_POWER` (548), which is ignored in steps. End a running scan first, as the step does. Then `docs/protocol.md`.
5. **A test of batch 11's own code** on the new store and channels. Today's test only applies its range rule (0 to 500, else 0).
6. `armsyn.sh`, the build, then the full TX review.

Build line: `fw watts-power test_wattset test_wattstab test_pwrtab test_pwrfloor_glue test_meters_glue test_tuner_glue test_rmsteps_glue test_banddrive`.

Docs now out of date: the comment on `POWER_WATTS` in `tools/usbctl/usbctl.py` 213 (a step set now ends watts), and the release note the design asks for: for someone on watts with a filled table, a program's 0x28 starts to act.
