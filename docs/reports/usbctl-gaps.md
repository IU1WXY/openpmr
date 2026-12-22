# usbctl-gaps: the receive-only gaps of the remote control plan (22 Dec 2026)

Branch `usbctl-gaps`, stacked on `usb-run` (#215, head 105c2522). Brief: `~/.local/state/openpmr/briefs/usbctl-gaps.md`. Plan: #268, `docs/reports/remote-ctl-plan.md` on `remote-ctl-plan`, "Gaps and what each runner needs". Radio: receive only, nothing keyed, image sitting-22dec.

## The brief against the code
The plan was written against an older `usb-run-2`; `usb-run` at 105c2522 already holds rows R10-R19 (from `usbctl-levels`, `docs/reports/usbctl-levels.md`) for gaps 1, 3, 4 and a runtime check for gap 6. So no runner row was added: the job ran those rows on the radio, added the gap 6 host check and a guard test, and traced gap 5.
- Gap 1: R10 (`l` STRENGTH, RAWSTR, RFPOWER_METER, SWR, `L RFPOWER` 0.05, 0.5, 1.0 read back by `l RFPOWER`), R15 (`G TOGGLE`). These are every level the driver reads (`has_get_level` in `rigs/guohetec/pmr171.c` at Hamlib 08f351a5d: RFPOWER, RAWSTR, STRENGTH, RFPOWER_METER, SWR). `U TUNER 0/1` and `u TUNER` are R11, which the code makes a TX row (`PRESS_ROWS`: a short press may key until a K2 run shows it doesn't), so R11 was not run here: the brief's "receive only" and the code disagree, and the code was followed.
- Gap 3: R12 (0x0F-0x12, 0x18-0x1A, 0x27, 0x53, 0x66, 0xF0, 0x02-0x05), R13 (0x1D), R14 (0x22), R16 (0x39). None keys or writes calibration, the region or the model.
- Gap 4: R17 (MENU_READ, SET_DESC, SET_STEP), R18 (TUNER_STATE, HOP_STATE, CRYPT_STATE pushes, TIME_SET), R19 (MEM_SET, CHAN_SET on a spare channel, emptied after). The plan's TUNER_MEM and TUNER_MEM_CLEAR are not in `docs/protocol.md` or `firmware/oproto/oproto.h` (only TUNER_STATE 0xA8, a push), and the link has no HOP or CRYPT set message (those states are pushes; hop and crypt are settings rows): nothing more to send.

## Gap 5: scan
`app/src` is `main.rs` and `serial.rs` (336 lines): it finds the radio's serial port and sends no link message, scan or other. `docs/protocol.md` has no scan message (scan appears only as the skip flag of MEM and channel tag 0x0C). The firmware starts a scan from the channel UI (`pmr171_chanui_glue.c` `scan_begin`, actions `CUI_A_SCAN_MEM`, `CUI_A_SCAN_BAND`), reached by holding LEFT or RIGHT on the panel (`docs/app-review.md` row Scan; its settings rows 554-556 and 491). What the plan should check: the scan settings rows by SET_GET and SET_VALUE with restore (an R5-style row), and scan start and stop by the link's KEY message (a hold of LEFT or RIGHT, then a press to stop), read by STATE's frequency moving and then holding. Whether a KEY hold over the link starts the scan as the panel does is not known until a row runs it.

## Gap 6: G TOGGLE on the host
`tools/catsim/hamlib.sh` row `vfo-toggle` (`make -C firmware hamlib`): `G TOGGLE` then `v`; fails if any frame but 0x0B and 0xF0 reaches the harness. By hand on catsim (22 Dec), Hamlib 4.7.2 (stock, 40f63488f) and the patched 5.0.0~git (08f351a5d) both answer "Feature not available" and send no frame. So the driver lists RIG_OP_TOGGLE in its caps with no `vfo_op`: the caps entry is the thing to change, or a `vfo_op` added; which is the driver's owner's choice, not made here.

## Commits
(filled in as made)

## Radio run
(filled in when the run ends)

## Next
Wait for the radio run (`~/Work/pmr171-wt/usbctl-gaps-job/rows.sh`, pid in `rows.pid`), then `make -C firmware hamlib` and fill in the results.
