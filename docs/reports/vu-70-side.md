# vu-70-side: 70 cm by two paths, the sound picks which, still switched off

28 Dec 2026, branch `vu-70-side`, code in `170b5f7fe`, tests and one mend in `40d93a4a7`. No radio was used and no firmware was built. Nothing new keys: `PMR171_VU_CONFIRM`, `TXC_VU_2M_READY`, `TXSW_VU_2M_OPEN` are as they were, and the new `TXC_VU_70_IF_READY` and `TXSW_VU_70_OPEN` are 0.

## 1. The path by band and sound
- `txc_vu_row(model, variant, hz, narrow)` finds the row. A row says which sounds it is for: narrow FM from the microphone, the rest, or both. 70 cm has a row for narrow FM (the BK4819's own) and three for the rest (the IF path). 2 m keeps its one row for everything. Narrow FM by the BK4819 on 2 m would be one more row.
- The rest is SSB, CW, AM, DIGI, wide FM, and FM with sound from USB, the computer's I and Q, or the radio's own packet or keyer.
- **Shut, the three rows count as absent**: each sound finds the BK4819's row, and the refusals are today's 70, 80 and 81.
- The switch, the meter and the refusals ask the same question (`Pmr171TxCarrier_VuNarrow`, `Pmr171TxCarrier_VuIf`), so they can't pick different rows.
- To open it: `TXC_VU_70_IF_READY 1u` gives wide FM and FM from USB; the other modes also need `TXSW_VU_70_OPEN`, as on 2 m. The words "FM only" and "70 cm needs mic audio" (`txrefuse.c`, `txpolicy.c`, `web/oproto.js`) change then.

## 2. 70 cm's numbers (`firmware/meters/vu_bench.h`)
- Three curves, from row 26: read at 430.010, 446.000 and 449.990. Each holds from its frequency up to the next, as it is the one that needs the weaker drive. The last factor allowed is the lower of the two at its ends: 0.1438, 0.2246, 0.2246.
- **Worked out, not read:** the points under 1.35 W at 430.010 and under 0.66 W at 446.000 (449.990's shape, moved), and 449.990's fourth factor, 0.1797 (the bench's list gives the first and last; the steps are 1.25).
- The brief's "lowest watts read at the top of each" is taken as each stretch's own. One top for the whole band would be 2.64 W, under the 3 W least, and no steady carrier could key.
- The meter's points (101, 122 and 226 counts) were read with the BK4819 making the FM. Whether the IF path's stray lines add to the count is not known. The 6 W stop keeps the old line, the larger of the two. The 250 ms wait is 2 m's, not looked at on 70 cm. Reflected's counts a watt are not read, so 59 still refuses.

## 3. What the numbers give: much of the band can't reach 3 W
A made-up radio, row 26's with the factor drawn straight in log between the frequencies read (an assumption), at 12.0 V and step 25. Steady carrier, then speech's peak, in watts; "79" is ended for too little power, with what the top gives.

| MHz | drive 20 % weaker | speech | as read | speech | 20 % stronger | speech |
|---|---|---|---|---|---|---|
| 430.010 | 79 (2.6) | 1.6 | 3.4 | 2.9 | 3.3 | 4.2 |
| 433 | 79 (1.9) | 1.1 | 3.3 | 2.2 | 3.2 | 3.4 |
| 435 | 79 (1.6) | 0.9 | 79 (2.9) | 1.9 | 3.5 | 3.0 |
| 440 | 79 (0.9) | 0.5 | 79 (1.9) | 1.1 | 3.0 | 1.9 |
| 445.9 | 79 (0.4) | 0.2 | 79 (1.0) | 0.5 | 79 (1.8) | 1.0 |
| 446.000 | 79 (2.0) | 1.5 | 3.2 | 2.8 | 3.2 | 4.0 |
| 448 | 79 (1.7) | 1.3 | 79 (3.0) | 2.4 | 3.2 | 3.6 |
| 449.990 | 79 (1.4) | 1.0 | 79 (2.6) | 2.0 | 3.0 | 3.1 |

- Over 11 frequencies, 3 drives, 3 supplies and steps 1, 13 and 25, 159 of 297 steady key-ups end with 79. Highest: 3.53 W steady, 5.16 W speech. With 3 dB more watts and a meter 1.5 dB low: 5.23 W.
- The supplies are 0.85 (made up), 1 and 1.23 times the watts; 1.23 is the stock's FM at 13.8 V over 12.0 V. The IF path itself was only read at 12.0 V.
- **It is safe and it is short of power.** Two bench readings would lift it: drive to watts at about 435, 440 and 445 MHz (each adds a curve and a row), and reflected's counts a watt, which sets the 3 W least.

## 4. The rule on it
- The start, climb, 6 W stop, wait, 79 and the held top for speech are 2 m's code on 70 cm's rows.
- **One change to the shared rule**: a steady carrier aims at the row's least even where the curve's top is under it. Before, at 449.990 a stronger radio settled at 2.9 W, under the least, with no 79. 2 m's top is over its least everywhere, so nothing moves there.
- What one key-up teaches the next is kept per band; a 2 m factor means nothing on 70 cm. Learned cells belong to one row. After a cut, another stretch starts from its own row's start.
- `TXC_VUL_N` is 32, was 24: 70 cm's rows span 7.6 dB. 2 m never reaches the added cells.
- The envelope map works for SSB, AM, CW and data there, with that row's curve.

## 5. Keyed
- A mode can't change while keyed (`RadioManagement_SetDemodMode`, as before). The FM width could: where the sound picks the path, it now stays the key-up's until its unkey, so the unkey's steps are that path's own.
- Between 2 m and 70 cm a keyed move is refused in every mode once both are by the IF path. The PA switch sees one band there and would let it through.
- Over a stretch's edge a keyed move is allowed: the new row's top is applied before the carrier moves, and the envelope table is made again.

## Tests, on `40d93a4a7` (after it only `test_txc_glue.c` changed)
- 46 test programs that use a changed file: 46 passed. New: `test_vu70` (the rule and the made-up radio), `test_vu70g` and `test_vu70g2` (the glue ready, 2 m shut and ready), `test_txswitch_70`. The shut setting is in `test_txc_glue` and `test_vu2m`. ARM syntax: 21 files, 0 errors.
- Old glue (`10426a874`) against new, 200,000 random key-ups a line, every write, factor and refusal in one hash, all equal: 70 cm shut; narrow FM on 70 cm, shut and ready; HF; 10 and 6 m; 2 m, shut and ready; moves between all bands, shut.
- Broken copies, one line undone in each: 18, of which 17 are caught. The 18th, clearing the held-width flag at the unkey, changes nothing: the flag is read only while keyed and each key-up sets it. One was missed at first (67 for FM between the two bands), so `db8e47c08` adds its check; the four glue programs it touches were run again on that commit and pass.
- Changed stand-ins: `test_meters_glue` and `test_txrxswitch` gained one each. No assertion was changed.

## For the TX review
1. `txc_vu_row`'s fall-back to the band's first row when one isn't ready, and that 57 now goes by the sound.
2. `txc_key_split` (the width held while keyed) and `vu_band_moved`.
3. The change to `txc_vuf_aim_w`, shared with 2 m.
4. Section 2's worked-out points, and speech's top at 20 % stronger and 13.8 V.
5. `txc_vu_was`, the panel's last watts, doesn't say which path gave them: narrow FM's can show for wide FM within 500 kHz at the same aim. Display only, as left.

## Next
The TX review; then the bench readings of section 3. The firmware build is asked for in the build queue only when the coordinator wants an image.
