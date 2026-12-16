# meter-users: which readers take the scaled forward watts (16 Dec 2026)

Brief `docs/briefs/meter-users.md`. Branch `meter-users`. Paths: `g/` is `uhsdr/mchf-eclipse/drivers/pmr171/`, `fw/` is `firmware/`.

## How the scale reaches the readers
Setting 876 (`pmr171_meter_scale`, default 100 = x1) goes into `m->meter_scale` each reading (`g/pmr171_meters_glue.c:83`). There is one reading, no raw copy: `meters_power_scaled` (`fw/meters/meters.c`) builds `m->pwr` and `m->pwr_other`, and every reader below takes those. Before this job the scale was a dB offset applied before the stock's floors; it now applies after them (item 1).

## Readers and what each must take
| Reader | file:line (this branch) | Takes | Must take | State |
|---|---|---|---|---|
| Stock's no-carrier floor 0.05 W, reflected floor 0.02 W, SWR floor 0.08 W, share of forward off reflected | `fw/meters/meters.c` `meters_power_scaled` | was scaled | the stock's own watts | fixed, item 1 |
| Watt limit (`trip_fwd_w`) | `fw/meters/meters.c:226`, `g/pmr171_meters_glue.c:106`, `g/pmr171_txprotect_glue.c:73` | scaled | scaled | right; tested at x23 |
| SWR trip (`trip_swr`) | same lines | a ratio | x1's ratio | right once item 1 is in (it read 14 at noise counts, x23) |
| Shown watts: main view, top meter | `uhsdr/.../ui/ui_driver.c:5235`, `:5237` | scaled | scaled (real watts) | right |
| Shown SWR bar gate, UHSDR's 0.25 W | `ui_driver.c:5200` (`SWR_MIN_CALC_POWER`) | scaled | not decided here | listed for the tuner jobs |
| Link: METERS and TX_STATE frames | `g/pmr171_oproto_glue.c:1372`, `:1397-1398` | scaled | scaled | right |
| CAT PO bar | `g/pmr171_cat_glue.c:657` | scaled | scaled | right |
| CAT FT-817 TX status | `uhsdr/.../cat/cat_driver.c:1284`, `:1297` | scaled | scaled | right |
| Last key-up record (`pmr171_txlast`) | `g/pmr171_meters_glue.c:90-98` | scaled, with the scale saved | scaled | right |
| SWR sweep, 0.25 W floor (`SWS_MIN_CALC_W`, UHSDR's `SWR_MIN_CALC_POWER`) | `g/pmr171_meters_glue.c:107`, `fw/swrsweep/swrsweep.h:35` | scaled | not decided here | listed for the tuner jobs |
| Tuner, 0.25 W floor (`TUN_MIN_CALC_W`) | `g/pmr171_meters_glue.c:108`, `fw/tuner/tuner.c:120`, `:505` | scaled | not decided here | listed for the tuner jobs |
| FM power loop from 28 MHz | `g/pmr171_meters_glue.c:109`, `g/pmr171_txcarrier_glue.c:238` | scaled | not scaled (tx-plan § 3 A) | left to `fm-10m`, per the brief |
| UHSDR's own SWR path | `uhsdr/.../ui/radio_management.c:2539-2571` | n/a | n/a | not built on the PMR-171 (`#else` of `PMR171_BOARD`, `:2514`) |

## Items
1. d45791d4: `meters_power_scaled` runs the stock's floors and its share of forward on the stock's own watts, then multiplies forward and reflected by the scale (dBm + 10 log10 of it). The SWR and the no-carrier figures (0.01 W, 0.001 W) are not scaled. Why, from the stock's curve (`fw/meters/meters.c` `power_from_adc`, worked in Python from its coefficients): at x1 the 0.05 W and 0.08 W floors are ADC counts 63 and 118; scaled first at x23 both fell to count 15, next to the curve's zero (count 13-14), so forward 20 counts with reflected 20 read SWR 14 (the most) and counted toward the SWR trip. Test that failed before: `test_meter_floors` in `fw/test/test_meters.c` (6 failures on the old `meters.c`, 7713 readings at scales 50-5000 off x1's floors, the 20/20 case and the trip). Passes after.
   Cost: at x23 the meter shows 0.01 W below about 1.15 W real (the stock's count 63), and the SWR is not worked out below about 1.8 W real (count 118), as at x1 in counts. Whether the stock's own display does the same is job B's (`stock-meter`).

## Watt limit once a scale is set (for the owner, no change here)
The owner's meter, FM step 25 (`docs/reports/power-run-16dec.md`, via the coordinator): 14-27 W, over 21 W on 80, 60, 40 and 17 m. The limit is HF 21 W, on by default, a trip after 25 results over (tx-plan § 1). With the meter scaled to real watts it takes those readings, so at step 25 it would trip on those bands unless the limit or the step changes. Row 10's call.

## For the tuner jobs (no change here)
The 0.25 W floors in watts sit at count 338 at x1 and at count 19 at x23 once a scale is set (same curve). `TUN_MIN_CALC_W` (`fw/tuner/tuner.h:57`), `SWS_MIN_CALC_W` (`fw/swrsweep/swrsweep.h:35`), `SWR_MIN_CALC_POWER` (`uhsdr/.../ui/ui_driver.h:140`, used at `ui_driver.c:5200`).

## For fm-10m
The loop gets scaled watts (`g/pmr171_meters_glue.c:109`). The unscaled forward is `m->pwr.fwd_w * 100 / m->meter_scale` when forward is not the 0.01 W no-carrier figure; no field holds it today.

## Checks
Pending.

## Next
Run the host tests on d45791d4, the firmware build, `tools/txtick`, merge `origin/master`, open the draft PR.
