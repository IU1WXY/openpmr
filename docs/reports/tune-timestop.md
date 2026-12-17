# tune-timestop: a tune's time stop keeps its best set

Branch `tune-timestop`, from `tune-power` (PR #133, which holds #113). No radio, no key-up.

## Finding
- `docs/reports/tune-power.md`: the glue's wall stop (`time_limit_ms + 3000`, `pmr171_tuner_glue.c`) counts relay busy time; the engine (`tun_tick`, `firmware/tuner/tuner.c`) got `dt_ms` 0 while relays moved, so its `run_ms` ran behind.
- Reproduced in `test_timestop` (`firmware/test/test_tuner.c`), a glue model: 10 ms ticks, 2 ticks per relay moved, the wall stop, keying only with no relay moving. Our search, 2 s limit, three loads at 7.1 MHz: before the fix all three ended by the wall stop at 5010 ms, result STOP (bypass, best set lost): 6 checks failed.

## Next
- The fix in the engine and glue, then build and panelsim.
