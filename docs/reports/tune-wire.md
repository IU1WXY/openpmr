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
- **5 W chosen on 12 m** (T, the code on the bench's range 1 watts of #411, steps between read ones filled in, 7 % either way, 12.0 and 13.8 V): 0.4 of 1.4 s, 1.75 of 3.7 s and 1.75 of 7.0 s are inside 0.3 to 2 W. At 14.0 V it can be 6.6 of 7.0 s. On 17 m, 5 W can still be inside for 6.6 of 7.0 s, so the manual claims it for 12 m only.

## 10 m, the end words and the simulator (28 Dec, later)
- **10 m from 29.0 MHz: decided, the code stays as it is**, as on 17 and 12 m. A match can send a carrier inside the held-back range at any setting, 1 W too (T), and "5 W acts as 2.5 W" would not stop it.
- 10 m TX is off by default, and its setting says it is for a dummy load or tests. The way round: tune the outside tuner just under 29.0 MHz, then go to the frequency and look at the SWR.
- The manual and known issue 4 say so. Bench row 4 has 29.5 MHz, into the load only.
- **Why the own tuner's end words were gone** (F, S from the pictures): its tune keys in CW, so the CW screen opens between two key-ups, and the words went to that screen's line. The user's mode comes back in the same tick, the screen closes and drops them. Master's code does the same (F; not run there). Now they go on the main screen once it is back (2e5167d88).
- **The end words stay 4 s**, both tuners, or until a key, a dial move or a key-up. A key in the first 0.3 s doesn't count, since it was meant for the tune. Other notes keep 1 s. With a panel open they stay on its line for 5 s, as every note there. In `uitime.h`; ten broken copies, each failed `test_uitime`, `test_heldnote` or `test_tuner_glue`.
- **The simulator's overlap was real**: on the TX watt scale the "0" was drawn over half of the "W" (not "PA L 20" over "PA L 2 W"). Mended in the code, on every TX screen with the scale (57411c6c6). Master has it. The eight tune scenes run only in the relays build. In the plain one they drew the main screen and passed; that now fails. They are in the relays list, and the end words must be there after 3 s (1f1580e96). The stand-in gave no power factor, hence "PA TX Power Factor is 0" and the cut text: now it gives one.
- **Seen, not mended**: while a tune is keyed the top line keeps the step it started at ("PA L 5" at step 11). In the simulator the big watts read 0.0, since its meter isn't fed to that line; on a radio, not known.
- **Tests.** On 65e8dc085, 21 programs, 0 failed, among them tuner_glue 12853 (keyed mode), heldnote 100, keybar_glue 122, tuneoff 1222, cwkeep 162208, uitime, txprotect. ARM syntax: 27 files, 0 errors. The whole `check.py` on 1f1580e96: 279 of 279 scenes pass. The firmware built on 9977817c8 (both images); the build of the last head is queued.

1. Next: the build's result, then the second look: the end words (`uitime.h`, `HeldNote`); `sg_dt` in `Pmr171Tuner_Tick`; `fits`, `nearest` and the unkeyed part of `run` in `tunestage.c`; `good_at` in `tuner.c` (a match may be 0.1 over the user's limit, never over the trip).
2. The bench rows in `tune-wire-bench.md`: 1, 2, 5, 6 and 7 before the merge, 4 before a release.
