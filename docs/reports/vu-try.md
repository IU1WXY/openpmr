# vu-try: transmit on 2 m and 70 cm behind a switch in Settings, off by default

30 Dec 2026, branch `vu-try`, cut from 562f33bfe. No radio and no probe were used. **Not finished: the setting itself isn't built yet, so nothing in this branch can turn the switch on, and both bands stay shut.**

## 1. What is built
- **The runtime switch,** `vu_try_on` (`firmware/meters/vu_open.h`), 0 at every start. While it isn't exactly 1, the drive rows, the confirm bits, the mode table and 2 m's stray-signal rule all answer as before any step.
- **The image now holds two steps:** `PMR171_VU_OPEN` is 1 (70 cm, 435 to 450 MHz) plus a new bit 8 (2 m, 144 to 148 MHz), both narrow FM from the microphone, by the BK4819's own FM.
- **2 m has one level and no power control:** the one row 48 read, 3.28 W at 146.520 MHz and 12.0 V. No level, loop, power step or keyed move can write another. The next one gave 8.56 W.
- **Refusal 87,** "TX off: Settings, V/UHF transmit": said only where setting 638 is all that stands in the way. Everything else keeps its own words. 87 is the next free number in the project's list; it still has to be written there as taken.
- **A mend found on the way:** a key-up by the BK4819's own FM moved from 2 m to 70 cm was refused by the PA switch alone. The carrier's own lock now refuses it too.
- **Words:** 80 says "needs mic audio here" and 81 "narrow FM only here", since both can now be about 2 m.

## 2. Numbers taken on trust, not read
| Number | Taken as | Row that reads it |
|---|---|---|
| Reflected's counts a watt on 70 cm, `VU70_CHIP_REV_LINE` | forward's line | 13 |
| The same on 2 m, `VU2M_CHIP_REV_LINE` | forward's line | 14 |

- The build knows them by name (`VU_TRUST` in `VU_WAITS`). Forward's number typed in for reflected without that word stops the build, and `test_vu_waits` holds the list of names.
- Worked out from them: the least watts, 2.31 on 70 cm and 1.36 on 2 m.
- **Stray signals on 2 m,** row 48, 146.520 MHz, 3.28 W: ours -17.0 dBm, the stock's -5.0.
- **Not known:** 2 m's watts and stray signals at 144 and 148 MHz, at 13.8 V, and on any second radio. The tests take the band's ends as 0.78 and 1.17 times the middle, as the sideband path reads.

## 3. A radio that isn't like the one read (worked out by the test, not measured)
Antenna at SWR 1.1. "Ends" is the time from key-down to the 6 W stop.

| | 3 dB hotter | 6 dB hotter |
|---|---|---|
| 146.520 MHz | 6.6 W, ends at 1.1 s | 13.1 W, ends at 0.6 s |
| 147.990 MHz | 7.7 W, 0.95 s | 15.3 W, 0.5 s |
| 435.000 MHz | 9.5 W, 0.8 s | 19.0 W, 0.4 s |
| 440.000 MHz | not over 7.0 W | 13.9 W, 0.55 s |
| 446.000 MHz | 4.3 W, goes on | 8.5 W, 0.9 s |

- The stop is late because the meter reads high just after key-down, and the protection allows for it. **So the 6 W stop doesn't hold a hot radio to 6 W in its first second.**
- 6 dB colder on 2 m: 0.8 W, too weak to show a bad antenna, ended at 0.4 s with "too little power here".
- With the trip at 3 and reflected as assumed: SWR 3.2 ends at 1.1 s or sooner, SWR 10 at 0.2 s.

## 4. Tests on the first commit's files
Passed, each run by itself: `test_vu_open` at sums 0, 1, 7, 8, 15 and the file's own, `test_vu_ways` at 0, 1, 7, 8, 9, 15 and own (each with the switch off, then on), `test_vu_waits`, `test_txrefuse`, `test_txswitch` with `_2m` and `_70`, `test_txcarrier`, `test_txc_glue`, `test_vu2m`, `test_vu70` with `g` and `g2`, `test_meters`, `test_unknown_board` with the switch off and on, `test_keyup_ops`, `test_txpolicy`, `test_txchain`, `test_txrxswitch` with `_on` and `_open`. **Not run:** the full suite, panelsim, the web tests, the ARM syntax check and a firmware build.

Tests changed because they held the shipped image's old answers: `test_meters` and `test_vu70` (2 m now has a meter row for each path), `test_txrefuse` (the words of 80 and 81), `test_unknown_board` and `test_keyup_ops` (they ask the runtime switch).

## 5. For the reviewer
- CTCSS under the microphone's voice goes out as bit 1 was prepared. The brief shuts "tones"; I read that as the radio's own tones, which stay refused. If it means CTCSS too, it needs a refusal.
- `VU2M_CHIP_PA36` is the one word let through the BK4819 driver that isn't the stock's.
- The driver's bias on 2 m is lowered in the switch's glue (`Pmr171TxSwitch_DriveOps`). No test holds that line yet.

## Next
1. **The setting, id 638, in the store and the table.** `EEPROM_PMR171_VU_TRY` 638, a UInt8 with default 0 and range 0 to 1, in `ui_configuration.h` and `.c`. A row "V/UHF transmit", Off / Experimental, after "PA throttle from" in `firmware/settings/settings.c`, with `ST_R_VU_TRY`, and `web/settings-table.js`, `test_settings` and `tools/settings-rows-check.py` with it.
2. **A glue file, `pmr171_vutry_glue.c`,** the only writer of `vu_try_on`. Turned off while keyed on either band, it unkeys first and clears the word only in receive. Clearing it while keyed would take the protection's V/UHF rules away.
3. **On only from the radio's screen.** In `row_set` (`pmr171_uiapps_glue.c`) any value but 0 is refused, with words that say to do it on the radio, unless the screen's own second press set it. The callers are `Pmr171UiApps_RowSetLink`, `Pmr171UiApps_RowSet`, `pmr171_menu_glue.c`, `pmr171_cat_glue.c` and `pmr171_uikeys_glue.c`. CAT's raw store write (`cat_driver.c`, near line 930) refuses id 638 with any value but 0.
4. **The warning page,** in the brief's words. The firmware update's question (`pmr171_uiapps_glue.c`, near line 2676) is a page of its own and may serve as the pattern; a turn of the knob must not be able to answer it.
5. The guide mark on watts and SWR, and the page with the last V/UHF key-up. Look at `meters_vu_uncal` and `meters_txlast_*` first.
6. Tests: the glue's 0x36 word and bias on 2 m, off while keyed, every way to set 638 without the screen, broken copies of each guard, panelsim.
7. The words: manual 04, 05 and 06, known issues, README, CHANGELOG under test.17, `web/test/oproto.test.js` for 87.
8. `newstatics.py`, `armsyn.sh` (plain and `dev`), the `fw` line in the build queue, then the draft pull request.
