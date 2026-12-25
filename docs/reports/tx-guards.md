# Two protections: no power out, and no climb without a reading (25 Dec 2026)

Branch `tx-guards`, from `batch-12`. Code and tests on a computer only: no radio, no key-up, no firmware build. Code: fa6595570, a804628d9; merge of the newer `batch-12`: 5ae97cf82; the tuner test's stand-ins: the commit after them.

## No power out (code 77)
- A steady carrier that should give a clear forward reading, and neither detector shows power for half a second (500 ms and 5 results in a row, from the first such result): TX ends by the path every trip uses.
- Words: "TX OFF: NO POWER MEASURED / FILTER, CABLE OR METER FAULT?" on the screen, "TX off: no power measured" for the links (PTT_STATE 77), reason 17 in the trip's record.
- Steady carrier: CW with the key down, FM, TUNE, the tuner's and the sweep's carriers. One audio block with CW's carrier off starts the time again, so keying never adds up.
- When a reading must be there: the built-in table's watts at the drive in effect (a drive held down by a protection counts as it is), at least 2 times the watts the meter's floor stands for on that band's trim. On the computer: floor 0.21 W at trim 100, so from 0.43 W; position 10 gives at least 1.04 W on power range 1 at 12.0 V. A lower trim raises the floor.
- Nothing is watched in SSB, AM and the digital modes, on V/UHF, on a board, range or band with no built-in table, on a band with the user's own table, with the calibration not loaded, with the receive supply under 11.5 V or the running average under 11.0 V, in a receive-only image, or on the carrier for an outside tuner.
- Reflected power seen: not this trip. It leaves that to the SWR trip.
- A blocked signal and a dead forward detector read the same (the detector's rest level), so the words name both. A detector whose reads fail is told apart already: "NO SWR READING".
- No setting turns it off: the SWR, watt and heat trips have none either. Only the TX timer has an off.
- It is checked last, so every other trip keeps its order and words.

## 10 m FM doesn't climb without a reading
- Forward under the meter's floor: the loop may lower its level, never raise it. The first real reading lets it climb as before. The stock climbs there.
- A normal key-up starts at the same level 0 as before. Level 0 gave 14.5 to 14.7 W on the one radio measured (`fm10-power.md`), far over the floor, so the hold shouldn't be met there.
- If the first results do read under the floor, each used to add 1 to the loop's level and now adds 0. The climb adds 2 per result later, about 54 ms each (11 to 100 in 2.4 s, same report), so each such result costs about 27 ms. How many a radio has: not known; the last key-up's record (`first`) shows it.
- 10 m FM is watched by the first protection too, at every step, because its lowest level gives 14.5 W.

## Tests
- On a804628d9: 17 host tests passed (txcarrier, txrefuse, txprotect, meters, txc_glue, meters_glue, pwrfloor_glue, pwrcap_glue, cplload_glue, txpforce, txrefuse_glue, tuneoff, banddrive, bandfollow, fault, acall_glue, chanui_keyed), `web/test/oproto.test.js` 23 of 23, ARM syntax check 172 files, 0 with errors. `test_tune_glue` didn't build there; with its stand-ins added it passes. The full suite and the simulator: not run.
- 19 rules undone once each. 18 were caught by a failing test. The 19th, a second check of the calibration, changed nothing because `wset_in` already refuses it, so it was taken out.
- Changed on purpose in `test_txc_glue`: its blind-meter rows wanted the level at the cap. They now want it held at the start, then at the cap once a reading comes.
- Main loop: one table lookup per full result while a carrier is steady, 2.3 us on this computer with other jobs running. The floor's search runs once per band trim. The radio's own time: not measured.

## Found, not changed
- With forward between 0.05 and 0.08 W (the stock's own watts) the meter keeps the last SWR (`meters.c`). A forward detector resting there with high reflected power gives the SWR trip nothing new, and this protection leaves reflected power to it.

## Bench rows for @aramder (HF port, 50 ohm dummy load, each key-up with his OK)
Write down for each: stopped or not, the forward count, the supply volts.
1. Receive, no key-up: forward and reflected rest counts (the record's `now` word).
2. CW key down 3 s at step 10 on 160, 80, 60, 40, 30, 20, 17, 15 and 12 m. Expected: no stop.
3. The same at step 5 on 160, 40 and 12 m. Expected: no stop.
4. FM 3 s and TUNE 3 s at step 10 on 40 m. Expected: no stop.
5. CW text at 12 and 35 WPM, 20 s each, step 15 on 40 m. Expected: no stop.
6. USB speech with pauses of 2 s or more, 20 s, step 15 on 40 m. Expected: no stop.
7. "10 m and 6 m TX" on: FM on 28.5 MHz for 5 s at steps 1, 10 and 25. Expected: no stop, and the watts as in `fm10-power.md`. Write down the record's `first` word.
8. Row 2 on 40 m with the supply at 11.6 V. Expected: no stop.
These rows look for false stops. None makes the protection act: that needs the signal blocked inside the radio, or a forced case in a development build, which isn't written.

## Not sure
- 10 m FM's 14.5 W comes from one radio. A radio whose lowest level gives under about 0.2 to 0.6 W there, by its trim, would be stopped after half a second. Row 7 on a second radio settles it.

## Next
The build queue line, not queued: `fwrx tx-guards test_txprotect test_txcarrier test_txc_glue test_meters_glue test_pwrfloor_glue test_txrefuse test_tune_glue`. Then the merge check's full suite and the simulator.
