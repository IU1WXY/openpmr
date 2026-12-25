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

## Batch-12-join-4 (25 Dec; branch `batch-12b`; no radio, no key-up, no firmware build)
**1. Flash room** (7bde018b8). To sectors 8-11: the FT8/FT4 decoder, the DSC, NAVTEX and fax decoders, and the receive side of `Pmr171Dec_Tick` with `push_rec`. 32,050 B by 3c1b73645's symbols, so about 98,000 B free in bank 1 is expected; not known until the build says. All run from the main loop in receive only. SSTV's send tick was split off and stays in bank 1, for it ends a key-up. Not moved: `Pmr171Js8_Run` (it arms JS8's answers), `Pmr171Ft8_Tick` and `Pmr171CwText_Poll` (they send), `Pmr171UiKeys_Poll` (it reaches the store), `row_set`, `UiDriver_Init`.
**2. `test_pwr_b11`** (fba2d27b3). AM in watts on a filled table is counted apart: 3,480 figures, 3,312 more than batch 11, 0 over the drive batch 11 gives a CW carrier for the same figure (AM peaks at the drive itself, as CW does). AM's drive raised by 3 % once: 3,282 over, it fails.
**3. The timer review** (39d38baf7, 887f4eae6).
- M1: `test_meters_glue` runs the send's own limit through the glue: refused in TX and with TUNE, CAT PTT or PTT held, dropped when one comes, one key-up only. M2: a 10 min timer in the sweep, the tune, KISS and Bluetooth. 17 rules undone one at a time, 17 caught.
- The tune's own limit is 40 s at most, so no TX timer reaches it; its 60 s cap is tested past that limit.
- L2: "LONG TX: STEP 10 AT MOST" shows while long sending holds the power ("POWER TO LOWEST" where the radio isn't in steps). In steps only when your step is over 10; in watts always, since the step behind them isn't kept.
- L1, L3, L4: manual 06 and the changelog. L5: only the WSPR sender may ask now. L6 is `wspr-send-2`'s.
**4. `fdv-mend` 5ec0aab02** (583225ecb; one conflict, the changelog, both sides kept) and the roadmap's goal for sending. `test_voicelim` reads 20 runs of noise together at each level, and the frames in step only without noise. With the limiter off, and with a lower drive in its place, it fails. Its known issue is 41 now, "fixed in the version after test.15". No pushed branch has a 41, so test.15's own page was not seen; 38 to 40 are copied from `origin/release-15`.
**5. The mic on 10 m** (7c3b2f779). `test_voicelim`: at 28.0 to 29.7 MHz the mic's narrow FM takes the IF path, and a 1 kHz tone into the mic swings the I and Q 2,229 Hz loud, 223.0 at a tenth, 111.6 at a twentieth; 0 from a silent mic. 3 breaks, 3 caught. The codec and the mic's wiring are not covered.
**6. `release-15`** isn't in `master` yet, so the changelog is not split.

**Tests.** Each program named above passed on the tree its commit was made from, and with them `test_fxdec` 1,249, `test_decrx`, `test_dsc`, `test_navtex`, `test_wefax`, `test_fmdev`, `test_modekey_glue`, `test_undercover`, `test_pwrcap_glue`, the 13- and 14-build power comparisons, and for `fdv-mend` `test_fdvair` 56, `test_fdv700` 419, `test_fdvtail` 6,039, `test_digsend` 1,324, `test_rttytx` 100, `test_txc_glue`, `test_txpeak` 540, `test_ambench` 1,400. `armsyn.sh` plain since 3c1b73645, on fba2d27b3: 171 files, 0 errors (only tests changed after it).
**Still running at the job's end, on 7c3b2f779:** every host test whose rule names a changed file, web, `armsyn.sh` plain, dev and rx, then panelsim. Their results are not in this report: Next, 1.

## Next
1. Read `~/.cache/tmp/b12j4/final.log`, `ps.log` and `q.log`. When all pass, `q.sh` puts `fw batch-12b test_meters_glue test_voicelim test_dec_glue test_btcat` in the build queue itself; else `q.log` says it didn't. The build says the room in bank 1 and whether the layout check takes what moved.
2. Then the joined TX review, by someone else.
3. When `release-15` is in `master`: merge it, and put the changelog's newer lines under the version after test.15; compare known issue 41 with test.15's pages.
4. `wspr-send-2` after its next job and its review.
5. On the radio, never done yet: code run from sectors 8-11 (FT8, DSC, NAVTEX and fax received), the mic on 10 m, the long-sending note.
