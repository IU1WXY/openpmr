# fm-10m: can the FM power loop on 10 m pass the step's target? (issue #15)

Brief `docs/briefs/fm-10m.md`, rescoped by the coordinator on 16 Dec (the report's mode is uncertain and not taken as evidence). Branch `fm-10m`, base `0cf143e1`. No radio runs.

Brief against the code: the glue is `uhsdr/mchf-eclipse/drivers/pmr171/pmr171_txcarrier_glue.c` (not `drivers/ui/pmr171/`); `docs/reports/txc-fm-digi-3.md` and `power-steps-3.md` don't exist, so `txc-fm-digi.md` and `power-steps.md` were read.

## Answer: yes, from the code alone
- The loop covers FM (2.5 kHz deviation) keyed on the HF path from 28 MHz (`txc_fm_hi`, `Pmr171TxSwitch_HfKeyed`): 10 m, and 6 m where the HF path keys it. Power there is only BK4819 0x36's low 3 bits, `level x P / 100`, the band's calibrated level 0-7; P starts at 10 (level 0) and the loop trims it once per forward result (`Pmr171Meters_Read` -> `Pmr171TxCarrier_Reading`).
- Its only bound below P 100 (the band's full level) is the meter. Two ways past the target:
  1. The meter shows a forward reading under 0.05 W as 0.01 W (`meters_power_scaled`). The loop measures that as 0.01 x 16 x 30 / 34 = 0.14 W, over its 0.1 hold, so "no carrier seen" counts as under target and P climbs 1 per result to 100. Test: stock copy, meter blind, step 1 ends at P 100, the full level (made-up plant: 10 W).
  2. A meter reading low by more than the loop's x 14.1 settles past the target: the loop stops when reading x 14.1 is near target. Tests: meter 23x low (the 40 m figure, `tx-meter.md`), step 5 settles past 1.2 x 4 W; meter 100x low, step 1 settles at 5 W (made-up plant).
- Whether this happened on the tester's radio is not known: the mode is uncertain, and 10 m's meter error and each level's watts are not measured (rows below).

## Fix (`52a1c2f4`)
- `txc_fmpl_next` (here `firmware/txcarrier/`), which the glue now calls instead of `txc_fmpl_step`; the stock copy is unchanged and keeps its tests.
  - A reading under `TXC_FMPL_FWD_MIN_W` (0.05 W, the meter's no-carrier bound) or not a number holds P.
  - P never passes `txc_fmpl_cap(step)` = max(10, 100 x step / 25): steps 1-2 stay at level 0, step 25 may reach the full level; a step lowered while keyed drops P to the new cap at the next result.
- Default chosen: the cap linear in P (the step's share of the band's level). It bounds the 0x36 level whatever the meter reads; it bounds watts only as far as the levels' watts follow P, which is not measured. Where the meter is blind the loop holds at level 0 on every step (errs low).
- Where the loop's measure is right, every step whose target is reachable under its cap moves on the same results as the stock's loop (test below).

## Tests (host, `test_txcarrier`, linked with `meters.c` for the real formula)
- Reproduction on the stock copy: no-carrier value measures over 0.1; blind meter climbs to P 100 at step 1; 23x and 100x low settle past target.
- Must hold: every band level 0-7 plus a fine plant, steps 0-26, meter x1, x14.1, 23, 100, 1000, blind: P never over the cap, steps 1-2 never off level 0, blind never moves. Step lowered keyed, floor, NaN, stale.
- Must move: meter right, steps 3-25 settle within 20 % of target and match the stock's loop result for result; meter 23x low, step 25 still climbs past P 50.
- Before the fix: mutant without the cap 2 FAIL (393 runs over the cap, 14 off level 0), mutant without the floor hold 2 FAIL (207 blind moves). With both: `txcarrier: ok`.

## Findings for the next job
- The meter scale (setting 876, `tx-meter.md`) feeds the same `fwd_w`. Set to the 40 m figure (about 2300) the loop's measure becomes about 23 x 14.1 times the stock's reading, so 10 m FM would settle far under each step's target (errs low; the cap still holds). Whether the loop should use the unscaled reading is for review.

## Radio rows (the owner; 29.600 MHz FM, lowest power, one key-up each, the outside meter)
1. This branch's build, step 1, PTT 2 s: outside meter watts and `run.py diag`'s key-up line (peak forward). Settles what level 0 gives on 10 m.
2. test.11, same settings: the same two readings. Settles whether test.11 climbed (watts well above row 1) or not.

## Checks
- In progress, see Next.

## Docs made out of date
- `docs/reports/txc-fm-digi.md` § txc-fm-digi-2 describes the unguarded loop as what ships.

Next: host `make check test` on `52a1c2f4`, `tools/build-uhsdr.sh firmware-pmr171`, `pytest tools/txtick`, merge `origin/master`, draft PR, issue #15 comment.
