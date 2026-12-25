# watts-table: the built-in power table (25 Dec 2026)

Job 1 of setting power in watts, now with 60 m and the low steps as measured (commit 7c06280d1). Nothing uses it yet but its test, so nothing changes on the air. No radio was used.

## What is there
- `tools/watts/readings.txt`: the published readings (Aram's CW steps in #411, comments 8048458735 and 8051079556, with the drive of each; the FM steps in `power-steps-16dec.md`). `tools/watts/gen_table.py` makes `firmware/wattstab/wattstab_data.h` from it; its header says how each row is worked out.
- `firmware/wattstab/`: `wattstab_drive` (watts to a position), `wattstab_watts` (a position to watts), by model, board variant, power range, band index, supply volts and mode. A position is a CW step with a decimal, at most 25.
- 13 figures a band, 0.1 to 20 W, and the band's top. Range 1 has a row for 12.0 V and one for 13.8 V, read off between; range 0 has one. Only the PMR-171, board variant 2, 160 to 10 m has a table; the rest answer "none".
- Watts are the peak in SSB and AM, the carrier in the others. Levels by `tx-power-b.md`: CW 1, FM 0.875, SSB, digital and tune 1.037, AM 0.976.
- The power range is a setting (store id 12: 5 W is 1, 20 W is 0), not a kind of radio. The two ranges here come from two radios, each read on one range only. Whether the range or the radio makes the difference isn't known: one radio read at one step on 160 m on each range settles it.

## 60 m
- **Which slot 5.3320 MHz is in.** On the ALL band plan, the 80 m slot (`EEPROMCAL_BI_80M`, 3.5 to 5.3515 MHz), so `drive_caps` puts 0.7262 on it. On the three ITU plans it is the first frequency of the 60 m slot (5.332 to 5.405 MHz), which has no cap. Aram's drive says the 80 m slot: 0.180 at step 25 is a drive row of 45 with the cap (0.1797); without a cap no whole number gives it (32 is 0.176, 33 is 0.1815).
- **Its row.** Each reading sits at the position that gives its measured drive in the 60 m slot: 80 m's step for that drive, times 0.7262. At 12.0 V: 1 W at 7.3, 5 W at 10.7, 10 W at 13.7, top 14.5 W at 18.1. The top stays at the most drive measured. Past it nothing is known, so on range 1 a figure over 14.5 W (17.3 W at 13.8 V) answers "max".
- **In the 80 m slot** no figure takes more than the 60 m readings allow either. This costs 80 m up to 0.4 dB (0.75 dB at 0.1 W). One figure gives the same drive in both slots within 0.4 dB. Exception: between 14.37 W (80 m's top) and 60 m's 14.53 W, 60 m can give 0.05 dB over.
- **Not known: the 60 m slot's own drive row on Aram's radio.** The table takes it as equal to the 80 m slot's; the stock's default is one value, 50, for both. If it is higher, the 60 m slot gives more than asked. What settles it: the TX record's drive at one key-up in the 60 m slot (5.3585 MHz, step 10): 0.099 means equal.
- 13.8 V was not measured on 60 m: 80 m's gain from 12.0 to 13.8 V at the same step is used. Range 0 has no 60 m reading here: the lower drive of its 80 m and 40 m, as before.

## The low steps and "never more than asked"
- Every range 1 reading from 0.1 W up (118, both supplies): asked for its watts, the table never takes more than the step it was read at. Rounding to the nearest 0.1 step, as before, could give up to 0.25 dB more. Now they round down, and are lowered where the straight line between two figures would pass over a reading.
- What that costs, by the readings: at most 0.57 dB less than asked at any figure (20 m, 0.2 W), but for 80 m at 0.1 W.
- Range 0's readings have one digit under 10 W and whole watts over it, so half a digit is let by there. It never takes more drive than range 1 at 12.0 V (tested to 11 W).
- 160 m, step 8: 1.107 W read, 1.14 W by the table.
- The 73 key-ups of 20 Dec from 1 W up: -0.71 to +0.68 dB, rms 0.24 (the old table, by the same sum: -0.71 to +0.56, 0.21). The five under 1 W: +0.31 to +1.14 dB, so less came out than the table says.
- A 13th figure, 17 W, was added so the lines near the tops fit. It takes no flash: it uses a spare byte.

## How far off the old table was
Its watts less the new reading, in dB. Minus means more came out than it said. Steps under 0.1 W are left out.
- 160 m: step 4 -0.09, 6 +0.03, 8 +0.25, 9 +0.20.
- 80 m: step 6 +0.31, 8 +0.17, 9 +0.23.
- 60 m in its own slot: steps 7 to 10 +0.05 to +0.38, 13 to 16 -0.02 to +0.11, 20 and 25 -0.22 and -0.20. In the 80 m slot: -0.21 to +0.41.
- 40 m: step 8 +0.07, 9 -0.33.
- 30 m: step 8 -0.72, 9 -0.77.
- 20 m: step 8 -0.88, 9 -1.04.
- 17 m: step 8 +0.24, 9 -0.21.
- 15 m: step 8 -0.38, 9 -0.42.
- 12 m: step 8 -0.19, 9 -0.71.
- 10 m: step 8 -0.28, 9 -0.65.
So reading off across a gap of three steps (7 to 10) was good to about 1 dB. From 30 m up it mostly said too little.

## Tests (`firmware/test/test_wattstab.c`, on commit 7c06280d1)
- All pass, and a rebuild from the readings is the committed file. The radio's compiler, syntax only: 0 errors (1 file). No firmware build and no full suite were run. The table is 480 bytes, as before.
- Undone one at a time in a copy, each made the test fail: the cap on 60 m, 80 m held to 60 m, 13.8 V on 60 m, the lines held at the readings, rounding down, range 0 held to range 1, range 0's 60 m from 80 m too. Without the half digit the generator itself stops.
- By the drive or by the step gives the same 60 m row today, as the two bands' drives are equal, so no test on these readings can tell them apart. With one 60 m drive altered in the copy the row followed it, and the test failed.
- Changed because the readings replaced what they tested: the 60 m test (it wanted the lower of 80 and 40 m on range 1), 60 m's tops, and the 10 and 17 m points at 0.1 W.

## For job 2 (`watts-power`)
- The 80 m positions have the 0.7262 cap in them: the drive must go on applying it, once. The 60 m slot has none.
- The table holds no limits: 13.8 V tops and range 0's reach over 21 W, so the hold and the protections stay on top of it.
- While `pmr171_txcal.ok` is 0 the range isn't read: pass 0xFF, so no watts are shown. Call it from the main loop only. Narrow FM on 10 m gives about 14.5 W whatever is asked, and 10 m varies across the band (+1.1 dB at 28.0 MHz, -1.6 dB at 28.5).
- Next: a review of 7c06280d1. Build, not queued: `fw watts-table test_wattstab test_pwrtab`.
