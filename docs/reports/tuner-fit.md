# tuner-fit: the radio's tuner works out the antenna from a few readings

Setting 877 "Tuner search" has a third choice, **quick**, the default (30 Dec 2026). It reads the antenna without the tuner and through two or three sets of relays, works out the antenna and the tuner's own errors from them, and goes to the set that matches. Tried on a computer only: no radio has run it.

## What changed
| What | Commit | Tests |
|---|---|---|
| The sum (`firmware/tuner/tunefit.c`): the load and 21 part errors fitted to the readings | b40d47b2d, 990263a97, ad5579544 | `test_tunefit`: `test_sum`, `test_kinds` |
| The search (`tuner.c`, stage `ST_FIT`) and the layout field `net` (which side each pattern has its capacitors on, strays, Q) | the same, and 9c9a5440f | `test_tunefit`: `test_round`, `test_all`; `test_tunewire` |
| Setting 877: 0 stock, 1 long, 2 quick (default); fork menu, web table, `tools/swd/tunecompare.py` | 3a0a429d4 | `test_settings`, web's tests |
| Merge of `tune-out-two` (bde5dc0ef): 1 commit, no conflicts | 24ba1444e | `test_tunestage`, `test_tuner_glue`, `test_tunewire` |
| Merges of `master` with #567 (cfd16a9d1) and of `hop-no-pause` (f43f45ef0), no conflicts | | the tests below; `test_hopsync`, `test_hop_glue` |

Keying, power stages, drain, relays moved with the carrier off, stops, heat and limits aren't touched: the search only names the next set. A set not read before is read at about 1 W, never at the finishing power.

## Which side the capacitors are on
Relay pattern 0xC has them on the radio's side, 0x0 on the antenna's side. The stock's code doesn't say. Each of the four arrangements was fitted to 321 readings of one radio on 80, 40 and 20 m: this one leaves a joint error of 0.074 to 0.093 of the reflection, the others 0.098 to 0.156. The same fit has the coils about 1.25 and the capacitors 1.15 to 1.30 times the table's values, strays up to about 60 nH and 65 pF, Q 50 to 60. `docs/hardware-reference.md` has it now. Another radio's sides were not checked; if they differ, the readings make no sense together and the long search takes over (tested below).

## How a reading counts
- An SWR is taken as it is. Nothing at the reflected detector is "at most" the SWR that can hide there (2.8 at 1 W), never that number. All of it back is "at least". No reading says nothing, and that set isn't asked for again.
- At the lowest step without the power stages, an SWR under 2.4 with less than 1 W forward counts as "at most 2.4" (known issue 5).
- Up to 5 loads that explain the readings are kept. The next set is the best one for the likeliest load, or the one that tells the loads apart. Once a set is foreseen to match and shows nothing at 1 W, it goes to the finishing power at once.
- Over to the long search, which starts afresh when its lines find nothing better than the best set so far: no load explains the readings, or no match by 14 sets or 4 finishes. A coil that may be open is asked after and left out.

## The three searches on a made-up radio
72 loads a band: SWR 1.5, 2, 3, 5, 7 and 10, 12 angles each. Parts up to 15 % off, strays to 60 nH and 70 pF, Q 50 to 150, a meter error of 0.02 and its counting noise. "Can": loads that some set brings there, tried one by one. Each search: ends at 1.5 or under, at 2.0 or under, sets, seconds, ended by the SWR trip.

No coil open:

| Band | Can (1.5, 2.0) | Stock | Long | Quick |
|---|---|---|---|---|
| 160 m | 56, 66 | 13, 33, 22.5, 5.4, 1 | 18, 41, 43.6, 10.1, 2 | 48, 66, 4.8, 1.3, 0 |
| 80 m | 72, 72 | 18, 39, 21.2, 5.1, 0 | 21, 52, 48.6, 11.3, 2 | 63, 72, 4.7, 1.4, 0 |
| 60 m | 72, 72 | 17, 35, 19.2, 4.3, 0 | 11, 40, 45.5, 10.1, 2 | 56, 71, 5.5, 1.3, 0 |
| 40 m | 72, 72 | 15, 35, 22.8, 6.1, 1 | 20, 56, 41.8, 10.4, 4 | 63, 72, 4.9, 2.0, 0 |
| 30 m | 71, 72 | 19, 36, 22.2, 5.9, 1 | 22, 54, 45.0, 11.1, 4 | 60, 72, 5.1, 2.1, 0 |
| 20 m | 70, 72 | 16, 43, 20.8, 5.6, 1 | 26, 51, 44.3, 11.0, 7 | 60, 72, 5.1, 2.1, 0 |
| 17 m | 68, 72 | 18, 40, 20.9, 5.6, 2 | 26, 48, 41.5, 10.3, 13 | 58, 72, 4.9, 2.0, 0 |
| 15 m | 65, 71 | 16, 36, 21.9, 5.9, 3 | 25, 48, 43.7, 10.8, 12 | 53, 70, 5.1, 2.1, 0 |
| 12 m | 61, 69 | 21, 43, 22.0, 5.9, 3 | 28, 53, 44.0, 10.9, 12 | 49, 69, 5.4, 2.2, 0 |
| 10 m | 62, 66 | 26, 43, 21.4, 5.7, 5 | 27, 52, 41.5, 10.3, 14 | 53, 65, 6.2, 2.4, 0 |

Where the network can't match: 160 m wants more than the largest coils, 10, 12 and 15 m less than the smallest coil and the strays. No search helps there; the best set found is kept, or bypass.

All bands together, ends at 2.0 or under of the loads that can (stock, long, quick), and quick's sets and seconds: no coil open: 383, 495 and 701 of 704, 5.2 sets, 1.9 s; one coil open: 374, 444 and 688 of 694, 6.1 sets, 2.1 s; two coils open: 366, 425 and 682 of 687, 6.9 sets, 2.3 s; every part high by 15 to 20 % more: 385, 492 and 699 of 702, 6.0 sets, 2.1 s.

With the two sides written the wrong way round: 44 of 45 at 3.0 or under, 0 worse than without the tuner, 6.0 s each.

## Cost on the radio
- Time: about 2 ms a reading, 4.9 ms at most, at 400 MHz: counted operations times assumed cycles, not measured on the radio. It runs once a reading, with the relays at rest.
- RAM: 876 bytes in the tuner's own state (2220 in all), 3.6 KB of stack while it works, about 8 KB of code. No `double`, no heap.

## Tests at f43f45ef0
No failures (number: checks): `test_hopsync` 120, `test_hop_glue` 30, `test_tuner` 428616, `test_tunewire` 15020, `test_tunestage` 4323873, `test_tunefit` 4365, `test_tuner_glue` 12902, `test_tuneoff` 4486, `test_settings` 6467321, `test_swr_rest` 10371028, `test_keygate_glue` 28, `test_relaytry` 167; `test_tune_glue`, `test_tune`, `test_fmapp`; web's 1095 (at 24ba1444e). `armsyn.sh` at cfd16a9d1 against `master`: 36 files, 0 errors; at f43f45ef0, the hop merge's files: armsyn: 5 files, 0 with errors, f43f45ef0. Simulator 286 of 286 scenes, started at cfd16a9d1 (the hop merge came in while it ran). Settings rows 0 failing, no new static without its line. `test_hopsync`, `test_hop_glue` pass. Build order of `make -n test`:  order check: make exit 2 runs 0 not built first 0 [] . No firmware build, no full host suite, no radio.

Broken copies of the code, each one change: 24, of which 22 fail a test. Two don't: leaving out the finish of the other sets that showed nothing at 1 W (1 of 960 made-up loads ends worse), and giving up instead of going over to the long search when nothing is left to ask (no made-up load reached a difference). A reader should look at both lines.

Two tests relied on the stock search being the default; they now name it. `test_tuner_glue` wanted more than 3 key-ups; quick needs exactly 3 (bypass, one set, the match), so it wants 3 or more.

## Good to know
- A radio that has saved its settings keeps 877 at what it was (stock), since a save writes every setting. To use quick there: Settings, Radio, "Tuner search".
- The long search can run to its time limit with sets that show nothing at 1 W and never take them to the finishing power: with fewer than 4 of them no finish starts, and the time limit's end doesn't finish them either. Left as it is: not this job's.
- Other models: a layout with no `net` goes straight to the long search.

## On the radio (a transmit test, with the owner's yes)
1. Settings, Radio, "Tuner search" on quick; "Tuner time limit" as it is; clear the tuner's memory.
2. Tune once each on 80, 40 and 20 m. Write down the sets, seconds, watts and the last SWR; `tools/swd/tunecompare.py` knows the third search.
3. The same with stock and long, from a cleared memory each time.
4. Look for: no set read for the first time over 2.2 W, no more than 14 sets before the long search, and the time per reading.
