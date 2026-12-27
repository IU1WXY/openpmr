# vu-2m-next: 2 m by the IF path, the parts that wait on no bench row

27 Dec 2026, branch `vu-2m-next`. No radio was used and no firmware was built. Nothing keys on 2 m or 70 cm: `PMR171_VU_CONFIRM` is 0, `TXC_VU_2M_READY` is 0 and the stray refusal (76) is on. This branch changes none of the three. DAC values are not in here.

## 1 and 5. The meter as a table, and all of 2 m's numbers in one file
- `firmware/meters/vu_bench.h` holds one block per oscillator level (the gain bits of the BK4819's `0x36`): the drive curve, the start, the last factor read, the band's two ends, the least watts, the meter's points and the word for `0x36`. `VU2M_GAIN` picks the block. A level nobody has read stops the build. A lower level also needs its word let through by `bk4819_tx_value_is_stock`, which refuses it today.
- The meter's points: 81, 134, 241 and 348 counts (27 Dec), then 599, 618 and 646 (25 Dec), straight lines between. The watts shown and the drive rule's aim use them. True watts against shown, before: 0.32 as 0.41, 1.16 as 1.45, 2.93 as 3.55, 4.94 as 5.65. Now each reads as itself.
- **The 6 W stop does not use the table, on purpose.** It takes the larger of the table and the old straight line, so it comes at the count it always came at (366):

| the 6 W stop, true watts | this radio | a radio whose meter reads 1.5 dB low |
|---|---|---|
| before, and now | 5.34 | 7.54 |
| on the table alone | 6.01 | 8.48 |

  So for a radio that reads 1.5 dB low the stop was never at 6 W, and no code puts it there without stopping a good radio at 3.8 W. What holds that radio under 6 W is the aim (item 2). The same line decides from what power an SWR is worked out.

## 2. The top follows the frequency
- The brief asked for 4.5 W at 146.52. I built it, ran the review's model, and took it back: a radio 2 dB stronger whose meter reads 1.5 dB low went from 0.5 s over 6 W to 8.6 s.
- What is in: the top gives 4.2 W by the curve at each frequency (3.9 W at 144.01, where the last factor read is the bound), and nothing aims over 3.8 W. A meter that reads 1.5 dB low then settles at a true 5.9 W at most.
- Settled true watts, power step 25, this radio with a true meter:

| MHz | 144.01 | 146.52 | 147.99 |
|---|---|---|---|
| before | 2.80 | 3.23 | 3.32 |
| now | 3.65 | 3.64 | 3.63 |

- The same FM key-ups on both rules (step 25, 10 s, the worst of six frequencies): most true watts, and in brackets the seconds over 6 W:

| meter | PA 0 dB | +1 | +2 | +3 | +3 at 148 only |
|---|---|---|---|---|---|
| true, before | 3.3 | 3.5 | 3.5 | 4.2 | 4.2 |
| true, now | 3.8 | 3.8 | 3.8 | 3.8 | 3.8 |
| dead, both | 2.3 | 3.0 | 3.7 | 4.7 | 4.7 |
| half, before | 4.2 | 5.3 | 6.7 (9.1) | 6.6 (9.4) | 6.6 (9.4) |
| half, now | 4.2 | 5.3 | 6.7 (8.8) | 7.5 (9.4) | 7.2 (9.4) |
| 1.5 dB low, before | 4.2 | 4.8 | 4.9 | 4.9 | 4.9 |
| 1.5 dB low, now | 4.2 | 5.3 | 5.4 | 5.4 | 5.4 |

- No cell of this table is over 6 W for longer. In the review's random key-ups (1,000 a cell) the longest times differ by up to 1 s either way, and a meter 1.5 dB low on a radio 3 dB stronger peaks at 8.1 W for 0.7 s, where it was 7.1 W for 0.6 s. A meter that reads half reaches 7.5 W where it was 6.6. At one frequency it can be worse than that: under 147 MHz the old top held such a radio lower, 5.7 W at 146.52 at +2 dB where it is 6.7 now.
- If forward does read high for 250 ms after every step, more key-ups end with 79 than before: 5 % on this radio (1 % before), 15 to 17 % on one 2 to 3 dB stronger (1 to 4 %). Bench row 3 settles whether it does.
- A keyed move lowers the factor to the top at the new frequency before the carrier moves. Before, the top was one figure for the band.
- 5 W, or 4.5, needs to know how far other radios' meters are off: a second radio's counts beside an analyzer.

## 3. SSB, AM, CW and data: the design
1. **The fault.** Under a third of the peak's drive the amplifier gives next to nothing, so quiet speech is lost. `txc_vue` (in since #452, never called) puts the envelope through the inverse of the drive curve.
2. **What a unit's curve is.** The bench's, moved: watts = a x curve(d x factor). The gain `a` drops out of the inverse, so only `d`, where the threshold sits, has to be learned.
3. **Learning it.** Every steady carrier (FM, TUNE) climbs by the meter in steps of 1 dB, and each settled reading is a point on this unit's curve. Points go into 24 cells of 0.25 dB of factor, in RAM alone, each brought to one frequency by the band's slope. The fit picks `a` and `d` together, pulled toward the bench's curve. One reading alone can't tell `a` from `d` and gets some of each. The next key-up starts 1.9 dB lower and climbs, and that settles it. With no reading the bench's curve is used as it is.
4. **The peak.** After a steady carrier within 500 kHz and 10 minutes: that carrier's factor less a tenth, as today. Otherwise the most at which a radio 3 dB stronger stays under 6 W peak, whether it needs 3 dB less drive or gives 3 dB more.
5. **Every mode without a steady carrier** goes through it last, after the limiters, so RTTY, PSK and CW are held to the same peak.
6. AM's own map is made for HF's amplifier. On 2 m it is a straight one, and the curve is undone once.
7. What it can't know: how the phase moves with the level, and the true curve under 0.5 W on another radio.

## 3. What it gives
Two tones, level alone, by `test_txcarrier` (`VUE_SHOW=1`). "Raw" is without the curve undone. Third order in dB under one tone, peak watts in brackets, at 146.52, step 25:

| radio against the bench's | raw | bench's curve, nothing learned | after one FM key-up | after two |
|---|---|---|---|---|
| the same | 10 (2.9) | 101 (2.4) | 106 | 103 (2.9) |
| needs 2 dB less drive | 10 (2.7) | 20 (4.5) | 31 | 98 (2.7) |
| needs 3 dB less drive | 10 (2.7) | 17 (5.9) | 28 | 97 (2.7) |
| needs 2 dB more drive | 8 (1.4) | 20 (0.8) | 43 | 92 (1.4) |
| gives 2, 3 dB more | 9, 8 (2.5) | 101 (3.7, 4.7) | 32, 26 | 93, 87 (2.5) |
| gives 2 dB less | 11 (2.1) | 101 (1.5) | 98 | 98 (2.1) |
| slope 15 % less, more | 12, 9 (3.1, 2.8) | 28, 29 (2.3, 2.4) | 41, 33 | 41, 33 (3.1, 2.8) |

- Figures over about 45 only say the arithmetic is right. A radio whose curve has another shape gets 33 to 41 dB by level. The phase isn't in it, so **whether SSB on 2 m is good enough is not known**: bench row N7.
- B4: a radio 3 dB stronger, SSB with nothing remembered: 4.7 W peak over the whole band in the review's model, where it was 6.6 W for the whole over. The price is about 2 to 2.4 W peak on this radio until FM or TUNE has been sent nearby.
- RTTY and PSK: only the last limit, 1.6 times the step's amplitude, held them. On 2 m nothing passes 1.037 now (`test_vu2m`). Their real peaks are not measured. On HF and 70 cm the call returns at once.

## 4. FM on 2 m with the computer's sound
The code has no refusal of its own for it: 80 and 81 are 70 cm's. With the switches on, FM keys by our own modulator from the microphone, USB sound or the radio's own packet, as one steady carrier, so the power rule is the same. Missing: its deviation and watts on the air (row N6). FT8 on 2 m is sideband, refused with 70 until `TXSW_VU_2M_OPEN` opens it, which waits on N7.

## 6. The review's six guards
#452 has tests for all six (its report, Tests). Nothing added.

## Tests
On `9d2d07d68`: `test_txcarrier`, `test_vu2m`, `test_txc_glue`, `test_meters`, `test_meters_glue`, `test_txprotect`, `test_ambench` (1,402 checks), `test_txpeak` (540), `test_txswitch_2m`: all pass. ARM syntax on `878beaec9`: 168 files, 0 errors; only a test changed since. Not run: the full suite, a firmware build, the screen check, the new lines undone one by one.
Older assertions changed: shown watts and the limit's are no longer one figure (`test_meters`, `test_meters_glue`); 3:1 on 2 m reads 3.0 to 3.2, as reflected is still on the line; the top's and the aim's figures; `test_ambench` counts 9 writes of the factor.

Next: a TX review; the undo-one-line runs; a firmware build; then rows N1 to N9 (local, `ten/vubench-rows-next.md`).
