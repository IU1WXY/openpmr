# vu-open: what opening transmit on 2 m and 70 cm takes, written while it is off

28 Dec 2026, branch `vu-open`, from `vu-last-mends`. No radio, no probe, no firmware build. As it ships `PMR171_VU_OPEN` is 0 and no V/UHF key-up goes through. The words that change on the day are in [vu-open-words.md](vu-open-words.md).

## 1. The one switch
`PMR171_VU_OPEN` in `firmware/meters/vu_open.h`. The six switches of before follow it, and the build stops, with the name, while a number a step waits on still holds what it holds today.

| Step | What keys | What it sets |
|---|---|---|
| 0 | nothing | as it ships |
| 1 | FM on 2 m: narrow, wide, the computer's sound | 2 m's bit of `PMR171_VU_CONFIRM`, `TXC_VU_2M_READY`, 2 m out of the stray-signal refusal |
| 2 | and narrow FM from the microphone on 70 cm, from `VU70_HZ_CHIP` up | 70 cm's bit |
| 3 | and the rest on both: all of 70 cm by the IF path, CW, SSB, AM, data | `TXC_VU_70_IF_READY`, `TXSW_VU_2M_OPEN`, `TXSW_VU_70_OPEN` |

- **The higher limits (2 m 15 W, 70 cm 8 W) are not a step, and not numbers alone.** `TXC_VU_CAP_W` and `vu_watt_cap_w` are one figure for both bands, so each band needs its own first. That is a job of its own, after the SWR trip has been seen to act on both bands (question 196).
- **The SWR sweep on 2 m and 70 cm** keeps its own switch, `TXSW_VU_SWEEP_OPEN`. It keys with the SWR trip at 10, so it comes after the trip is proven too.

## 2. The numbers the build waits for
All in `firmware/meters/vu_bench.h`. The bench reads, a job works the number out, and the transmit review checks it before the switch moves. Rows are the bench sheet's (`vu-bench-rows.md`, branch `vu-bench-10`).

| Number, line, today | Unit | Row | Wrong high | Wrong low |
|---|---|---|---|---|
| Step 1 | | | | |
| `VU2M_REV_LINE`, 42, 0 | reflected counts a watt | 14: a known 3:1 on 2 m | SWR reads low: **the trip comes late or never** | SWR reads high: good antennas trip |
| `VU2M_LEAST_W`, 34, 2.0 | W | 14, worked out: SWR 2 must give over 66 counts reflected | more power than asked for at low settings; 79 ("too little power here") where the drive is short | **SWR 2 doesn't show at the least power** |
| Step 2 | | | | |
| `VU70_CHIP_REV_LINE`, 71, 0 | reflected counts a watt | 13: a known 3:1 at 446.000 | as 2 m's | as 2 m's |
| `VU70_CHIP_LEAST_W`, 74, 3.0 | W | 13, worked out | as 2 m's; over 3.2 a level up could reach the 6 W stop | as 2 m's |
| `VU70_HZ_CHIP`, 65, 432000000 | Hz | 42: the BK4819's level 0 at 432.010, 433, 435 and 440 MHz, at 12.0 and 13.8 V | a stretch stays shut in step 2 that needn't | its lowest level is over 5 W there: key-ups end at the 6 W stop |
| `VU70_HOLD`, 77, 0 | 0 or 1 | 42 | 1 for nothing: 2.7 to 3 W stands, and SWR 2 shows from about 2.1 | 0 where level 0 reads just under 3 W: level 1 follows, up to 5.4 W |
| Step 3 | | | | |
| `VU70_REV_LINE`, 114, 0 | reflected counts a watt | 39: as 13, by the IF path | as 2 m's | as 2 m's |
| `VU70_LEAST_W`, 107, 3.0 | W | 39, worked out | 449.990 gives 2.64 W at the last factor read: every key-up there ends with 79 | as 2 m's |
| `VU70_LOW_READ`, 82, 0 | 1 once read | 36: the curves' low points | they read more than worked out: the start is too strong | they read less: a slower climb |
| `VU70_MID_READ`, 85, 0 | 1 once read | 37: the drive from 433 to 445.9 MHz | more watts than 430.010's curve says: over the aim until the meter turns it down | less: 79 between the two |
| `VU70_SUPPLY_READ`, 88, 0 | 1 once read | 40: the watts at 13.8 V | over 1.23 times: the first moment can pass 5 W | none |
| `VU70_SETTLE`, 117, 250 | ms | 41: forward's first 250 ms against its last | a slower climb | power turned down on a high reading, and SWR read low that long |
| `VU2M_TONES_READ`, 91, 0 | 1 once read | two tones on 2 m, 1 and 3 W | sideband opens unseen: not known if it is clean | - |
| `VU70_TONES_READ`, 94, 0 | 1 once read | G: two tones on 70 cm | the same | - |

- The five that are 0 or 1 "once read" change no number by themselves. When rows 36, 37 or 40 differ from the curves, `VU70_DRIVE_A` and `VU70_DRIVE_B` and their start and last factors change first.
- **A number the bench confirms as it stands** leaves the list in `vu_open.h`, with its row and date beside it in `vu_bench.h`. The build can't tell a confirmed number from an untouched one any other way.
- If reflected gives half of forward's counts a watt, every least doubles (4 and 6 W). That doesn't fit under the 6 W stop, and the least and the limits have to be thought through again.

## 3. What the build doesn't wait for
| What | Where | Row | What it decides |
|---|---|---|---|
| 2 m FM by the BK4819 itself | `vu_chip_w` (`txcarrier.c:317`, 0 W) and a row of its own in `vu_bands` | 30, 31 | a cleaner 2 m FM. At 9 to 11 W it needs the higher limits first (question 195) |
| Channel 1 lower on 2 m's IF path | no constant yet | 32 | the oscillator's stray line in sideband |
| The oscillator below the dial | no constant yet: a sign in the plan | 33 (D), 34 (E) | 70 cm sideband's image |
| CLK2 weaker | no constant yet | 35 (F) | 2 m's line at 99.9 MHz |
| 70 cm's lines against the stock's | none | A, B, C | the bar step 3 is judged by |
| 70 cm's top end | `VU70_DRIVE_C`, `VU70_LAST_C` | 38 | the least at 449.990 (section 2) |
| Each band's most power | `vu_tops`, `TXC_VU_TOP_W` 5, `TXC_VUF_AIM_W` 3.5, `TXC_VUF_TOP_W` 4.2, `TXC_VU_CAP_W` 6, `vu_watt_cap_w` 6, and curves past 5 W | the stock's and ours at 12.0 to 15.0 V | too high: over what the PA or a supply can give; too low: less than the stock |

## 4. The order on the day
1. The step's numbers go into `vu_bench.h` with their rows. `make run-vuopen` in `firmware`: the made-up numbers still pass, and `test_vu_waits` lists what is left.
2. `PMR171_VU_OPEN` up one step. The tests that say "refused as it ships" then fail and are changed to the new step; no other may.
3. The words (vu-open-words.md), the transmit review, the firmware build and its merge check.
4. The rows of section 5, on the bench's radio first. The next step only after they pass.

## 5. What a radio must show
**On the bench, into the load, a yes to each key-up:**

| Row | Do | Pass |
|---|---|---|
| O1 | Before any RF: a PTT in each sound the step leaves shut, on both bands, and FM at 430.010 in step 2 | each refused with its own words, no RF |
| O2 | FM at the band's two ends and middle, the least and the most watts, 3 s | within 10 % of the watts on the screen, never 6 W, no trip |
| O3 | The 3:1 with the SWR trip at 2, at the least watts, then at the most | each trips within 1 s, and the PA is off. **Fails: back to step 0** |
| O4 | Watt protection at 2 W, then a key-up that needs more | refused, "watt limit 2W, needs 3W" on 70 cm |
| O5 | The TX timer at 40 s, 70 cm, the PA's temperature written down | ends at 40 s |
| O6 | Keyed in FM, the dial across 432 MHz (step 2) and from 2 m to 70 cm | the key-up ends, "FM path changes here" |
| O7 | 13.8 V: O2 at 430.010 or `VU70_HZ_CHIP`, and 147.990 | under 6 W |
| O8 | Step 3: each new mode once, 3 s, with the wide sweep | no line stronger than the stock's worst on that band |

**Then on a second radio, on an antenna that reads under 2:** O1, O2 at the least watts, and one contact or a second receiver that hears clean FM on each band. How far two radios differ is not known, and this is the first row that shows it.
