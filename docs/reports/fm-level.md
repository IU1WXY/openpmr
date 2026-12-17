# fm-level: FM from 28 MHz, the starting level and the loop (issue #15)

Branch `fm-level`. Code commit 6985baea. No radio was used and nothing was keyed.

## 1. The test-only image `firmware-pmr171-fmlevel`
- `tools/build-uhsdr.sh firmware-pmr171-fmlevel` builds the full image with `-DPMR171_FM_LEVEL_HOLD`. In FM from 28 MHz (10 m and 6 m), 0x36's low 3 bits are held at one level, chosen by the power step: steps 1 to 8 are levels 0 to 7. Any other step holds level 0, so a high step set by mistake gives the lowest level (my choice). The step used is the lower of the step set and the step in effect, as the loop's cap does.
- The loop does not move 0x36 there. A change of step while keyed writes the new level at the next reading. A band whose level isn't loaded still refuses the key-up. Every protection is unchanged.
- `pmr171_fm_level_hold` (0 to 7, 0xFF none) holds the level, for a read over SWD. The build checks that the symbol is in the test-only image and not in `firmware-pmr171`.
- The hold is in `firmware/txcarrier/fmhold.h`. The normal image passes the loop's value through unchanged. With `PMR171_RX_ONLY`, the build stops with an error.
- Host tests: `test_txc_glue` (the normal image: no hold, 0x36 at the loop's start at step 8) and the new `test_txc_glue_hold` (the same glue with the flag: steps 0 to 26 on 28.5 and 50.1 MHz, step in effect lower, level not loaded, 100 readings that never move it, a step change while keyed). Both pass on 6985baea, and so does `test_txcarrier`. The hold checks can't pass on the old glue, which has no hold or symbol.
- The brief names `firmware-pmr171-protect` as the model. That image is only on the `protect-forced` branch, not on master. I followed its pattern.
- 10 m FM is still enabled. Nothing new refuses it.

## 2. Does our FM loop from 28 MHz hunt? (from the code, `txcarrier.c`)
- Step size: P moves 1 (2 when measured > 5 W) out of 100 for each forward reading. 0x36's bits are floor(level x P / 100), so they change only at a few P values (level 7: P 15, 29, 43, 58, 72, 86, 100).
- Rate: one step for each call of `Pmr171TxCarrier_Reading`, from `Pmr171Meters_UpdatePowerAndVSWR` in the UI loop. I did not check the interval in the code (the brief says about 50 ms). An SWD count of readings over a timed key-up would measure it.
- Target and window: target = step x 0.8 W against 14.12 x the forward reading. P holds while the error is within 20 % (the 0.1 and 0.2 tests both hold). The thresholds going up and going down are the same, so there is no hysteresis.
- So it can hunt. Suppose the watts at two adjacent levels lie on either side of the target, and neither is within 20 % of it. Then P climbs to the threshold, the bits go up, the next reading is over target, P drops back and the bits go down. 0x36 then toggles between those two levels every reading. Noise in the forward reading can also move P across a threshold near the window's edges. How large that noise is isn't known.
- The same rule is in the stock's code (txc-fm-digi-2), so this is not a coding fault in our copy, and I made no change to the loop. Whether it hunts on a band depends on each level's watts, which section 1's rows measure.
- The cap (#36) is P ≤ 4 x step, so at steps 1 to 3 the bits stay at 0 and nothing toggles. From step 4, with level 7, the cap reaches the first threshold.
- At about 50 ms for each reading, a toggle each reading is a 10 Hz switch, not the stock's few-kHz chop. The loop's rate alone doesn't explain that chop. Its cause is not known: the stock's loop rate there was not checked.
- Aram's 6.5 W at step 1 came from P 10, which is level 0. If level 0 gives that much on 10 m, then at low steps no level is lower: the output is level 0's watts, whatever the loop does.
- What would show hunting on a radio: in the normal image, choose a step whose target lies between two levels' watts (from the table below). Key 10 m FM and look at the envelope at 50 ms/div. Two levels switching at about two readings per cycle means the loop hunts. Over SWD, `txc_fmpl_36` changing on every reading shows it too.

## 3. Radio rows (the owner's OK for each key-up; ham bands only; not run)
1. Flash `firmware-pmr171-fmlevel` (from this branch). Key into the antenna through the tuner, or a load rated for the band's full power, with an outside power meter and a supply that holds the full current (a 3 A supply browned out on 15 Dec).
2. 10 m, 29.600 MHz FM, no tone. For steps 1 to 8 (levels 0 to 7), make one key-up of about 0.5 s each. Record the meter's watts, the current, the radio's shown W and `pmr171_fm_level_hold`.
3. 6 m, 52.525 MHz FM: the same 8 key-ups and readings.
4. Fill in the table: band, level 0 to 7, watts out, current. Then check section 2's hunt test against it.

## Next
Done: the image, the host tests and this report. Left: the image build (section 4 of the brief, handed back) and the radio rows above.
