# batch-12-join: AM's mend, FreeDV's tail and the Morse filter with power in watts (25 Dec 2026)

Branch `batch-12` from `origin/watts` (8db45c8d1). Firmware at 600c3f76c; tests and lists at d932b99b4. No radio, no key-up, no firmware build, no pull request.

## The merges
`freedv-tail` 489aa3b8b, no conflict. `cw-live` 99a45fead: the Makefile's test list. `am-bench` 7005dcd0c: five files, both sides kept; the manual's AM lines written anew. `batch-11` 52a5545ad: none. The mends: b2a11f75f.

## 1. AM and the watts
- **The brief and the code differ.** On the built-in table the figure was already AM's peak. The quarter was only on a band whose power table the user filled in.
- Built-in table: AM's level was 0.976 of CW's drive, the old modulator's. The new envelope peaks at the drive itself, so it is 1.0. With 0.976 left, the peak had 2.5 % more drive than asked for.
- Filled table: read at the figure, not a quarter, at 0.875 of FM's drive, as CW. **That is more drive than before in AM there**: the changelog and the manual say so.
- The tuner's lowest step in watts on a filled table is no longer four times the figure in AM.
- **A tune in AM** is a plain carrier at TUNE's 1.037, but took AM's level. It takes TUNE's now.
- The limiter's 1.037 never touches AM: with it and without it the output is the same to the bit (`test_voicelim`, which now runs AM through its own map).
- The 20 W hold, the watt limit and a protection's step hold the peak (`test_wattset`, `test_pwrtab`). While keyed, watt protection still sees the average: AM's carrier, about a quarter.
- The map's supply is now the one the watts are worked out with, as read in receive.
- By the model (CW readings of the second test radio, power range 1), 20 m. Peak and carrier in W, no reading in AM:

| Asked | 12.0 V: peak, carrier | 13.8 V: peak, carrier |
|---|---|---|
| 1 W | 0.94, 0.26 | 0.85, 0.23 (under step 13 the readings are 12.0 V's) |
| 5 W | 5.00, 1.34 | 4.66, 1.20 |
| 10 W | 9.45, 2.69 | 9.68, 2.35 |
| 20 W | 15.01, 4.10 (the band's most) | 18.21, 4.70 (the band's most) |

- The same on every band with readings: the peak within -13 and +6 % of the figure at 12.0 V (-20 at 13.8 V), the carrier within 1 dB of a quarter. A full tone gives 90 to 96 % on 20 m.

## 2. What a key-up clears
- Three filters were cleared twice: the voice filter, the Hilbert pair and the EQ. `voice-limiter`'s clears stay, `am-bench`'s three and their two functions went; its own start (the block held, the gain, the 5 ms rise) stays. None is lost: `test_voicelim` and `test_ambench` key up after a loud over.
- Counted in the ARM code: 108 instructions of our own, and about 4.5 KB cleared. The C library linked here (nano) takes 4 instructions a byte: about 18,000 in all, plus the ALC's delay (1,280 bytes, not counted). The double clears were about 9,000 more. A block has 266,667 cycles. Not timed.
- FreeDV's tail: the same clear ends the tail and empties both buffers, so a key-up inside it starts clean (`test_fdvtail`).

## 3. The map AM uses
- The factor is written in two functions, both in `radio_management.c`, and the map is made after each: at the end of `RadioManagement_SetPowerLevel`, and at a move while keyed. A figure, a channel, the app, a step, a key-up and a protection's cap all go through the first. `test_ambench` stops building if a write is added.
- **The old map does meet a new factor for a moment**: while the new map is made (time not measured) and for the 2 ms the limiter holds. Its peak is never over the new drive. Going from step 25 down to 5 W the carrier is 0.06 W in that time instead of 1.34, by the model. Only a change while keyed does it. Not changed.

## 4. Unkey paths
The other branches add none. Unmarked, so TX ends at once, as before: CW's generator and typed CW, RTTY, PSK, packet, FT8, JS8, Olivia, the decoders' sends, the voice keyer, a USB keyboard, the app's stop and lost link, and two in `ui_driver.c` (8015, 8667).

## Later rounds, in short (whole in this file at f643025e2)
- After the review: USB I/Q in FM counts as TUNE does; our own sends stop at 1.037 of the step's amplitude; Hamlib's "no such row" is code 3 only; SPECTRUM's centre is the points' true middle, and `RX_HALF_BIN=no` goes with every image from ba56bbf13 on; 4 m is a band of its own for watts, steps only, its TX off.
- The last joins: 10 m FM goes by the path that carries the key-up; the two 60 m readings at 13.8 V fit the table within 0.34 dB, on the safe side, and 0.13.
- Finished and joined: `tx-guards`, `region-plans`, `stock-back-12`; "about 5W" for a channel is asked with a figure of its own.

## Batch-12-fix-4 (25 Dec; no radio, no key-up, no firmware build)
**1. The three tests** (e803a4927). All three were gaps in the tests, not faults in the firmware.
- `test_unknown_board`: `unkboard_forced.c` builds `rfp_board.c` a second time under other names, and `stock-back-12` had added `rfp_board_saved_match` without its other name there. The unknown-board image is not hit: it builds `rfp_board.c` once, with a flag (`tools/build-uhsdr.sh` 313), and `unkboard_forced.c` is only in the host test's recipe.
- `test_usbq` now also checks that a closed port tells the update question which port went.

**2. `PAST_9=1`** (31c422db4, f8c8e81dd).
- 9 checks of 38 in `bank2-negtest.sh` failed with it, and all nine were old expectations: four wanted the closed layout's limits (SECTOR10, BIG, FLOOR and B2_ROOM at sector 9 and 24 KB), five the line printed when the environment opened 10-11. None found a fault. The four run on a copy of the check with `PAST_9=0` now, the rest on the check as it is.
- `BANK2_PAST_9` is gone: nothing in the environment can loosen the check of a release.
- **Room**: `tx-guards`' image, watts in it, had 22,488 B free in bank 1, so 65,536 needs more than the setting. To sectors 8-11 go FreeDV 700D's packed codebooks (43,624 B), the start-up tables (7,808), the WSPR decode (about 5,700) and `decrx_feed` (about 6,600), by their sizes in that image: about 63.7 KB. In it no interrupt handler reaches any of them by direct calls, and none reaches a store write. **What this image leaves free is not known until it is built**; the layout check fails the build under 65,536.
- `make-update.py` and `release-files.sh` read `PAST_9` and take an image past sector 9 with no flag when it has the OpenPMR model mark. A file with no mark (the stock V3.7.7), or a tree with `PAST_9=0`, is refused with that reason; `--past-9` still allows it. Both print what the release notes must say, with the releases named.
- The update path:

| From | Cable | USB stick |
|---|---|---|
| test.15 | goes: `web/test/serial-update.test.js` 765, `pmr171/tests/test_fwupdate_cli.py` 676; the radio's writer `test_fwwriter.c` 638-644 | settings kept |
| test.14 | refused before anything is sent, in words that say to put a release on first: the same tests, 757 and 665. **test.15 goes on first** | settings kept |
| test.13 or older | refused | settings and keys lost, unless test.14 or test.15 was started once |

- "Settings kept" is `test_flash_store.c`'s new case: a store as test.14 and test.15 leave it, then an image over all of 10-11; the first start reads the same settings, erases nothing and saves on.
- Sectors 0, 14 and 15: the writer's and the flash guard's limits are not touched (`test_fwwriter`, the layout check's guard rule). A stick writes from sector 1, and the tools refuse a file past sector 11.
- The app's other way in, the chip's USB updater (`dfu.js`), still stops at sector 9, so it can't put this version on. The page says to use the cable or a stick.

**3. `batch-12a` 142f11b7c merged** (c45a434bd), 13 files in conflict. AM keeps batch-12a's limit and its carrier at half the drive where there is no table, with this branch's watts. Known issues and the README tell what test.14 does and what the next build mends; the manual tells what this version does. The manual said our own sends may reach 1.25 times the step's amplitude; it is 1.04 since e62f81f08, and now says so.

**4. Tests**: on the firmware of c45a434bd (c20104c8e adds this file only): 194 host test programs, every one that reads a file changed since f643025e2, all pass (`test_ambench` run with its readings file, 1,400 checks); web 889 of 889; `pmr171` update and protocol 78; `make check` exit 0; layout negative tests 38 of 38; at 31c422db4 `romtab-negtest.sh` 19 of 19, make-update 25 of 25, release-files 15 of 15. `armsyn.sh` plain, dev and rx: 752 files each, one error, the same each time: `js8_tables.c` isn't there, a file only the build makes. panelsim rc=0: panelsim: host build 0 warnings, main build 0 new fork warnings and 0 in panelsim's own files, start-up 20 commands from the doc, 253/253 scenes pass.

## Next
1. The build: `fwrx batch-12 test_flash_store test_fwwriter test_ambench test_voicelim test_wattstab`. If bank 1 is under the floor, the next to move are the FT8 decoder (`fx_dec.c`, about 13 KB) and `FilterPathInfo` (4,224 B), once who reads it is checked.
2. On the radio, never done yet: code and tables run from sectors 10-11 (WSPR, RTTY and FreeDV 700D received), the update by cable from test.15, and by stick from test.14, settings and channels kept.
3. The release notes name test.15 as the first that can write this size over the cable: it has to be out first.
