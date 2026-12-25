# batch-12-join: AM's mend, FreeDV's tail and the Morse filter with power in watts (25 Dec 2026)

Branch `batch-12` from `origin/watts` (8db45c8d1). Firmware at 600c3f76c; tests and lists at d932b99b4. No radio, no key-up, no firmware build, no pull request.

The rounds before fix-4: whole in this file at cd60703bc.

## Batch-12-fix-4 (25 Dec; whole in this file at cd60703bc)
The three tests that failed were gaps in the tests. `PAST_9=1`: sectors 8-11 carry code and tables, and the layout check fails a build with under 65,536 B free in bank 1. `make-update.py` and `release-files.sh` take such an image. From test.15 the cable works; from test.14 test.15 goes on first; a USB stick keeps the settings from both. `batch-12a` 142f11b7c merged. 194 host programs, web 889 and panelsim passed on c45a434bd.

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

The results of join-4's last full run (7c3b2f779) were never in this report; join-6's below replace them.

## Batch-12-join-5 (25 Dec; branch `batch-12c`; no radio, no key-up)
`batch-12b` holds a stray commit (f53c5130d, put back by 9a92f110c) and is not used again. The review of 4ac4da448: `review-batch-12b.md`, with the coordinator. That head built: 98,028 B free in bank 1 (the review's L6).
- **M1** (fcfa59723): a tune on the user's own power table runs at its step's drive, whatever power is set, on both ranges, and still under the watt protection.
- **M2** (fcfa59723): while the power is held under the tune's step no tune starts: "Tune: wait, PA cooling", before any relay moves, and an auto tune keeps its turn. On the link ERROR 9, detail 136.
- **L1** (fcfa59723, cd60703bc): a row of the watts table that isn't one gives no drive (`test_wattstab_bad`).

## Batch-12-join-6 (25 Dec; branch `batch-12c`; no radio, no key-up)
**The review's other Lows** (88afbe866, c480bfe00)
- **L2, in part.** The image ends with a word of its own (the linker script). A USB stick is written upwards after the whole erase, so a write that stopped leaves the word blank. It is read once, at the start. Without it there is no TX at all with that image: "TX off: firmware not complete", PTT_STATE 78. A spot written wrong before the end is not seen: that needs a CRC put into the file after the link, which is not built.
- **L3.** The long-sending note says "LONG TX: TAKE A BREAK SOON" where the BK4819 makes the FM (narrow FM from the mic on 6 m, VHF and UHF). Whether the hold lowers the power there is still not known; a power reading would settle it.
- **L4** is not mended here: `wspr-send-2` refuses a beacon that the hold would cut (`Pmr171TxProtect_DutyAhead`), so it comes with that merge.
- **L5.** The writer in sector 8 is looked at before an update or the rescue jumps into it: its stack, its first address, and an end that isn't blank. The rescue doesn't open without it, and the start goes on.

**`bias-offset` 38a0918e2** (merge a304b96b9, no conflict). Both percentages are 0. Its settings key is 64, as in the shared list. It broke one web test, "fix-344-5": the table's generator left out the bench image's row only when it wrote the file. Now it does so every time.

**Mends undone one at a time, in a copy.** Caught: 3 of M1's, 2 of M2's, 2 of L2's, L3's, L5's. Not caught: M1's `fl != 0u`. With the watt protection under the tune's need, `Pmr171Tuner_TuneFloor` is 0 already, so the guard is not reached there; no case that needs it was found. `test_pwrfloor_glue` has that case now.

**Tests**
- On a304b96b9: all 130 host programs whose rule or source reaches a file changed since cd60703bc pass, `test_pwrfloor_glue` 672,092 checks and `test_pwrcap_glue` 1,000,165 among them. `test_pwr_b11`, `_t13` and `_t14` pass with their argument `build/pwr_forms.txt`; the failures of join-4's last run were its script's, which left it out.
- On c480bfe00 (one name changed after the 130): `test_fault`, `test_rxlines`, `test_fwrescue` pass; `armsyn.sh` plain, dev and rx since 4ac4da448, 74 files each, 0 errors; `settings-rows-check.py` 0 failing.
- Web: only the files that read what changed, 183 of 184 at a load of 13; the one is "fix-344-5", and `settings-table.test.js` passes with its mend. **Not run:** all of web (it waits for a load under 6), panelsim, the layout check on an image with the end word.

## Next
1. The build queued as `fwrx batch-12b`: it says the room in bank 1 and whether the layout check takes the image with its new last word.
2. `origin/wspr-send-2` (0359a4e10 when this was written, no conflict in a trial merge with 88afbe866) once the coordinator says it is ready; then the host tests it touches.
3. All web tests on a quiet machine, and panelsim.
4. A review of L2's refusal and L5's look at the writer: both came after the TX review.
5. When `release-15` is in `master`: merge it, and put the changelog's newer lines under the version after test.15; compare known issue 41 with test.15's pages.
6. On the radio, never done yet: code run from sectors 8-11, the mic on 10 m, the long-sending note.

