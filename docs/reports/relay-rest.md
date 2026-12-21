# relay-rest: a tuner relay coil left driven after a NACKed rest write

Job of 21 Dec 2026 (brief `relay-rest`), branch `relay-rest` from `origin/master` 68c7a0ff. Takes Aram's first follow-up on #227. No radio, no firmware build.

## Cause (file:line on 68c7a0ff)

- `firmware/expander/expander.c:114-121` `seq_put` sets the sequence's shadow (`q->r5`, `q->r6`) before the write and keeps it when the write is NACKed; only `q->ok` records the failure.
- A pulse's last row-5 write is the rest write, strobe back high: `seq_end` (`expander.c:124-129`), called from `seq_pulse` (`:133-146`) and, for group 1, from `expander_relay_pulse` (`:160-163`). Nothing retries it. Each write sends the whole register, so a later acknowledged row-5 write puts the strobe back, but after the last one nothing does.
- Run time (`expander_relay_pulse`, `:149-165`): a NACKed rest write after an acknowledged strobe-low leaves exp 5 bit 10 (relays 4-19) or bit 14 (relays 0-3) low on the chip. `ex->output[5]` says rest (`:162-163`). The glue (`pmr171_tuner_glue.c:153`) gets EXP_IO, and the planner retries the relay. Each retry's own rest write fixes the strobe if the bus answers. If the planner reaches FALLBACK or DEAD (`firmware/tuner/tuner.c:850`) no more pulses go out, and the strobe stays low until reboot.
- Start-up (`relay_startup`, `:168-181`; `expander_start_ms`, `:205-207`): any failed write clears row 5's `started` bit, so `put()` (`:217`), `expander_relay_pulse` (`:154`) and the glue (`pmr171_tuner_glue.c:140`) never write row 5 again. If the writes after relay 19's strobe-low (group 2, code 0xA, the sequence's last group-2 pulse) are NACKed, row 5 stays at 0x4000: bit 10 low, with row 6 holding code 0xB and 0xA in groups 1 and 2 (relays 11 and 19). That lasts until reboot.
- What a low strobe does on the hardware is not traced (Aram's note: inferred). Whether a coil draws current the whole time, and how hot it gets, is not known; a bench reading of the relay supply current with a strobe held low would settle it. The expander's TX-side checks read the shadow (`put()`, `:222-232`), so they see rest while the chip doesn't hold it. The PA and TX path are not directly touched by row 5 bits 10 and 14, except that txswitch's key-up writes bit 14 (`pmr171_txswitch_glue.c:205`, `expander_key_set`).

## Fix (c714bd98)

- `expander.c`: `relay_seq_t.bad` records whether each row's last write was NACKed. `seq_rest` writes the whole row (row 5 first) up to `EXP_REST_RETRIES` (3) more times. Rows still NACKed go into `expander_t.rest_due` and stay marked there.
- `expander_relay_rest(ex)`: one write of each marked row's shadow (its rest value), whether or not the row started. No waits and no retries, so it never blocks the main loop. `expander_relay_pulse` calls it first and moves nothing (EXP_IO) while a row is still marked. A successful `put()` of the row clears the mark, because the whole register was written. `relay_startup` stores its end levels in the shadow, the same values as before (`test_startup`).
- Glue: `rly_step` (every 10 ms tick) and `Pmr171Tuner_KeyGate` each call `expander_relay_rest` while a row is marked and `Pmr171Codec_BusFree()`. Neither changes what the gate returns. Panelsim stub added for `expander_relay_rest`.
- Default chosen: `EXP_REST_RETRIES` 3 (4 tries in a row in all). A marked row doesn't hold back the key gate. Refusing TX while a coil may be driven would be a new policy, so it is left to the owner, like follow-up 2 below.

## Tests

`firmware/test/simbus.h` gains `nack` per device: the next N transactions addressed to it are NACKed, or all of them when N is negative. The new `test_relay_rest` in `test_expander.c` arms it from the 10 ms wait inside a strobe-low:
- run-time pulse of relay 19, rest NACKed once, 3 times, always (put back by `expander_relay_rest`), always (put back by `expander_key_set`);
- start-up, from relay 19's strobe-low on: 8 NACKs (the last retry answers), always.

Before the fix: a copy of the test with the lines that use the new state (`rest_due`, `expander_relay_rest`) taken out, built against 68c7a0ff, gives 6 failures. Row 5 is left at 0x4000 in every case, once, 3 times, always ×2 (a later pulse writes again) and start-up ×2. The lines that were taken out can't build there, because that state doesn't exist yet.

After, on c714bd98: test_expander all pass; test_tune 0 failures; test_tune_glue 0 failed; and 18 other binaries built on the expander, all 0 failures: test_bandfollow, test_board, test_eepromcal, test_exp4, test_fmapp, test_fmchip, test_hop, test_hoprun, test_hopsync, test_pwrtab, test_rfpath, test_rfp_startup, test_tuner, test_txcarrier, test_txpath, test_txp_glue, test_txprotect, test_txsweep.

## Follow-up 2: the relay gate (dd6d6631; the owner's "Yes", 21 Dec 2026 about 18:26 UTC)

- Before: `tun_rly_busy` is false when DEAD (`tuner.c:902`), so `Pmr171Tuner_KeyGate` gave GO with relays not known.
- Now: `tun_rly_unknown` (`firmware/tuner/tuner.c:855`) is 1 when the planner is DEAD with a relay not known, or a relay row's rest write is still due. `Pmr171Tuner_KeyGate` (`pmr171_tuner_glue.c:211`, the check at `:227`) then returns the new `PMR171_TUNER_UNKNOWN`, after the tuner's init: a model and variant with no tuner layout gets GO before it. `RadioManagement_TunerHoldsKeyUp` (`radio_management.c:1400`) refuses it as it refuses LATE: the request and CAT's PTT dropped, reason `TXR_TUNER_RELAYS` ("TX off: tuner relays unknown", wire 63), on screen and pushed to the links. Every key-up (PTT, CAT, links, apps, TUNE) goes through `RadioManagement_SwitchTxRx`.
- Retries: each 10 ms tick writes a due rest again (`rly_step`, c714bd98), and so does the key-up check. A refused key-up, at most once per `TUN_RLY_RETRY_MS` (1000 ms, a default chosen here), sends a stopped planner back to the bypass (`tun_rly_retry`: FALLBACK, 3 tries anew; failing, DEAD again). Idle, a dead planner drives no coil. The gate lifts by itself once the writes go through and every relay is known.
- Never refused by it: relays known (at rest or a match, tuner on or off, DEAD with every relay known); boards with no tuner layout; images built without `PMR171_TUNER_RELAYS` (every relay counted known).
- Wire code 63 clashes with open #251 (chan-txoff, `TXR_CHAN_TX_OFF`, 63). Both add a line after `TXR_TUNER_WAIT`, so the second to merge conflicts in `txrefuse.h`, `txrefuse.c`, test_txrefuse and `docs/protocol.md`, and its code becomes 64 (test_pttwait here checks 63 too): the coordinator picks the order.
- Tests: on fc1e5fac the new checks don't compile (the names don't exist). On dd6d6631: test_tuner 1320 checks (8 new: unknown when DEAD with relays not known or a rest due; a retry goes to the bypass; writes through lift it; a failing retry stops again; known at rest, or DEAD with all known, never refused), test_pttwait (UNKNOWN refused with 63 and CAT's PTT dropped; a TUNE press too), test_txrefuse (63, its text, on screen), test_tune_glue, test_expander, test_tune, test_txchain: 0 failures each. `arm-none-eabi-gcc -fsyntax-only` with panelsim's flags on the glue (relays off, on, on with CAT) and radio_management.c: no errors or warnings.

## Not covered

- Panelsim not built (it is a heavy run, and the merge-check queue runs it). The firmware build is the coordinator's.
- The glue's calls (`rly_step`'s rest write, `Pmr171Tuner_KeyGate` with the relay gate and its retry clock) have no host test: test_tune_glue doesn't take them in. The pure parts (`tun_rly_unknown`, `tun_rly_retry`) and the refusal (test_pttwait) have.
- Panelsim's relay scenes not changed and not run. The rly==3 scene checks that no write goes out after the planner stops (rlyfailstop); a key-up in it would now retry the bypass. Whether its ticks ask the gate is not known.

## Next

Coordinator: panelsim, firmware build and merge check; the 63/64 order with #251.
