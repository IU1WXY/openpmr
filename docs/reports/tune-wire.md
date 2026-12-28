# tune-wire: both tuners run on the power stages (28 Dec 2026)

Branch `tune-wire`, from `freedv-out` ed16cbf5b (now on `master`). No radio, no probe. Not tried on a radio, and the image isn't built yet.
Marks: **F** read in the code or a record, **S** a sum of mine.

## What changed
1. `tune-stages` merged (5fcc00d07; one conflict, in `meters.c`, both sides kept).
2. The core (11e11e01f). The radio's own tuner searches in stage B. Sets that show no reflected power tie, 12 at most, and are read again in stage D; the best there is kept if it is within "Tuner accepts SWR". None good enough: the search goes on.
3. The glue (d131dba4d). `sg_run` in `pmr171_tuner_glue.c` gives the stages each meter result with the step it was read at, changes the step on the air and restarts the average. Rest counts and supply are from receive, just before the key-up. The highest step is 25, lowered by a held level, by Watt protection where the radio has its own watts per step, and for an outside tuner by the user's own power. Watt protection also caps each stage in watts.
4. Hold TUNE runs on the same stages. It ends on a match held 0.5 s, or after 10 s. SysTick's cut and the raised trip (over 10) last 10 s for it, 3 s otherwise.
5. Setting "Outside tuner W" (store id 502): 1, 2.5 (default) or 5 W. The brief's name, "Outside tuner needs", is too wide for the row (180 px).
6. Words (f79d712c7) and the app's carrier line (a6ab72815).

## What didn't go as the brief says
- **2.5 W gives 0.9 to 1.5 W.** (S, the owner's readings of 16 Dec x 0.72, 13.0 V.) A step can double the power, so the rule never takes the next one. The radio's own watts per step help on 160 and 40 m only.

| Outside tuner W | 160 m | 80 m | 40 m | 20 m | 17 m |
|---|---|---|---|---|---|
| 2.5, no own table | 0.9 W | 1.2 W | 0.9 W | 1.4 W | 1.3 W |
| 2.5, own table | 1.5 W | 1.2 W | 1.3 W | 1.4 W | 1.3 W |
| 5, either (40 m: 3.1 or 4.0 W) | 3.7 W | 3.6 W | 3.1 W | 3.9 W | 4.5 W |

- The owner's tuner (F, `tune-low.log`, 25 Dec): at 0.8 to 0.9 W no match on 40 and 20 m in 3 tries each. At 2.1 W on 40 m the log ends with exit 0 at SWR 3.06. At 2.9 W on 20 m no match in 3 tries. So the default may not start it; 5 W is the one to try first.
- **60, 6 and 4 m** use 160 m's figures, its blind step 6 too. If the meter reads under 0.2 W at step 6 the tune ends there with "no power read". What step 6 gives on those bands is not known; one key-down each, by the bench radio, settles it.
- **"Tuner accepts SWR" under about 1.7** can find no match where today's 5 W does. At 1.5 the made-up antennas lost 2 matches on measured bands and 6 on 60 and 6 m, where 1.5 can't be shown at 2.2 W. The default is 3.0.
- **Our own tuner now has the pause too:** 2 s between tries, 30 s after three without a match, as the design says.
- The trip over 10 stays on for an outside tuner. An antenna over SWR 10 can still end the carrier before the tuner has worked.

## Made-up antennas (`test_tunewire`, 96 loads: 8 bands x 12)
| Search, SWR limit | Matched today | Matched now | Keyed per match, today at 5 W | Now |
|---|---|---|---|---|
| Stock, 3.0 | 50 | 50 | 0.56 s | 1.02 s |
| Long, 3.0 | 78 | 78 | 9.65 s | 10.08 s |
| Stock, 1.5 | 16 | 8 (6 of the 8 lost are on 60 and 6 m) | 1.19 s | 3.24 s |

Never over 2.2 W for more than 0.1 s into an SWR over 3; never over 2.2 W at all on 60 and 6 m.

## Tests
Counts are in the pull request, on its last commit. Mends undone one at a time in a copy: a try with no reading counted, SysTick's 10 s, the average restarted at a step, the finish, Watt protection as a limit, own watts per step, and B only on bands not measured each fail their test. The glue's own supply check doesn't: `tsg_start` asks again, and `test_tunestage` holds that one.
Changed on purpose: `test_tunestage`'s band test (60, 6 and 4 m start now, in B only) and the app's line "ended after 3 s". The older tests of the glue run with no raw-count curve, as on another board; `t_stages` runs with one.
Not covered by a test: `Pmr171Tuner_TuneFloor` giving the stage's step to the watts table, the raised trip's 10 s in `txprotect.c`, and the glue's own tune when it has to search (only a good antenna is run there).

## For the TX review, in this order
1. `sg_run` and `sg_start`: the step on the air, the reading's step, the caps.
2. `Pmr171Tuner_TuneFloor` with `eepromcal_glue.c` 303 to 340: with a filled watts table, the stage's step must be what is keyed.
3. `rise_of` in `tunestage.c`: a user's own table that is wrong can let one step pass a stage's limit for one or two results.
4. `txprotect.c`, `tune_low`: 10 s with the trip over 10.
5. `fin_dwell` in `tuner.c`.

## Next
1. The build and the simulator on this head, then the TX review.
2. Aram's bench rows 1 and 2 before a release has it.
3. Tests for the three places above.
