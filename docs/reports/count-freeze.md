# count-freeze: going back to test.14 or test.15 keeps the settings

Each save now writes the entry count as 1013, test.14's own, whatever the highest setting id is. test.14 and test.15 load every default when the count is above their own, and save those over the user's settings. The count stays at 1013 for all of 1.x (`PMR171_STORE_COUNT`). Tested on a computer, not on a radio.

## What differs
The three settings tables, compiled for the radio and compared as numbers: 662 rows in test.14, 663 in test.15, 669 here. Only the rows marked * have another range or default. For the rest, each changed line that names a stored value was read in the code.

| Setting (id) | Saved here | test.14 | test.15 |
|---|---|---|---|
| *Power in watts (989) | bit 15 and the watts | out of range: the step (10) | the same |
| Power step (10) | the step set, or one under the watts in every band and mode | that step, no more drive | the same |
| *Low power (996), default 1 here, 0 there | 1 after any power set here | kept: the step isn't raised to the tuner's lowest | the same |
| *100 % means 20 W (1014), Power set by (1015) | 0 or 1 | not read | not read |
| TX lock (169), TX range (490), region (433) | as set | kept | kept |
| Watt protection (673), SWR trip (426), PA temp limit (878) | as set | kept | kept |
| *TX timer (437) | 62 to 65: 2 to 10 min | 60 s; 40 to 60 s and off kept | the same |
| VOX (506), Tune power (313), own compressor (655) | as set | kept | kept |
| *Hold TUNE (1013) | 0 or 1 | not read | kept; about 5 W there, 7 W here |
| **10 m and 6 m TX (1012)** | on as 0x81 | **off** (as 1: FM voice on 10 m at about 15 W at any step) | **off** (the same fault) |
| **TX audio from (5)** | USB I/Q as 0x84 | **mic** (as 4: full drive at any power set) | **mic** (4 is safe there) |
| **Antenna tuner (566)** | on as 0x81 | **off** (as 1: tunes with 9 to 12 W on 20 and 17 m) | **off** (1 is safe there) |
| **Compressor level (167)** | OFF as 0, and 1 in id 500 | **0** (as OFF: no limit on loud audio) | **0** (sounds as OFF does) |
| *A-CALL mode (675) | 3, HELL | CW | CW |
| *Power table marks (995), channel in use (1016 to 1018) | as set | not read | not read |

The four in bold are why the count alone wasn't enough: test.14 or test.15 would have sent more, or with less protection, than here. Both read a value the same way, so what is out of range for one is for the other. Here nothing changes: each is read back as it was, and an older version's own values still load.

What an older version saves replaces these. After coming back here, the tuner and 10 m and 6 m TX stay off until switched on. A radio started here and never saved still has the older count.

## Left as it is
- **Regional in test.14** doesn't refuse a mode that is too wide for part of a band; test.15 and this version do. No stored value can change that: the default, Filters, is wider still.
- **test.14's and test.15's faults** that hang on no setting come back with them, as before (known issues 32, 35, 43).
- **10 m power table points** measured in test.14 after going back aren't marked again when you return: the mark is set once.
- **From test.15 to test.14** everything still starts at its default: test.15 writes 1014.

## Tests
- `run-stepback` (new; `make test` runs it): 90 stores saved by this version's own code, loaded by this version, test.14 and test.15, each with its own rows, load and store code, unpacked from its tag. 0 checks failed in each.
- `test_pwr_t15` (new) and `test_pwr_t14`: 9,660 powers in watts and 25,200 steps saved here give no more drive there. The steps now have a check of their own for it.
- `test_save_result` 23 of 23 (a later store with the count 1013 added), `test_pwrfloor_glue` 1,729,700 checks, `test_pwrcap_glue` 1,227,812, `test_pwr_b11`, `test_calhold`, `test_chanui_keyed`, `test_fmapp`, `test_restart_save`: 0 failed.
- `test_store_ids.sh`: 12 broken headers, each refused for its own reason, and three free ids that pass.

Each line undone in a copy of the tree, exit codes (1: the test ran and failed):
- `run-stepback`, by the program for test.14 / test.15 / here: the count 1 / 1 / 1; USB I/Q, the tuner, 10 m and 6 m TX and OFF as they were stored before, each 1 / 1 / 0; each value read back here, and OFF read back, 0 / 0 / 1; the watts' mark 1 / 1 / 1.
- In the test itself, Low power saved off: 1 / 1 / 1. One step's figure made 10 % lower here: `test_pwr_t15` 1. This version refusing a count above its own ids: `test_save_result` 1.

## Look at
1. The tuner and USB I/Q would be safe in test.15, but come back off and on the mic there too.
2. `docs/public/release-notes-test15.md` is corrected: test.15 to test.14 starts at defaults. The published page still says the settings stay.
3. `tools/check-store-ids.py` now takes the free ids under 432 and refuses 7, 330 to 353, 553 (but for its own name), 672, 674, 876 and 990 with the reason. Id 500 is used, for the compressor's OFF.
4. Not done on a radio: set TX lock on, region, TX range, Watt protection, SWR trip and 5 W, and switch off and on. Put test.15 on and read them: the same, a step for the 5 W, the tuner and 10 m and 6 m TX off. Put this version back and read them again.
