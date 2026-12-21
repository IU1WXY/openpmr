# chan-txoff: a TX off setting per channel (21 Dec 2026)

Brief: `chan-txoff` (the owner's rule of 5 Dec 2026: no channel TX-locked by default; a per-channel TX off only as a setting the user picks in the channel programmer). TX lock, the TX range and every protection are unchanged.

## Where the flag lives
- Not in the extension: the record's own flags word, `chan_record_t.flags` (offset 0x48), bit `CHAN_FLAG_TX_OFF` 0x20000000 (`firmware/channel/channel_manager.h`), beside our skip bit 0x40000000. No new store id, no extension entry, no word of the channel store (the record is stored whole, so the capacity limit of 55 new extension entries is not touched).
- The extension (`chanui.h`: byte 2 power, 3 DCS, 4 DCS inversion, 5 step; inline only while byte 1 and bytes 6-15 are 0, `chanstore.h:15-18`) was not used: a bit there would make an inline ext non-inline and cost a word.
- An older image: it keeps the bit (its channel manager, CAT 0x40 write, the programmer and the link's raw tag all leave unknown flag bits as they are) and transmits as before. Every channel, old or new, reads TX on (bit 0); a channel stored over an empty record, or cleared, gets TX on.

## Commits
- c01ebc11: the flag, the programmer's "TX" row (on/off) and a " TXOFF" mark on the channel line (`firmware/chanui`), the key-up refusal, CHAN_GET/CHAN_SET carrying it (`firmware/memmap`), the page's channel table (`web/app.js`), tests.
- 2b6231a8: the key-up chain test's row for it.
- This report and `docs/protocol.md`: the docs commit after them.

## How the refusal works
- `chanui_set_on()` names the channel the radio is tuned to: the glue's `recall()` (entering channel mode, another channel, a channel scan's stop), each channel scan step; `restore_vfo()` and a band scan's step name none. `chanui_tx_off()` is true only while channel mode is on (state not VFO) and that channel is in use with its TX row off. It reads the record live, so a change in the programmer counts at once.
- `RadioManagement_SwitchTxRx` refuses with the new `TXR_CHAN_TX_OFF` ("TX off: set off for channel", shown on screen as the other refusals; PTT_STATE third byte 63), right after CW practice. Every key-up goes through it: PTT, CAT PTT, the link's PTT (`RadioManagement_Request_TxOn`) and TUNE.
- Not a new `txp_result_t`: the next one would be 17, which PTT_STATE keeps as "none named" (`docs/protocol.md`), and `test_txrefuse` holds the policy's numbers equal to their wire codes. So it is in the refusal list (`firmware/txrefuse`), not `Pmr171TxPolicy_Check`. Because of that, the tuner's own precheck (`pmr171_tuner_glue.c` `check()`) and DMR's `Pmr171TxPolicy_DmrPtt` don't see it; the key-up itself is refused in SwitchTxRx. Whether a DMR key-up passes through SwitchTxRx was not checked: not known.
- Answered by review-251 (F3): a CAT or link frequency set in channel mode left `on` set; fixed below.

## Link and page
- The protocol already had it: CHAN tag 0x0C flags bit 1 TX off (`OPROTO_CF_TX_OFF`, accepted by `oproto.c`). The firmware dropped it; now `memmap_to_chan` sends it and `memmap_from_chan` stores it, and the bit is named (left out of the raw tag). No protocol change.
- `web/app.js`: the channel table gets a "TX off" checkbox column (the CSV columns and the bulk set already had it).

## Tests (host, on 2b6231a8)
- test_chanui 0 failed (new `t_txoff`: default and old records TX on, the row shown and stored, refused on that channel, lifted on another channel and on the VFO, kept across a reload, a new channel TX on); test_memmap ok (CHAN_GET/SET bit 1 both ways, not in raw); test_txrefuse ok (63, its text); test_txchain 16 alone, 117 pairs, 0 failed (new row: refused after practice, PTT ask kept); test_txrefuse_glue 47 checks 0 failed; test_acall_glue 163 checks 0 failed; test_pttwait 0 failed; web channels, chan-steps and pages tests (node): node exit 0, pass 19, fail 0.
- Before the change the new tests don't build (CUI_I_TX, chanui_set_on, CHAN_FLAG_TX_OFF, TXR_CHAN_TX_OFF missing): a failure, though not an assertion failure.
- Not run: panelsim (a merge check was running), the firmware build: not built, no size line. The full host suite is the merge-check queue's.

## Radio rows (receive only, no key-up)
1. Channel mode, a stored channel, MENU, turn to "TX": shows "on". Set it "off": the channel line shows " TXOFF".
2. With the owner there (a fault here would key): press PTT once briefly on that channel: "TX off: set off for channel" shows and nothing keys (the refusal comes before any TX switching).
3. Turn to another channel, then A/B to the VFO: no TXOFF mark. Rows needing a key-up to show "lifted" wait for the owner.
4. Reboot: the channel still shows TX off. Set it "on" again.
5. From the page: read channels, the TX off box is ticked for that channel; untick, write, read back.

## Docs made out of date
- `docs/manual` has no page for the channel menu (only "BAND held: channel mode"), so the TX row is not in it; a page for the channel menu is a docs job (it needs STYLE.md).
- "How the refusal works" above: `chanui_tx_off` also counts a scan's channel in the VFO state, and the tuner's pre-check now sees TX off (below).

## Review-251 fixes (chan-txoff-2, 55ec4102)
- F1, traced: `Pmr171Keys_EncoderCount` runs every main-loop pass, TX included, and in channel mode hands the knob's and the link's KEY turns to `Pmr171ChanUi_Turn` with no TX check; the tick's `chanui_turn` then `recall()`s, naming the channel and setting `df.tune_new`. Fixed in `RadioManagement_ChangeFrequency`'s keyed move: after the policy and switch checks, `Pmr171ChanUi_TxOff()` unkeys (CAT's PTT dropped too), and the step stands, so RX comes back on the channel shown. New `test_txmove` (the keyed move cut by `tools/txmove_cut.awk`): 4 failed on a53edc32's radio_management.c, 0 on 55ec4102.
- F2: `scan_set_priority_mem` gives the scan the priority channel's number; `out.mem` reports it during the look and after a stop that stays there (a memory scan's `idx` becomes it). The glue names it with `chanui_scan_on`, which `chanui_tx_off` counts in the VFO state too (a band scan) until the next `chanui_set_on`. Tests: test_scan `t_prio_mem` (the look, then PTT in HOLD), test_chanui rows; on a53edc32 they don't build (new functions).
- F3: the radio has no frequency entry in channel mode (its keys are channel mode's: `uk_route` UK_S_CHAN, MODE and BW beside), and `docs/stock-firmware.md` doesn't say what the stock does with a CAT set there. So a set from outside channel mode's steps names no channel (`Pmr171ChanUi_FreqMoved`), channel mode left as it is: CAT (`glue_set_freq`, Hamlib's path), the link's STATE_SET, and the VFO's dial and typed frequency (for a band scan's priority stop). A scan keeps its own. Glue only (no glue host test); test_chanui pins that `on` none refuses nothing.
- Bit 29: the stock backup's sector 14 (block + 0x24, 0x74 stride, flags at record + 0x24), read only: 36 records with a frequency, 0 with bit 29, 0 with bit 30, 33 with bit 7. Kept.
- F5: the tuner's `check()` returns `TXP_REFUSED_TX_LOCK` while the channel's TX row is off, so the tuner refuses before its relays. The text it shows for that is not checked on a radio.
- F7: a save from the VFO into a channel gives TX on whether the slot was empty or not (the brief's "fresh save", read as any save from the VFO); the skip bit is kept as before; the programmer's TX row keeps the user's choice. test_chanui row (it fails on a53edc32's chanui.c by reading: `if (!was)` kept the bit; not run).
- Review (d): a record with bits 31, 30, 28 and 7 set and 29 clear reads TX on; with 29 as well, TX off.
- F6 (DMR): unchanged, no DMR key-up exists; when it is wired, `Pmr171TxPolicy_DmrPtt` must ask `Pmr171ChanUi_TxOff`.
- Left for the next review: band keys (`band_to`) and the apps that set the frequency themselves (satellite, SWR sweep, mode key, apps glue) don't call `FreqMoved`, so after a band scan stopped by PTT on a TX-off priority channel the refusal holds until a dial turn, typed frequency, CAT or link set, or channel step.
- Tests (host, 55ec4102): test_chanui 0 failed, test_memmap ok, test_txrefuse ok, test_txchain 16 alone 117 pairs 0 failed, test_txrefuse_glue 47 checks 0 failed, test_scan ok, test_txmove ok, test_tuner 1312 checks 0 failed. Not run: the firmware build, panelsim.

Next: the coordinator's firmware build and merge check.
