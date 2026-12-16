# tune-safety: points 3 to 5 of the review of PR #38 (16 Dec 2026)

Stacked on `tuner-stock-search` (PR #38): this branch holds #38 until #38 merges.
The review's points were checked in the code; all three were right and are fixed in 3dbf86df.

## Done (3dbf86df)
- Point 3, the margin over the SWR trip. Checked: `tun_accept_x100` gave 315 for the stock's search at
  the default limit 3, and `txprotect` trips when the SWR is over its threshold (`swr <= threshold` passes),
  default 3. Fix: `tun_cfg_t.trip_x100` (0: no cap, the engine's default); the accept limit of either search
  is never over it. The glue sets it from VSWR-THRESHOLD (`ts.vswr_protection_threshold`) each time it
  builds the config; a threshold out of 2-10 gives 2.00, the cautious side. `tun_cfg_check` refuses a trip
  outside 2.00-10.00. Bypass within the limit uses the same capped limit.
  Tests that failed before the fix: trip 3 caps the stock's 3.15 and ours at limit 5 to 3.00; trip 1.99
  refused; every set at 3.15 under trip 3 is not kept (3.00 is).
- Point 4, the dwell against the meter's rate. Checked: the dwell ended after 20 ms whatever came, and a
  dwell with no reading was judged unread. The meter's power result is an average of 5 ADC reads
  (`METERS_PWR_SAMPLES`); how often it comes was not traced here (the review says about 50 ms: not
  checked). Fix: in each dwell the first reading is dropped (it may average samples from before the
  settle's end); the dwell ends at `dwell_ms` with one counted reading at least, or unread after
  `TUN_READ_WAIT_MS` (250 ms, as `TXPR_SWR_STALL_MS`) more. With a reading every tick (the old tests) a step
  takes the same ticks as before. Tests that failed before: one reading per 50 ms, nothing for 40 ms of
  dwell, then 1.20 (dropped) and 5.00 (counted: bypass 5.00, the search goes on); no reading at all is
  judged unread only after the wait.
- Point 5, the relays at key-up. Checked: `tun_start` sets the first relay set, and on the same tick the
  engine went to P_KEY and asked for the key; the glue took `rly_busy()` before `apply()` put the new set
  in `rly.want`, so it keyed with relays still to move, and they then moved keyed. Fix: the engine asks
  for the key only on a tick after the one that sends the relays; the glue checks `rly_busy()` after
  `apply()`. Relays moving between sets during the tune, at the lowest power, are unchanged (as before).
  Test that failed before: both searches, with the relays elsewhere at start, never ask for the key on
  or before the tick that sends them.

## Bytes
- `tuner.o` alone, `arm-none-eabi-gcc -mcpu=cortex-m4 -mthumb -Os`: text 6502 to 6538 (+36). The glue's
  two lines are not measured alone. The firmware build's figures: see Tests.

## Tests (3dbf86df)
- `test_tuner`: 926 checks, 0 failed (7 failed before the fix, the 7 new checks). Only `test_tuner`
  builds `tuner/tuner.c`. The full host suite was not run (the merge-check queue runs it).
- `tools/build-uhsdr.sh firmware-pmr171` on 3dbf86df: firmware-pmr171 rc=0 147s warnings=36 errors=0;layout: bank 1 851984 B used, 65520 B free; sectors 8-9 259571 B;layout FAIL: 65520 B free in bank 1 (image ends at 0x080f0010), under 65536;nor check negative test ok: names a write command in the list, norflash_sector_erase and an ungated Pmr171Nor_Xfer;

## Not changed, for the next review
- The SWR trip takes the larger of two trimmed SWRs (`trip_swr`), the tuner reads `m->pwr`; a match at
  exactly the cap could read a little over on the trip's figure. By how much is not known.
- `tun_swr_trip_held` says the stock skips its SWR trip during the tune; whether `TXPR_SWR_STALL_MS`'s
  watchdog is held with it was not checked.
- The question in #38's report (an antenna at 2.9 stays bypassed under limit 3) is unchanged.

## Docs made out of date
- None found: `docs/settings-app.md` has no row for the dwell or the trip.

## Next
1. The coordinator's merge check on this branch once #38 merges.
2. At the radio, once tunes are allowed: the meter's real result rate, and a tune's readings per step.
