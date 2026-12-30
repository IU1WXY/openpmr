# tuner-fit: the radio's tuner works out the antenna from a few readings

Setting 877 "Tuner search" has a third choice, **quick**, the default (30 Dec 2026). It reads the antenna without the tuner and through two or three sets of relays, works out the antenna and the tuner's own errors from them, and goes to the set that matches. Brought up to date at 22cde544a, after the meter's new law (`docs/reports/swr-law.md`), which changed what 1 W can show, the end of a search and the most power. An earlier build ran on a radio on 30 Dec 2026, on 20 and 40 m, and found no match: that is what the new law came from. This one has run on a computer only.

## What changed
| What | Commit | Tests |
|---|---|---|
| The sum (`firmware/tuner/tunefit.c`): the load and 21 part errors fitted to the readings | b40d47b2d, 990263a97, ad5579544 | `test_tunefit`: `test_sum`, `test_kinds` |
| The search (`tuner.c`, stage `ST_FIT`) and the layout field `net` (which side each pattern has its capacitors on, strays, Q) | the same, and 9c9a5440f | `test_tunefit`: `test_round`, `test_all`; `test_tunewire` |
| Setting 877: 0 stock, 1 long, 2 quick (default); fork menu, web table, `tools/swd/tunecompare.py` | 3a0a429d4 | `test_settings`, web's tests |
| Merge of `tune-out-two` (bde5dc0ef): 1 commit, no conflicts | 24ba1444e | `test_tunestage`, `test_tuner_glue`, `test_tunewire` |
| Merges of `master` with #567 (cfd16a9d1) and of `hop-no-pause` (f43f45ef0), no conflicts | | the tests below; `test_hopsync`, `test_hop_glue` |

Keying, power stages, drain, relays moved with the carrier off, stops, heat and limits aren't touched: the search only names the next set. A set not read before is read at about 1 W, never at the finishing power, and that power is 2.5 W at most since swr-law (it was 5 W).

## Which side the capacitors are on
Relay pattern 0xC has them on the radio's side, 0x0 on the antenna's side. The stock's code doesn't say. Each of the four arrangements was fitted to 321 readings of one radio on 80, 40 and 20 m: this one leaves a joint error of 0.074 to 0.093 of the reflection, the others 0.098 to 0.156. The same fit has the coils about 1.25 and the capacitors 1.15 to 1.30 times the table's values, strays up to about 60 nH and 65 pF, Q 50 to 60. `docs/hardware-reference.md` has it now. Another radio's sides were not checked; if they differ, the readings make no sense together and the long search takes over (tested below).

## How a reading counts
- An SWR is taken as it is. Nothing at the reflected detector is "at most" the SWR that can hide there (1.43 at 1 W, 1.54 at 0.7 W), never that number. All of it back is "at least". No reading says nothing, and that set isn't asked for again.
- At the lowest step without the power stages, an SWR under 2.4 with less than 1 W forward counts as "at most 2.4" (known issue 5).
- Up to 5 loads that explain the readings are kept. The next set is the best one for the likeliest load, or the one that tells the loads apart. A reading at the search's own power ends the search at 1.5 or under; from 1.5 to 2.0 it goes on only while a better set is foreseen.
- The finish (up to 2.5 W) is left for what 1 W leaves open: a limit of 1.5 with less than about 0.8 W forward, sets the long search has as equals, and a good set with others read since. That one is read again before it is called a match, since the antenna or an outside tuner may have moved. If it reads bad then, its older reading is void.
- Over to the long search, which starts afresh when its lines find nothing better than the best set so far: no load explains the readings, or no match by 14 sets or 4 finishes. A coil that may be open is asked after and left out.

## The three searches on a made-up radio
72 loads a band: SWR 1.5, 2, 3, 5, 7 and 10, 12 angles each. Parts up to 15 % off, strays to 60 nH and 70 pF, Q 50 to 150, a meter error of 0.02 and its counting noise. "Can": loads that some set brings there, tried one by one. Each search: ends at 1.5 or under, at 2.0 or under, sets, seconds, ended by the SWR trip.

All ten bands from 160 to 10 m, 720 loads a row, detectors by the bend, limit 2.0. Each search: ends at 2.0 or under, of the loads that can.

| Radio | Can | Stock | Long | Quick | Quick's sets, seconds |
|---|---|---|---|---|---|
| No coil open | 704 | 390 | 564 | 703 | 3.7, 1.3 |
| One coil open | 694 | 373 | 510 | 690 | 4.5, 1.5 |
| Two coils open | 687 | 368 | 483 | 683 | 5.4, 1.7 |
| Every part high by 15 to 20 % more | 702 | 390 | 559 | 700 | 4.3, 1.4 |
| All | 2787 | 1521 | 2116 | 2776 | 4.5, 1.5 |

Sets and seconds of the others, all loads: stock 19.2 and 4.7, long 69.5 and 16.0. Ended by the SWR trip, of 2880: stock 71, long 487, quick 5. Quick ends at 1.5 or under with 2267 of the 2657 loads that can.

Where the network can't match: 160 m wants more than the largest coils, 10, 12 and 15 m less than the smallest coil and the strays. No search helps there; the best set found is kept, or bypass.

With the two sides written the wrong way round: 43 of 45 at 3.0 or under, 0 worse than without the tuner, 5.5 s each.

## Cost on the radio
- Time: about 2 ms a reading, 4.9 ms at most, at 400 MHz: counted operations times assumed cycles, not measured on the radio. It runs once a reading, with the relays at rest.
- RAM: 876 bytes in the tuner's own state (2220 in all), 3.6 KB of stack while it works, about 8 KB of code. No `double`, no heap.

## Tests at f43f45ef0, before swr-law
The tests since are in `docs/reports/swr-law.md`.
No failures (number: checks): `test_hopsync` 120, `test_hop_glue` 30, `test_tuner` 428616, `test_tunewire` 15020, `test_tunestage` 4323873, `test_tunefit` 4365, `test_tuner_glue` 12902, `test_tuneoff` 4486, `test_settings` 6467321, `test_swr_rest` 10371028, `test_keygate_glue` 28, `test_relaytry` 167; `test_tune_glue`, `test_tune`, `test_fmapp`; web's 1095 (at 24ba1444e). `armsyn.sh` at cfd16a9d1 against `master`: 36 files, 0 errors; at f43f45ef0, the hop merge's files: armsyn: 5 files, 0 with errors, f43f45ef0. Simulator 286 of 286 scenes, started at cfd16a9d1 (the hop merge came in while it ran). Settings rows 0 failing, no new static without its line. `test_hopsync`, `test_hop_glue` pass. Build order of `make -n test`:  order check: make exit 2 runs 0 not built first 0 [] . No firmware build, no full host suite, no radio.

Broken copies of the code, each one change: 24, of which 22 fail a test. Two don't: leaving out the finish of the other sets that showed nothing at 1 W (1 of 960 made-up loads ends worse), and giving up instead of going over to the long search when nothing is left to ask (no made-up load reached a difference). A reader should look at both lines.

Two tests relied on the stock search being the default; they now name it. `test_tuner_glue` wanted more than 3 key-ups; quick needs exactly 3 (bypass, one set, the match), so it wants 3 or more.

## Good to know
- A radio that has saved its settings keeps 877 at what it was (stock), since a save writes every setting. To use quick there: Settings, Radio, "Tuner search".
- The long search aims at 1.2, and most of its tunes run to the time limit (16 s of 20 on average). A best set read long before the limit isn't read again then.
- Other models: a layout with no `net` goes straight to the long search.

## On the radio (a transmit test, with the owner's yes)
1. Settings, Radio, "Tuner search" on quick; "Tuner time limit" as it is; clear the tuner's memory.
2. Tune once each on 80, 40 and 20 m. Write down the sets, seconds, watts and the last SWR; `tools/swd/tunecompare.py` knows the third search.
3. The same with stock and long, from a cleared memory each time.
4. Look for: no set read for the first time over 2.2 W, nothing over 2.5 W, no more than 14 sets before the long search, and the time per reading.
