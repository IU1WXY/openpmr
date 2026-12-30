# own-tuner: the radio's own tuner finds a match on a real antenna (30 Dec 2026)

Branch `own-tuner`, onto `stock-day`. No radio, no probe, no firmware build. Tests below, on 1b9d58e62.
Marks: **R** read in the stock's code, **F** read in ours or in a record, **S** a sum or an inference of mine, **T** run in a host test, **?** not known.

## Why it never matched
1. **Too little power** (F). The search of 30 Dec keyed step 12 in CW: 0.20 to 0.245 W forward on the stock's scale, under the 0.25 W it needed. Ten sets were thrown away, then "too little power".
2. **Half of the search had no capacitors in** (S, from R below). Our two configurations were 0x8 and 0xC. The image on the radio searched 0x8 first. By the stock's own use, 0x8 is the coils alone.

## What is in
| Item | Change | Commit |
|---|---|---|
| 1 | `tune-wire` (#471) merged in: 35 commits, 5 files in conflict (changelog, `Makefile`, `check.py`, `sim_main.c`, the tuner glue). Both sides kept | 6e76bcdff |
| 3 | The searches use 0xC, then 0x0. 0x8 stays in the table as side 0, only so that matches stored with it still mean the same | 9f0008d9e |
| 4 | The stock search stops at SWR 2.0, or at the user's limit when that is lower. A bypass over that is searched too | 9f0008d9e |
| 4 | Nothing within the user's limit: the best set stays when its SWR is 90 % of the bypass's or less, and 8.0 at most. It is stored only under the SWR trip's cap, as a recall asks | 9f0008d9e |
| 5 | The end says why, with the SWR (below) | 9f0008d9e |
| 4 | A bypass with nothing reflected showing is good up to the user's limit: at 1 W the meter can't show under about 2.4 | cac5fca34 |
| docs | The four configurations in `hardware-reference.md`; the changelog | 320307a06 |

**What #471 changes for the owner** (F, `tune-wire.md`): about 1 W during the search, 2.2 W at most, then up to 5 W for the best sets, where it was 3 to 5 W all along. A tune takes about 1 s keyed per match with the stock search, twice what it was. TUNE held for an outside tuner sends 1 W, then the watts chosen, 10 s at most. After three tries without a match it waits 30 s.

## Item 2: tonight's readings
- The stages judge raw counts, not the stock's scale (F). The search holds from 0.7 W by the counts, and takes a reading from 0.2 W. Tonight's lowest reading, 0.17 W on the stock's scale, was 508 counts and 1.67 W on the radio's own meter: well over both.
- So the stock's 0.1 W needs no change here (S). The stock searches only when the bypass reads over 0.1 W forward, and calls an SWR 10 under 0.05 W (R, `0x0805d8f2`, `0x0805d0c4`).
- It starts at step 5 on every band and goes up until it reads (F). On 80, 20 and 17 m no search had been recorded by 04:24 UTC, so whether it reads there is ?.
- `test_played` in `test_tunewire.c` plays the ten sets' ratios, rounded, with made-up ones for the sets never reached: five endings, all as wanted (T).

## Item 3: the relays against the stock's code
| What | Stock (R) | Ours |
|---|---|---|
| Which relay is which value | Table `0x080e9d44`: relays 4 to 11 are 160 to 4000, 12 to 19 are 15 to 1200, each with its base code | The same, all 20 |
| Which way each works | Groups 0 and 2: base code for 0, base + 1 for 1. Group 1 (coils): the reverse (`0x0805cd8e`) | The same |
| Bypass | Relays 0, 1, 3 at 1, relay 2 at 0 (0xB) | The same |
| First searched | 0xC: the tune passes 0 to the search | The same since 68d192ebc; the radio's image was older |
| Its other side | 0x0, with argument 1 | Was 0x8: **wrong**, mended |
| After a coil's pulse | The strobe stays low until the next pulse, so the coil may still be driven while it reads | Ended after 10 ms |

- 0x8 without capacitors: the stock's test page (`0x0805d3b0`) steps the coils alone with 0x8, the capacitors alone with the bypass, and both only with 0x0 and 0xC. **Read in code; that the capacitors are out with 0x8 is inferred.** Which of 0xC and 0x0 is the antenna side: ?.
- **L 0x01 and 0x02 reading all reflected is not explained by the table.** They are the 160 and 200 coils in the stock's table too. One steady antenna fits the other six coils and the bypass to about 0.03 to 0.05 in reflection (S), and by it both should read close to the bypass.
- L 0x01 read all reflected twice, 3.2 s apart, with good readings between (F). That leans to the radio (a contact, or a coil that needs its drive held), but the second time a capacitor's relay was in too. **Not settled.**
- **The run that tells them apart**: one search on 40 m with the new image. It reads L 0x01 and 0x02 at its start with 0xC, and again some seconds later with 0x0. All reflected both times: the radio. Only the first time: the outside tuner moved. The same search with the outside tuner in its own bypass confirms it.

## Item 4: what the stock does, and what I'd set
- The stock leaves alone a bypass within 5 % of VSWR-TUNER, 3.0 by default (R). It takes 0.1 x forward off the reflected power first, so its 3.0 is about 3.9 by the raw reading (S).
- It also ends at the first capacitor that doesn't help: on band index 0 and 1 always, elsewhere with a bypass of 8.0 or less (R, `0x0805d704`). Ours goes on through both sides.
- I'd leave "Tuner accepts SWR" at 3.0. It now says only what counts as matched, and what a stored match may read; the search aims under 2 by itself. "Auto tune at SWR" is 2.0 by default already.

## Item 5: the words
"Matched: SWR 1.6", "Best found: SWR 2.3" (over the user's limit), "Good without tuner: SWR 1.8", "Nothing better, tuner out: SWR 2.9", "Time up, tuner out: SWR 2.9", "Too little power to read SWR". A key, a protection or a refusal says what it did before. The Settings row and the app keep their short words.

## Safety
It touches transmit. No power, time limit, trip or protection is changed by this branch's own commits. More sets are read when the first is only within the limit, inside the same 20 s. A set kept over the user's limit can still trip a normal send, as the bypass would.

## Made out of date
`docs/manual/04-settings.md` and `05-transmitting.md`: what "Tuner accepts SWR" means, and the end words. `tune-wire-bench.md`: rows 1, 2, 5, 6 and 7 go on our own radio with this branch.

## Tests
On 1b9d58e62: `test_tuner` 0 failed, `test_tunewire` 0 of 4908, `test_tunestage` 0 of 3753609, `test_tuner_glue` 0 of 12863, `test_tuneoff` 0 of 4486. ARM syntax: 0 errors.
- Made-up antennas (T, `test_tunewire`), stock search: at a limit of 3.0, 57 of 57 that matched with the old power still do, 67 of 120 at random; keyed 2.95 s per match, where it stops at 3.0 no more. At 1.5, 43 of 49 and 64 of 120.
- **Expectations changed on purpose** (item 4, 5): the stock search's stop is 2.0, not 3.0, so it reads on (`test_tuner`); a set over the limit may stay when it is better than the bypass (`test_tuner`, `test_tunewire`); a 2:1 antenna is searched, 1.5:1 is left alone (`test_tunewire`); "Matched" now has its SWR (`test_tuner_glue`). The made-up tuner has no capacitors at 0x8.
- Not run: panelsim's tune scenes, the full suite, a firmware build.

## Next
1. The merge check, with the panel's tune scenes.
2. The queue's `fw` build, then the run above on 40 m, then 80, 20 and 17 m.
3. An idea, not built: single relay flips from the best set when both sides end over 2.
