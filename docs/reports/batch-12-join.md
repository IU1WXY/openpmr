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

## Batch-12-join-3 (25 Dec; branch `batch-12b`; no radio, no key-up, no firmware build)
**1. `master` 193ab06b8 and `tune-range-2`** (12d5b4c4d), then 80 m's step 11 (0c32759a0, 09e3157ff) and what ends a tune for low power (58d9f8639, b0f73ec61). A tune, Hold TUNE and the sweep use CW's steps by power range. The power you set is still never raised. "Under 5.0 W: no auto tune" goes by the watts our meter needs, as before. On a band whose power table the user filled in, the tune runs at the table's watts at CW's step, on either range (`Pmr171Tuner_TuneFloor`).
**2. #318** (1aefbce83). On the PMR-171 narrow FM on 10 m takes the IF path for every source, a tune too; the edge is 30 MHz, read in one place (`txc_path_in`) by the key-up and by what is told of it.
- 10 m points marked "measure again" are read by nothing: the drive, the watts, the texts and the step kept beside them take `pwr_use()`. New case in `test_pwrfloor_glue`; `test_txc_glue`'s path test runs on both edges.
- "10 m FM: 15 W only" stays in the code, for a model whose edge is the stock's 28 MHz. On the PMR-171 nothing reaches it. The simulator's edge is 30 MHz now.
- 6 m narrow FM from the mic still goes by the BK4819 and its loop.
**3. The timer review is not done**: the job reached its size limit. The WSPR review's findings are another job's (`wspr-send-2`).

**Tests.** 131 host test programs read a file #318's merge changed: 130 pass (five needed the new calls in their stand-ins). The six tuner programs pass again on 58d9f8639. Web 906 of 906 before 1aefbce83's commit. `armsyn.sh` plain, dev and rx at b0f73ec61, since 98ee6d962: 68 files each, 0 errors. panelsim, with the stand-in it needed (16e153a48): host build 0 warnings, 257 of 257 scenes.
- **`test_pwr_b11` fails, and did at 98ee6d962 too**, against what the section above says. All 3,312 figures are AM in watts on a table the user filled in, where this build gives more than batch 11. That is `am-bench`'s change (the whole figure, not a quarter). The test counts AM as the same only for steps. It is left as it is: the coordinator decides whether its rule changes (counting AM on a filled table apart in its line 85: tried, it passes).
- 12d5b4c4d was committed and pushed with that test failing, by a script of mine that hid its exit code; mended.

## Next
1. The timer review (`~/.local/state/openpmr/reviews/review-tx-timer.md`): M1, a test of `OtherKey`, `SendLimit` and the tick's two lines in `pmr171_txprotect_glue.c`; M2, one case each with the timer at 65 for the sweep, the tune, KISS and Bluetooth's 3 min cap; L1 to L5 (manual 06, changelog, a note on the screen for the drop to step 10, the makefile guard).
2. The mic's sound on the IF path (pre-emphasis, limiter, 2.5 kHz, sub-tones, DCS) with a test for each source above 28 MHz: only the path is tested here. No sound code under `uhsdr/mchf-eclipse/drivers` names 28 MHz.
3. The changelog: test.15's own entry is on `release-15`. Once that is in `master`, only what is new since test.15 stays under "Not released yet"; here both are still in one list.
4. The build: `fwrx batch-12b test_pwrfloor_glue test_txc_glue test_tuner_glue test_txmove test_wattset`. Flash and RAM are not known until then.
