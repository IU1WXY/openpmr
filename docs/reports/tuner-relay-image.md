# tuner-relay-image: a test image that drives the tuner relays, the tune refused, and its SWD check

Brief: `docs/briefs/tuner-relay-image.md`. Branch `tuner-relay-image`. Full check needed: the coordinator runs `tools/merge-check.sh`.
The brief names `tools/run.py`; the row is in `tools/swd/run.py` (the file that exists).

## Done
- `709ca10f` `tools/swd/run.py`: row `tuner-relays ELF --label start|on|off`, read only (no halt, no write, no reset), with 9 tests in `tools/swd/test_run.py` (pass, four failures it must catch, four refusals).
- `fea71b54` fork glue `pmr171_tuner_glue.c`: `TUN_TUNE_ON`, 1 only with `PMR171_TUNER_RELAYS` and without `PMR171_TUNER_NO_TUNE`; the long TUNE key (`.allowed`, so CAT's TUNE too) and the auto tune (`auto_pend`) use it in place of `TUN_RELAYS_ON`. Without either flag both are 0, as before. `tools/build-uhsdr.sh firmware-pmr171-tunerrelays`: both flags, then the layout, legacy, EEPROM, NOR and full pin checks (not the saicheck).
- `9a0d8d1c` the row finds `tuning` and `pend_start` as `NAME.lto_priv.N`: the base `firmware-pmr171` ELF lists them so (link-time optimizer); `rly` keeps its name. A name listed more than once is refused.
- `5a29d5ab` `docs/device-runs.md`: the row in the rows table and "Plan: the tuner relays on our image", marked as needing the owner there.

## Expected values and where each comes from
- exp 5 `0x4400`: `expander_startup` row 5 (`firmware/expander/expander.c`); the start-up sequence (`tuner_startup_seq`, `relay_startup`) ends with bits 14 and 10 high (group 2's pulse raises 10) and clears bits 9 and 13, already low. The glue's `latch()` puts the strobe back to rest after each pulse.
- exp 6 `0x5ab4`: `expander_startup` row 6. The sequence's last codes per group are 4, 11 and 10 (`{0,4}`, `{1,11}`, `{2,10}`), the same nibbles; selects bits 12 and 14 stay high, 13 low. The planner's release (`tun_rly_step`, `prev`) latches each group's earlier code back, so the word is the same once the planner is done.
- Only a key-up writes the source codes (`firmware/txswitch/txswitch.c` line 316: `keyed`); no key-up in these rows.
- Relays known `0xfffff` (`TUN_RLY_N` 20); start-up positions `0x0000b` (`TUN_RLY_START`); bypass `0xffff4` (the PMR-171 layout in `firmware/tuner/tuner.c`, invert 0).
- With the tuner off the planner moves all 20 relays from `0x0000b` to `0xffff4` after start-up (the first tick sees `last_on` 0xFF). `pmr171_tuner_on` is a saved setting (`ui_configuration.c`), so `start` accepts either state.
- The long TUNE in this image shows "Tune held off: relays untested" (`tun_key_text`); the text is shared with the normal image, so it stays.
- `tuning` and `pend_start` 0 always: the tune is refused in this image.
- `rly` layout: `tun_rly_t` (want, latched, known, then hold/g/prev bytes, pulses, fails): 6 words.
- The row reads our firmware's shadows of the expander outputs, not the chips' pins: the owner's ears check the clicks.

## Checks (not finished: the call budget ran out while the builds waited on the build lock)
- Base `firmware-pmr171` on `beb2c2ad` (before any fork change): rc 0, 314 s; `.bin` kept as `build/tuner-relay-image/base-fw-i40h7-pmr171.bin`, SHA-256 starts `8f6107fb110130bb`.
- `tools/swd` tests `-k "tuner_relays or symbol"`: 23 passed on `9a0d8d1c`. The full `tools/swd` run was cut off by its 170 s timeout (not a failure, not a pass).
- `make -s -C firmware check test`: started on `66ce37f1`, stopped by me on the coordinator's note (it ran beside a queued build); no result.
- `66ce37f1` merges `origin/master` (10 commits, 0 conflicts, docs only: no fork file).
- Full check needed: the coordinator runs `tools/merge-check.sh`.

## Next
- Running, handed back: pid 1763571 (process group 1763573), waiting on the build lock at 03:52 UTC; it builds `firmware-pmr171`, then `firmware-pmr171-tunerrelays`, from the sources of `fea71b54` (unchanged since). Logs: `build/tuner-relay-image-firmware-pmr171.log`, `build/tuner-relay-image-firmware-pmr171-tunerrelays.log`.
- When it ends: both rc 0; `cmp build/tuner-relay-image/base-fw-i40h7-pmr171.bin build/uhsdr/fw-i40h7-pmr171.bin` must print nothing (the normal image unchanged); `arm-none-eabi-nm build/uhsdr/fw-i40h7-pmr171-tunerrelays.elf` must list `rly`, `tuning.lto_priv.N`, `pend_start.lto_priv.N` once each.
- Then the host tests under the lock, detached: `flock -w 1500 "${XDG_RUNTIME_DIR:-/tmp}/pmr171-build.lock" tools/capped.sh make -s -C firmware check test`, and the full `tools/swd` pytest.
- The owner at the radio: `docs/device-runs.md`, "Plan: the tuner relays on our image" (no key-up; listen for clicks).
