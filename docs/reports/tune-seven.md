# tune-seven: Hold TUNE's carrier for an outside tuner at about 7 W (25 Dec 2026)

Branch `tune-seven` from batch-12d (c45577bb0). Code 95ae29b07, docs d127ab369. No radio, USB port or probe used. Needs a transmit review.

**20 and 17 m gain nothing.** No whole power step there gives 5.5 to 8 W, so the carrier stays at 4.9 and 5.0 W. 20 m is the band that failed on 25 Dec.

## 1. The step on each band, no power table filled in (watts in CW)
| Band, range 0 | Before | After | Next step up |
|---|---|---|---|
| 160 m | step 7, 5.2 W | step 8, 7.0 W | 9: 9.1 W |
| 40 m | step 12, 4.0 W | step 14, 6.8 W | 15: 9.1 W |
| 20 m | step 12, 4.9 W | the same | 13: 8.5 W |
| 17 m | step 11, 5.0 W | the same | 12: 8.5 W |
| 80, 60, 30, 15, 12, 10, 6 m | refused, detail 135 | the same | |

- Range 0's watts are sums, as tune-range-2's: the owner's FM readings of 16 Dec at step / 0.875. No CW watts were read on that radio. `test_tuner` works the rows out from those readings again.
- 80 m stays refused: its readings are from before its drive cap. By the sum, step 12 would give 7.0 W.
- Range 1: refused on every band, before and after. The built-in table (CW, 12.0 and 13.8 V) has a step for each: 160 m 14 (6.5, 6.5 W), 80 m 16 (6.6, 7.2), 60 m 11 (6.5, 6.8), 40 m 15 (7.4, 7.8), 30 m 12 (6.7, 7.0), 20 m 12 (5.8, 6.5), 17 m 12 (6.1, 6.4), 15 m 13 (6.6, 7.1), 12 m 12 (5.4, 5.5), 10 m 13 (6.8, 7.0). Not used: a job of its own.
- A table of the user's own: the step nearest 7 W, never over 8 W or Watt protection. Zeros between two steps no longer hide a fitting one. A step above one that gives over 8 W is never taken.
- Where the watts are known to be under 5.5, the line at the start is now "Tune at about 5 W: let go to stop". A lower step of the user's with no figure says "Tune at step 10: ...".

## 2. What leaned on 5 W
- **The power set still caps it (not changed).** In watts, the cap uses the built-in table at the digital level (1.037), which reads higher than CW: 40 m needs 8.1 W set, 160 m 7.6, 20 m 7.2. Below that a lower step goes out: with 5 W set, step 11 on 20 m, about 2.8 W. The manual now says 10 W or more, or step 14 or higher.
- Watt protection (133): 7 W or more lets the new steps by. Under that, the old step is used where it fits (6 W: 160 m step 7, 40 m step 12), else refused as before.
- With Low power off and power in steps, 40 m's floor (step 14) now raises a lower set step to 14, as any key-up there; before, the carrier stopped at 12.
- The raised trip, 3 s, 3 tries and 30 s: unchanged. The heat hold still lowers the step; detail 136 is only for the radio's own tune.
- Window guard: rows for range 1 only (17 m drive 0.079 to 0.109, 12 m to 0.099). Step 12, about 0.119, is outside both.
- 10 and 6 m: refused without a table of the user's. FM: the carrier is always CW. The radio's own tune keeps its steps, 5.3 W at most.

## 3. Reflected power (arithmetic, not a reading)
- The ceiling was 8 W before too, so the worst case has not grown; the usual one has, from 4 to 5.2 W up to 7.
- The meter takes 0.1 of forward off reflected, so a shown SWR of 10 is a real 15 or so: 77 % comes back, 6.2 W of 8. At full power (20 W) the default trip at a shown 3 (real 3.9) already allows 35 %, 7 W, for as long as the key is down. With the trip set to 10 it allows 15 W.
- Time: 9 s keyed in each 43 s, 21 %. Over SWR 10 the trip takes up to 1.15 s (review of tune-outside).
- Parts: two RD15HVF1, rated 48 W of loss each at a 25 C case, and for a 20:1 load at 15 W and 15.2 V. Full drive at 12 V loses about 30 W by @aramder's current readings (`bias-offset.md`). The loss at 7 W into a bad match was not measured.

## 4. Tests
On d127ab369, 0 failed: test_tuner 428,610 checks, test_tuner_glue 12,732, test_pwrfloor_glue 1,729,700, test_pwrcap_glue 1,000,165, test_settings, test_oproto, test_tune_glue, test_tuneoff, test_meters_glue, test_txprotect; the app's three tuner and five settings test files. `armsyn.sh` plain, dev and rx: 755 files, 0 errors (with the build's own JS8 table in place; without it that one file can't be read). No firmware build and no full host suite.
- New: the choice in 20,000 made-up tables, in order with gaps and out of order; each band; Watt protection from 1 to 25 W; the start's line.
- 16 limits undone once each in a copy, all caught by a failing run: the 7 W aim, the 8 W ceiling (three places), Watt protection (three), the step after an unmeasured one, no step above one over 8 W, the user's power, the board variant, the power range, 40 m a step up, 20 m at 8.5 W, the radio's own tune raised, the weak carrier's line.
- Old assertions changed because the brief changes the rule: the steps and "7 W" words; 8.0 W may now be chosen; a table with 2 W at step 10 and 6 W at step 12 now gives 12, where "at most one step over" gave 10.

## Next
1. The owner's choice for 20 and 17 m: raise the ceiling there to 9 W (step 13 on 20 m, 12 on 17 m, 8.5 W by the sum), or set this carrier's drive between two steps for a true 7 W (a change in the transmit path, with its own review).
2. Read CW watts on the radio at these steps: 160 m 8, 40 m 14, 20 m 12. Range 0's figures are sums.
