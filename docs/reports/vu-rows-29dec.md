# Rows 45 and 46, the stock's watts by voltage, and 70 cm FM made ready but for row 13
29 Dec 2026, branch `vu-70fm-open` from `master` at bfdb8ee96. No radio, nothing keyed by this job, no firmware build. The rows and the stock visit were run by @aramder's side on 28 Dec on one PMR-171, variant 2, into about 40 dB and an analyzer; dBm at the radio's port. "Worked out" is arithmetic. `PMR171_VU_OPEN` stays 0: neither band transmits.

## 1. The rows
| Row | Read, 12.0 V | Bar | Result |
|---|---|---|---|
| 45, 449.990, level 1 | 2.921 W, 2nd harmonic -19.6 dBm, 3rd -21.8 | strays no stronger than the stock's -11.0, at the level the radio settles on | **passed.** A key-up settles here with a least of 1.5 to 2.92 W |
| 45, level 2 | 5.021 W, -15.9 | the same, for a least over 2.92 W | passed |
| 45, level 3 | 6.528 W, -13.0; the strongest other line -17.8 | not used: over the 6 W stop | under the stock's too |
| 46, 442.000, level 1 | 4.695 W, -15.9 | 4.87 W or less | **passed by 0.16 dB: `VU70_HOLD` 0** |

- **How sure row 46 is:** one key-up. The radio's own meter agrees (202 counts, 4.73 W by its line), and the same level read on two days differed by 0.1 dB at most (446.000 and 449.990, levels 0 and 1). A second radio isn't covered. It matters little: a key-up reaches level 1 at 442.000 only with a least over about 3.0 W (level 0 there, worked out), and row 13 should give 2.3. **A repeat isn't needed.**
- **Level 1 is 2.0 times level 0 at 449.990,** where the drive rule's comment has 1.81 at most (`TXC_VU_UP`, 1.85). Worked out from 435 to 450 MHz, on this radio and on one with 1.23 times the watts, and for a least up to 3.2 W: never over 5.9 W. For the transmit review.
- **435.000 on a high supply:** 5.36 W was read at 13.8 V. If ours rises to 14.8 V as the stock does, that is 5.9 to 6.05 W: at 14.8 V a key-up at the very edge could end at the 6 W stop. O7 at 14.8 V too settles it.

## 2. The stock's watts by voltage (narrow FM, 72 key-ups, 1 s in)
| MHz | 12.0 V | 13.8 V | 14.4 V | 14.8 V |
|---|---|---|---|---|
| 144.100 to 147.900 | 11.1 to 11.2 | 14.9 to 15.0 | 16.2 to 16.4 | 17.3 to 17.4 |
| 430.100 | 6.6 to 6.7 | 8.4 | 9.1 | 9.5 |
| 446.000 | 6.7 | 8.2 | 8.8 | 8.9 to 9.1 |
| 449.900 | 6.5 | 7.9 | 8.2 to 8.3 | 8.6 |

- **The tops agreed for later** (2 m 15 W, 70 cm 8 W, once the SWR trip is proven): the stock at 13.8 V, within half a watt. Above that the stock goes on, to 2.4 W more on 2 m and 1.5 W on 70 cm at 14.8 V.
- **Under today's 6 W limit** 70 cm FM gives 2.7 to 4.8 W at full power at 12.0 V (worked out between the readings), where the stock gives 6.5 to 6.7: 1.4 to 4 dB less.
- **Question 210's bar** (our strongest stray no stronger than the stock's strongest, same band and mode), 70 cm FM: ours -15.4 dBm (435.000, 4.76 W), the stock's -11.0 at 12.0 V and -10.0 at 14.8 V (446.000). **Met by 4 dB.** On 2 m the stock's FM gives -5.0 at 12.0 V and -1.9 at 14.8 V. The code keeps 70 cm's -11.0, the stricter.
- **The stock in sideband on 446.000 is still not settled:** its dial came and went between -15 and +38 dBm, and nobody checked that the tone reached the modulator. The line at 99.9 MHz was -1.6 at most, against +18.1 before. `VU70_SB_STOCK_DBM` stays unread, and 70 cm sideband shut.

## 3. What is in the code now
- **`5ab968720` and `d8d333f98`, numbers:** the edge at 435 MHz with 4.763 W read there; `VU70_HOLD` 0, confirmed; strays -15.4 (435.000), -20.1 (440.000), -19.6 (449.990). The watts table has 435.000, 440.000 and 449.990's level 1.
- **Left out of that table, against the brief:** 442.000's level 1 and 449.990's levels 2 and 3. No key-up settles there with the least row 13 should give, and the screen would have offered 5.0 W at 449.990 where 2.9 goes out. `test_txcarrier` now holds the table to what the drive rule settles at.
- **The switch refuses bit 1 for row 13 alone.** `test_vu_waits` holds the exact list: `VU70_CHIP_REV_LINE`, `VU70_CHIP_LEAST_W`, and 449.990's stray signal as long as the least stands at 3.0. With a made-up row 13 (24, 30 or 40 counts a watt) and every other number the file's own, bit 1 builds and its key-ups pass on the watts read.
- **`3095986a7`, the tests that hold the shipped image's answers** have bit 1's beside them. `test_txrefuse` needed none: its words are the same at bit 1. The words with 435 MHz are in [vu-70fm-words.md](vu-70fm-words.md).

**At 0 it is master's but for numbers nothing reads.** ARM compiler, make's own flags without link-time optimisation, the five firmware objects that take in a changed header: `meters`, `txswitch`, `txrefuse` and `txpolicy` have the same code and data. `txcarrier` differs in its two tables and in the three functions that walk the watts table, which is three rows longer. With the switch at 0 a key-up is refused, and the watts on the screens answered, before that table is asked (`Pmr171TxSwitch_VuLeastW` is 0). From 432 to 435 MHz the path told for narrow FM is now the IF one, as it was under 432: by reading its callers, they ask it for 10 m, for HF's watts table, or while keyed. The cores give the same answer to 774,009 questions (100 to 530 MHz every 5 kHz, nine sounds).

## 4. Row 13, and the last hour
**It must read,** on 446.000, own FM, into the known bad load: both counts and the watts at levels 0 and 1, and the SWR a VNA shows at the radio's end. Into the good load reflected stays near 60. At 3:1, with detectors alike: 76, then 90; at 2:1: 67, then 73.
1. `VU70_CHIP_REV_LINE` = (reflected count less 60) / (watts out x ((SWR - 1) / (SWR + 1))²), from the stronger key-up. The build takes 21 to 40.5.
2. `VU70_CHIP_LEAST_W` = 63 / that number, and a tenth more: 30 gives 2.31 W. Under 23.7 counts it passes 2.92 W, and the build stops until `VU70_FM_449_DBM` is -15.9 and its watts 5.02.
3. `PMR171_VU_OPEN` 1. `rm -f build/test_*` first: some test programs aren't rebuilt when only the switch's header changes. Then `make run-vuopen run-vu70 run-vu2m` and the six tests of section 3.
4. The words, the transmit review, `fw vu-70fm-open test_txcarrier test_vu_open_own test_vu_ways_own test_unknown_board`, the merge check. Unmerged until O1 to O3 pass on its own image.

**Asked for in the same sitting, one short key-up each:** level 0 at 442.000, so a watt limit there is judged on a reading; 435.000, level 0, at 14.8 V.

## 5. Results
All on `d8d333f98`; the commits after it are docs.
- **The branch, switch at 0:** `make run-vuopen run-vu70 run-vu2m`, and `test_keyup_ops`, `test_meters`, `test_txrefuse`, `test_txswitch`, `test_unknown_board`, `test_txpolicy`, `test_spur`, `test_meters_glue`, `test_txcarrier`, `test_txc_glue`: all passed. `test_vu_waits`: 16 numbers and 17 stray signals each stop their step.
- **A scratch copy with the switch at 1 and a made-up row 13 typed in** (30 counts a watt, 2.31 W): the same three `make` targets, the six tests, `test_txp_glue`, `test_linktxoff_glue`, `test_tuneoff`: all passed. In `test_unknown_board` FM from 435 MHz up keys (2,392 presses) and goes back to receive with every line dead, and all else is refused (24,908).
- **Broken copies:** 9 of 9 caught.
- **Tests changed because the numbers did:** `test_txc_glue` asked about 440 MHz as a place nobody had read; it asks at 438 now, and 435 and 440 have answers of their own. `test_vu_open`'s made-up radio follows the readings, and may settle over 5.1 W only at the BK4819's lowest level, never at 6 W.
- **Not run:** the full host suite, the panel simulator, a firmware build. **Not known:** row 13; ours at 14.8 V; level 0 at 442.000; how far a second radio is from this one.
