# swr-law: the detectors' real curve, so the own tuner sees a match at 1 W

Part A only: what a tune reads. The SWR on the screen, in the app and over CAT, the bar, the sweep and the SWR trip are not touched. No radio has run this.

## The law
- Before, both detectors were read by the bench line, volts = 0.343 + 0.002125 n (n: counts over the count at rest). Its first count already stands for 0.343 V, so a few counts back made a good match look bad at low power.
- Now, for the SWR alone: volts go as sqrt(n x (n + 468)), both detectors alike. Only their ratio is used, so the scale and the power range drop out. The row is for the PMR-171, variant 2; another board reads "not known", as before.
- Forward watts stay on the line. Reflected watts are forward times the reflection squared.
- Reflected power shows from 15 counts over rest (it was 25): three times what one result spreads. Below that the SWR is "at most" 1.54 at 0.7 W, 1.43 at 1 W, 1.25 at 2.5 W (it was 2.8, 2.3 and 1.7).

## How it was tried
- 468 comes from public watt pairs measured by Aram. On the 78 public key-ups with raw counts (`firmware/test/data/meter-fit-78.txt`), which it was not made from, the best figure is 540, and 380 to 540 by parts; 468 costs 0.034 against 0.032.
- Key-ups at several powers into one unchanged load read the same SWR within 0.07; by the line they fall as the power rises. Leaving one group out at a time gives 360 to 440. It hangs on the reflected rest count: two counts less give 620 to 500.
- In 8 searches on a radio, one antenna explains all sets better by the new law in 7, and as well in 1.

## What it changed in a tune
| What | Before | Now |
|---|---|---|
| Most power, own tuner | 5 W | 2.5 W by the radio's meter: an automatic tuner in the line may start from about 3 W |
| A match at about 1 W | read again at up to 5 W | ends the search: at the aim (2.0 or the user's limit), 1.5 for Long |
| The finish | every match | only what 1 W leaves open, and a good set with others read since |
| Quick on 60 m | up to 3 more sets where nothing shows | gone: 1 of 1313 matches still reached them, and no result changed |

Two faults found on the way, both a match kept on an old reading after the antenna changed:
- A set read good at 1 W, others read since: it was kept unread (one made-up tune said 1.51 and was 18). Now it is read again.
- A second look that read bad was forgotten, and the first reading stood. Now it is void. This one is older than swr-law.

Still open: a tune ended by its time limit has no time to read again, and 60 m has no finish. An antenna that changes during such a tune can leave a match that isn't one.

## Hold TUNE's carrier for an outside tuner
Compared with 7c07d1520 on made-up antennas on 160, 80 and 20 m, each with the same detectors:
- SWR over 2.0 that stays: the same power at every step and in watts. The same time too, but where the figure crosses 3.0 (a real 3.0 read 3.1): "No better" after 5.3 s, not "No match" after 7.3 s; with "Outside tuner W" at 1 W, 4.3 s, not 10 s.
- SWR 2.0 or under from the start: about 1 W shows it now, so it ends there as "Tuned" after 0.75 to 1.35 s. Before, it went up to 2.5 to 6.5 W first. An outside tuner that needs more than 1 W isn't woken any more by an antenna of 2.0 or under.
- A tuner that leaves 1.9 to 2.0 now gets "Tuned" where it got more power and "No better: 2.1". The rule, 2.0, is the same.
- With "Outside tuner W" at 1 W: a real 2.33 reads "No better: SWR 2.4", where it read "Tuned: SWR under 2.6".

## Made-up radios
The same 72 loads a band and four kinds of radio as in `tuner-fit.md`: quick ends at 2.0 or under with 2776 of the 2787 loads that can, 4.5 sets and 1.5 s each, 5 trips in 2880.
- An automatic tuner in the line that starts over 3 W: 1296 tunes, three searches, never woken, 2.12 W at most.
- Detectors that follow the old line after all: 797 of 924 loads end at 2.0 or under, the worst match is really 3.5, none worse than without the tuner.

## Tests changed, and why
- `test_tunestage`: the own tuner's last stage ends at 2.5 W at every supply; its steps start from 0.7 and 1.1 W, not 0.9 and 1.8.
- `test_tunewire`: a good antenna or a stored match is read at 1 W and not again; the cases that want a finish use a limit of 1.5 at 0.7 W; the drain test checks 2.5 W; new, the tuner in the line.
- `test_tuner_glue`: the same, both with and without a finish; new, the outside carrier's watts and time at ten SWRs.
- `test_tunefit`: finish cases at 0.7 W; quick ends at the first set that reads 1.5 or under; "sharpened first" went with its code; new, a load that moves half-way, with all three searches, and detectors by the line.
- `test_meters`: the raw SWR by the new law; the dummy load's bound is tighter, 1.5 (2.0).

## Tests at 268e7f9d8
- 28 host test programs that use the tuner, its stages or the meters: none failed (checks: `test_tuner` 428616, `test_tunestage` 4391373, `test_tunewire` 18923, `test_tuner_glue` 12924, `test_tunefit` 9290). `armsyn.sh` since dbc2b7e06: 22 files, 0 errors. No new static without its line, settings rows 0 failing. Simulator, its 14 tuner scenes alone: 14 pass, on 22cde544a's firmware code (only comments changed since). No firmware build, no full host suite, no radio.
- Broken copies: 26, of which 25 fail a test (reflected watts, quick's end at 1.5 and a stored match's extra power only after a test was added for each). Not caught: Long ending at the aim and not at 1.5. Its best set nearly always has others read since, so it is read again either way.

## Not known
- What known 2:1 and 3:1 loads read. No reading here had an outside SWR meter beside it.
- Under 0.3 W: two public pairs only, 32 % low by the new law, 32 % high by the line. And where an outside tuner in the line starts: about 3 W is one tuner's.

## The bench row for Aram, each key-up with Aram's own yes
1. Dummy load, 3.6, 7.1 and 14.2 MHz, FM carrier 3 s at 1, 2, 5 and 10 W. Write down both detectors' counts and their rest just before. Pass: reflected under 15 over rest up to 2 W.
2. A known 2:1 load, the same. Pass: the law's SWR is 1.9 to 2.1 at each power, and the same within 0.1 from 1 to 10 W.
3. A known 3:1 load, 1, 2 and 5 W. Pass: 2.8 to 3.2. If 2 or 3 fails, D is fitted anew from these counts before part B (the shown SWR and the trip) is built.
