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

## Follow-up 2 (TUN_RLY_DEAD and the key gate): not changed, the owner's call

`tun_rly_busy` returns false when DEAD (`firmware/tuner/tuner.c:902`), so `rly_quiet()` (`pmr171_tuner_glue.c:169`) is true and `Pmr171Tuner_KeyGate` (`:208-214`) gives GO with `rly.known` short of every relay. The change, if the owner chooses to refuse TX, would go in `Pmr171Tuner_KeyGate`: return a refusal when `rly.failed == TUN_RLY_DEAD && rly.known != tun_rly_all(map)`, perhaps also while `pmr171_expanders.rest_due` is set. It would touch `RadioManagement_TunerHoldsKeyUp` (`radio_management.c:1393`; LATE refuses and drops CAT's PTT, with `TXR_TUNER_WAIT` or a new reason in txrefuse), test_tune_glue, and panelsim's relay scenes. With DEAD the radio could not transmit until reboot.

## Not covered

- Panelsim not built (it is a heavy run, and the merge-check queue runs it). The firmware build is the coordinator's.
- The glue's two new calls have no host test: test_tune_glue doesn't take in `rly_step` or `Pmr171Tuner_KeyGate`.

## Next

Coordinator: firmware build and merge check.
