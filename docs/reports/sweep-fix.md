# sweep-fix: the SWR sweep as the stock's

29 Dec 2026, branch `sweep-fix` from ebec911f7. Host tests only: no radio, nothing keyed. An independent transmit review comes before the merge.

## 1. The cause: proved in the code, likely in the chip

- **Ours, before (high).** A keyed move (`txc_retune`) wrote the Si5351 and the BK4819's 0x38 and 0x39, nothing else.
- **The stock (high; its V3.7.2 image read again today).** Its frequency write 0x0805f580 ends in a call to its transmit-on 0x0805f4ec, on every path: 0x37 0x1D0F, 0x52 0x028F, 0x30 0, 0x40, 0x43, 150 ms, 0x30 0xC0FA. Its dial update (0x08051174) passes the TX state to the frequency set (0x08046fd4), which returns early only when the frequency is the same. So the stock goes off the air for about 150 ms at a keyed move of the dial. That its sweep's points take the same way is not read here: another job reads the stock's sweep.
- **The chip.** Public BK4819 drivers name 0x30's bit 15 the VCO calibration's enable (`bk4819-regs.h` in egzumer/uv-k5-firmware-custom). Its spectrum page writes 0x38/0x39 and then 0x30 to 0 and back at each step (`app/spectrum.c`, `SetF`). DualTachyon/uv-k5-firmware does the same at a key-up (`BK4819_TxOn_Beep`).
- **Why that gives a flat curve.** On HF the Si5351 stays at the TX IF, so only the BK4819 moves the carrier. If it keeps its old frequency, every point measures the first one. The counts of 29 Dec fit: no change over a band beyond noise and a slow drift.
- **Not proved:** that this chip really stays put without the 0x30 cycle. A radio settles it (section 7).

## 2. The move

- `txc_retune`: 0x30 0 first, the Si5351, 0x38/0x39, then the stock's transmit-on. The stock switches off after the words; ours before them, so nothing goes out between two frequencies. 0x36 isn't written: the stock skips it unchanged.
- The glue takes the I/Q drive to 0, waits 2 ms for the sound under way, runs the list, waits 10 ms after 0x30's last write, then gives the same drive back. The 10 ms is what a public driver waits before its PA; the chip's lock time is not known.
- Every keyed move gets it, as the stock's do: the knob, a program and the app too. The time off the air is one constant, `TXC_MOVE_OFF_MS` (150 ms, the stock's; FM by the chip `TXC_MOVE_OFF_FM_MS`, 200). The public drivers wait nothing between 0x30's 0 and its TX value, so less may do: not known until a radio run. About 162 ms off the air a move, about 212 ms in FM made by the chip.
- A write that finds the bus busy is tried up to 50 times, 1 ms apart. One that never goes out leaves the drive at 0, and the caller unkeys as before. Before, one busy try ended the transmission.

## 3. Protections: what is looser, and what isn't

- **Looser: the set power no longer holds the sweep.** It goes to its own step, about 5 W, with 1 W or step 1 set, and with Low power on. The brief asks for it; the stock and our own tune do the same.
- **Looser: with Watt protection under the tune's watts** the sweep used to stay at step 1. Now it takes the highest step whose watts, by the built-in table and the user's own, are at or under the protection.
- **Looser: the no-power guard** doesn't count reads in the 10 ms after a move's drive is back. The SWR and watt trips count every read.
- **More power than before on 30, 15, 12 and 10 m:** up to about 5 W, from step 1.
- **The gap:** the main loop stands still for it, as at a key-up, so no protection acts in those 162 ms, and no power goes out in them. The TX timer counts the gap as keyed.
- Unchanged: TX lock, the TX range, split, the trip at 10, PA heat and the duty cap (they still hold the step), supply, the 10 and 6 m stray-signal row, and any key or PTT ending it. The trip needs 25 results in a row or its weighted time; with fewer results a second the count takes longer, so the time acts first.

## 4. The sweep

- **Not settled:** the points, the time at each and the power wait for the stock's sweep to be read (the coordinator, 29 Dec, 18:48 UTC). What follows is what is built.
- 25 points, both edges. More power only at the first point, a step at a time until forward reads 0.25 W, then the power stays.
- **Time:** about 7 s a band, a sum and not a measurement: 87 ms a point in the runs of 29 Dec, plus 162 ms, times 25, plus about 0.8 s of climb.
- **Power:** the tune's step where one is measured (4.0 to 5.3 W by the table). Elsewhere the highest step the watts table gives 5.0 W or less for, passing over a step inside a stray-signal range. On power range 1 that puts 10 m at step 10, under its range from 29.0 MHz.
- On power range 0 the table's 30, 15, 12 and 10 m rows are worked out from range 1, not measured: a few tenths of a dB to about 1 dB more may come out there. The climb stops at the first step that reads 0.25 W.

## 5. The least honest forward

The reflected detector never rests at 0, and that rest makes a good load look worse the lower forward is. What counts is the rest's share of forward, not a fixed number of watts.

| Forward over the rest | A good load reads at most |
|---|---|
| 7 times or more | 1.58 (engine test, 5886 runs), 1.64 with each count's rounding |
| 0.15 W with a rest near 0.05 W | up to 3.0 |

So the least is now 7 times the reflected reading in receive, held between 0.15 and 0.25 W. It is never stricter than before. At that least a true 3 still reads clearly over a true 2, and a true 1.5 can't be told from 1.0, as at 0.25 W. The counts of 29 Dec on 160, 80 and 40 m are over it.

## 6. The guard against this fault

"SWR doesn't change: curve not trusted" and no curve, when all hold: a finished sweep of a band at least 2 % wide, every point read with forward 7 times the rest or more, no point under 1.80, and the means of the five parts of the band within 6 %. A good load reads 1.64 at most, so it can't set it off: tested over 5886 rests and powers. A resistive 100 ohm load, or an antenna behind a very lossy line, can. 60, 30, 17 and 12 m are too narrow to judge.

## 7. What the radio run must show

1. 40 m, then 80 m, power at step 1: one press of MENU. Forward and reflected counts change from point to point well beyond 7 counts, and the dip is where the antenna has it.
2. The same sweep twice gives the same curve.
3. The cause itself, with no second receiver: sweep, then unkey and key TUNE at the first, a middle and the last frequency. Each point's SWR matches its own key-up. On the old image all points match the first key-up.
4. Time a band, the longest main-loop pass, watts on an outside meter, no trip, the user's power back after.
5. Turn the knob while TUNE is on: short gaps, no trip.
6. 30 and 15 m read an SWR at about 5 W or less.

## 8. The app

Its SWR sweep page draws a CSV file or stand-in data, not a radio's sweep: the protocol has no sweep message. Not small, so a brief: `docs/briefs/sweep-app.md`.

## 9. Tests

On a8aa397e5: 28 test binaries built from the changed files, 0 failed (`test_swrsweep` 12873 checks, `test_tuner_glue` 12827, `test_pwrcap_glue` 1255164, `test_pwrfloor_glue` 1844828, `test_tuneoff` 1241, `test_txcarrier`, `test_txc_glue`, `test_meters_glue` ok). ARM syntax check: 0 errors, normal and receive-only (receive-only on the sources before the constant).

19 broken copies of the new guards: all caught. Two were not at first: one didn't build, one showed a missing check (a high SWR that does change), added in a8aa397e5.

Not run: the full suite, a firmware build, the development image, the panel simulator. Its VSWR scenes will change: 25 points, and the sweep's step no longer follows the set power.

Tests whose expectation changed because the behaviour did: the retune's list and "no wait on HF" (carrier), the sweep held to the set power (tuner, power floor, power cap, tune-off), more power at a later point (engine).

## Next

1. The stock's sweep, read by another job (`stock-sweep-early.md`), was not there when this one ended. Then settle: the gap (`TXC_MOVE_OFF_MS`, `TXC_ON_MS` in `firmware/txcarrier/txcarrier.h`), the points (`SWS_POINTS_DEFAULT` in `firmware/swrsweep/swrsweep.h`), the power (`SWEEP_DW` in `sweep_step`, `pmr171_tuner_glue.c`), and the words "7 seconds", "0.2 seconds" and "as on the stock firmware" in the manual and the changelog.
2. By the same sum, 25 points take about 3.3 s with no gap but the 12 ms of drive waits, and about 4.5 s with a gap of 50 ms. What the chip needs is not known. On a radio: sweep the same band at 150, 50, 20 and 0 ms, and take the shortest gap whose curve matches the one at 150 ms and single key-ups.
3. The panel simulator's scenes, the firmware build, the transmit review, the radio run of section 7.
