# full-power: the watts set are the watts that go out

Branch `full-power`, from `stock-day`. State: items 1, 2 and 4 are written, **nothing is built or tested yet** (the radio run asked for quiet until the job's budget ended); item 3 isn't started. Nothing here has been on a radio.

## 1. The 80 m drive limit is out
- `EEPROMCAL_CAP_80M`, its table and `eepromcal_drive_cap` are gone: 80 m has its step's whole drive, in every mode.
- The watts table is made again. Sets A and B were read under the limit, so `gen_table.py` moves their 80 m steps to the drive they had (x 0.7262). 5 W on 80 m, range 0, is position 7.8 (was 10.8), 20 W 14.8 or near it. Range 0's readings over 23 W are left out: with them the 20 W figure itself fell by a whole step.
- Range 1 has no 80 m reading over the old limit's drive (14.4 W at 12.0 V, 17.1 W at 13.8 V): a higher figure there gives that as its most, and a step over 18 shows too few watts. One reading at steps 20 and 25 on such a radio settles it.
- **The tuner's own step on 80 m, range 0, was found under the limit**: 11 is 8 now, the same drive (about 5.3 W by the sum). At 11 a tune would have gone out at about 9 W.

## 2. The heat rule
- The three points stand 20, 15 and 10 degrees under a limit of 70, as before, and nearer in proportion under a lower one, none at 25 C: `k x (limit - 25) / 45`, whole degrees. At a limit of 40: step 20 from 34 C, 15 from 35, 10 from 37. The way back: 3 degrees at 70, 2 at least.
- Unchanged: the trip at the limit, and the step-down to the **lowest** step from 5 degrees under it. So at a limit of 40 a PA at 35 C still goes to the lowest step. The brief names three points only; a limit of 50 or more avoids it.

## 4. The shown watts on power range 0
- `(0.452 + 0.002268 x (count - 62))^2` W, fitted to the 16 Dec wattmeter table and the 30 Dec counts. The 16 Dec counts weren't kept: they are worked back from its forward watts. At the steps read on both days the counts agree within 11 %.
- Error from 1 W up, against the curve used until now (range 1's):

| Band | Readings | New | From 5 W up | Until now |
|---|---|---|---|---|
| 80 m | 19 | -8 to +4 % | -6 to +2 % | -27 to -14 % |
| 40 m | 16 | -11 to +4 % | -6 to +3 % | -30 to -14 % |
| 20 m | 17 | -9 to +15 % | -4 to +15 % | -27 to -6 % |
| 17 m | 17 | -3 to +8 % | -3 to +7 % | -21 to -10 % |

- 69 readings, 4.2 % rms. The +15 % is one reading, 20 m step 14 on 30 Dec against 5.4 W on 16 Dec. 160 m is left out: its counts can't be worked back without a reading there. The other bands weren't read. The scale stays the user's trim on top.
- What reads what: SWR, the SWR trip, the sweep and the tuner: the stock's watts, unchanged. The watt limit: the larger of the stock's line and range 1's curve, unchanged to the digit (`limit_w`); by the new curve 25 W on 80 m would trip the 25 W default at a power the stock gives. The screen, CAT, the app and FM's power loop with power in watts (`loop_fit_w`): the new curve. The sweep's own watt guard (`meters_real_w`): the new curve too, so it acts sooner.
- The curve goes by the power range setting. Whether the range or the radio makes the difference is not known: a radio moved to the other range may read wrong.

## What else lowers the drive (read in the code, not tried)
- The long-sending rule, 50 % of 300 s keyed: step 10 (a note while keyed; in receive nothing).
- The lowest step from 5 degrees under the PA limit (a note while keyed; in receive nothing).
- Watt protection set under the power set: the power is held to it, no word why.
- 17 and 12 m, and 10 m over 29 MHz: a steady carrier waits at a drive window's lower edge ("0.3W (1)", no word why).
- The supply, range 1 only: a lower most by the table ("MAX", no word why).
- FM's top is step 25 where the others have 30. A frequency moved while keyed never raises the drive. A tune, a sweep and a beacon have a step of their own. `swrm.high_vswr_detected` keeps the tuner's floor from raising the step.
- Not looked at: what a power set over the link or CAT does beyond these.

## Next (a fresh job)
1. When `~/.cache/tmp/radio-quiet-done` exists: read the newest run, `python3 ~/.local/state/openpmr/full-power/fit.py -v` (it reads every run; only steps up to 14 off 80 m count as pairs), change the constants in `meters.c` and the table above if they move.
2. Build and run: test_txprotect, test_meters, test_meters_glue, test_meters_glue_rest, test_swr_rest, test_txcarrier, test_eepromcal, test_pwrtab, test_txsweep, test_tuner, test_tuner_glue, test_wattstab, test_wattset, test_ambench, test_pwrfloor_glue, test_pwrcap_glue. Expect test_tuner (outside carrier on 80 m) and the pwrfloor figures for 80 m to need a look.
3. test_meters lacks a test for range 0: the row by range, the curve against mean pairs (no band or step beside a count: with the 16 Dec table that gives the unit's calibration), the watt limit the same on both rows. Undo each change once to see it fail.
4. Item 3. In receive `RadioManagement_PowerCap()` is 0, so the figure hides a hold until the key-up: `Pmr171EepromCal_PwrShow` should take the held step (`Pmr171TxProtect_LevelHeld`) unkeyed too. The reason: `Pmr171TxProtect_HeldFor`, the PA's degrees beside it; then the watt limit, the window and the supply. Shown by `pmr171_mainview_glue.c:347`, the Power panel's `pwr_text` (`pmr171_uikeys_glue.c`), and the app, whose source for the power words wasn't found. New names need stand-ins in `tools/panelsim/main/stubs.c` and `firmware/test/test_spur.c`.
5. `docs/manual/06-protections.md` for the heat points, CHANGELOG, `armsyn.sh`, then a second reader.
