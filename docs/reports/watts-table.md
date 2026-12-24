# watts-table: the built-in power table (24 Dec 2026)

Job 1 of setting power in watts. Nothing uses it yet but its test, so nothing changes on the air. No radio was used.

## What is there
- `tools/watts/readings.txt`: the published readings (Aram's CW steps in #411, and the FM steps in `power-steps-16dec.md`). `tools/watts/gen_table.py` makes `firmware/wattstab/wattstab_data.h` from it; its header says how each row is worked out.
- `firmware/wattstab/`: `wattstab_drive` (watts to a position), `wattstab_watts` (a position to watts), by model, board variant, power range, band index, supply volts and mode. A position is a CW step with a decimal, at most 25.
- 12 figures a band, 0.1 to 20 W, and the band's top. Range 1 has a row for 12.0 V and one for 13.8 V, read off between; range 0 has one. Only the PMR-171, board variant 2, 160 to 10 m has a table; the rest answer "none".
- Watts are the peak in SSB and AM, the carrier in the others. Levels by `tx-power-b.md`: CW 1, FM 0.875, SSB, digital and tune 1.037, AM 0.976.

## Results, by the table's own sums
- The 73 key-ups of 20 Dec from 1 W up: -0.56 to +0.71 dB. The five under 1 W: -0.30 to +0.04 dB.
- CW tops in W, range 1 at 12.0 / 13.8 V: 160 m 11.3 / 13.4, 80 m 14.4 / 17.1, 40 m 18.6 / 21.7, 30 m 16.7 / 20.7, 20 m 15.0 / 18.2, 17 m 17.7 / 21.1, 15 m 17.0 / 21.3, 12 m 18.6 / 22.4, 10 m 15.8 / 18.8.
- FM tops are lower, by about 0.2 to 0.8 dB: FM at step 25 is a CW position of 21.9.

## Flash
480 bytes in bank 2 (`.bank2_ro`). Code and small constants in bank 1: 1,250 bytes with -Os, 1,512 with -O2, which the image is built with (compiled alone, before link-time optimization). Today the image should gain nothing, as nothing calls it: a build settles that.

## Tests (`firmware/test/test_wattstab.c`, run on commit 26076d670)
All pass: the 73 key-ups within 1 dB; range 1's own readings within 0.6 dB; range 0's on 160 and 80 m within 0.8 dB; watts always rising with position and back; never over position 25; there and back within 0.1 dB; AM's peak the same drive as SSB's; every other model, variant, range and band none; the supply rules; and a rebuild from the readings is the committed file. 27 rules were undone or figures changed one at a time in a copy: every one was caught. The radio's compiler, syntax only: 184 files, 0 errors. No firmware build and no full suite were run.

## Where this differs from the design page
- The step readings of range 0 are in `power-steps-16dec.md`; the brief names `power-run-16dec.md`, which has step 25 only.
- A row is 16 bytes, so 480 in all, not about 440. Both supply rows have all 12 figures.

## My choices
- Positions are kept to 0.1 step. 0.01 fitted the readings no better.
- Supply not known: the 13.8 V row, which needs less drive near the top. Outside 12.0 to 13.8 V the nearer row holds.
- 0.1 W on 17 and 10 m sits at the first usable reading (0.11 and 0.17 W). Lower readings are under 0.01 W and aren't used.
- Range 0's top is its last rising reading (positions 21 to 23), so a figure over the top never drives past what was measured.

## For job 2 (`watts-power`)
- On the ALL band plan, 60 m under 5.3515 MHz is in the 80 m slot, so it would be read from the 80 m row: 5 W asks 14.8 there and 13.7 by the 60 m row, 10 W asks 19.0 and 16.4. Not measured either way.
- The 80 m positions have the 0.7262 cap in them: the drive must go on applying the cap, once.
- The table holds no limits: 13.8 V tops and range 0's reach over 21 W, so the hold and the protections must stay on top of it.
- It may be called from the main loop only: if the drive is set anywhere else, keep the last position in RAM.

## Next
Review: rebuild the table from #411 by other code. Build: `fw watts-table test_wattstab test_pwrtab`.
