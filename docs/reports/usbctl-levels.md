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
- Slip, round 12: one empty heredoc command (a no-op guard check), against the no-hecript file.

## Round 13: the default limits, the slow send; the reversion table not done (usbctl-keyed-10, 22 Dec 2026)
Code c9aefe3e (`tools/usbctl/usbctl.py`, `test_usbctl.py`).
- Default limits: `prot_defaults()` reads each protection's default from its store id's ConfigEntry row in `ui_configuration.c` (426, 673, 878, 490; the PMR171_BOARD branch of an `#ifdef`), the macro or enum resolved in the `firmware/` and `uhsdr/` headers. On this branch it reads SWR 3, watt 25 W, PA 70 C, range 0; the fake radio takes its values from it. With the source missing, or two rows that differ, that default is not known and the key-up is refused until R7 has recorded the radio's value. `test_prot_defaults_follow_the_firmware_table`.
- With #236 (20 W): once #236 is merged into this branch, the tool reads 20 from `TXPR_WATT_HF_DEFAULT` with no change here (not run: #236 is not merged). A radio running a #236 build, checked by a tool whose tree still says 25, is refused on watt protection until R7 runs once (R7's record wins over the default); the reverse too. The radio's own build's default is not read: the SETTING reply holds value, min, max and flags, no default.
- Slow send (Aram's 3): the fake watch now queues: passes the fake clock skipped during a send come back one by one, each 100 ms after the last, as Watch's queue does; the fake's `slow_send` makes U TUNER take that long. `test_k2_watch_runs_its_time_past_a_slow_send`: a 1.8 s send that keys 1.5 s after its end is caught by K2's own watch, not by the stop after it.
- Runs: `-k 'slow_send or prot_defaults or k2'` 30 passed, on the working tree committed unchanged as c9aefe3e. The whole `test_usbctl.py` was not run (three merge checks running, and calls ran out): `cd tools/usbctl && nice python3 -m pytest -q -p no:cacheprovider test_usbctl.py`.
- Reversion table (the 15 round-12 tests) and D's three ways: not done. The job's mutation script (23 reversions: each round-12 fix, D as T3's settle first, T3's single unkey frame, and `unkey_paths`' settle with a single frame, and the defaults) ran on a copy of `tools/`, but every run stopped at collection: `ModuleNotFoundError: No module named 'pmr171'` in the copy (PYTHONPATH at the worktree root didn't fix it; cause not known). No D test was added: the three ways were to be run against `test_t3_unkey_ahead_of_the_settle` first.
- Next: find where `test_usbctl.py`'s `pmr171` import resolves, fix the copy, run the table, add a D test for each way that survives; the whole file; Aram's re-review.

## Round 14: the reversion table, D's tests (usbctl-keyed-11, 22 Dec 2026; rounds 11-12 in the history file)
Tests 18235ba7 (`tools/usbctl/test_usbctl.py` only; `usbctl.py` unchanged).
- The copy's import: `tools/rx-trial.py` puts `tools/../pmr171` on `sys.path` (line 33) and the copy held only `tools/`. With `pmr171/` copied beside it, collection works (`~/.local/state/openpmr/usbctl-keyed-11/mut11.py` runs keyed-10's `mut10.py` with that change). The script holds 22 reversions, not 23.
- Each reversion in the copy of 10733850's `usbctl.py`, its tests run by `-k` (unreverted: 21 passed). Tests that fail:

| Reversion | Fails |
|---|---|
| M | `test_r11_a_stop_never_presses` [keys], [signal] |
| N | `test_k2_press_unkeys_before_the_watch_closes` |
| O | `test_signal_during_mains_unkey_is_ignored_loudly`: the second signal escapes and stops the pytest session (no pass) |
| Q-mark, Q-left | `test_on_mark_carries_its_runs_timer_and_tot` |
| A2-check | `test_protection_in_range_but_not_as_found_refused` |
| A2-restore, A2-record | `test_r7_records_and_restores_item_by_item` |
| A3-cap; A3-loop | `test_k2_watch_covers_the_send`; `test_k2_watch_runs_its_time_past_a_slow_send` |
| A4; A5 | `test_blocking_during_never_holds_the_watch`; `test_unkey_paths_clears_cw_text_ahead_of_ptt_off` |
| low2 | `test_tx_lock_read_before_each_key_up` |
| S; T-row; T-press; U | `test_t1_tries_go_through_k2_press_watch`; `test_press_rows_are_tx_rows`; `test_cat_press_flag_follows_tx`; `test_main_refuses_tot_not_positive` |
| D-t3-settle, D-t3-once | none before; now `test_d_t3_own_unkey_ahead_of_any_settle` [2], [4] |
| D-paths | none before; now `test_d_unkey_paths_unkeys_ahead_of_any_settle` [2], [4] |
| low3, DEF | none (below) |

- D-t3-settle could not fail before: T3's `drop()` closes its held link port without setting `ctx.after_link`, so a `ctx.cat()` after it never settles, whatever `settle=` says. The new test marks the held session as a link session (`Ctx.new_link` wrapped to set `after_link`). Code finding, not changed here: after T3's held link session ends, the next CAT session skips the settle. Whether `drop()` should set `after_link` is the coordinator's call.
- low3 not caught: other T3 steps call `new_cat` and `new_link` through `ctx.cat()` and `ctx.link()`, so the test's list holds both whatever the held sessions use. DEF not caught: with the source missing, `prot_defaults()` returns before the reverted line, and with it present the hard-coded values equal this tree's (3, 25, 70, 0). Neither test written (calls).
- Runs on 18235ba7: `-k "test_d_ or test_t3_unkey_ahead"` 7 passed. The whole file not run: a merge check was running. Owed: `cd tools/usbctl && nice python3 -m pytest -q -p no:cacheprovider test_usbctl.py`.
- Next: that whole-file run; a low3 test that tells the held sessions' ports apart; a DEF test on a source copy whose watt default differs; the `drop()` question; Aram's re-review.
