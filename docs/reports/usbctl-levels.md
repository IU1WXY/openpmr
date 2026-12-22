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

## Round 9: Aram's review of #215 at f42ef671 (usb-run-fix, 22 Dec 2026)
- `7a37ea45`: merge of `origin/usb-run` (f42ef671, its report commit). One conflict, this file: it took usb-run's text; rounds 1-8 moved word for word to `usbctl-levels-history.md`.
- `07ba1ca4`, `tools/usbctl/usbctl.py` and its tests (line numbers at that commit):
  1. Unkey result: `unkey_all` (:1423) sends the unkey on every path (`unkey_paths`, :1452) up to `UNKEY_ROUNDS` (2) times, recording each round that doesn't read TX off. T2 and T3 key through `x_keyup` (:2231): its stop unkeys on every path whatever the first exception (Stop, Ctrl-C, SIGTERM, Refused) and puts the read-back in the Stop. `main` (:3404-3420): a Refused or Skipped with TX read on, or not read, unkeys; a failed unkey ends STOPPED, loud, "CHECK THE RADIO NOW", for every kind of stop.
  2. Link stop rules: the probe's watch holds every T key-up's stop rules, as X's: a pass over 250 ms late or a failed read, SWR over 3, PA 50 C or unknown, supply under 11.5 V. `watch` (:1569) also stops on a supply of 0 in the link's pushes.
  3. CAT and Hamlib: the same `x_keyup` on all three paths, the path's session held open through the key-up (`t_path`, :1634), PTT on again every 250 ms on the link; the rig path reads Hamlib `t` while keyed, with no CAT session (a CAT close can unkey: T3 cat).
  4. Holds: T2 and T3 take `--hold` 3-5 as the key-down's cap (`t_keyed`, :1616; `x_hold` 3.75 s at most); each call while keyed is time-limited; no probe read while keyed but the watch. T3 (:1767) drops control 2 s before the cap (rig at once) and the runner unkeys at the cap. T4 (:1841) is refused: its 40 s key-up is past the bound.
  5. Band and port: above 30 MHz a key-up needs `--load` naming the load on that port (`t_load`, :1465, in `tx_setup` and in `x_tx_path` :2207 for X and the K rows). The question added: "which port has a load on it, and what is it?". `x_tx_path` runs before each T key-up: split and VFO B off, RIT and XIT 0, TX frequency plus XIT in the region's bands.
  6. Protections: `pre_key` (:1520) reads the SWR trip, watt protection, PA temperature limit and TX range, and refuses one off or out of its range.
  - Low, T3's own unkey outside the try: gone, the unkey is `x_keyup`'s. `x_keyup` (:2279): with `ends`, a key-up txlast counted that ended between two passes is "ended" (rigctl's exit in T3 rig), not "not seen".
- Not done: the other low item (DTR and RTS on open; receive rows not confirming OpenPMR): receive rows, outside this brief.
- Defaults chosen: `UNKEY_ROUNDS` 2; `HF_TOP_HZ` 30 MHz (the port split was not checked: everything above HF needs `--load`); T3's loss 2 s before the cap (`T3_AFTER_S`); txlast's keyed ms within 600 ms of the cap (`T_TOL_MS`); a CAT or Hamlib read while keyed only with 1.5 s of the hold left.
- Tests (`tools/usbctl/test_usbctl.py -k 'not catsim'`, under nice): 332 passed, 8 deselected on 07ba1ca4. The same tests on the old `usbctl.py` (7a37ea45's): 41 failed, 291 passed; there T2 keyed 10/10 at 145.5 MHz with no load named.
- New: `test_t2_live_stop_rules_on_every_path` (8 stops x 3 paths), `test_failed_unkey_is_loud_whatever_stopped_the_row`, `test_refused_with_tx_on_and_a_failed_unkey_is_loud`, `test_t3_hold_bounded`, `test_t3_cat_not_unkeyed_is_capped`, `test_vuhf_needs_load`, `test_t2_refuses_a_protection_off_or_split`, `test_link_watch_zero_supply_stops`.
- Changed tests: the keyed T tests run on X's fakes (`trig`: the probe's watch, the region's bands, Hamlib `t`); `test_t2_keys_and_unkeys` gained the rig path; `test_t4_tx_timer` became `test_t4_refused_past_the_bounded_key_down`, a changed expectation for the review to check.
- Finding, not fixed: the tests' gap records also go to this machine's `~/.local/state/openpmr/usbctl-last-key` (`gap_files`), with the fake clock's times; a real keyed run reads that record.
- Slip: one call held an empty heredoc (it ran nothing), against the no-heredoc rule.
- Next: the coordinator pushes this branch to usb-run; Aram reviews #215 once. T4 waits for a form the owner watches at the radio.
