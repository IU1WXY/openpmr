# tuner-relay-image: a test image that drives the tuner relays, the tune refused, and its SWD check

Brief: `docs/briefs/tuner-relay-image.md`. Branch `tuner-relay-image`. Full check needed: the coordinator runs `tools/merge-check.sh`.
The brief names `tools/run.py`; the row is in `tools/swd/run.py` (the file that exists).

## Done
- `709ca10f` `tools/swd/run.py`: row `tuner-relays ELF --label start|on|off`, read only (no halt, no write, no reset), with 8 tests in `tools/swd/test_run.py`.
- `5a29d5ab` `docs/device-runs.md`: the row in the rows table and "Plan: the tuner relays on our image", marked as needing the owner there.

## Expected values and where each comes from
- exp 5 `0x4400`: `expander_startup` row 5 (`firmware/expander/expander.c`); the start-up sequence (`tuner_startup_seq`, `relay_startup`) ends with bits 14 and 10 high (group 2's pulse raises 10) and clears bits 9 and 13, already low. The glue's `latch()` puts the strobe back to rest after each pulse.
- exp 6 `0x5ab4`: `expander_startup` row 6. The sequence's last codes per group are 4, 11 and 10 (`{0,4}`, `{1,11}`, `{2,10}`), the same nibbles; selects bits 12 and 14 stay high, 13 low. The planner's release (`tun_rly_step`, `prev`) latches each group's earlier code back, so the word is the same once the planner is done.
- Only a key-up writes the source codes (`firmware/txswitch/txswitch.c` line 316: `keyed`); no key-up in these rows.
- Relays known `0xfffff` (`TUN_RLY_N` 20); start-up positions `0x0000b` (`TUN_RLY_START`); bypass `0xffff4` (the PMR-171 layout in `firmware/tuner/tuner.c`, invert 0).
- With the tuner off the planner moves all 20 relays from `0x0000b` to `0xffff4` after start-up (the first tick sees `last_on` 0xFF). `pmr171_tuner_on` is a saved setting (`ui_configuration.c`), so `start` accepts either state.
- `tuning` and `pend_start` 0 always: the tune is refused in this image.
- `rly` layout: `tun_rly_t` (want, latched, known, then hold/g/prev bytes, pulses, fails): 6 words.
- The row reads our firmware's shadows of the expander outputs, not the chips' pins: the owner's ears check the clicks.

## Next
- Wait for the baseline `firmware-pmr171` build (base commit, before any fork change), keep its `.bin`; then the glue flag, the build target, the two builds, the byte compare, the checks, merge `origin/master`, the draft PR.
