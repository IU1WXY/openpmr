# Report: txprotect-trips (16 Dec 2026)

Brief: `~/.local/state/openpmr/briefs/txprotect-trips.md`. Branch `txprotect-trips` from master 7fec6f55. No radio used.

## 1. False NO_SWR trip, 17 m step 17 (17:34:55Z): confirmed, fixed in 9f773277

Cause, from the code:
- `Pmr171TxProtect_Tick` runs from the main loop at most every 10 ms (`ui_driver.c`, the SysTick block) and passes `dt = ms - last_ms`, the whole time since its last tick.
- `txpr_tick` zeroes `swr_wait_ms` at the first keyed tick (`!p->was_keyed`), then adds that tick's full `dt_ms` to it (`txprotect.c`, the SWR result watchdog). So the time between the last unkeyed tick and the first keyed tick counts as keyed, though the key-up (`RadioManagement_SwitchTxRx`, run in the same loop pass, just before the tick) happened somewhere inside it.
- The record says 25 ms keyed (`keyed_ms`, the same SysTick `ms` as the tick). The trip needs 250 ms in `swr_wait_ms` (`TXPR_SWR_STALL_MS`), and nothing carries over from an earlier key-up. So the first keyed tick's `dt` was at least 225 ms, most of it before the key-up. Aram's lead is right.
- Not known: what made that gap 225 ms or more. The candidates in the code are the key-up's own steps (the TX switch's WAIT steps, `Codec_PrepareTx`, the audio mute busy-wait in `RadioManagement_SwitchTxRx`) and any other main-loop task in that pass. A SysTick stamp of the key-up's start and its drive-on in the `pmr171_txlast` record would settle it.

Fix:
- `Pmr171TxProtect_DriveOn()` (new, `pmr171_txprotect_glue.c`) takes `HAL_GetTick()` when the key-up's drive goes on, called in `RadioManagement_SwitchTxRx` right after step 10 (`DriveOps`). `ts.txrx_mode` turns TX a few assignments later, with no wait between them.
- The glue passes `pre_key_ms` (new `txpr_in_t` field): on the first keyed tick, the part of `dt` before the drive went on. A stamp outside that tick's span passes 0.
- `txpr_tick` leaves `pre_key_ms` out of `swr_wait_ms` on the first keyed tick only. Every later keyed tick counts in full, and so does the time after drive-on, so a stall while keyed still counts in full. A `pre_key_ms` of 0 (not known) counts the whole `dt`, as before.
- Not changed: TOT's `tx_ms` still takes the first tick's full `dt` (at most that gap, on the safe side). The audio-clock watchdog counts unkeyed time by design.

Test that failed before the fix: `test_txprotect` `test_watchdogs`, "240 ms before the key-up, 15 ms keyed: no NO_SWR" (3 checks failed before the core change). Added with it: a stall after drive-on trips (250 of 300 ms), an unknown key-up time counts all of `dt`, and `pre_key_ms` on a later keyed tick is ignored.

## 2. No SWR trip at SWR 14, 10 m key-up 102 (about 17:42Z): by design, the tuner's hold

- With the threshold valid, only `swr_scan` stops both the SWR trip and the NO_SWR watchdog. A result stream that stopped would have tripped NO_SWR, and a bad threshold refuses the key-up. The glue sets `swr_scan` from `Pmr171SwrSweep_Scan()` or `Pmr171Tuner_SwrHeld()`. The record doesn't say which, but the run was a tune.
- `Pmr171Tuner_SwrHeld()` is `tun_swr_trip_held()` (`tuner.c`): 1 while a tune runs (`phase != P_IDLE`). The rule is the stock's (`tuner.h`: "The stock skips its SWR trip for the whole tune"; commit 2034d001).
- Bounds while held (`tun_tick`): keyed only at the lowest power step (`TUN_RES_POWER` ends it otherwise); keyed time capped by the tune time limit (default 20 s, 2 to 40 s) and TOT; PTT, CAT PTT and the PTT line end the tune (`TUN_RES_PTT`), which ends the hold the same tick. These txprotect checks still act during it: TOT, PA temperature, the battery, the audio-clock watchdog and the watt limit (on by default, 21 W HF), which counts "during the scan and tune too".
- Not bounded in real watts: the hold trusts the lowest step to be low power. On that image the lowest step at 10 m gave about 21 W (owner's meter, #15) while ours read about 1.1 W, so the watt limit could not see it. #36 on master fixes step 1 at 10 m. On master, a bad match during a tune can run up to the time limit at what the lowest step really gives.
- Not known: whether key-up 102 was the tune's own key-up (`ts.tune`) or a PTT press. A PTT press ends the tune, so the hold can't have covered a PTT key-up.
- Out of date: `tuner.h`'s header comment ("the SWR trip stays armed (no scan flag)") contradicts its own `tun_swr_trip_held` comment and the glue. Not changed here.

## 3. 40 m step 19 first try (16:59:05Z, PTT asked, no key-up counted)

Not traced: no budget left for it. Next step: read the key-up refusal chain in `RadioManagement_SwitchTxRx` (`Pmr171TxRefuse_Note` reasons) against the `pmr171_txlast` and refusal records of that try.

## Tests (commit 9f773277)

test_txprotect ok (0 failed); test_txchain 0 failed; test_keyup_ops ok; test_vupower ok; test_tune ok. Full host suite not run (brief).

## Build

`tools/build-uhsdr.sh firmware-pmr171` on 9f773277: rc=0, errors=0, 36 warnings (137 s); flash guard 59 checks, 0 failed; bank 1 806148 B used, 111356 B free; layout ok; bool order check 0 failing.

## Defaults, dependencies, permissions

No new settings or defaults, no dependencies, no permission changes. Docs made out of date: none beyond the `tuner.h` comment above.

## Next

Draft pull request open; the coordinator reviews and runs the merge check. Item 3 needs its own job.
