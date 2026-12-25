# watts-table: the built-in power table (24 Dec 2026)

Job 1 of setting power in watts, with its review's findings fixed. Nothing uses it yet but its test, so nothing changes on the air. No radio was used.

## What is there
- `tools/watts/readings.txt`: the published readings (Aram's CW steps in #411, and the FM steps in `power-steps-16dec.md`). `tools/watts/gen_table.py` makes `firmware/wattstab/wattstab_data.h` from it; its header says how each row is worked out.
- `firmware/wattstab/`: `wattstab_drive` (watts to a position), `wattstab_watts` (a position to watts), by model, board variant, power range, band index, supply volts and mode. A position is a CW step with a decimal, at most 25.
- 12 figures a band, 0.1 to 20 W, and the band's top. Range 1 has a row for 12.0 V and one for 13.8 V, read off between; range 0 has one. Only the PMR-171, board variant 2, 160 to 10 m has a table; the rest answer "none".
- Watts are the peak in SSB and AM, the carrier in the others. Levels by `tx-power-b.md`: CW 1, FM 0.875, SSB, digital and tune 1.037, AM 0.976.

## The power range is a setting, not a kind of radio
- It is the stock's 5 W (range 1) or 20 W (range 0) choice, store id 12. It picks which pre-PA bias and trims are loaded.
- The table's two ranges come from two radios, each read on one range only: Aram's on range 1, the owner's on range 0. Whether the range or the radio makes the difference isn't known yet.
- What it can cost: by its 16 Dec readings, the owner's radio with range 1's rows would give 6.2 W for 1 and 14.5 for 5 on 160 m. What the other bias would change isn't known.
- What settles it: one radio read at one step on 160 m with the range on each choice. Aram's side is asked.

## Results, by the table's own sums
- The 73 key-ups of 20 Dec from 1 W up: -0.56 to +0.71 dB. The five under 1 W: -0.30 to +0.04 dB.
- CW tops in W, range 1 at 12.0 / 13.8 V: 160 m 11.3 / 13.4, 80 m 14.4 / 17.1, 40 m 18.6 / 21.7, 30 m 16.7 / 20.7, 20 m 15.0 / 18.2, 17 m 17.7 / 21.1, 15 m 17.0 / 21.3, 12 m 18.6 / 22.4, 10 m 15.8 / 18.8.
- FM tops are lower, by about 0.2 to 0.8 dB: FM at step 25 is a CW position of 21.9.

## Flash
480 bytes in bank 2 (`.bank2_ro`). Code and small constants in bank 1, measured before the review's fixes: 1,250 bytes with -Os, 1,512 with -O2, which the image is built with (compiled alone, before link-time optimization). Today the image should gain nothing, as nothing calls it: a build settles that.

## Tests (`firmware/test/test_wattstab.c`, run on commit 7f43a95ef)
All pass: the 73 key-ups within 1 dB; range 1's own readings within 0.6 dB; range 0's on 160 and 80 m within 0.8 dB; watts always rising with position and back; never over position 25; there and back within 0.1 dB; AM's peak the same drive as SSB's; every other model, variant, range and band none; the supply rules; and a rebuild from the readings is the committed file. The first job undid 27 rules or figures one at a time in a copy: every one was caught. The radio's compiler, syntax only: 0 errors (184 files then, the changed one now). No firmware build and no full suite were run.

## What the review found, now fixed (commit 7f43a95ef)
Each rule was undone in a copy, and the test then failed.
- **60 m (finding 1).** Its row took 80 m's positions with the 0.7262 cap still in them, but the radio caps the 80 m slot only, so 60 m could give 2 to 4 times the watts asked. Now 80 m's positions times the cap, or 40 m's where lower. Range 1 at 12.0 V: 1 W at 7.2, 5 W at 10.7, 10 W at 13.8. The test compares the drive that comes out, cap and all: at the table's figures within 2.5 % of the lower band's, between them never over 5 % more (0.4 dB). The old test compared positions; it is replaced, and the old table fails the new one. If the PA at 60 m acts as on 40 m, this gives far too little (0.14 W for 1) until 60 m is measured.
- **Range 0 under 1 W (5).** At each figure the lowest position now counts all the owner's readings, so 0.1 W on 80 m is 3.6 (was 4.2), 0.2 W on 40 m 6.7 (was 7.1), 0.5 W on 160 m 2.9 (was 3.2). Between two figures a reading can still be over the line: 0.30 W read where the table says 0.26 (40 m) and 0.40 where it says 0.36 (160 m). Both are within half of the reading's one digit, which is what the test allows.
- **0.1 W on 10 and 17 m (5).** Not refused: the lower position. It now sits between the first usable reading and the one under it (10 m: 0.006 W at step 5 and 0.17 at step 7), so 10 m is at 6.6 (was 7.0). 17 m, whose first reading is 0.11 W, stays at 7.0 at 12.0 V.
- **Supply (6).** Under 9.0 V counts as not known and takes the 13.8 V row.
- **Infinity (8)** is refused, as other bad figures are. A huge but finite figure still gives the band's most.

## Where this differs from the design page
- The step readings of range 0 are in `power-steps-16dec.md`; the brief names `power-run-16dec.md`, which has step 25 only.
- A row is 16 bytes, so 480 in all, not about 440. Both supply rows have all 12 figures.

## My choices
- Positions are kept to 0.1 step. 0.01 fitted the readings no better.
- Supply not known: the 13.8 V row, which needs less drive near the top. From 9.0 to 12.0 V and over 13.8 V the nearer row holds.
- Readings under 0.01 W aren't used, except the one each on 17 and 10 m above.
- Range 0's top is its last rising reading (positions 21 to 23), so a figure over the top never drives past what was measured.

## For job 2 (`watts-power`)
- On the ALL band plan, 60 m under 5.3515 MHz is in the 80 m slot, so it is read from the 80 m row and capped. The old report had this the wrong way round: with the old 60 m row the drive under the edge was lower, not higher, by 2.1 dB (5 W) to 2.7 dB (1 W). Now 5 W is 14.8 there, 10.75 once capped, against 10.7 in the 60 m slot: the step is under 0.1 dB at 1, 5 and 10 W on both ranges. Not measured either way. On the ITU plans the 60 m slot starts at 5.3320 MHz.
- The 80 m positions have the 0.7262 cap in them: the drive must go on applying the cap, once.
- The table holds no limits: 13.8 V tops and range 0's reach over 21 W, so the hold and the protections must stay on top of it.
- While `pmr171_txcal.ok` is 0 the range isn't read: pass 0xFF, as `pmr171_tuner_glue.c` does, so no watts are shown (finding 3).
- Not changed here: narrow FM on 10 m gives about 14.5 W whatever is asked (4), and 10 m varies across the band, +1.1 dB at 28.0 MHz and -1.6 dB at 28.5 (7).
- It may be called from the main loop only: if the drive is set anywhere else, keep the last position in RAM.

## Next
A second look at these fixes. Build, not queued: `fw watts-table test_wattstab test_pwrtab`.
