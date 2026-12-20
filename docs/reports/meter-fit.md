# meter-fit: shown forward watts from counts, on aramder's bench fit

Brief `meter-fit` (20 Dec 2026). Branch `meter-fit` from `origin/master` 7e8086ee. No radio. Data: aramder's comments 7883473566 and 7883593145 on issue #15 (OpenPMR a972d84a on his bench, 50 W attenuator and analyzer).

## 1. Before this change

The stock's curve turns the average ADC count into watts (`firmware/meters/meters.c:62`), times the band's forward trim (`:99`). The floors (no carrier under 0.05 W, SWR kept under 0.08 W) and the SWR, with the stock's share of forward taken off reflected (`:126`), all read these watts. `fwd_x1_w` keeps them before the meter scale (`:143`); the meter scale (setting 876, 100 % = x1) then multiplied forward and reflected alike, and that was the shown figure (`swrm.fwd_pwr`, `pmr171_meters_glue.c:90`). The watt limit takes `trip_fwd_w`, the larger of 14.12 x `fwd_x1_w` and the shown watts at either trim (`meters.c:260-263`, factor `METERS_LIMIT_X100`, `meters.h:78`), and compares it with the setting (`txprotect.c:155-164`, 21 W HF). The SWR trip takes the stock SWR (`trip_swr`); the FM power loop takes the stock watts at x1 (`loop_fwd_w`, `meters.c:245`). The earlier fit to our radio, 17.6 x F^1.14, is not in this repository's docs, STATUS.md or development/ (searched); it is cited only in aramder's comment.

## 2. The change (f882c5ca)

- The model's row (`meters.c:15`, keyed by model id and board variant) gains a forward curve: shown W = (0.343 + 0.002125 x (count - 62))^2, his counts fit (error -2 % to +4 % on 14 pairs, 0.65 to 16.2 W, four bands; within 1.5 % in USB from 7.8 to 18.5 W and at 1.2 W, 5 % low at 2.5 W). A row with no curve (a = 0) shows the stock's watts as before.
- New `meters_power_t.shown_w` (`meters.c:164`): the curve times the meter scale, which stays as the per-unit trim; no carrier stays at 0.01 W. The band forward trim is not applied: his fit is in raw counts.
- The display, CAT, the app protocol's watts and the watt limit's "shown" side read `shown_w`. Unchanged: `fwd_w`/`rev_w` (stock x scale) for the SWR, the SWR sweep and the tuner; the TXL3 record's `fwd_mw` (stock watts, so it stays comparable with older records; the counts words hold the raw data); the FM loop's `loop_fwd_w`.
- The watt limit now compares max(14.12 x stock watts at x1, curve watts x scale) with the setting. The 14.12 factor never multiplies the curve's watts.
- Tests (`test_meter_fit`, `firmware/test/test_meters.c`): his 14 measured watts within -2 % to +4 %; scale 100 is the curve exactly, 200 doubles it, rest counts show 0.01 W; with his trims (43 %, below) the limit reads under 21 W from 1.5 to 20 W real and 21 W or more at 21 W, and at 16.2 W reads under 1.2 x real. His counts per key-up were not posted, so the 14 counts are his formula's inverse: this checks our code against his formula, not his formula against his data. A second check uses data he did post: the stock's curve at a 43 % trim gives his six recorded figures within 5 % from those counts (derived trims 0.420 to 0.447), so his counts and his recorded watts agree.
- Three existing tests of the stock-x-scale path (`test_meter_scale`, `test_meter_floors`, the scale loop) now run on a copy of the row with no curve (`nocurve()`), assertions unchanged: they test that path, which the PMR-171 row no longer takes by default. For the coordinator to judge.
- These tests fail to build on the base (no `shown_w`).

## Our 16 Dec readings (`power-steps-16dec.md`, steps 10-25, 72 readings on 160, 80, 40, 20, 17 m)

Our counts were not kept (only TXL2's forward watts), and our band trims and null at the time were not recorded, so what the new curve would have shown can't be worked out exactly. Calculated: the trim at which his curve gives the owner's meter from our recorded watts is 0.29 to 0.35 on all 72 (0.32-0.34 on 160 and 80 m), against 0.42 to 0.45 on his radio. So the curve's shape fits ours within that spread; if our trims and null were x1 and 100 the curve would show about a quarter of the owner's meter (80 m step 25: then 1.40 W, owner 25 W, curve 7.2 W). Calculated, not measured: with our old shown watts the limit's 14.12 side reached 21 W near 27 W real; if the curve holds on ours it acts at 21 W, so 80 m steps 21-25 (24-25 W on the owner's meter) would trip.

## 3. SWR

His reflected reads 22 to 25 mW at every step up to 16 W into a load near 1.03; his recorded SWR 1.3 to 2.6. Calculated with the stock rule: recorded F 1.22 W gives 1.31-1.33; 0.086 W gives 2.30-2.55, matching his range. With the curve's forward watts and reflected as recorded: 1.08 at 14.4-16.2 W, 1.23-1.25 at 2.06 W, 1.45-1.49 at 0.65 W. Less the 22-25 mW offset, 1.00 throughout. Not changed: the data shows reflected's rest offset only, never a mismatch, so the reflected detector's scale is not known. If it reads low as forward does, SWR from curve forward and stock reflected would read low on a real mismatch and the trip would act late. The SWR and its trip stay on the stock's watts. Questions for aramder: a key-up into a known mismatch (2:1 or 3:1) with the TXL3 counts, and the TXL3 counts of the 14 key-ups.

## 4. Build and tests (on f882c5ca)

- Host: test_meters 0 failures, test_txprotect 0 failed (no separate watt-limit binary: txprotect's tests cover it).
- firmware-pmr171 (`tools/build-uhsdr.sh`): rc=0, errors=0, 36 warnings; flash guard 59 checks, 0 failed.

## Defaults and notes

- Rest count 62 (his "about 62"; our detectors rest at 61 to 65, `tx-power-a.md`). The curve is his radio's; it must be checked on ours at the sitting's meter rows before the watt limit is relied on.
- A unit whose meter scale was set high to make up for the old low meter (for example 1300 %) now shows 13 times the curve and trips the watt limit early (the safe side); reset it to 100 %. Our radio's stored scale was not read in this job.
- Docs out of date: `power-watts.md` and `meter-users.md` describe the shown watts as stock x scale.

Next: check the curve on our radio at the sitting's meter rows before the watt limit is relied on; ask aramder for the TXL3 counts of his 14 key-ups and a key-up into a known mismatch (section 3).
