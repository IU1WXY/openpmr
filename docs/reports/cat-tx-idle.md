# cat-tx-idle: a quiet USB FT-817 CAT key-up ends after 30 s

Brief: `cat-tx-idle` (22 Dec 2026, the owner's yes to question 74). Branch `cat-tx-idle`, based on #307's head `523bd3a8` (approved by Aram at that head), which holds #216's approved head `2dc2db72`. No radio, no key-up.

## What changed (commit c82888175)
- `pmr171_cat_glue.c`: `cat_tx_idle()`, run after each pass of the FT-817 driver (`ft817_service`). Every CAT byte from the PC on USB counts (`usb_cat_n`, raised in `ft817_put` for USB and in `pmr_ring_put`, the stock frames' ring). When the FT-817 driver holds a key-up that came on USB, not by the virtual RTS PTT, and no such byte has come for 30 s, it unkeys as the driver's own PTT off does and notes refusal 69, so the links get PTT_STATE off with code 69 and the screen shows "TX off: no CAT poll for 30 s".
- `firmware/txrefuse`: `TXR_CAT_IDLE`, wire code 69 (`TXR_WIRE_CAT_IDLE`), its own case in `txr_wire` so it stays 69 when the branches holding 64-67 merge ahead of it; `web/oproto.js` lists 69.
- Untouched: the radio's PTT, the app's PTT (open protocol), our CAT's key-up (A5 A5 frames), FT-817 key-ups on RS-232 or Bluetooth, the virtual RTS PTT's key-up, and the TX timer.

## Tests
- Before the fix (test edits only): `test_catptt_glue` 5 failed (cases 20, 20b, 20c).
- On c82888175: `test_catptt_glue` ok (0 failed), `test_txrefuse` ok, `test_pttwait` 0 failed, `test_txchain` 0 failed, `test_txrefuse_glue` 0 failed; `node --check web/oproto.js` ok.
- New cases (test 20): 30 s quiet unkeys once with code 69 and not a second time; a new PTT on keys again; an FT-817 poll, a lone byte and a stock-frame byte each restart the 30 s; RS-232 bytes don't hold a USB key-up; RS-232, Bluetooth, virtual RTS and our CAT's key-ups stay past 600 s; the TX timer's drop still ends a polling program's key-up and the rule adds nothing after it.
- Firmware build: queued in the coordinator's build queue (`fw cat-tx-idle`), result not known at hand-back.

## Choices
- Any CAT byte on USB restarts the time, the stock frames' too; a line-state request (DTR, RTS) does not.
- All modes, CW too: in CW a program keyed by CAT that sends CW on DTR and sends no CAT byte for 30 s is unkeyed.
- Not covered: our CAT's own key-up (A5 A5 frames, which Hamlib's PMR-171 model uses) still has no idle end; the brief named the FT-817 command set only.

## Docs
`docs/protocol.md` (code 69), `docs/manual/05-transmitting.md` (the 30 s rule and the poll a program needs), `docs/test-plan-usb.md` (keep-alive line).

## Next
The coordinator merges after #216 and #307. A device check, keyed by FT-817 CAT over USB with the program stopped, is for the owner's test list.
