# meter-curve: the forward meter's correction curve

Brief `meter-curve` (17 Dec 2026). Branch `meter-curve` from master `07961821`. No radio, no key-up. Code `b00e8465`.

## What F is
- F is the forward watts in brackets in `power-steps-16dec.md`: `pmr171_txlast.fwd_mw / 1000`, the meter's forward at the key-up's peak. That is the stock's curve (`meters.c` `power_from_adc`) on the average of 5 reads of ADC3 input 1 (PC3_C), x the band's forward trim, x the Power meter scale (setting 876). In code: `meters_power_t.fwd_x1_w` when the scale is 100.
- The scale and trims in force on 16 Dec are not in the readings (`steptable-readings.txt` has no `scales` word). The default is 100. If another scale was set, F was that scale x `fwd_x1_w` and the curve's k is off by that factor to the power 1.14. A `run.py diag` read of the record's `scales` word settles it, if the radio's settings haven't changed since.
- The curve takes `fwd_x1_w`, so it doesn't move with the scale.

## The curve (`b00e8465`)
- `meters_board_t` gains `curve_k[2]`, `curve_e[2]` ([0] HF, [1] V/UHF, picked by `meters_t.vu` as `limit_x100` is). PMR-171 row: HF 17.6 and 1.14 (`METERS_CURVE_K`, `METERS_CURVE_E`), V/UHF 0: not measured, so it reads as today. Another model's row with 0 reads as today.
- `meters_curve_w(b, vu, F)`: 17.6 x F^1.14; F itself under the 0.05 W no-carrier floor, for NaN, or with no curve.
- `meters_feed_pwr_trip`: the shown forward (`m->pwr.fwd_w`, its dBm too) becomes the curve x the meter scale. The figure that changes is what's shown. Reflected keeps today's (scale x the stock's watts): the curve was fit on forward only. SWR, the SWR trip, the floors and the FM loop's F (`loop_fwd_w`) are unchanged.
- The watt limit (`trip_fwd_w`) is the larger of today's figure (14.12 x F, and the scale on the stock's watts, at both trims) and the curve's shown watts. NaN in any of them stays NaN (counted as over). A wrong curve can make it act sooner, never later.
- Effect at the default HF limit of 21 W: on 40 m at step 25 (23 W on your meter, F 1.30) the limit read 18.4 W before and now reads about 23.7 W. It now acts there. That is the limit doing its job, but those steps will stop with "TX OFF" until the limit is raised.

## Per-radio correction
- The existing Power meter scale does it (setting 876, 50-5000 %, default 100, Settings › Transmit). On a board with a curve its percent now applies to the curve's forward watts: the tester's radio that reads about 20 % high at 1 to 1.5 W on 40 m sets about 83. No new store id. Its help text now reads "100: none".
- A saved scale other than 100 now multiplies the curve. Aram's radio had 5000 % on test.11 (16 Dec): it will read about 50 times high, and the watt limit will act at once. Set the scale back to 100 after flashing this.
- Privacy: 17.6 and 1.14 are a fit of the table in `power-steps-16dec.md`, public since `7d3c3c41`. They hold nothing that table doesn't. Neither holds ADC counts or trims, and F mixes the two, so neither gives the unit's EEPROM trims. Checked against the files named here; high confidence.

## Raw counts (condition 3)
- TXL2 (master) keeps `counts` (forward low 16, reflected high 16, the averages at the forward peak, before any floor) and `scales` (trim low 16, meter scale high 16). TXL3 in `origin/pa-record` keeps both and adds the supply words. Nothing changed there.
- `fwd_mw` now records the shown (curve) watts. A refit takes F from `counts` and the trim through the stock's curve, not from `fwd_mw`.

## Tests (`b00e8465`)
- New `test_curve` in `test_meters`: the PMR-171 curve values; the shown forward and its dBm; the limit = max(today's, curve's); a curve reading low (0.5 x F) leaves the limit on today's figure; one reading high is taken; V/UHF stays today's with its limit NaN; the FM loop keeps F; no carrier still reads 0.01 W. Each runs at 5 counts x 6 scales (50, 83, 100, 2300, 5000, 5001 out of range).
- Before the fix: master's `meters.c` doesn't build with the test (no curve fields, 15 errors). With `curve_shown` emptied: 3 failures (shown, limit, high curve).
- Passed on `b00e8465`: test_meters 0 failures, test_txprotect 0, test_pwrtab 0, test_settings 0 of 6433129, test_uiapps 0 of 68257. A first help text ran to 4 lines and failed test_settings 11 times; shortened.
- For the coordinator: `test_meter_scale`, `test_meter_floors` and `test_followup` check today's figure (the scale on the stock's watts, 14.12 x F). They now run on the PMR-171 row with its HF curve set to 0 (`today_init`, 6 `meters_init` calls swapped). Every assertion is unchanged. On the curved row, 10 of them failed, by design.
- Not run: panelsim (the help text changed), the full host suite, hamlib.
- Build owed: `tools/build-uhsdr.sh firmware-pmr171` was not started. Two merge checks were running (17 Dec, about 09:00 UTC), and the brief holds heavy runs while one does.

## Next
- The build above once no merge check runs; then the radio rows below.

## Docs made out of date
- `tx-meter.md` § Fix and `power-watts.md` (the scale as % of the stock's watts), `meters.h`'s scale comment (updated here).

## Radio rows (each key-up needs your OK; FM, your antenna through the ATU)
1. Note Settings › Transmit › Power meter scale, then set it to 100.
2. 40 m 7.165 MHz: steps 9, 11, 15 and 20, 5 s each. For each: your meter's watts, ours, and `run.py diag` (counts, scales). Expected: within -8..+7 % from 5 W.
3. 80 m 3.6 MHz: the same steps.
4. 40 m step 25 with the HF watt limit at 21 W (`TXPR_WATT_HF_DEFAULT`): expect "TX OFF" within about 25 readings. Then at a limit of 30 W, expect no trip, and compare the readings.
5. If a band reads off by a steady percent, set the scale to your meter / ours x 100 and repeat one row.
