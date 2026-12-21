# usb-run: the runner for the USB and Hamlib test plan

Job of 21 Dec 2026 (UTC), branch `usb-run` from `origin/usb-plan` (PR #212's plan, `docs/test-plan-usb.md`). No radio was used. Code commit `746c2613`, fixes and probe tests in the commit after it (see `git log`).

## What it is

`tools/usbctl/usbctl.py`, run as `python3 -I tools/usbctl/usbctl.py ROW --run DIR [--port /dev/ttyACM0] [--elf ELF] [--paths cat,link,rig] [--tx]`. One row a call. Each row writes `DIR/ROW-STAMP.csv` (one line per check: time, path, what, set, read, ok, note) and `DIR/ROW-STAMP.frames.jsonl` (the link's frames), prints one summary line and appends it to `DIR/summary.txt`. Exit 0 pass, 1 fail, 2 stopped (a loud `!!! STOP` line on stderr), 3 refused before anything was sent. No pip packages: the port is rx-trial's `Port` (os, termios), CAT frames and CRC and the link's `hello` come from `tools/rx-trial.py`, probe reads go through `tools/swd/run.py symbol`.

## Rows implemented

- Receive: R1 (frequency by each path, read by the others and the probe), R2 (modes; CAT 10 and 11 must leave the mode), R3 (VFO A/B and A=B by 0x1B, split by 0x1C read by the probe; Hamlib `V`/`S` gaps logged as known), R4 (steps 1-25 by STATE_SET, read by STATE and the probe; CAT 0x28 d0 0-100 by 4, STATE and probe must agree), R7 (the eight TX settings rows: ends and 3 inside, both sides out of range, restored), R8 (0x0B, 0x2D, 0x54 and 0x55-0x59, 0x60-0x64 with d0 0; bad frames counted), R9 (SUBSCRIBE state, meters and spectrum for `--secs`, 600 by default: meters and spectrum never quiet over 2 s; state pushes, on a change only, counted; usb-run-2).
- Reliability: L1 (set-and-read cycles per path), L2 (100 CAT frames back to back, answered in order), L3 (reopen and read, CAT and link alternating), L6 (bad CRC, LEN 1, LEN 255, a split frame, a partial frame idle 600 ms, junk, unknown command 0xF0; state unchanged), L7 (median and p99 per path; pass under 200 ms for CAT and link, Hamlib logged), L8 (CAT poll at 1 Hz for `--secs`).
- TX, refused without `--tx` and `--elf`: T1 (TX lock on: link PTT, CAT 0x07 d0 0, CAT 0x00, Hamlib `T 1`, CAT 0x21 2, `--count` each; nothing keys, key-ups unchanged), T2 (one path a call, `--count` key-ups at `--step`, hold 3-5 s), T3 (`--case repeats|close|cat|rig`: keep-alive lapse, link port closed, CAT port closed, rigctl exit), T4 (TX timer exactly 40 s with link PTT held: unkey at 38-42 s, no key-up in the next 10 s). T5 is refused (the plan: it waits on the measured step watts).
- Not in the runner yet (exit 3 with the reason): R5, R6, L4, L5, T4's probe-reset case; R8's 0x41, 0x44, KEY_LIST and LOG_GET (their request data was not checked).

## The guards (on the bytes sent)

- CAT allowlist: reads 0x0B, 0x2D; 0x54, 0x55-0x59, 0x60-0x64 only with d0 0; the receive settings of the inventory; 0x07 d0 1 always; 0x07 d0 0, 0x00, 0x21 d0 2 only with `--tx`. Never: 0x0C, 0x34, 0x40, 0x67, 0x2C, writes of 0x54-0x64, anything else. Raw bytes (L6) may only hold CAT syncs heading 0x0B or 0xF0, no link sync.
- Link allowlist: HELLO, BYE, PING, PONG, CONTROL, STATE_GET, STATE_SET, MENU_READ, SET_DESC, SET_GET, SUBSCRIBE (state, meters, spectrum), SET_VALUE only on the eight TX rows (169, 490, 426, 673, 878, 437, 313, 567 as 0x4000 + id), PTT off always, PTT on only with `--tx`. Never: region 433, model 671, meter scale 876, VOX 506, KEY, SET_STEP, keys, updates, channel and log writes.
- Hamlib: only `F f M m V v S s t T`; `T 1` only with `--tx`.
- Before each key-up (T1-T4): ham band frequency; CAT 0x0B d0 and probe `ts.txrx_mode` 0 and the `pmr171_txlast` keyed flag clear; TX timer 40-60 s by SET_GET (T4: exactly 40); TX lock as the row needs (T1 on, others off); step by STATE and by the probe; frequency by CAT, STATE and the probe dial; mode by CAT and STATE. Any mismatch refuses the row.
- While keyed on the link: TX_STATE and METERS pushes stop the row on SWR over 3, PA 50 C, supply under 11.5 V; a PTT_STATE off the row did not ask for stops it.
- After the unkey: the probe must read TX off; else the unkey goes out on every path (CAT 0x07 d0 1, link PTT off and BYE, `rigctl T 0` when rig is in `--paths`), then a loud stop that says whether the probe now reads TX off. Then `pmr171_txlast`: key-ups +1, tx_hz, keyed ms within 200 ms of the hold, no trip (T4 wants trip 2), no limit flags. Any exception while keyed unkeys on every path first.

## Radio results, 21 Dec 2026 (run `20261221T0703Z-rx`, image S+CW; usb-run-2)

R1, R3, R4 and R8 passed. R2 and R7 failed; both were the runner's expectations, not the firmware:
- R2, 20/27: every miss is the firmware's mode map by design. CAT 3 (CW-L) and the link's 3 (CW-R) set CW and read back as 2 (`firmware/cat/cat_dispatch.c:105-106`, :116-121, :126-130; `docs/protocol.md:132`; the owner's rule that CW has no side). CAT 5 (WFM), 8 (PKT), 9 (DMR) are no radio mode, so the mode stays as it was (`cat_dispatch.c:110`; `cat_dispatch.h:221-222`): 5 read 4 and 8, 9 read 7, the modes before them. Hamlib's CW goes out as CAT 3 (read 2) and WFM as 5 (read 4, the AM before it). The runner now expects `CAT_READS` (`usbctl.py`, from those lines); a radio keeping CW-L as 3 fails R2 (`test_r2_cw_side_kept_fails`). Confidence: high (code read; each failed value matches the map).
- R7: the refused SET_VALUE was TX range = 1, Regional (link frames: item 0x41EA, value 1, then ERROR code 3), with no region set. `txp_set_tx_range` refuses Regional while the region is none (`firmware/txpolicy/txpolicy.c:27-29`), and the link answers a TX policy refusal with ERROR 3 (`pmr171_uiapps_glue.c:1117-1126`, via `pmr171_menu_glue.c:257-259`). By design, so no firmware fault; `docs/protocol.md:136` says a table row's SET_VALUE is clamped rather than refused, and does not name this refusal: out of date (not changed here). The runner now reads the region (SET_GET 433, never set) and expects ERROR 3 for Regional when it is none; any other in-range refusal is a failed check and the row goes on, restoring each row. Confidence: high.

## Finding: the CAT parser goes deaf after a long LEN (catsim, firmware/cat)

`test_catsim_cat_rows[argv3]` (L6 on catsim) fails: after `A5 A5 A5 A5 FF 0B` the next good 0x0B polls are not answered (5 failed checks, the row ends LinkLost). Cause, from the code: `cat_parser_feed` (`firmware/cat/cat_proto.c`) takes LEN 255 as possible (260 bytes fit its buffer of `CAT_MAX_FRAME + 4` = 264) and waits for 260 bytes, with no idle drop, so the frames after it are eaten and dropped with the bad CRC. On the radio, the USB path's parser is reset when the port disconnects (`pmr171_cat_glue.c`, near line 1093); an idle drop like the UART's `PMR171_FRAME_IDLE_MS` was not found for USB in the lines read, so whether the radio shows the same is not known: L6 on the radio settles it. The test was left failing: it is the code under test, not the test. Confidence: high for catsim, not known for the radio.

## Choices made (the plan's figures are "proposed")

- R1 uses each band's low edge, centre and high edge of rx-trial's `HAM_HZ`: 42 points, not the plan's 40 (`--points` cuts it).
- R7 counts an out-of-range value as right when it is refused with ERROR 3 or clamped to the end: the plan says refused, `docs/protocol.md` says table rows are clamped. The CSV note says which.
- T2 times the link's unkey by the PTT_STATE off reply (the plan says TX_STATE), then the probe.
- `--gap` under 30 s is refused for every T row, T1 too (the plan: T1 runs under the key-up rules), so T1 at 20 tries on 5 paths takes about 50 minutes.
- SUBSCRIBE meters at rate 5 per second.
- The probe finds field addresses by `tools/swd/txrows.py`'s `resolve` (gdb, cached per ELF in the run folder) and symbol bases by `arm-none-eabi-nm`.

## T3 and #216

The plan's T3 row and its CAT gap now say a USB CAT key-up ends on DTR falling (#216), except in CW, and that Hamlib clears HUPCL on Linux, so the TX timer stays the backstop for Hamlib programs. T3 `--case cat` now sets HUPCL on its port before the close (`hupcl`): `tty.setraw` leaves HUPCL as the last program left it, so after a Hamlib run the close might not drop DTR (whether Linux keeps a cleared HUPCL across opens of a cdc-acm port was not checked). The case still only records how long the unkey took; a pass limit waits on an image with #216.

## Tests (host only; usb-run-2's run on `0c66037e`; the first job's on `d748d8d8`)

On `0c66037e`, `pytest tools/usbctl/test_usbctl.py -k 'not catsim'`: 51 passed, 7 deselected. The catsim cases were not run: a merge check was running and `firmware/build/catsim` was not built (owed; on `d748d8d8`: 51 passed, 1 failed, the L6 finding above). New in usb-run-2: `test_r2_cw_side_kept_fails`, `test_r7_regional_needs_region` (region none and set), `test_r7_refusal_recorded_and_row_goes_on`, `test_r9_streams` (no gap, a 3 s gap); the fake radio now follows the firmware's mode map and the TX policy's Regional refusal. None was run against the old runner. Fake radio (CAT and link on one fake port, fake probe, fake clock): the receive rows pass with no key command sent; refusals (no `--tx`, no `--elf`, TX timer off, probe read-back mismatch, gap under 30 s); T1 nothing keys and T1 stops when a key-up gets through; T2 on link and CAT; failed unkey (one path stuck: unkey on every path, stop, TX off; every path stuck: loud line with "CHECK THE RADIO NOW"); T3 four cases; T4. catsim (`make -C firmware build/catsim`): R1, R2, R3, L2, L7 on CAT, R1 with Hamlib `rigctl -m 40001`; L6 fails as above. Probe parsing of `run.py symbol` lines and a failed read.

## Device steps (for the coordinator, receive first)

1. USB control at Allow; probe on P6; `ELF=` the running image's ELF; `RUN=` a new run folder.
2. `python3 -I tools/usbctl/usbctl.py R1 --run $RUN --elf $ELF` (first run of the probe resolves fields with gdb, about 100 s), then R2, R3, R4, R7, R8, R9.
3. L1 `--count 1000`, L2, L3, L6, L7; L8 detached with `--secs 28800`.
4. TX, under the maintainers' rules: T1 `--tx --elf $ELF` with TX lock on; T2 `--tx --paths link` (then cat, then rig) with TX lock off; T3 each `--case`; T4.
5. R2 and R7 again on this runner (the run of 21 Dec 2026 used the runner before `352195a1`).

## Next

Done in usb-run-2: R2 and R7 expectations (`352195a1`), plan T3 and report (`26c5e97a`), R9 (`0c66037e`). Left: R5, R6, L4, L5, T4's probe-reset case, R8's channel and key reads (still exit 3). Next step: L5 and T4's reset need a plain `reset run`; `tools/swd/run.py` has it only inside its diagnostic rows (lines 320-343, 724-735), so add a reset-and-run row there (its guards) and call it from usbctl only after the unkey on every path failed. R5 needs the inventory's receive-level item ids. Owed: the catsim cases with no merge check running; `docs/protocol.md:136` to name the TX policy's ERROR 3; the L6 parser decision.
