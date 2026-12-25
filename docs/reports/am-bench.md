# am-bench: AM that a bench would pass (25 Dec 2026)

Branch `am-bench` from `origin/batch-11` 57f44ec8d, with `origin/watts-table` 3a98b453c merged in (a2fde74f3, no conflict): AM reads its table, so that branch has to go in first or with this one. Code and tests: c1061f8d0. Nothing here was on a radio: every figure is worked out from @aramder's published readings (#411, #421) unless it says measured.

## 1. The bias word is right: 0x0290 is 20 m's, in every mode
- No code reads the mode on the way to the DAC: `txsw_drive_cal` takes the band slot, the power range and the radio's own calibration. The unkey, the trip and the start-up only write 0.
- @aramder's own table of 20 Dec (#15, stock firmware, low range) has 0x0290 on 20 m and 0x0540 on 80 m, read under the stock. So AM on 20 m has the stock's value, which is the ceiling, and 0x0540 there would be twice it. Nothing changed.
- Not known: which band the 0x0540 in the #421 comment was read on. A CW key-up at 14.200 MHz should give 0x0290.

## 2. The audio path was not at fault either
- The default compressor level (2) gives 2.5 times gain, then the ALC holds 30000 of 32768. So -3 dBFS gave 96 % modulation at the drive and -15 dBFS 45 %: 6.5 dB apart, as built.
- The PA did the rest. AM's carrier sat at 0.499 of the step's drive, on the steep part of the curve just over the dead zone, so 45 % at the drive came out as 112 % at the antenna.

## 3. The burst at key-up is the last over's sound
- The TX filters were cleared only at a mode or filter change. The Hilbert filter (201 taps, 4.2 ms) kept the end of the last over and sent it at the next key-up. By the real code, an over that ends in a 1 kHz tone, then one with no audio: two peaks at 14.3 W (step 20) or 11.2 W (step 15), near zero twice between, settled after 2.4 ms. The bench saw 11 to 15 W, near zero twice, 2.5 ms.
- Every voice mode shares it: SSB the same filter, FM the voice filter ahead of it. CW, RTTY and PSK don't use them. FM's and AM's carrier also began as a step.
- Not known: whether the bench's first AM key-up after a mode change had it too. If it did, there is a second cause. Bench row 5 settles it.

## 4. The model, and the change
- The model: the envelope as drive, through set A's CW readings for 20 m, straight in logs between them.

| 20 m, 12.0 V | Bench | Model |
|---|---|---|
| Carrier, steps 10 / 15 / 20 | under 0.005 / 0.171 / 2.05 W | 0.004 / 0.169 / 2.21 W |
| Step 20, full tone: depth, PEP, near zero | 132 %, 14.4 W, 41 % | 130 %, 14.2 W, 40 % |
| The same: 2 and 3 kHz | -22.9, -16.7 dBc | -24.7, -17.2 dBc |
| Step 20, -15 dBFS: PEP, near zero | 11.5 W, 29 % | 10.6 W, 27 % |
| Mean, full tone, steps 15 / 20 / 25 | 3.33 / 5.78 / 7.13 W | 3.14 / 5.67 / 7.14 W |

- `firmware/amlin`: the envelope is now what should leave the antenna, and a 65-point map from the watts table turns it into drive. Under the table's 0.1 W the line of its first two figures goes on. The peak is the step's own drive, never over it.
- The audio is held to 90 % by gain, one block (0.67 ms) ahead, on both sides, so it is never cut. The carrier rises over 5 ms.
- `TxProcessor_PrepareRun` clears the Hilbert filter, the voice filter and the TX EQ at every key-up, in every mode.
- The map is made in the main loop wherever the power factor is set, with the supply as it was before the key-up. No protection, cap or step rule changed.
- Judged on the readings, nine bands and the 60 m slot, steps 10 to 25 at 12.0 V (step 10 up): carrier -0.03 to +0.60 dB of a quarter of the step's power, a full tone at most 93 %, lines past 3 kHz at -38 dBc or lower, envelope never under 2.1 % of the peak's volts, peak never over the step's. At 13.8 V, steps 13 to 25: -0.13 to +0.60 dB, 94 %, -43 dBc.

**What the model can't tell**
- These are the readings the table is made from. Another radio differs: a PA 5 % more sensitive in drive gives +1.65 dB of carrier on 20 m, 5 % less gives 98 % modulation. On range 0, against the owner's meter (whole watts), -1.3 to +0.6 dB and up to 98 %.
- Range 0 on 30, 15, 12 and 10 m uses range 1's rows. Phase shift with level, the supply's sag at speech rate and the 49.95 MHz filter's width aren't in the model.
- No table (another board variant or model, and 6 m, 2 m and 70 cm on every board): changed after the review of #427. With no audio the drive is 0.499 of the step's, as up to test.14, and the audio takes it 0.14 either way. On variant 2's readings at 12.0 V: at steps 20 and 25 the carrier is -5.2 to +2.7 dB of a quarter, a full tone 39 to 85 %, nothing cut off; at step 10 the carrier is down to -28 dB and a full tone over-modulates on some bands. Before: the top 30 % of the step's drive, a carrier up to 5.7 dB over a quarter.
- Power in watts still asks AM for a quarter of the figure (`am-level`), so the peak stays far under the watts set.

## 5. What it costs
About 47 instructions a sample in the audio interrupt, by the ARM compiler's listing (-O2): 1,500 a block, against 266,667 cycles at 400 MHz. RAM about 700 bytes. Time on the radio, and the map's in the main loop, not measured.

## Tests
- `test_ambench` (new): 533 checks, 0 failed on c1061f8d0; on 57f44ec8d's code 152 fail. 19 rules undone one at a time, 19 caught.
- 0 failed: test_txpeak (540), fmdev (537), pwrfloor_glue (376), rmsteps_glue, banddrive, txmove, wattstab, digsend. Stand-ins were added to five of them; no check was loosened.
- The ARM compiler, syntax only, over the 165 files changed since 57f44ec8d: c1061f8d0 had one error, a missing include in AM's glue; with it added (d9c7fac6a) that file has none, and test_ambench passes there. The other tests above ran on c1061f8d0. The firmware build is queued, not run.

## 7. For the bench (20 m, 12.0 V, 5 s each)
1. AM, no audio, steps 10 and 20: 0.45 to 0.71 W, and 2.9 to 4.5 W. 3.900 MHz, step 10: 0.21 to 0.32 W.
2. AM, step 20, 1 kHz at -3 dBFS: 1 kHz lines at -6.4 dBc or lower, 3 kHz and past at -30 or lower, PEP at most CW's, no near-zero stretch.
3. The same at -15 dBFS: 1 kHz lines near -13 dBc.
4. AM, step 20: unkey while the tone runs, then key with no audio. First 10 ms: a rise over 5 ms, nothing over the carrier. Then the same in USB: nothing at all.
5. On 57f44ec8d: change mode away and back, then key AM with no audio. Clean means §3 is the whole cause.
6. CW at 14.200 MHz: the DAC word's upper half, expected 0x0290.

Next: a TX review, then these rows.
