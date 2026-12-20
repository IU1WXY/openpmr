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
- Docs out of date: `power-watts.md` and `meter-users.md` describe the shown watts as stock x scale.

Next: check the curve on our radio at the sitting's meter rows before the watt limit is relied on; ask aramder for the TXL3 counts of his 14 key-ups and a key-up into a known mismatch (section 3).

## 5. Fix round: aramder's review 6429462706 at a1ff6cac (meter-fit-2, code 376f7c42, docs a172611e)

1. Stored scale: the setting moved from store id 876 to 988, the way his review points to (#107 did the same), and on a row with a counts curve it now trims the shown watts only; the stock's watts (SWR, sweep, tuner, the limit's 14.12 side) stay x1. Not a second setting: nothing shown reads the old path's watts now, so the old scale would be a row with no visible effect, or a hidden value. The tuner and sweep take the pair for their SWR (a ratio) and records. 964-987 are skipped: #107's report gives them to open tuner branches; first unused 989. Help: "The shown watts x this, after the meter's curve. 100: none. An older scale isn't kept."; watt protection: "It acts at the shown watts or sooner." README (test.11's known bug), CHANGELOG and `stock-firmware.md:265` match. Tests: test_settings (row at 988, none at 876), test_fmapp (the define 988, first unused 989), `test_meter_fit78`: a scale of 1300 leaves the stock's watts the same on all 78; at the scale the store gives once 876 isn't read, the limit reads under 21 W on all 78 (0.11 to 19.23 W real). A scale set at 988 by hand still multiplies the curve: that's the owner's own trim.
2. CAT bar: the stock draws it from F x 16 (range 0) or x 70 (range 1) (`cat_dispatch.h:124-126`) and shows 14.12 x F or 10.29 x F watts (`docs/stock-firmware.md:193`). `cat_po_bar_w` (`cat_dispatch.c`) divides the shown watts by 14.12 or 10.29, so the bar per shown watt is the stock's: full (127) at about 112 W or 18.7 W; 20 W gives 22, 8 W gives 9 (test_cat). `pmr171_cat_glue.c:661` calls it. His suggestion, `fwd_x1_w`, keeps the stock's F exactly but not the curve's shape; the brief asked for the new watts.
3. `firmware/test/data/meter-fit-78.txt`: his 78 rows as posted. The curve on the steady counts: -5.2 to +5.8 % from 1 W up (73 key-ups), -3.1 to +2.6 % at step 25 (36). From 1 W per band: 160 m -3.4..+5.8, 80 m -2.3..+3.3, 40 m -3.8..+1.0, 30 m -3.9..-0.8, 20 m -5.2..+1.1, 17 m -3.1..-0.6, 15 m -1.6..+2.2, 12 m -3.0..0.0, 10 m -2.4..+3.6. Under 1 W (0.35, 0.23, 0.11, 0.65, 0.46 W): +16, +16, +47, -1, +12 %. The test takes his stated bounds in whole per cent, as he gives them: -5..+6, and -3..+3 at step 25. The 14-pair test stays.
3b. #107 (17.6 x F^1.14, F = `fwd_mw` / 1000): on our 16 Dec readings it is the fit itself (its report: -8 to +7 % from 5 W). This curve can't be put on them: our counts and trims weren't recorded (section above: it matches them at a trim of 0.29-0.35). On his 78, where both can be computed, #107 reads +26 to +57 % high from 1 W (+26 to +40 % at step 25, every band +26 % or more); this curve -5 to +6 %. So they differ by about a third on his radio; whether ours gives the same F per real watt isn't known until our counts are read at a known power.
4. Also changed: `test_meter_scale` runs on `nocurve()`, assertions unchanged, as f882c5ca did for three others: it tests the stock x scale path, which the PMR-171 row no longer takes (31 failures on the curve row). For the coordinator to judge.
- Not run on a1ff6cac: whether the new checks fail there (`cat_po_bar_w` and the 988 id don't exist there, so test_cat and test_fmapp would not build or would fail; not checked).
- Not done (his should-fix 3-6, outside the brief): `txrows.py` on the old `fwd_mw`; the SWR display's 0.25 W gate now about 0.3 W real; the 0.01 to 0.33 W jump where the curve starts; no V/UHF gate.
- Firmware build (`tools/build-uhsdr.sh firmware-pmr171`): not run. It waited on a merge check's build lock and was stopped at 12:49 UTC 20 Dec, so nothing waits on the lock (brief). Owed on this branch's head.
- Tests on 96dbf391, rebuilt from clean: test_meters 0 failures, test_cat passed, test_txprotect 0 failed, test_settings 6433420 checks 0 failed, test_fmapp ok.

Next: the firmware build on this head once no merge check runs; then the curve checked on our radio at the sitting's meter rows.

## 6. meter-fit-3: the runner's scale advice (Aram, #198 issue comment 20 Dec 12:49 UTC): not fixed, blocked
- Found: `txrows.py` rows 5-8 divide the owner's watts by the TXL3 `fwd_mw` (`meters_txlast_reading` takes `p->fwd_w`, the stock's watts, x1 on a curve row), so `ratio_lines` advises about 1300 % (his 7.200 MHz USB step 25 key-up: 18.46 / 1.396 = 13.2). From the steady count the curve gives (0.343 + 0.002125 x (1933 - 62))^2 = 18.65 W, ratio 0.990, scale 100 %. The steady count is TXL3 word 17, but `txrows.py` reads only `run.TXL_WORDS` (15) words; it needs the 20 words, as `run.py` tries.
- Blocker: nothing tells the runner whether an image has the curve. TXL3 predates meter-fit (txlast-raw), no new global symbol came with the curve (`pmr171_meter_scale` is older), and the curve constants are in the static `rows[]` of `meters.c`. A gdb read of `'meters.c'::rows` could not be checked: no `arm-none-eabi-gdb` on this PC, and the host gdb refuses the ARM ELF. Advice from the curve for every TXL3 image would be wrong on images before it, so no code was changed.
- Proposed (needs a firmware change and a build): export the curve as a global, for example `const float pmr171_meter_curve[3]` (rest, a, b, all 0 without a curve), read by the runner from the ELF with `arm-none-eabi-nm` and `arm-none-eabi-readelf` (both here); or a TXL flag bit set on a curve row. Then: rows 5-8 record the steady count and the curve's watts, the ratio is owner / curve W and the advice is the curve's trim (about 100 %); row 9 compares the shown watts (curve W x scale); a no-curve image keeps today's advice. Host test: his 18.46 W key-up above, expecting 0.990 and 100.
- Should-fix 4-6 left: the SWR display's 0.25 W gate, the 0.01 to 0.33 W jump at the curve's start, no V/UHF gate.
- Tests: none run; no code changed in this round (head f7f7b0ed for code).

Next: the coordinator picks the marker (global or flag bit); then meter-fit-4 does the runner change and its test as above.
