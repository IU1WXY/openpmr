# tune-wire: both tuners run on the power stages (28 Dec 2026)

Branch `tune-wire`, pull request #471. No radio, no probe. Not tried on a radio.
Marks: **F** read in the code or a record, **S** a sum of mine, **T** run in a host test.

## What it does
1. The radio's own tuner searches in stage B (about 1 W, 2.2 W at most). Sets that show no reflected power tie, 4 at most, and are read again in stage D (5 W at most). The best there is kept if it is within "Tuner accepts SWR". None good enough: the search goes on.
2. Hold TUNE for an outside tuner runs on the same stages, with C (the user's 1, 2.5 or 5 W) between B and D. It ends on a match held 0.5 s, or after 10 s. SysTick's cut and the raised trip (over 10) last 10 s for it, 3 s otherwise.
3. `sg_run` in `pmr171_tuner_glue.c` gives the stages each meter result with the step it was read at, changes the step on the air and restarts the average. Rest counts and supply are from receive, just before the key-up.
4. The highest step is 25, lowered by a held level, by Watt protection, and for an outside tuner by the user's own power.
5. Setting "Outside tuner W" (store id 502): 1, 2.5 (default) or 5 W.
6. After a try, 2 s; after three without a match, 30 s. Both tuners.

## The TX review's items (28 Dec), in 94651d415 unless named
Each mend was undone alone in a copy, and each test named then failed.

| Item | Mend | Test |
|---|---|---|
| 1. A key-up of 0.16 s ended every tune | The stages' time counts from the drive's start, every key-up, both tuners | `test_tuner_glue`: key-ups of 0, 160 and 250 ms; outside, own on a good antenna, own at SWR 4 |
| 2. Over SWR 10 an outside tuner never got C | B to C after 0.3 s, on two results in a row over 10. `txprotect.c` not touched | `test_tunestage`, `test_tunewire` |
| 3. A set not read before keyed at D's power | Carrier off with sets left: D goes back to B at its step | `test_tunestage`, `test_tunewire`: no such key-up over 2.2 W in 648 made-up tunes |
| 3. A user's table that is wrong | The row's own rise must fit the 30 V sum too, in every stage | `test_tunestage` |
| 4. The long search at 1.5 never matched | No reflected power shown at D's highest step is a match when the bound is within 0.1 of the limit | `test_tunewire` |
| 5. 60, 6 and 4 m | Words only (a2227dffa): "may not tune yet". Bench row 2 settles it | none |
| 6. "2.5 W" gave 0.9 to 1.5 W | C takes the nearest step up to 13.8 V. Over it, the rule as it was | `test_tunestage`, `test_tunewire` |
| 7. A held level said "no power read" | "Tune ended: PA cooling", the words used for a held step elsewhere. The own tuner's said "power not lowest" (f1abe9bca) | `test_tunestage`, `test_tuner_glue` |
| 8. The three gaps | The stage's step into the watts table, the raised trip's 10 s, the glue's own tune with a search. The code was right, so these fail only with it broken | `test_tuner_glue`, `test_txprotect` |

Expectations changed on purpose: C's old limits in `test_tunestage` (now asked at 13.81 V), "3 tries with no match" up to 3.4 W, the tuner that needs 1.5 W now matches without a table, and a step lower than asked for ends as held.

## Watts in C, the owner's steps of 16 Dec x 0.72, 13.0 V (T)

| Outside tuner W | 160 m | 80 m | 40 m | 20 m | 17 m |
|---|---|---|---|---|---|
| 2.5, own table or not | 2.6 | 2.4 | 2.4 | 2.6 | 2.6 |
| 5, no own table | 3.7 | 3.6 | 4.0 | 3.9 | 4.5 |
| 5, own table | 3.7 | 3.6 | 4.9 | 3.9 | 4.5 |

- **Differs from the review's table on 80 m (5.1) and 40 m (4.9).** On 80 m the row's rise, 1.9 x 3.6 = 6.8 W, is over the 6.2 W that reach 30 V there at 13.0 V. On 40 m it goes past 4.0 W only when the radio's own table says the next step is small.
- From 13.8 to 15 V: 2.5 W at most, so 0.9 to 1.5 W as before. Over 15 V: B only.

## Most watts into a bad load

| Stage | By the steps read | Most the rule allows (S) | Worst drain sum at 13.8 V (S) |
|---|---|---|---|
| First step, before any reading | 0.94 W | 1.1 W on a radio 20 % stronger | 21 V |
| B | 2.2 W | over it for one result | 24.4 V |
| C, 2.5 W | 2.6 W | 3.4 W | 27.0 V, 160 m |
| C, 5 W | 4.9 W | 7.0 W, held, where 30 V allows it: up to 6.8 W counts as nearest to 5; 4.5 W on 160 m | 28.9 V |
| D, the match lost: two results | 5 W; 4.5 W on 160 m | the same | 28.9 V |

## Made-up antennas (T, `test_tunewire`)
| Search, SWR limit | Matched today | Now | Keyed per match, today at 5 W | Now |
|---|---|---|---|---|
| Stock, 3.0 (96 loads) | 50 | 50 | 0.56 s | 1.02 s |
| Long, 3.0 (96) | 78 | 78 | 9.65 s | 6.49 s (10.08 with 12 sets) |
| Stock, 1.5 (96) | 16 | 8 (6 of the 8 lost are on 60 and 6 m) | 1.19 s | 2.61 s |
| Stock, 3.0 / 1.5 (120 at random) | 41 / 15 | 41 / 16 | | |
| Long, 1.5 (120 at random) | 72 | 52 (51 with 12 sets, and 0 with item 4 undone too) | | |

- **The long search at 1.5 still matches fewer: 52 against 72.** With a time limit of 40 s it is 60 against 76 (62 with 12 sets). The time limit counts the whole tune, key-ups included, and key-ups take no time in this test. With key-ups of 165 ms, see the next section.
- Over SWR 10 the trip still ends an outside tuner's carrier: 1.76 s after the start on 20 m, 0.75 s of it in C at up to 2.6 or 3.9 W; 1.26 s on 160 m, 0.85 s of it in C.

## The second look's items (28 Dec)
- **Five broken copies that passed every test** now fail one each: 5 of 5, and the code passes (2c599eb43). The 0.1 of room at a limit of 1.5 with power reflected, from the 1 W reading, in the stock search, or kept from the tune before: `test_tunewire`. Watt protection not asked before a step up in C: `test_tunestage`.
- **The finish starts at 4 sets, not 12** (ec340f5ec). T, the second look's 200 random loads, key-ups of 165 ms, matches with 12 and with 4 sets. Stock, 20 s: 64 and 64 at 3.0 (the default), 42 and 42 at 2.0, 17 and 18 at 1.5. Long, 20 s: 95 and 95 at 3.0, 14 and 35 at 2.0, 9 and 18 at 1.5. Long, 40 s: 149 and 149, 93 and 112, 59 and 76. All five test programs pass with it.
- **17 and 12 m stay as they are.** The guard leaves out a tune on a step of its own (F, `win_steady`), on every band. The manual and known issue 4 say so.
- **5 W chosen on 12 m** (T, the code on the bench's range 1 watts of #411, steps between read ones filled in, 7 % either way, 12.0 and 13.8 V): 0.4 of 1.4 s, 1.75 of 3.7 s and 1.75 of 7.0 s are inside 0.3 to 2 W. At 14.0 V it can be 6.6 of 7.0 s. On 17 m, 5 W can still be inside for 6.6 of 7.0 s, so the manual claims it for 12 m only.

## 10 m, master and the simulator (28 Dec, later)
- **10 m over 29.0 MHz, "5 W acts as 2.5 W": not built, since it would not keep the carrier under the held-back range.** The range starts over drive 0.1056, step 12, read at 2.6 to 3.4 W from 29.30 to 29.69 MHz and 3.8 W at 29.0 (F, `ten-window.md`). The manual's "about 5 W" is the watts table's figure. C at "2.5 W" may take 3.4 W, and D goes up to 5 W whatever is set, 1 W too.
- T, the real `tunestage.c` in CW, 12.0 and 13.8 V, the bench's 10 m watts scaled so that the edge gives 2.6 to 5.0 W. Range 1's step size: C at 2.5 W ends on step 10 or 11, under the edge; D ends on step 13, inside, where the edge gives 2.6 W, and on 11 or 12 for the rest. Range 0's step size on 10 m isn't in the repository and the range was never read there, so 181 step sizes were tried: C at 2.5 W is inside in 0 to 31 of them, D in 7 to 140.
- What would keep it under: on such a row, every stage held to the steps whose drive is at or under the edge (`dwin_row`'s, by model, variant, range and frequency). Range 0 has no row, so it needs a decision. Not built.
- Master (54019f958) merged in da4d77a72, no conflicts.
- **A mend from the pictures** (e4a96b680): the Tuner state row in Settings said "Tuning 188: 4.8 W, SWR under 2.8", 388 px of 312, over its label. Now the power and SWR alone.
- The simulator (34daf3b64): `setout` and no tune scene pass and are in `check.py`. Left out of its list, since they still fail its checks: `tsgcool`, `tsgfar`, `tsgnone`, `tsgout`, `tsgown`, `tsgownno`, `tsgownrun`, `tsgrun`. Looked at: the setting and its help, a held TUNE keyed, "Tuned", "No match" with SWR very high, "PA cooling", "no power read", the radio's own tune running, matched and failed. The end words fit on one line. The SWR trip isn't in the simulator, so over SWR 10 it shows the tune run to its own end. The whole `check.py` was not run.
- **Not mended.** The end words are on screen for 1 s (`UI_NOTE_HOLD_MS`, all notes): short for a power and an SWR. The radio's own tuner's end words are drawn as it ends and were gone from the picture 0.3 s later. Why, and whether master does it too, is not known.

## Tests on 34daf3b64
17 programs, 0 failed: tuner 428610; tunestage 3753609; tunewire 4598; tuner_glue 12846 (keyed mode); pwrfloor_glue 1844636; settings 6447299; txprotect, meters, meters_glue, tuneoff, tune_glue and the six that touch master's V/UHF files. ARM syntax check: 0 errors. The firmware built on 3226d8931; the build with master in is queued.

## Next
1. Decide 10 m (above) and how long the end words stay. Then the build's result, the whole `check.py`, and the second look: `sg_dt` in `Pmr171Tuner_Tick`; `fits` and `nearest` in `tunestage.c`; the unkeyed part of `run` there; `good_at` in `tuner.c` (a match may be 0.1 over the user's limit, never over the trip).
2. The bench rows in `tune-wire-bench.md`: 1, 2, 5, 6 and 7 before the merge, 4 before a release.
