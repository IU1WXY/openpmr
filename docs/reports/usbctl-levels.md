# usbctl-levels: runner rows for the remote-control plan's top gaps (21 Dec 2026)

Branch `usbctl-levels`, stacked on `usb-run` (draft #215). No radio, no firmware build, nothing keyed. Brief: `~/.local/state/openpmr/briefs/usbctl-levels.md`.

## Done
- `4d430e3c`: rows R10-R12 in `tools/usbctl/usbctl.py`, their guards, the fake radio's new answers and the host tests.
  - Guards: `rig_guard` takes `l` (STRENGTH, RAWSTR, RFPOWER, RFPOWER_METER, SWR only), `L RFPOWER` (above 0, at most 1), `u TUNER`, `U TUNER 0/1`; never `G`, never another level. `cat_guard` takes 0x11, 0x12 as setters, 0x27, 0x53, 0x66, 0xF0 as queries with no data, and broadcast FM 0x02 d0 0-2, 0x03, 0x04, 0x05 d0 1; 0x21 d0 2 stays `--tx` only.
  - R10: `l STRENGTH RAWSTR RFPOWER_METER SWR` and `t` three times, CAT 0x2D d0 beside them (no TX bit, 0-33), probe TX off; `L RFPOWER` 0.05, 0.5, 1.0 read back by `l RFPOWER` and the radio's step (link STATE, probe) against `cat_power_step` (either range); start step put back.
  - R11: needs 0xF0 "OPMR" layout 1 or later (tuner-bit, #261); else it fails as "not run". `u TUNER` against 0x0B d21 bit 6; `U TUNER` to the state it has (must not press), the other state, and back; each read by the bit and a fresh rigctl, TX off after each (0x0B d0, probe).
  - R12: 0x0F mic, 0x10 compression, 0x11 bass, 0x12 treble swept by 0x2E bytes 2-5 and restored; 0x19 NR, 0x1A NB by 0x0B d12 and restored (NB's own state under NR on can't be read: left off, noted); 0x18 put back on its own filter path (0x0B d15); 0x27 replies 00; 0x53's byte equals 0x66's first; 0xF0 logged; broadcast FM answers as `cat_dispatch.c` says, 0x0B d0-d16 unchanged.
  - Fakes: the fake radio answers 0x2D, 0x27, 0x53, 0x66, 0xF0, drops 0x02 d0 1-2 and 0x04, keeps NR, NB, filter and a tuner that 0x21 d0 0/1 toggles; its 0x28 now follows `cat_power_step` (was `1 + d0 x 24 / 100`); `rigctl_rx` stands in for the patched driver, `blind_tuner` for the old one.
- Plan copy: `docs/reports/remote-ctl-plan.md` from `origin/remote-ctl-plan` (#268 is not merged), Runner column and gap items 1 and 3 updated. It will conflict with #268 when both merge: take this copy's rows.

## Skipped CAT commands, and why
- 0x1D band: needs a band-to-frequency table (the plan says so); not written here.
- 0x22 span: the wire-to-code order (cat_dispatch.h:164) was not traced; 0x0B d16 now carries the span (5 - code), so a row can restore it once the order is read.
- 0x39 spectrum: its 512-byte reply is not a CAT frame the runner's parser takes.
- None in the gap list is keyed or writes calibration in our firmware: 0x02-0x05 only echo or drop.

## The tuner inversion (radio-hamlib-1 row 8)
Cause: the Hamlib driver of that run (c62b57a99). CAT 0x21 d0 0 and 1 are both a short TUNE press that toggles (cat_dispatch.h, `CAT_CTL_TUNE`), and that driver didn't know the radio's state, so `U TUNER 1` with the tuner already on turned it off and the driver reported its own 1. The "runner" read in that review was the hand run's probe word, not usbctl (usbctl had no tuner read); it moved as a toggle predicts. Fixed in the driver on `pmr171-levels`: ac831395f refuses a set until the state is known, 08f351a5d reads 0x0B d21 bit 6 on OpenPMR firmware (the bit is #261, open). Nothing to fix in the runner; R11's first step (a set to the current state) fails on the old behaviour (test `blind_tuner`).

## Tests (`tools/usbctl/test_usbctl.py`, run alone)
- Before, on ef8408ae: 98 passed, 8 skipped.
- After: not run. Merge checks ran back to back from 22:24 to past 22:37 UTC and the job ran out of calls waiting; the coordinator runs this file (one command: `python3 -m pytest -q tools/usbctl/test_usbctl.py`).
- New: `test_level_and_tuner_guards`, `test_level_rows_pass` (R10, R11, R12), `test_level_rows_catch_faults` (TX bit in 0x2D, the old driver's blind press, no tuner bit, a broadcast FM command that moves the dial).

## Record
- The baseline run started while a merge check was running (the brief says wait): an 11 s run of this one file, my mistake; later runs waited.

## Next
- Device steps (need the radio, tuner-bit firmware for R11): 1. `usbctl.py R10 --paths cat,link,rig`; 2. `R11`; 3. `R12`; each restores what it changed.
- Left: 0x1D, 0x22, 0x39 rows; keyed `l RFPOWER_METER`/`SWR`; link SET_STEP, TUNER_*, HOP, CRYPT, MEM writes (plan gaps 2, 4-7).

## Round 2: radio-rx-6 (R10-R12 on usb-rerun-22dec)
- `b0c28b7e`: merge of `origin/usb-run-2` (527d05a3): R4 and R10 take the top power step from the ELF (`STEPS`, usbctl.py:71). One conflict, the fake's 0x28 step (test_usbctl.py:186): kept `cat_power_step(0, d0)`, the firmware's (cat_dispatch.c:499). R10's failed probe values 29, 18, 5 give 30 - lvl = 1, 12, 25, the wanted steps; its label now names `STEPS` (usbctl.py:2179). Not run on the radio again.
- `0741f6a8`, runner and fake:
  - R11 (usbctl.py:2201): no 0xF0 answer, or an echo with no data, records why and exits 4 "skipped" (`Skipped`, usbctl.py:97, 2352), no tuner command sent; an answer that isn't "OPMR" layout 1 or later still fails the gate.
  - R12 mic gain (usbctl.py:918): wanted 2-99, the Mic gain row's range: runner fault.
  - R12 NR (usbctl.py:2243): in FM, NR on is wanted to read 0: runner fault.
  - R12 0x18 (usbctl.py:2263): sends one path up (wanted over the start), then the start path back (wanted the start); each note says what it wants: runner fault.
  - Fake: 0x18 keeps d0 (test_usbctl.py:158), no NR in FM (:155), mic gain starts at 15, not 0 (:49).
- New tests: `test_R11_skips_without_identify` (none, empty), `test_mic_gain_ends_and_R12_in_fm`; the R11 fault case now answers "OPMR" layout 0. The first run of the new tests failed one check, "0x0F mic gain restored" 0 read 2: the fake started at 0, which the row can't hold, so the fake was changed, not the check.

## R12 failures: causes
1-3. 0x0F 0, 100, 101 read 2, 99, 99: the firmware clamps to UHSDR's Mic gain row on purpose (`pmr171_cat_glue.c:671-672` on usb-rerun-22dec, `MIC_GAIN_MIN` 2, `MIC_GAIN_MAX` 99, `uhsdr_board.h:113-114`). The row wanted the dispatcher's 0-100. Runner fixed. Whether the stock reads back 0 and 100 is not known: no doc records it. Sending 0x0F 0 and 100 to the stock and reading 0x2E byte 2 would settle it. If it does, a firmware job would scale 0-100 onto 2-99 in that glue case rather than clamp.
4. 0x19 NR on read 0: no DSP state in FM by design (`pmr171_menu_glue.c:131-133`, `UK_MENU_DSP_MODE`: "none in FM"). The run ended on FM (review End state). R12's start mode isn't in the CSV, and the frames log wasn't read, so it is not checked that R12 ran in FM. NR on is only tested outside FM: running R12 on a USB frequency covers it.
5. 0x18 set 2 read 2, wanted 1: the row's wanted value was wrong. The stock (`bw-cat-trace.md:13`) and ours (`pmr171_cat_glue.c:596-604`) take the next path the mode has from d0 - 1 up, so d0 itself when the mode has it; cat-fill.md:20 read 14 and 12 back as sent. Runner fixed.
- No firmware fault found. No radio and no firmware build in this round.
- Slip: one command held an empty heredoc (`python3 - <<'X'`, no body; it ran nothing), against the no-heredoc rule.

## Next (round 2)
- On the radio: R10 with `--elf`, R11 (expect "skipped" on usb-rerun-22dec, a run on tuner-bit #261 firmware), R12 on a USB frequency.
- Tests 21 Dec 22:51 UTC at 0741f6a8: `pytest -q tools/usbctl/test_usbctl.py` 124 passed, 8 skipped (106 passed, 8 skipped on 22992c12; 121 passed, 8 skipped on the merge b0c28b7e).

## Round 3: R13-R15 (usbctl-rows, 21 Dec 2026)

- Brief and code differ: the plan's 0F/10/11/12, 18/19/1A and NR/NB gaps were already sent by R12 (#271). New rows cover what was left: 0x1D, 0x22 and G TOGGLE.
- `f82c879d`: R13, R14, R15, `Rig.answer`, rig_guard lets `G TOGGLE` through and nothing else under G, the fake radio's 0x1D, 0x22, 0x0B d16 and `G`, and the tests below.
- R13, 0x1D band: wire 1-11 are stock bands 0-10, 12-13 as sent, the rest none (`cat_dispatch.c:52-75`); the glue maps stock 0 to UHSDR's 160 m and the rest to band - 1 (`glue_set_band`); the band memory is used as stored: our SET › BAND-PULL (id 505, `EEPROM_PMR171_BAND_PULL`, off by default) is the stock's OUT-BAND-EN the other way round, off keeps the frequency, on pulls it to the band start + 3 kHz (`ui_driver.c:3654`, `firmware/bandpull/bandpull.c`). The edges are the union of `radio_management.c`'s region rows. Not checked: "ignored in TX" (the row never keys) and `ts.band` by the probe (`txrows.FIELDS` has no `ts.band`; the dial is read instead). With BAND-PULL off, a band memory outside its band fails the row: radio-rx-7's wire 12 read 225000000, and an SWD read of `vfo` (run 20261221T235033Z-symbol) shows VFO A's 2 m memory (band 11) holds 225000000 and 4 m's 77077000, so that fail is the row's check, not the firmware. How those values got there is not known. Row fix still to do: accept VFO A equal to the band's stored memory (read by the probe) when BAND-PULL is off.
- R14, 0x22 span: d0 is clamped to 0-5 (`cat_dispatch.c:286`), the glue sets `sd.magnify`, and 0x0B d16 reads 5 - code (`cat_status.c:25`). 0x2E byte 14: `cat_status.c:108` copies `p->span`, but no radio-side writer of it was found in the glue, so its read-back is not known; the row logs it beside each set.
- R15, G TOGGLE: on catsim with Hamlib `08f351a5d` (`~/.local/hamlib-openpmr`), `rigctl -m 40001 G TOGGLE` exits 0 and prints "Feature not available" on stdout (this build also prints its trace lines on stdout with no `-v`); with `-vvvv`, `rig_vfo_op` returns -11 (vfo_op NULL) and catsim logged only rig_open's 0x0B polls, so no frame reaches the radio. Confidence: high for this Hamlib build.
- Tests on `f82c879d` (`tools/usbctl/test_usbctl.py -k 'not catsim'`, under nice): 131 passed, 8 deselected in 20.60s. New: `test_band_span_toggle_restored_and_guarded`, `test_band_span_toggle_rows_catch_faults` (band ignored, span read inverted, a toggle that acts), and R13-R15 in `test_level_rows_pass`. The catsim cases were not run (a merge check was running; L7 is a timing run).
- Device steps (receive only): 1. `python3 tools/usbctl/usbctl.py R13 --run RUN/R13 --elf ELF`; 2. `R14 --run RUN/R14`; 3. `R15 --run RUN/R15`. Each puts back what it changed; R13 visits 13 bands, so the band memories of those bands are left as the radio holds them.
- Next: the coordinator runs R13-R15 on the radio.
- R13 fix (r13-fix, `3c50366b`): with `--elf` the probe reads VFO A's stored memory of the band (`vfo` + band x 8: `VfoReg` is 8 bytes, `uhsdr_board.h:235`; the UHSDR band by `band_uhsdr`, as `glue_set_band`) before each select, and the row passes when VFO A lands inside the band or on that stored value. Without `--elf` an out-of-band landing is logged as "stored memory not read" and counted in the summary, not failed. The 0, 14, 255 checks are unchanged. Assumes VFO A is the active VFO (the glue loads the active one's memory). Test: `test_r13_band_memory_out_of_band` (probe pass, no-probe note, a landing off the stored value fails); `tools/usbctl/test_usbctl.py -k 'not catsim'` on `3c50366b`: 141 passed, 8 deselected. Radio: `python3 tools/usbctl/usbctl.py R13 --run RUN/R13 --elf ELF`.

## Round 4: R16-R19 (usbctl-link, 21 Dec 2026)
- `27b5affd`: R16-R19, `Cat.spectrum` (0x39's reply has LEN 0, so the frame reader can't take it), `link_guard` lets SET_STEP (one step, the receive rows only), TIME_SET, MEM_GET, CHAN_INFO_GET, CHAN_READ through, and MEM_SET or CHAN_SET only to the index a row put in `Link.spare` (R19's, read empty first; CHAN_SET tags 0x01, 0x02, 0x03, 0x08, 0x0C only); the fake radio's 0x39, menu, SET_DESC, SET_STEP, pushes, TIME_SET and channel store.
- R16 0x39: one 520-byte frame a request, CRC good, no second, TX off and VFO A unchanged. R17: MENU_READ paging, SET_DESC (AGC's choices, the volume's step), SET_STEP +1 and -1 on the handset volume, restored. R18: TUNER_STATE, HOP_STATE, CRYPT_STATE pushed after HELLO and in a control session, in range; TIME_SET refused listen-only, no ERROR in control. R19: MEM_SET and CHAN_SET on a spare channel, read equal, cleared.
- Defaults chosen: R19's channel holds STATE's RX frequency and mode (the dial is always in the model's range), name "R19", TX off where CHAN_INFO lists tag 0x0C; R18 sends the host's true UTC and doesn't undo it (the link has no read of the radio's time base).
- Not rows: CAT 0x27, 0x53, 0x66 and broadcast FM (R12 sends them; the plan's "gap" is out of date); TUNER_MEM and TUNER_MEM_CLEAR (no such link message; tuner memory is EEPROM 571-618, the tuner glue's only); scan (no link or CAT message starts one: the channel keys do, `pmr171_chanui_glue.c` `CUI_A_SCAN_MEM`, `CUI_A_SCAN_BAND`).
- Not known until the radio run: whether the radio's PONG, SET_DESC_R choice count for AGC and HOP_STATE's rate while off (0 is taken as off) match what the rows expect; a mismatch fails the check and is a finding.
- Tests on `27b5affd` (`tools/usbctl/test_usbctl.py -k 'not catsim'`, under nice): 140 passed, 8 deselected in 14.62s. New: `test_r16_r19_guards`, `test_r16_r19_pass`, `test_r16_r19_catch_faults` (7 faults). Catsim tests not run: R16-R19 send nothing through Hamlib.
- Device steps (receive only): 1. `python3 tools/usbctl/usbctl.py R16 --run RUN/R16`; 2. `R17 --run RUN/R17`; 3. `R18 --run RUN/R18`; 4. `R19 --run RUN/R19`.
- Next: the coordinator runs R16-R19 on the radio; the remote-ctl plan's table marks these rows.

## Round 5: K1-K4, the keyed gaps (usbctl-keyed, 22 Dec 2026)
- Commits `cae250a9` (K1-K4; `x_prologue`, `x_pre` and `keyed_tries` taken out of X with X's behaviour kept, its 141 tests passing; `link_guard` lets TEXT_SEND of `TES ` text to the CW keyer through for K4 alone, and its clear always) and `b33e9438` (K3 and K4 hold their CAT or link session through the key-up: the fake unkeyed a tune when the CAT port closed, as T3's port-close rule; K4 pings the link each second, the session's idle limit being 5 s). Not known until the radio run: whether a short TUNE press keys (K2 finds out and stops there); how long the internal tuner's long tune takes (K3 fails past the 5 s cap); the SWR trip setting's units (logged raw); the CW break-in delay (logged); RFPOWER_METER's watts per unit (the ratio logged); whether a closed CAT port ends a tune or a closed link ends a CW send. Defaults chosen here: K1 reads 1.5 s in with an SWR tolerance of 0.1, K2 watches 2 s per press, K4's text keys 3-4 s. The brief's "link KEY" for CW: no link key keys CW, so K4 sends none.
- Tests on the tree committed as `b33e9438` (`tools/usbctl/test_usbctl.py`, under nice): 232 passed, 8 skipped. New: `test_k_rows_pass_with_only_their_frames`, `test_k_guards_stop_before_any_keyup` (14 guards on each row), `test_k4_refused_on_a_receive_only_image`, `test_k_trip_or_limit_stops_and_unkeys`, `test_k2_stops_at_the_first_press_that_keys`, `test_k2_presses_keep_the_gap`, `test_k_cap_unkeys_within_5_s`, `test_k_three_tries_then_the_gap_to_the_next_band`, `test_k1_gap_between_steps_and_meter_checks`, `test_link_guard_text_send_cw_only`, `test_cw_text_keys_3_to_4_s`. Device steps (keyed, by the coordinator): 1. K2; 2. K1; 3. K3; 4. K4, each `python3 tools/usbctl/usbctl.py ROW --run RUN/ROW --tx --elf ELF`. Next: the coordinator runs them; the remote-ctl plan's gaps 2 and 7 then point here.
