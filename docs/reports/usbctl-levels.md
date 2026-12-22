# usbctl-levels: runner rows R10-R19 and where every row stands (22 Dec 2026)

Branch `usbctl-levels` (#271, draft), stacked on `usb-run` (#215, draft, head ef8408ae). Head tested: 51ba2353. No radio, no firmware build, nothing keyed in this round (brief: `~/.local/state/openpmr/briefs/usb-run-ready.md`). Radio reviews: `~/.local/state/openpmr/reviews/radio-rx-N.md`, N as in the table; run folders under `~/Work/pmr171-re/swd/runs/usbctl/`.

## Tests: whole `tools/usbctl/test_usbctl.py` on 51ba2353 (catsim built, `make -C firmware build/catsim` up to date; under `nice`, load about 15 from merge checks)
- 147 passed, 2 failed, 0 skipped (the catsim cases run twice gave the same two failures). `-k 'not catsim'`: 141 passed.
- `test_catsim_cat_rows[R2]` FAILS: 4 failed checks, "mode read by cat" for CAT modes 3 (CW-L), 5 (WFM), 8 (PKT), 9 (DMR). The firmware maps them as `cat_rsel_from_cat` says (CW-L reads CW, the others keep the mode); the `op_mode` stub in `tools/catsim/catsim.c` keeps the raw value. Cause: 352195a1 made R2 expect the firmware's map (the radio passes R2: rx-3, rx-5) and the catsim case was not updated. A fixture mismatch, not a firmware or runner fault; not fixed here.
- `test_catsim_cat_rows[L6]` FAILS: "LinkLost: no 0x0B reply; 6 failed checks". The finding already in #215's body (a CAT header with LEN 255: the parser waits for 260 bytes with no idle drop). No fix to `firmware/cat` is on this branch.
- Older counts: ef8408ae 98 passed, 8 skipped; 0741f6a8 124/8; f82c879d 131 (not catsim); 3c50366b 141 (not catsim).

## Finding: the radio passes are on code #215 does not have
`usb-run-2` (527d05a3: d7aa7ef8 R8, d58fb02d R4 steps from the ELF and a lost 0x0B asked again, the 0x24 clamp) has no pull request. It reached a branch only through the merge b0c28b7e into #271, and rx-3 and rx-5 ran it. #215 at ef8408ae lacks it: on that head rx-2 had R1, R2 (LinkLost), R4, R6, R8 failing and R3, R5, R7, R9 passing. 352195a1 (R2, R7) is in #215. So #271 should merge with #215, or usb-run-2 goes into #215 first.

## Rows on the radio (latest result)
| Row | Latest result | Recorded | Still owed |
|---|---|---|---|
| R1 freq | pass 126/126, on usb-run-2 | rx-3, rx-5 | none |
| R2 modes | pass 27/27 (352195a1 in both runs) | rx-3, rx-5 | none: #215's "R2 re-run" is done |
| R3 VFO, split | pass 50/50 | rx-3 | none |
| R4 steps | pass 56/56, steps 26-30 too (#214) | rx-5 | none; fails on ef8408ae without usb-run-2 |
| R5 levels | pass, CAT 177/177, link 115/115 | rx-3 | none |
| R6 CAT levels | FAIL 233/234: 0x24 speed, set 32 reads 31, wanted 30 (0x23 passes) | rx-5 | cause not known (firmware read-back or the row); rx-5 says what would settle it |
| R7 TX settings | pass 51/51 | rx-3 | none: #215's "R7 re-run" is done (not repeated in rx-5) |
| R8 log, replies | pass 36/36 (LOG_GET ERROR 1 accepted) | rx-3 | none |
| R9 meters 600 s | pass, longest gap 0.57 s | rx-3 | the "S-meter moves with a known signal" check was not looked at |
| R10 Hamlib levels | FAIL 3/6: runner `STEPS` 25, image 30 | rx-6 | fixed in b0c28b7e (STEPS from the ELF); re-run `R10 --elf` |
| R11 tuner | not run: the gate got no 0xF0 answer | rx-6 | 0741f6a8: no answer now exits 4 "skipped". Owed on an image with the tuner bit and 0xF0 (#261). The CAT side of the bit was read by hand in rx-5 (it follows each press); the symbol read was refused (byte symbol) |
| R12 CAT extras | FAIL 88/93: mic gain ends, NR in FM, 0x18 | rx-6 | runner fixed in 0741f6a8, not re-run; run on a USB frequency for NR; whether the stock reads mic gain 0 and 100 is not known |
| R13 band 0x1D | FAIL 15/16: wire 12 read 225 MHz (VFO A's stored 2 m memory) | rx-7 | fix 3c50366b accepts the stored memory with `--elf`; re-run `R13 --elf` |
| R14 span 0x22 | pass 8/8 | rx-7 | 0x2E byte 14 read-back not known |
| R15 G TOGGLE | pass: "Feature not available", nothing moved | rx-7 | none |
| R16 spectrum 0x39 | pass 5/5 | rx-8 | none |
| R17 menu, SET_STEP | pass 6/6 | rx-8 | none |
| R18 pushes, TIME_SET | pass 8/8 | rx-8 | none |
| R19 channel store | FAIL 3/4: CHAN_SET flags 0x02 (TX off) reads back 0x00 | rx-8 | waits on #251 (chan-txoff, open): master stores only the skip bit (`memmap.c:246`) |

Tally of the latest results: 13 pass (R1-R5, R7-R9, R14-R18), 5 FAIL (R6, R10, R12, R13, R19), R11 not run. R10, R12 and R13 have runner fixes not yet run on the radio; R6 and R19 are not fixed. L1-L8 and T1-T4 are outside this report (see `usb-run.md`).

## #215's owed items
1. "catsim cases not run on 0c66037e": run on 51ba2353, 2 fail (above).
2. "R2 and R7 re-run owed after 352195a1": both passed in rx-3.
3. "Not yet: R5, R6": out of date; both exist and ran (rx-2, rx-3, rx-5).

## Design notes from earlier rounds (details in the commits)
- `4d430e3c` R10-R12 with guards (`l` levels, `L RFPOWER`, `u`/`U TUNER`, CAT 0x0F-0x12, 0x18-0x1A, 0x27, 0x53, 0x66, 0xF0, broadcast FM 0x02-0x05; 0x21 d0 2 stays `--tx`). `b0c28b7e` merge of usb-run-2 (one conflict, the fake's 0x28 step: kept `cat_power_step`). `0741f6a8` R11 skip, R12 wanted values. `f82c879d` R13-R15 (G TOGGLE sends no frame on Hamlib 08f351a5d). `3c50366b` R13 stored-memory fix (assumes VFO A is the active VFO). `27b5affd` R16-R19 (R19's channel holds STATE's RX frequency and mode, name "R19", TX off where CHAN_INFO lists tag 0x0C; R18 sends host UTC and doesn't undo it).
- The tuner inversion of radio-hamlib-1 row 8 was the Hamlib driver of that run (a blind toggle), fixed in the driver (ac831395f, 08f351a5d); R11's first step catches it (`blind_tuner`).
- Mic gain: the firmware clamps to 2-99 on purpose (UHSDR's Mic gain row, `uhsdr_board.h:113-114`).
- Not rows: TUNER_MEM, TUNER_MEM_CLEAR and scan (no link or CAT message). `docs/reports/remote-ctl-plan.md` is a copy from #268 and will conflict with it: take this copy's rows.

## Next
- Radio, receive only: `R10 --elf`, `R12` on a USB frequency, `R13 --elf`, `R6` (cause first), R11 on a tuner-bit image; each puts back what it changed.
- Decide: usb-run-2 into #215 or merge the pair together; catsim's mode stub for R2; the LEN 255 parser in `firmware/cat` for L6.
- Slip this round: one empty heredoc command (no-op), against the no-heredoc rule.

## Round 10: review-keyed-4 at 69b84e35 (usbctl-keyed-7, 22 Dec 2026; round 9 is in the history file)
Fix 91bb36b6 (`tools/usbctl/usbctl.py`, `test_usbctl.py`). Tests, `-k 'not catsim'` on 91bb36b6 under `nice`: 353 passed, 8 deselected. The 22 new tests on 69b84e35's usbctl.py: 21 failed, 1 passed (T3 with no frames dropped, as in the review).
- A: `x_tx_path` reads every `PROTECTIONS` setting by SET_GET before each key-up or press (X, K1-K4, T1-T3, R11), as `pre_key` does, and refuses or stops on one off or out of range. `test_a_protection_off_refuses_every_keyed_row` (6 rows x 2 settings).
- B: `row_T3` runs `gap_wait` before its key-up. `test_t3_gap_from_the_last_key_up`.
- C: R11 is a TX row (`tx_row`, `PRESS_ROWS`) until a K2 run on the radio shows a short press never keys: --tx, the key lock, the gap, the stop signals and main's unkey; `x_prologue` (TX lock on or off, the TX timer, the first band of --bands, FM, step 1) and each `U TUNER` through `k2_press`; a press that keys is unkeyed on every path and stops the row. `test_R11_needs_tx`, `test_R11_passes_through_the_gate`, `test_R11_press_that_keys_stops`; R11's receive tests moved to `krig` with --tx.
- D: `Cat.unkey` sends 0x07 d0 1 `CAT_SETTLE_TRIES` times back to back with no `cat_settle` first (`Ctx.cat(settle=False)`), in `unkey_paths` and T3's unkey at the cap; `tx_reads` still settles, after every unkey is sent. `test_t3_unkey_ahead_of_the_settle` (0, 2, 4 frames dropped). Not known: whether the radio's CAT parser takes 5 frames back to back.
- E: T1's tries go through `k2_press` (the gap and its marks, the protections and TX path, the probe's first pass and watch, the unkey on every path); its Hamlib try is one rigctl (`T 1 t T 0`) under `X_RIG_KEY_S`, read by Hamlib `t` instead of CAT 0x0B; T1 now takes `t_keyed`'s limits (FM, --hold 3-5). `test_t1_gap_and_watch_when_the_lock_fails`; T1's two older tests moved to `trig`.
- F: `k2_press`'s `U TUNER` runs under `X_RIG_KEY_S`. `test_rig_key_and_press_time_limited` (T1 and K2).
- G: `stop_signals` covers SIGINT. `test_stop_signals_cover_sigint`.
- Left: H-L and the `rig_guard` gap: fixed in round 11.
- Fake: KRadio's `ident` is now the identify bytes (`OPMR` and layout 1, was `True`), so R11 runs on `krig`.
- Slips: one call held an empty heredoc (it ran nothing), and one edit used `sed -i` in place of a script file.

## Round 11: review-keyed-4's H-L and rig_guard (usbctl-keyed-8, 22 Dec 2026)
Fix 68d27e20 (`tools/usbctl/usbctl.py`, `test_usbctl.py`). Tests, `-k 'not catsim'` under `nice` on 68d27e20: 366 passed, 8 deselected (73832b92: 353 passed). The 13 new tests on 73832b92's usbctl.py: 13 failed. Both runs went beside a running merge check (one test file, not a folder).
- H: `main` refuses a --tot that is not positive and finite; `pre_key` refuses a --tot under the TX timer it reads (`ctx.tx_timer`); `gap_left` waits the larger of the two after an "on" mark. `test_tot_under_the_tx_timer_refused`, `test_gap_after_an_on_mark_waits_the_larger_timer`.
- I: `tx_reads` reads the probe under `UNKEY_READ_S`, 6 s (a default chosen here: a symbol read holds a 1 s sleep; its real length on the radio is not known). A read cut off counts as failed: the next round goes out, and no reset without a read showing TX on. Whether openocd outlives the killed run.py is still not known. `test_probe_read_on_the_unkey_path_is_bounded`, `test_unkey_rounds_read_the_probe_bounded`.
- J: `x_tx_path` runs the CAT settle after its link session, before the watch, so T2's CAT key-up no longer settles inside the keyed window. `test_t2_cat_settles_before_the_key_up`.
- K: `x_after_hold` checks PA and supply on every pass the unkey loop and the settle loop read; the Stop says the unkey was already sent. `test_passes_after_the_hold_checked_for_pa_and_supply` (CAT and Hamlib; PA and supply).
- L: `unkey_all` swaps the frames log for `QuietLog` and records through `quiet_rec`: a full disk loses records, never an unkey, round 2 or the reset. `test_full_disk_on_the_unkey_path_sends_every_unkey`.
- rig_guard: `U TUNER` needs --tx, and so does CAT 0x21 d0 0/1 (`cat_guard`'s `press`, `Cat.press` from --tx, apart from `cat_keys`: K2 and R11 press but never send 0x21 2). `test_level_and_tuner_guards` changed to the new rule: it let `U TUNER 1` through without --tx; it now passes it with --tx. New: `test_tuner_press_needs_tx`.
- Not known: the bounds of the other steps on the unkey path (the link's HELLO in `unkey_paths`, the port opens); not measured here.
- Next: Aram reviews #215 again; a K2 run on the radio decides whether R11 goes back to receive; the first radio run with a stop shows how long a probe read on the unkey path takes.
