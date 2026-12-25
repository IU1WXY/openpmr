# batch-12-join: AM's mend, FreeDV's tail and the Morse filter with power in watts (25 Dec 2026)

Branch `batch-12` from `origin/watts` (8db45c8d1). Firmware at 600c3f76c; tests and lists at d932b99b4. No radio, no key-up, no firmware build, no pull request.

## The merges
`freedv-tail` 489aa3b8b, no conflict. `cw-live` 99a45fead: the Makefile's test list. `am-bench` 7005dcd0c: five files, both sides kept; the manual's AM lines written anew. `batch-11` 52a5545ad: none. The mends: b2a11f75f.

## 1 to 4: AM's figure is its peak, what a key-up clears, AM's map, the unkey paths
Whole in this file at fc5483cf7. AM with a filled power table has more drive than before; the double clears of three filters are gone; only a power change while keyed meets the old map, for a moment and never over the new drive.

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

## Batch-12-join-2 (25 Dec; branch `batch-12b`; no radio, no key-up, no firmware build)
**1. `wspr-send` d13c69ea6, with `tx-timer-long`** (merge af089a9c8, then 9f7d6a5d3). Nine conflicts, both sides kept. `web/settings-table.js` was made again from `settings.c`.
- A beacon's power is the watts a key-up really sends (`Pmr171EepromCal_PwrShow`): the figure set, held by the band's most and the protections. The row says "37 dBm, 5W".
- Where those watts are only "about", or the power is a step, the last beacon's meter reading goes first ("by the meter"), else the "about" watts or the step's.
- PTT while a beacon only waits now transmits at once and turns the beacon off. Before, the first press only turned it off. A press from the beacon's key-up on, and in the moment after it, is still only the stop.
- What that changes besides: while a beacon waits, the app may swap the VFOs (it got "busy" before). A dial outside the WSPR window turns the beacon off, as before. An FT8 send that waits for its slot still takes the first press as a stop.
- `test_send_glue --wspr` covers both: 14,820 checks.

**2. `world-channels` 25588de2f** (merge 6e2ed3f0a). No conflict. `firmware/worldchan/` is in no firmware makefile, so nothing new is in flash. Its own checks: 15,013 in C, 48 in Python, 906 web tests with everything else.

**3. `fix-15-fm28-path` (#318) is not merged.** The job reached its size limit. The merge was tried at 6e2ed3f0a and undone: 17 files in conflict.

**Tests, on 6e2ed3f0a** (this file alone changed after it): all 104 host test programs that read a file changed since fc5483cf7 pass, `test_send_glue` among them; web 906 of 906; `tools/worldchan` 48; `armsyn.sh` plain, dev and rx, the 179 files the change reaches, 0 errors. panelsim rc=0 panelsim: host build 0 warnings, main build 0 new fork warnings and 0 in panelsim's own files, start-up 20 commands from the doc, 257/257 scenes pass. Flash and RAM cost: not known until it is built.

## Next: #318 into `batch-12b`, from 6e2ed3f0a or later
1. `git merge --no-ff origin/fix-15-fm28-path` (0ca37a67b). In code:
   - `txcarrier.c`: `txc_fm_hi` keeps `!in->dsp_sound` and takes #318's edge, `in->fm_hi_hz ? in->fm_hi_hz : TXC_FM_HI_HZ`.
   - `txcarrier.h`, `pmr171_txcarrier_glue.h`, `ui_configuration.h` (the `#error` list), `pmr171_uiapps_glue.c`, `test_txmove.c`: both sides.
   - `pwrtab.h`: #318's five `pwrtab_remeasure`/`pwrtab_in_use` parts, not its `pwrtab_am_hold_step`, which this branch removed.
   - `test_fmapp.c`: first unused id 1016, and `EEPROM_PMR171_PWRTAB_MARK` 995.
   - `pmr171_eepromcal_glue.c` `tx_factor`: this branch's `wattset_tx_factor`. The points marked "measure again" must stay unread there: every place that hands `pmr171_pwrtab` to the watts (`wset_in` first) has to take `pwr_in_use`'s copy, or 10 m reads points measured on the direct path.
   - `radio_management.c`, `test_txchain.c` and the documents: not looked at in detail.
2. The PMR-171's edge becomes 30 MHz, so `Pmr171TxCarrier_FmByChip` is 0 on 10 m. "10 m FM: 15 W only" (`wattset_fm10_refused`, `WATTSET_FM10_*`, `chip_step_dw`, `chip_top_dw`, code 2 of `PwrWBad`, its text in `pmr171_txprotect_glue.c` 391) then never applies on this model: take it out, or say what still needs it. `dsp_sound` is still needed on 6 m. The simulator's `Pmr171TxCarrier_NarrowFmByChip` (`stubs.c` 292) says 28 MHz: 30.
3. The mic's sound on the IF path (pre-emphasis, limiter, 2.5 kHz, sub-tones, DCS) with a test for each source, and the hold of 10 m FM in `txcarrier.c`.
4. Documents. Don't write that the protections are blind on the direct path: it's most likely the key-up record's raw figure that reads low, on every path; @aramder is asked. Known issue 4 and manual 05, for versions before #318: on 10 m the heat guard's lower step does nothing for narrow FM from the mic, because about 14.5 W is that path's floor, and #318 mends it; the watts shown on 6 m have not been checked against an outside meter. Known issue 4 also: on the IF path 10 m FM meets the two windows of stray signals (steps 8-9 and 13-14 at 12.0 V). Changelog: "Measured by @aramder".
5. From the TX review of `tx-timer-long` (nothing serious found), not done here: a test of the send limit's rules in `pmr171_txprotect_glue.c`; one case each with the timer at code 65 for the 60 s cap of the sweep, the tune and KISS, and for Bluetooth's 3 min cap; the words in manual 06 (step 10 holds until under 150 s of the last 5 minutes were keyed), the changelog, and a note on the screen for that drop.
