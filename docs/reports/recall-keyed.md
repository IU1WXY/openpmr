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
- A scan stop's retune that comes in TX is kept (`sc_held`) and applied at RX: the radio stays on the frequency and mode it keyed on.
- #251's TX-off unkey (radio_management.c:994-1029) and its reason are unchanged.

## R8: split channel after the TX-off unkey
Traced on 8fda2588: keyed on split, the recall wrote the new TX frequency into the other VFO, split could not change, the move was refused and unkeyed with `df.tune_new = df.tune_old`, and the move to the channel is skipped in split (1027). The radio was left with the new channel's mode, tones, power and TX VFO, the old split state, and `on` naming the new channel: a mixed state. The RX frequency SwitchTxRx's RX branch then sets in split was not traced. After e5fbba64 no recall runs keyed, and no glue path changes `on` keyed (recall, restore and `chanui_scan_on` all wait), so the `chan_off` branch is no longer reached from channel mode. It stays as a guard. No separate R8 fix or test.

## Tests (on e5fbba64)
test_chanui 0 failed; test_memmap ok; test_txrefuse ok; test_txchain 0 failed; test_txmove ok; test_scan ok; test_modeset_glue ok (it extracts `set_mode` from this file).
No test fails before the fix: no host test compiles `Pmr171ChanUi_Tick` or `scan_tick` (only test_modeset_glue extracts two functions by awk). The brief asked for one; that harness is left (see Next). The firmware build was not run (the coordinator builds).

## Next
- A host test for the glue's keyed gate, on test_modeset_glue's awk pattern: factor the gate into a static function, extract it and `scan_tick`, stub chanui and scan; check keys, turns and a PTT-stop retune change nothing while keyed.
- Radio check: in channel mode, key up, step the knob and UP: no change; at RX the note shows. Not run (no radio in this job).
