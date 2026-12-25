# watts-power: what keys when power is set in watts (25 Dec 2026)

Job 2 of setting power in watts. The code is finished: the drive, channels, CAT's percent and the link. No radio was used, nothing was keyed, and no firmware or panel simulator has been built from it.

Paths: `P/` is `uhsdr/mchf-eclipse/drivers/pmr171/`, `ui/` is `uhsdr/mchf-eclipse/drivers/ui/`.

## What changed
Parts 1 and 2 (b9c70b649, 6292bff2d): the store, one setter for watts and one for a step, the drive, the receive volts, 10 m FM. Part 3 is 645a71f57, with tests in b0c193a3f and 430b6aa05:
1. **Channels.** Byte 5 with its top bit set is watts (46 figures). Byte 2 is a level at or under them on both power ranges. `Pmr171EepromCal_PutForm` sets a level and its form together, and every power the channel glue sets goes through it. `vfo_own.pwr` holds the VFO's form, and the saves store that (`UiConfiguration_WriteOwn`), never the channel's.
2. **CAT percent.** Id 1014, "100 % means 20 W", off by default. On, 0x28 sets 0.2 W for each percent. Off, it is the stock's step as before. The row's key is its store id, so key 63 in `codes.md` is not used.
3. **The link.** STATE tells the watts set, 0 by step. With both fields in STATE_SET, `wattset_link_pick` compares them with the last STATE sent on that link: the changed one is set, watts if both changed, nothing if neither did. Refused watts get ERROR 3. `docs/protocol.md` has the rule.
4. **Keyed, with a hot PA's hold on**, `Pmr171EepromCal_SetPwrW` now refuses watts the unkey would undo ("Unkey first").

## Look at first
1. **A channel's step under an older build's watts.** With watts set by batch 11 still in use, a channel's step does not end them (`Pmr171EepromCal_PutChan`), because batch 11 keyed that way. After any new set, a channel's step acts.
2. **A move while keyed off a channel** puts the VFO's own power back only if it drives less. With watts on either side, `Pmr171EepromCal_FormLess` compares the two drives. For that sum it swaps `pmr171_pwr_w` and `pmr171_pwr_built` and puts them back. Check that no interrupt reads the two. The readers are in the eepromcal, tuner (577, 598, 637), oproto (416) and uiapps glues. I did not trace each one's callers.
3. **CAT 0x28 with the percent off ends watts** (since part 2). For someone on watts with a filled table that can be more power than before. The changelog says so.
4. **Low power off: an older build may key more than the watts set.** It reads the step beside the figure, or a channel's level, and raises it to the tuner's lowest, as it does any step. The same happens here when a step is set. Storing Low power on when its row goes would end it.
5. **Builds before test.9 don't know byte 5.** If one changes a watts channel's level, this build still finds the watts and uses them. The same gap was accepted for steps.
6. A STATE sent back whole no longer ends a running scan, since nothing in it is set. Batch 11 set the step again and ended it.
7. On V/UHF and 27 MHz the drive is the step kept beside the watts, so with the percent on, 100 % there is that step, not step 25.
8. `Pmr171Tuner_LowPowerNote` compares the figure with the floor step's watts, 12 W on 20 m in part 2's test, so it would show too often. The screen job should pick its own limit.
9. Filling a band's table after watts were set doesn't work the step beside them out again.
10. A user's own table still refuses watts under 1 W at the key-up.

## Tests
0 failures, all on 12445df35:
- `test_pwrfloor_glue` (363,767 checks): 46 figures, 15 frequencies, every mode in the test, both ranges. A channel's watts drive as the same watts set by hand. A channel's step drives as batch 11's rule, to the bit. The VFO's own drive comes back to the bit. CAT 0x28's own code, percent off and on.
- **`test_pwr_b11`** (new): batch 11's own code, unpacked from commit 4a008bef8 at build time, reads 9,660 stores and channels this build wrote. It never drives more, and never reads the figure as watts. It says "skipped" where that commit isn't in the clone.
- `test_chanui_keyed`: the VFO's own form after a channel, after a channel recalled from another, after a scan stopped on a channel, at power-off, and in the save.
- `test_chanui`, `test_setstate_glue`, `test_vfoctl_glue`, `test_wattset`, `test_settings`, `test_fmapp` (1015), `test_memmap`, and 45 others that use the changed files. The app's settings and protocol tests: 78 passed.
- 22 rules of part 3 were undone one at a time in a copy, and a test failed for each. Part 2 did the same for 34.
- `armsyn.sh` since 4fa19b762: 48 files, 0 errors.

## Not tested
- Batch 11's code on a band with a filled user table, or with Low power off.
- A real restart on a channel. The test checks what the save stores.
- The time `wattset_step_under` takes on the radio. It now runs at each recall of a channel in watts, in the main loop. Not known.
- The panel simulator: its stand-ins were edited, not built.
- Two apps on two links changing the power at once.
- `tools/usbctl`'s tests: only a comment changed there.

## Left for other jobs
- `watts-screen`: the channel editor shows a watts channel as its lower step, and a turn goes on from that step, which ends the watts. `chanui_ext_watts` gives the figure's byte.
- `watts-app`: CHAN has no field for watts, so a channel copied or restored by an app becomes the lower step. The same step sent back to the same channel keeps the watts.

## Next
1. The build: `fw watts-power test_wattset test_wattstab test_pwrtab test_pwrfloor_glue test_chanui test_chanui_keyed test_chanrecall_glue test_setstate_glue test_vfoctl_glue test_settings test_fmapp test_meters_glue test_tuner_glue test_rmsteps_glue test_banddrive`. `test_pwr_b11` is left out: it needs the file that `test_pwrfloor_glue build/pwr_forms.txt` writes, and `make test` runs the two in order.
2. The full TX review.
