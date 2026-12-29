# sweep-fix: the SWR sweep as the stock's

29 Dec 2026, branch `sweep-fix` (#526) from ebec911f7, master 911b0d812 merged in (docs only, no conflict). Host tests only: no radio, nothing keyed. An independent transmit review comes before the merge.

## 1. The cause, and the wait

- **Ours, before (high).** A keyed move wrote the Si5351 and the BK4819's 0x38 and 0x39, nothing else. The stock never moves without its transmit-on after them (0x30 to 0 and back; `stock-sweep.md` section 1, on its own branch). On HF only the BK4819 moves the carrier, so ours most likely stayed on the first point. **Not proved** on a radio.
- **The wait is 150 microseconds (high; read a second time, by itself).** V3.7.2's transmit-on calls `0x08093c88` with 150 at `0x0805f52a`. That routine counts n times the word at `0x24079198` on SysTick. The word's one writer is `0x08093c68`, called at `0x0802fd40` with 400, and it sets SysTick to the processor clock (its control's bit 2). PLL1 is 16 MHz / 8 x 400 / 2 = 400 MHz, undivided. The millisecond routine `0x08093cc8` is the same one with 1000, n times; the transmit-on doesn't call it. V3.7.7 calls the same kind of routine with 150 (`0x0805f678`) and, in FM by the chip, 200 (`0x0805f6b6`).

## 2. The move (6526c70b8)

- 0x30 to 0, the Si5351, 0x38/0x39, then the stock's transmit-on with 150 µs (`TXC_MOVE_OFF_US`; FM by the chip 200). Every keyed move: knob, program, app, sweep.
- The I/Q drive is 0 around it. **Before: 2 ms**, because sound already made is up to two blocks from the converter (1.33 ms) and `HAL_Delay` counts whole ms. **After: nothing** (it was 10 ms): the stock waits nothing there, and the returned drive reaches the converter 0.7 to 1.3 ms later by itself. The chip's lock time is not known.
- About 3 to 4 ms without drive a move by these figures, plus the bus writes. It was about 162 ms.
- The main loop stands still for it, so no protection acts in it, and no drive goes out. A write that never goes out leaves the drive at 0 and the caller unkeys.

## 3. The whole band, whatever the SWR (370cc3115, 088d0ff63)

- **Aram's reason, answered.** The trip in a sweep over step 1 was our own reviewer's finding and the coordinator's decision (`sweep-power-2`, 24 Dec), not a request in #407; no word on the sweep is in Aram's reviews there. Aram's recorded point (on #160 and #166) is that a higher step with the trip held needs the keyed time looked at, about 26 s then. The answer is the limit below, so it doesn't stand against this.
- **The trip is off during a sweep of one pass** (`swr_scan`), only while the sweep's own carrier is up (`Pmr171SwrSweep_Scan` asks `ts.tune`), so it is back at once however the sweep ends.
- **Two limits of its own.** Power: any level but the sweep's own ends it, checked every pass. Time: 6 s keyed (`SWS_PASS_MS`), then "Took too long: sweep ended".
- **A live sweep keeps the trip** at 10:1 over the lowest step: it has no end of its own.
- Unchanged: heat, supply, the TX timer, TX lock, the TX range, the watt limit, split, any key or PTT, a failed move.
- Over 10 reads ">10" and draws along the top. A point with too little forward but real reflected power is over 10, not unread. Reflected power that reads also stops the climb.
- A flat curve is drawn too; the head says "not trusted" and the bottom line "SWR doesn't change: curve not trusted". No line of advice (the owner, 29 Dec).

### What the PA sees at worst
- **By the code:** into an open or a short, at most the step for about 5 W, for 6 s at most (about 3 s expected), after the climb from step 1.
- **Known:** nearly all of that power comes back, and what the PA draws turns to heat. The PA is an RD06HHF1 driving two RD15HVF1. Their datasheets give 48 W of dissipation each for the RD15HVF1 at a 25 °C case and survival of a 20:1 load at 15 W and 15.2 V (`pa-study.md` section 3). The most a whole radio drew in the key-ups logged at 12.0 V is 2.8 A, 34 W, or about 200 J in 6 s. In the sweeps of 29 Dec (about 5 to 6 s keyed, SWR about 2.6 as shown) the PA read 24 to 25 °C (160 m's record; the others not looked at). By its code the stock sweeps at full drive with its trip skipped, about 4.3 s.
- **Not known:** the current at the 5 W step into an open or a short, the drain voltage then, whether a true open is worse than 20:1, and how far the sensor lags the transistor. Aram's bench supply and a deliberate mismatch at step 1, then up, would settle it.

## 4. Time and points

- 25 points, both edges. One result a point, a whole average of 5 reads all begun after the move and its 10 ms settle: as many reads as the stock's.
- One is enough by the runs of 29 Dec: in all five that could show it, the first result after a power step (counts up by a quarter to a half) was within 3 % of the later mean, and never more than 1 % under it. After a move the drive comes from 0, which those runs don't show.
- **Keyed 2.3 s with no climb, 3.1 s with the longest climb seen (11 steps),** plus the key-up's 0.15 s: under the stock's 4.2 to 4.5 s. From a model at the pace of 29 Dec (84 to 87 ms a point), not timed.

## 5. Power, the least forward, the flat guard

As before (05854022b, ed2222d7d): about 5 W by itself, whatever is set, held by Watt protection and a hot PA. The least honest forward is 7 times the reflected reading at rest, held between 0.15 and 0.25 W; a good load then reads 1.64 at most. The flat guard needs a band 2 % wide, every point over 1.80 and five parts within 6 %. The no-power guard passes over reads in the 10 ms after a move.

## 6. The built-in tuner: not taken out of line

The stock bypasses its tuner before a sweep. **Ours doesn't:** with the tuner on, its match stays in and the sweep reads the antenna through it. No relay moves during a sweep. Not built here for want of calls; the manual says to turn the tuner off. See Next.

## 7. Tests

On 088d0ff63: `test_swrsweep` (12894 checks), `test_tuneoff`, `test_txc_glue`, `test_vu70g`, `test_vu70g2`, `test_txcarrier`: all pass. On 370cc3115: 23 binaries, 21 pass; `test_vu70g` and `test_vu70g2` failed one check each time and pass now (below). `test_tuner_glue`, `test_meters_glue` and `test_txprotect` passed just before 370cc3115 was committed.

Broken copies (13, `mut.py` in the job folder): written but not run: a merge check held the machine. Next, item 2.

ARM syntax check of these heads: not run, for the same reason.

Not run: the full suite, the firmware build, the panel simulator.

Expectation changed because the behaviour did: `test_txc_glue`'s V/UHF move check now expects no drive (it was the lowered drive) before the first write. It had failed in `test_vu70g` and `test_vu70g2` since ed2222d7d, which didn't run them. A long single sweep ends at 6 s, not the TX timer. The slow-pass reading test sets its own time limit.

## 8. What the radio run must show

1. 40 m, then 80 m, one press of MENU: the counts change from point to point and the dip is where the antenna has it. The same sweep twice gives the same curve.
2. TUNE at the first, a middle and the last frequency: each point's SWR matches its own key-up.
3. The time of a band, the watts on an outside meter, the PA's temperature, the user's power back after.
4. A bad antenna: the whole band drawn, no trip. TUNE right after it into the same: the trip acts.
5. Turn the knob while TUNE is on: no trip.

## Next

1. The tuner out of line. In `pmr171_tuner_glue.c`'s tick, unkeyed: at a sweep's start with the tuner on, keep `rly.want` and set it to `tn.lay->bypass`; put it back once the sweep has ended and the radio is out of TX. The sweep's `.hold` must also wait for `rly_quiet()`. `SWS_HOLD_MAX_MS` (500) is likely too short: `tun_key_wait_ms` allows 20 ms a relay plus the settle.
2. Before the review: the 13 broken copies (`python3 ~/.cache/tmp/sweep-fix-2/mut.py`), the ARM syntax check (`armsyn.sh ~/Work/pmr171-wt/sweep-fix since=ebec911f7`), then the firmware build through the queue.
3. The panel simulator: its trip scene is changed for a live sweep and point 12, not run. `python3 -I tools/panelsim/check.py`, then look at the VSWR scenes.
4. The transmit review, then the radio run. `docs/briefs/key-up-wait.md` for the key-ups, `docs/briefs/sweep-app.md` for the app.
