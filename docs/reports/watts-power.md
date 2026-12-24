# watts-power: what keys when power is set in watts (24 Dec 2026)

Job 2 of setting power in watts. **Not finished.** The rules are written and tested in one module. The radio's own code does not call it yet, so nothing changes on the air. No radio was used, and there was no firmware build.

## Done: `firmware/wattset/`
- `wattset_tx_factor`: the drive for either form. A saved step, or watts an older build saved, goes through batch 11's own call. Watts set by this build take the built-in table where the user's own table is empty. A filled user table keeps its rule, and a band with neither runs on the step.
- On top of the table: the 20 W hold, the watt protection, a protection's lower step, the lower of two bands between bands, and the drive factor's own 80 m cap and 0.55 ceiling. Over the band's top, `st` is `PWRTAB_MAX` and `top_dw` is what the band gives.
- `wattset_step_under`: the step kept beside the watts for older builds. `wattset_next`: the knob's next stop, for job 3.
- The store's mark, the channel's 46 figures (0.1 to 2 W by 0.1, to 10 W by 0.5, to 20 W by 1), the percent, and the 10 m FM rule.
- `pwrtab_factor_at` is `pwrtab.c`'s own function made public, unchanged.

## Tests
- `test_wattset`: 0 failures. It covers steps and older watts to the bit against `pwrtab_tx_factor_held` (4 variants, 3 ranges, 17 slots, 8 kinds); every figure to 20 W on both ranges, ten bands, eight kinds and six supplies; the step beside never over the figure's drive; and the knob from every step and figure. `test_pwrtab`: 0 failures.
- 24 rules were undone one at a time in a copy, and 23 were caught. The one missed reads a channel's step for range 0 only. Range 0's rows never ask for more drive than range 1's (the design page), so today both give the same step.
- The calibration in the test is made up. Batch 11's store and channel code has not been run on the new values: that test is still to write.

## Look at first
1. **The store differs from the design page.** Watts set by an older build with an empty table drive by the step today, and must go on doing so. The plain figure in id 989 can't tell those from new ones, so new watts carry bit 15. By the code, an older build finds that out of range, reads 0 and uses the step beside it.
2. **The channel's lower level is byte 2,** not the byte before the step (byte 5): byte 4 is the DCS inversion. An older build finds a step byte over 30 and takes byte 2's level.
3. A step always beats watts once it is set, on every board, also where the user's table is filled.
4. Watts under 1 W on a band with a filled user table are refused at the key-up, as today.

## Next, in order
1. **Store.** `ui_configuration.c` line 740 reads id 989 into `pmr171_pwr_w`. Read it into a new variable (0 to `WATTSET_STORE_MAX`), unpack it after the load, and pack it at each set.
2. **One setter each for watts and for a step,** in `pmr171_eepromcal_glue.c`. Watts: the hold, watt protection and 10 m FM refusals, then the figure, its mark and `wattset_step_under`. Step: clears the watts. Callers: `RadioManagement_SetPowerStep` (the link and the PA panel), CAT 0x28 (`pmr171_cat_glue.c` near 908), `ST_R_PWR_W` (`pmr171_uiapps_glue.c` 948). Never `RadioManagement_SetPowerLevel`: the protections, the tune and band changes call it.
3. **Drive.** `tx_factor` in `pmr171_eepromcal_glue.c` calls `wattset_tx_factor`. `floor_dw`, `StepDw` (it feeds `tune-outside`'s 5 W), `PwrWBad` and `PwrTableBad` need the built-in case. A tune or sweep on a step of its own should run as in steps.
4. **Volts.** Keep the last reading taken while receiving. The key-up's own `SetPowerLevel` runs before `ts.txrx_mode` turns TX. A reading taken just after an unkey may still be low, which would ask for more drive: check how fast it recovers. The function that gives the volts was not found.
5. **10 m FM.** Refuse the set, and the key-up too when the figure came from another band: `Pmr171TxSwitch_KeyUpRefused` with `TXPR_BAD_SETTING`, and the text in the protection glue near line 360.
6. **Channels.** `chanui.c` (`chanui_ext_step`, `chanui_ext_next`, the check near line 239, the save near 123) and `pmr171_chanui_glue.c` (`recall_body`, `read_vfo`, `vfo_own.power`, `rem_apply`, the scan's saves): the VFO's own form must come back after a channel.
7. **CAT percent and the link.** Setting id 1014 and key 63 are claimed in `codes.md`. `fill_state`'s `power_dw`, and `OPROTO_SET_POWER`, which is ignored in steps today (`pmr171_oproto_glue.c` 414 and 548). Then `docs/protocol.md`.
8. The test of batch 11's own code on the new store and channels, `armsyn.sh`, the build, and the full TX review.

Build line, once the above is in: `fw watts-power test_wattset test_wattstab test_pwrtab`.

On the ALL band plan, 60 m under 5.3515 MHz still reads the 80 m row, whose figures match the drive that slot gets. Not measured. On 17 m, skipping 0.5 to 3 W is left to job 3.
