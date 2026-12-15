# tx-meter: the power reading, the watt limit and the SWR trip

Brief `docs/briefs/tx-meter.md`. Branch `tx-meter` here (base ff385bf9) and in the fork (base 69d256ed). No device.

## Cause
- Ours is the stock's read and formula: one 12-bit read at 1.5 cycles (`pmr171_meters_glue.c` `Pmr171Meters_Read`, as `adc-meters.md` § The ADCs), UHSDR's mcHF curve with no offset on forward (`firmware/meters/meters.c` `meters_power`, before the fix line 78; `adc-meters.md:36`). At the same drive ours and the stock read the same, 0.059 and 0.062 W (`tx-power-s1.md` item 2).
- That curve tops out at 11.9 W at the ADC's full scale (u = 2.5 V: 0.01209 + 0.8334u + 1.569u^2), so at x1 no reading can reach 23 W. About 1 W read means u near 0.57 V. The forward trim (settings 440-455) gives x2 at most (range 0-200), so it can't explain 23 times. Whether this radio's trims were imported: not known (an SWD read of `pmr171_eepromcal_result` and ids 440-455 settles it; `tx-cal-import.md`: a unit flagged before that job keeps x1).
- So the curve lacks this unit's coupler scale. The stock most likely under-reads the same way (same formula, same reading at 0.06 W); its own meter at full power was never read. Whether the error is a constant power factor or a different detector law: not known until rows 1-2 below.
- No SWR: the stock's rule takes 0.1 x forward off reflected (`meters.c` `meters_power`, the `rev_w - fwd_w * 0.1` branch). At a real 1.9, reflected is 9.6 % of forward, which leaves 4.6 %: 1.55 at most, lower with the reflected path's coupling. A common scale doesn't change the SWR. The trip at 3 would not act at 1.9 anyway.
- No pushes: TX_STATE goes only to a link with stream 2 on, and only when `stream_fits` (`pmr171_oproto_glue.c:1383-1384`). STATE goes only on a change and when it fits (`:1356-1364`). Both come from `streams_poll`, called by `Pmr171Oproto_Poll` (`pmr171_cat_glue.c:1068`). Why none came: not known. The candidates are a full CDC buffer or the poll not running while keyed. An SWD read of the link's `sub[]` and the CDC TX state during a key-up settles it.

## Fix
- Here `fdeef8d2`: `meters_power_scaled` applies the unit's scale (setting 876, % of the stock's watts, 50-5000, out of range x1) as a dB offset on forward and reflected, before the floors. The meter, the watt limit and the SWR trip get it through `meters_feed_pwr_trip`. `meters_txlast_*` keep the last key-up's record. `4b4b2415`: Settings › Transmit › Power meter scale (row after the VHF/UHF watt limit), and the panelsim stub.
- Fork `b038951c4`: id 876 (`EEPROM_FIRST_UNUSED` 877), the config entry, the glue sets the scale and keeps `pmr171_txlast` (12 words: key-ups, Hz, ms, peak forward/reflected mW, peak SWR, step, DAC1 x2, factor, trim and scale, trip flags). The TX protection's tick feeds the key edges and trips. `run.py diag` prints it (here, run.py commit below).
- Default chosen: 100, the stock's (as the brief says). Until row 2 sets it, the watt limit still acts on readings about 23 times too low.

## Tests and checks
- `test_meters`: 33 failures with the scale taken out (g forced to 0), 0 with it. Expected values come from the stock's curve worked in the test itself, at counts 300-4000 and scales 100-4000. `test_settings`: 0 failed (TX rows 12 -> 13, the store-id bound 876 -> 877: both follow the new id). `pytest test_run.py -k diag`: 23 passed.
- Build `tools/build-uhsdr.sh firmware-pmr171` on here `4b4b2415` / fork `b038951c4` (before the heat words): rc 0, 36 warnings, layout ok, bank 1 74176 B free. Not built: the heat commits. Not run: panelsim (the new row moves the Transmit rows below it down by one: a scene that walks Transmit may need a row shift), the full `make check test`, hamlib.

## Radio rows (coordinator and owner; 40 m 7.165 MHz FM, the owner's antenna through the ATU, the tuner meter beside ours)
1. Flash this build. Power meter scale at 100. Key FM for 3 s at steps 5, 10, 15 and 25. After each one, run `run.py diag`: note the tuner's watts and `peak forward`.
2. Work out tuner / ours at each step. If the four agree within 10 %, set the scale to the mean x 100 (to the nearest 10) and key step 25 again: ours within 10 % of the tuner. If they don't agree, the law is wrong, not the scale: record the four pairs and leave the scale at 100 for a later job.
3. Watt limit on, HF limit 10 W, step 25, 3 s: our watt limit is a trip. It unkeys after 25 results over the limit, and `diag` shows "the watt limit acted". It does not hold the output at 10 W (`docs/stock-firmware.md:113`), which differs from the brief's wording.
4. SWR trip: only as the owner allows.

## PA heat (the owner, 15 Dec)
- Record: here `bb21f7d4`, fork `b3c983f6b`: `pmr171_txlast` gains 2 words (14): the PA temperature at key-up, its peak while keyed and at unkey (int16 degC, 0x8000 not known), and a heat-guard flag (a HIGH_TEMP or unknown-temperature trip). `test_meters` passes. `test_diag_txlast` FAILS at `bb21f7d4`: the drive and temperature lines aren't in the captured stdout, cause not known (it passed with 12 words at the run.py commit). The keyed step-down to the lowest power is not recorded.
- Our heat guard (`firmware/txprotect/txprotect.c:19`, the PMR-171 row): readings outside -40 to 125 degC count as unknown and refuse a key-up (`:90`, `:172`). Hot at or above 71 (`:96`), cleared at or below 64 (`:98`). The stock (`docs/stock-firmware.md` TX protection row) refuses over 70 and clears at 64. In whole degrees that is the same. Row 52 of `hardware-unknowns.md` was not read.

## CW drive
Not looked at (calls). CW at 10 W against FM's 23 W stays for its own job.

## Docs made out of date
`docs/stock-firmware.md` trims bullet ("Ours (tx-cal-import)"): add the scale, setting 876.

## Part 2
- `test_diag_txlast`: the test was wrong, not the decoder. The three key-up lines are right in the run's record; `run.py` caps stdout at `SUMMARY_MAX` (20) and the third line, added with the heat words, pushed the drive line past it. Fixed in `645ff876`: the test reads the lines from the record. `pytest -s test_run.py -k test_diag`: 22 passed. The whole `test_run.py` was cut off at 250 s, not finished. On the radio the key-up lines come last in `diag`, so they may land only in the record: read it.
- Build `tools/build-uhsdr.sh firmware-pmr171` on here `645ff876` / fork `b3c983f6b`: rc 0, 36 warnings, layout ok, bank 1 74056 B free. ELF `/home/user/Work/pmr171-wt/tx-meter/build/uhsdr/fw-i40h7-pmr171.elf`.
- Not run: panelsim, the full `make check test`, hamlib.

Next: the merge check, then radio rows 1-4.
