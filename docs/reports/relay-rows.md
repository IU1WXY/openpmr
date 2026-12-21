# relay-rows: the tuner relay wiring in rows keyed by model and variant

21 Dec 2026, branch `relay-rows` from master 1e030df4. Brief: three of #26's four commits rebuilt on master, each as its own commit; the fourth held (below). No radio.

## Done

1. `1c1d515f` (from #26's b2140acf, review M3 and L5). The relay coils are a row of the tuner's layout table: `tun_rlymap_t rly_pmr171` (firmware/tuner/tuner.c:24), named by the PMR-171 layout row (tuner.c:41) through `tun_layout_t.rly`. The pulse's bus steps come from `relay_wirings[]` and `expander_relay_wiring(model, variant)` (firmware/expander/expander.c:99, :107); the glue's `grp[]` is gone and `wiring()` (pmr171_tuner_glue.c:79) looks the row up by `pmr171_board.model` and `pmr171_board.a`. `TUN_RLY_N` and `TUN_RLY_START` left tuner.h; `tun_rly_all`, `tun_rly_group`, `tun_rly_code`, `tun_rly_startup` and `tun_key_wait_ms` take the row. Conflicts: tuner.h and tuner.c (master's `tune_step`, fix-133-10, kept, `rly` after it), test_tuner.c (master's `test_timestop` and `test_fm_hi` kept, #26's `test_rly_rows` after). Added beyond #26: test_tune_glue.c:30 (`ALL`, new on master since #26) now reads the row's relays.
2. `01c296c4` (from de831942). The relay start-up sequence moved out of `expander_start_ms` into `expander_relay_startup` (expander.c:185), run by the glue after the board's identity from the model's row; an unknown board pulses nothing. Applied with no conflict.
3. `081f3d16` (from 4b9eaa77, fix-26-7). The relays count as known only after a start-up sequence that ran to its end with every write acked (`expander_relays_set`, expander.c:217; the tuner glue's setup, pmr171_tuner_glue.c:267). New `firmware/rfpath/rfp_relays.c` (`rfp_relay_startup`, called at pmr171_expander_glue.c:190). Conflict: panelsim sim_main.c, master's fix-133-9 TX Lock line kept, #26's `relays_set = 1` after it.

## Held: #26's 8deafefb (run.py tuner-relays reads rly.failed)

Master's `tools/swd/run.py` has no `tuner-relays` row (no `TRLY_` name or `tuner-relays` in run.py or test_run.py at 1e030df4). The row came in with #26's separate image: its comment names `firmware-pmr171-tunerrelays` and `PMR171_TUNER_NO_TUNE`, and it fails the row when "a tune started: this image must refuse it" (8deafefb's run.py). Taking the commit means adding the whole row (about 100 lines of run.py and its tests), which the brief's "leave out #26's separate image" rules out, and the row's tune check does not hold for the normal image. A choice for the coordinator: (a) a tuner-relays row adapted to the normal `firmware-pmr171` image, with the rly.failed check; or (b) leave it out. Nothing of 8deafefb is on this branch.

## The PMR-171's behaviour

- Keying: the same as the receive filters, the model id and board variant A: `rfp_variant_for` (firmware/rfpath/rfpath.c:61-66) from `pmr171_board.model` (pmr171_rfpath_glue.c:66), and the tuner's own `layout()` (pmr171_tuner_glue.c:55-59).
- Pulse: master's `expander_relay_pulse` used shift 4g, strobe `EXP_STROBE_LOW_NIBBLE` for group 0 and `EXP_STROBE_HIGH_NIBBLE` for 1 and 2, select `EXP_LATCH_SEL(g)`, select dropped for group 1 and raised at the end for group 0 (master expander.c:124-163). The PMR-171 row (expander.c:99-103) holds the same values; test_expander checks the bus writes against literals.
- Coils: test_tuner `test_rly_rows` checks each relay's group and both codes against the old constants and the whole pulse order from unknown to 0x5A5A5 against the old planner's.
- Start-up shadow: master left rows 5 and 6's shadows at their start-up values (0x4400, 0x5AB4, expander.c:35, :38) after the sequence; the new code stores what the sequence wrote. Worked through from the sequence (expander.c pmr171_startup_seq): row 5 ends 0x4400 and row 6 ends 0x5AB4 (nibbles 4, 0xB, 0xA from the last codes of groups 0-2; select bits 12 and 14 high, 13 low), the same values.
- Differences on purpose (#26's own): the start-up sequence now runs after the board's identity and not at all on an unknown board (de831942); `latch()` for the source codes returns 0 with no wiring row, where master wrote group 0 whatever the board (`Pmr171Tuner_SourceCode`, pmr171_tuner_glue.c:123; called at pmr171_txswitch_glue.c:200). An unknown board refuses every key-up (pmr171_txpolicy_glue.c:71-75), so no TX path reaches it then.

## Tests (on 081f3d16)

- test_tuner 1317 checks, 0 failed; test_expander all pass; test_tune_glue 0 failed (each commit's tree).
- Builds and panelsim: not run. tools/build-uhsdr.sh waited on a running merge check from 13:07 to 13:18 UTC; stopped at the job's call budget (process group ended and checked).

## Left for later (from #26's review, not in this brief)

- #26's L4 panelsim scene `rlytx` (157b1353) is not carried over.
- #26's last review: a board made known only through the owner's model answer leaves `rly.want` 0, so one extra coil pulse on relay 0 in receive; setting `rly.want` to the layout's bypass in `setup()` would avoid it.

## Next

Draft #227 is open; #26 has a comment pointing to it. Left: build firmware-pmr171 and firmware-pmr171-rx through tools/build-uhsdr.sh and run tools/panelsim/check.py (stubs.c and sim_main.c changed) on c85259ba or later; the merge check covers both. Decide (a) or (b) for 8deafefb.
