# recall-keyed: no channel settings applied while keyed (review-251b R7, R8)

Branch `recall-keyed` from `chan-txoff` (8fda2588). Fix: e5fbba64. File: `uhsdr/mchf-eclipse/drivers/pmr171/pmr171_chanui_glue.c`. Lines below are on 8fda2588 unless marked.

## Paths that ran a recall or a channel step keyed (before the fix)
1. Panel keys in channel mode or the list (UP, DOWN, LEFT, RIGHT, MENU, the knob press, A/B): keys_glue.c:275 queues them with no TX check; `Pmr171ChanUi_Tick` (glue:435-445) ran them, and chanui.c step, edit and list paths return `CUI_A_RECALL` (chanui.c:317, 337, 362, 388, 400, 514) or `CUI_A_LEAVE`.
2. The knob and a link's KEY turns: keys_glue.c:427 sends them to `Pmr171ChanUi_Turn` with no TX check; glue:447 stepped channels.
3. BAND held in VFO mode: keys_glue.c:275, then glue:438 `save_vfo()` ran keyed (what it reads in split TX was not traced), and the list close made `CUI_A_ENTER` for RX.
4. The list up at key-up: glue:413-418 closes it and holds its act until RX. Already right.
5. CAT 0x42 (channel mode): refused in TX (glue:427), but not in the window where PTT is asked and the switch has not run.
6. Scan: a PTT stop during a priority look (not HOLD or HANG) retunes to the scan's channel (scan.c:32-34); glue:387-390 then set the mode and frequency. Keyed if TX was on when the tick ran; the main loop order (ui_driver.c:8457 Tick, 8460 PTT handler) leaves it possible.
7. Oproto and the link carry no channel recall of their own (no chanui call in oproto.c); the link reaches channels only through 2.

## What each applied setting does keyed
- `set_mode` -> `RadioManagement_SetDemodMode` (radio_management.c:2019): no TX check in the lines read (2019-2060); it changes the codec, CW translation and the mode. Acts keyed.
- `set_filter_path`: `AudioDriver_SetProcessingChain` with no TX check in the glue (glue:113-121). What the chain does in TX was not traced.
- `set_tones`: sets the CTCSS generator directly (glue:96-103): acts keyed.
- `set_split`: writes the other VFO's dial (the TX VFO in split) first, then `UiDriver_SetSplitMode` refuses keyed (ui_driver.c:1428-1430): the TX VFO changed, the split state did not.
- `RadioManagement_SetPowerLevel` (radio_management.c:656): no TX check in its first lines (656-684). Whether the new level reaches the drive mid-TX was not traced.

## Fix (e5fbba64)
- Keyed is `ts.txrx_mode == TRX_MODE_TX || ts.ptt_req`. Keyed and not scanning, the Tick drops queued channel keys and knob steps and shows "Channel keys do nothing in TX" at RX. Refused, not held: a knob turned in TX does not jump channels later.
- The list close's held act, and CAT 0x42, now wait on keyed (was TX only).
- A scan stop's retune that comes in TX is kept (`sc_held`) and applied at RX: the radio stays on the frequency and mode it keyed on. One that comes with the key-up only asked (RX, `ptt_req` set) lands at once, before the switch: the hold is on TX only (review-260 R3; recall-keyed-4 relies on it).
- #251's TX-off unkey (radio_management.c:994-1029) and its reason are unchanged.

## R8: split channel after the TX-off unkey
Traced on 8fda2588: keyed on split, the recall wrote the new TX frequency into the other VFO, split could not change, the move was refused and unkeyed with `df.tune_new = df.tune_old`, and the move to the channel is skipped in split (1027). The radio was left with the new channel's mode, tones, power and TX VFO, the old split state, and `on` naming the new channel: a mixed state. The RX frequency SwitchTxRx's RX branch then sets in split was not traced. After e5fbba64 no recall runs keyed, and no glue path changes `on` keyed (recall, restore and `chanui_scan_on` all wait), so the `chan_off` branch is no longer reached from channel mode. It stays as a guard. No separate R8 fix or test.

## Tests (on e5fbba64)
test_chanui 0 failed; test_memmap ok; test_txrefuse ok; test_txchain 0 failed; test_txmove ok; test_scan ok; test_modeset_glue ok (it extracts `set_mode` from this file).
test_chanui_keyed (6f23a5bb): the glue's Tick, key queue and `scan_tick` cut out by the Makefile, with the real chanui and channel store, 5 cases. Keyed, channel keys and the knob change no mode, frequency, filter, tone, TX VFO, power or channel, and the note shows at RX; BAND held saves nothing; the list close waits for RX (past the key-up's asked window) and recalls once; CAT 0x42 is refused; a scan PTT stop's retune in TX is applied once at RX. On 8fda2588 (e5fbba64's parent, checkout `recall-keyed-pre`): 23 checks failed, in all 5 cases. On 6f23a5bb: 0 failed; test_chanui 0 failed, test_scan ok, test_txmove ok.
- Found by the test: a key in the asked window (PTT asked, the switch not run) is dropped and its note drawn at once (the draw waits on TX only), so it shows before the TX screen and not again at RX. The test keys in the order asked, TX, RX; whether an unkey passes through "asked" with RX was not traced.

## The note in the asked window (recall-keyed-3)
- Fix (cb87924a): the Tick's draw waits on `ts.ptt_req` too (pmr171_chanui_glue.c:472), so a key dropped in the asked window shows its note at RX, once, whatever the order (asked, TX, RX, or asked and refused).
- Traced: an unkey never passes through "asked" at RX. `RadioManagement_Request_TxOff` clears `ptt_req` (radio_management.c:2269), the unkey sets only `tx_stop_req`, and every refusal path clears `ptt_req`. `ptt_req` stays set at RX only while the tuner holds a key-up (fix-104-1, radio_management.c:2303-2304, 2318): keys are dropped and the channel screen does not redraw until that ends.
- A key-up asked and refused (TX disabled, TX lock) drops a key pressed in that tick, with the note, though no TX followed.
- CAT 0x42 keyed: the dispatcher sends its echo before the request reaches the Tick (cat_dispatch.c:412-417), and the Tick clears it with no note: the client gets the echo and no reason. Changed by recall-keyed-4: it now runs at RX.
- test_chanui_keyed case "key in the asked window" (09055cdb): 5 checks failed on 09055cdb (before the fix); on cb87924a test_chanui_keyed 0 failed (6 cases), test_chanui 0 failed, test_scan ok, test_txmove ok. Firmware build not run.

## Review-260 (recall-keyed-4, fix 21549b81)
- R1 fixed: `RadioManagement_HandlePttOnOff` holds a key-up asked during a scan's priority look, before `SwitchTxRx` (radio_management.c:2299-2307), through `Pmr171ChanUi_PrioLook` (glue:274) and `scan_ptt_returns` (scan.c:32, the test `stop()` uses to go back). The next 10 ms Tick sees `ptt_req`, stops the scan and retunes to its own channel at RX (glue:400); the next handler pass keys on that channel's frequency, mode and TX row.
- Mic PTT: the line's interrupt (uhsdr_main.c:134, pmr171_pttpin_glue.c:90) calls `RadioManagement_Request_TxOnLine`, which only sets `ptt_req`; CAT, VOX, keys and apps do the same, and all key up in this handler (ui_driver.c:8329, 8354). Same route, same hold.
- The hold ends when the scan stops (the next Tick; `PrioLook` needs `cui.scanning` and a phase other than idle), on `Request_TxOff`, or with the mic's PTT let go (dropped, as in the tuner's hold). It is checked again on each pass, so it can't outlast the scan. Key-ups that call `SwitchTxRx` directly (TUNE, the SWR sweep, the tuner's own) are not held; whether a TUNE press during a look stops the scan first: not checked.
- R2 fixed: CAT 0x42 keyed waits and runs once at RX, the last one asked (glue:455); refused with UHSDR's menu up, as before.
- R3: comments at glue:400-403 and 434-436 now say a scan return waits only in TX and lands at once with the key-up asked; code unchanged. Whether the tuner checks its match again after that move: not known.
- R3, a move in TX: fixed, `Pmr171ChanUi_FreqMoved` clears the held scan return when it moves (glue:285). Whether its callers run in TX: not checked. The note after a refused key-up: left as it is (known).
- Before (fafd02d3's sources, the new tests): test_pttwait 6 checks failed (a look did not hold VOX, CAT, other or mic key-ups; mic let go). test_chanui_keyed, on fafd02d3's glue with the one-line `PrioLook` added so it builds: 3 failed (CAT 0x42 keyed 2, move in TX 1). The cases "scan return with the key-up asked" and "priority look, real scan step" (scan.c's own step linked as `scan_step_real`) pass there too: the glue already retuned at once with the key-up asked; the fix is the handler's hold.
- On 21549b81: test_chanui_keyed 0 failed (9 cases), test_pttwait 0 failed, test_chanui 0 failed, test_scan ok, test_txmove ok, test_txrefuse ok, test_txchain 0 failed, test_tune_glue 0 failed, test_modeset_glue ok, test_txc_glue ok, test_vupower ok. Firmware build not run (the coordinator builds).

## Review-260b (recall-keyed-5, fix 5238e9d8, test fix 950964a2)
- Finding 1 fixed: `start_tune` refuses while a scan runs, "Tune: stop the scan first", moving nothing (tuner_glue:359-360). Placed in `start_tune`, not at tuner_glue:474 as the review said, so the long TUNE press, CAT 0x21 data 2 (`CAT_CTL_TUNE`) and the auto trigger all hit it, and test_tune_glue's cut-out drives it. The note text is a choice: no refusal note for a scan existed, so it goes out as the other refused tunes do (`say`); no TXR wire code was added.
- Finding 2 fixed: the PTT handler holds every key-up while a memory scan runs, or a band scan is in its look (`Pmr171ChanUi_KeyUpWait`, glue:279; radio_management.c:2303). The next Tick stops the scan and, at RX, recalls the channel by the channel recall's path (glue:411, 423): tones, split, power, TX row. A look's return is then that recall, not a retune as well. In TX (only reached by a path that skips the handler) the retune waits as before and nothing more is applied.
- Finding 3 fixed: a move made in TX or with the key-up asked drops a held CAT 0x42 (glue:293).
- Finding 4 (rank 3) fixed: any real move clears the held scan return, band scans included (glue:292).
- Finding 5 (rank 3): the VFO-state cases it asked for are added (c_cat_moved, c_scan_moved_vfo). Not covered: the real `set_mode` with `ptt_req` asked, and the main loop's order (handler before Tick); both stay stubbed.
- On 950964a2 (recall-keyed-5, review-260b: no tune start while a scan runs; a memory scan's PTT stop recalls the channel in full; a keyed move drops a held CAT 0x42 and a band scan's held return): test_chanui_keyed, test_pttwait, test_chanui, test_scan, test_txmove, test_txrefuse, test_txchain, test_tune_glue, test_modeset_glue, test_txc_glue, test_vupower and test_tuner all passed (12 of 12). Before the fix (the new tests on 177aeae1's code): test_tune_glue 2 checks failed, test_chanui_keyed 7. The firmware build was not run.
- A slip: the before runs (two test binaries) ran while a merge check ran in check-226; every later run waited for none.

## Review-260c (recall-keyed-6, fix a0ac130f, test fix f77f75fb)
- Finding 1 fixed as the review gave it: a memory scan's full recall is followed by `chanui_scan_on` (glue:426), so a PTT, signal or key stop of a memory scan started from the VFO keeps the channel's TX row in force (`on_scan`); in channel state nothing changes.
- Finding 2 fixed a little differently: `full` also needs the channel in use (glue:413), not only the retune's guard. One condition then covers both lines: a channel emptied during the look gets the retune back to the scan's own frequency and mode, and no recall that would stop part-way.
- Finding 3 fixed as given: a keyed move while a tune runs (the SWR sweep's steps, swrsweep_glue:95) no longer drops a held CAT 0x42 (glue:294). A dial or CAT move during a tune no longer drops it either. The Doppler step (sat_glue:249) is not changed: whether it runs keyed was not checked.
- Not done: finding 4 (defer the full recall of a PTT stop in TX to RX) changes what c_scan_stop asserts ("a PTT stop recalls nothing more") and is more than two lines; finding 5 needs no fix. Both left for the next review.
- Finding 6: the new cases c_scan_vfo_txoff (VFO-state memory scan on 9 with TX off then on, stored power 4: TX row and `ts.power_level` after the stop), c_look_gone (5 emptied during the look: back to 5's frequency and mode, not 9's TX row or power) and c_cat_sweep. Not covered: the handler with the real `KeyUpWait` (test_pttwait still stubs it).
- Tests: On f77f75fb (recall-keyed-6, review-260c: a memory scan PTT stop from the VFO keeps the TX row; a look return to an emptied channel retunes to the scan's own; the sweep's keyed steps keep a held CAT 0x42): test_chanui_keyed (15 cases), test_pttwait, test_chanui, test_scan, test_txmove, test_txrefuse, test_txchain, test_tune_glue, test_modeset_glue, test_txc_glue, test_vupower and test_tuner all passed (12 of 12). Before the fix (the new tests on 8f392d3c's glue): test_chanui_keyed 3 failed; failing cases: memory scan from the VFO, PTT stop, look return, the scan's channel emptied, CAT 0x42 keyed, the sweep's step. The firmware build was not run.

## Review-260d (recall-keyed-7, tests 06411ef0, fix 7cf3b846): one rule for key-ups during any scan
- Rule: `Pmr171ChanUi_KeyUpWait` is `cui.scanning` (glue:292), so the PTT handler holds every key-up while any scan runs. The next Tick stops the scan at RX (scan_tick, glue:423-446): it names one channel, recalled in full (frequency, mode, tones, split, power, TX row), or none, and then `scan_vfo` (glue:195) leaves the scan's own frequency and mode with no TX row, split off and the VFO's own tones and power. Finding 1: a band scan held on its priority channel names that channel (`cui.on_scan`, no retune) and recalls it. Finding 2: a channel emptied during the scan is not recalled; the stop gets `scan_vfo`.
- The VFO's own settings: a scan started in the VFO saves them first (`act`, glue:247), unless the VFO already holds a channel a scan stop recalled (`on_scan`); from channel mode they are the ones saved on entering it.
- Removed: `Pmr171ChanUi_PrioLook` (glue, header; used only by a test) and the look check in `KeyUpWait`. Kept: the TX-time branches (`sc_held`, no recall in TX), now reached only by a key-up outside the handler.
- Tests: test_chanui_keyed links radio_management.c's PTT request (cut out by the Makefile as test_pttwait's) and runs handler, Tick, handler on scan.c's own steps, recording the settings at the TX switch: band scan held on its priority channel, band scan's look, memory scan from the VFO and from channel mode, a channel emptied (5 new cases); c_scan_ptt_full's band-scan line now expects the hold. Not run: a merge check (check-248, started 22:18 UTC) still ran at 22:44 UTC, past this job's 20-minute wait. Command: `cd firmware && make build/test_chanui_keyed && ./build/test_chanui_keyed` on 06411ef0's code (expected: the band-priority and emptied cases fail) and on 7cf3b846, then the other 11 tests of the brief. Neither commit has been compiled.
- Not covered: a CAT power or tone change made during a scan is undone by `scan_vfo` at a stop naming no channel; review-260d 3 and 4 unchanged.

## Next
- recall-keyed-7: compile and run the tests above; fix what fails.
- The host test for the keyed gate: done, 6f23a5bb (above).
- Radio check: in channel mode, key up, step the knob and UP: no change; at RX the note shows. Not run (no radio in this job).
