# watt-weighted: the watt limit's weighted time (issue #103)

Branch `watt-weighted`, from master 1e030df4. Brief: `~/.local/state/openpmr/briefs/watt-weighted.md` (local).

## Done

- 41a48276 (`firmware/txprotect/txprotect.c`, `.h`, `firmware/test/test_txprotect.c`): the watt limit now trips on
  the stock's 25 results in a row (kept, so never later than before) or on weighted keyed time over the limit, as
  #118 did for the SWR trip. Each result over adds the keyed time since the previous result, weighted by
  forward / limit within 1 and the row's cap; it trips once the time reaches the row's time with at least 2 results
  in a row over. A result under the limit and unkeyed time take off half the time passed. The time is not cleared
  at a key-up; the count in a row still is.
- Kept: fix-133-5/6's tune floor (a tune's result under the shown floor and not over the limit neither adds nor
  takes off time, nor resets the count), NaN counts as over (weight 1), the V/UHF pass of vu-uncal and
  fix-134-2 (a passed result neither adds nor takes off; the pass's time-out trip clears the time).
- Reused from #118: the fade (`swr_fade` became `dose_fade` on either time), `TXPR_SWR_TRIP_MIN`,
  `TXPR_SWR_FADE_DIV`, and the row's `swr_trip_ms` (1250) and `swr_weight_max` (8), `txprotect.c:22-24`.
- The watt time has its own keyed time since the last result (`watt_wait_ms`): `swr_wait_ms` stays 0 during the
  scan and tune, where the watt limit still counts.
- Docs commit: `docs/manual/06-protections.md`, the watt protection's row and a line in the changes list.

## Defaults I chose (for review)

- Weight: forward / limit, not squared. The SWR trip squares SWR / threshold, a voltage ratio; watts are already
  power. With the 25 W default, 50 W trips in 625 ms of keyed time; 8 x the limit or more in 156 ms (the 4th result at 50 ms).
  Existing test lines below are the base commit's.
- Same base time and cap as the SWR trip, from the same row fields, rather than new row fields: one figure for
  both trips per model. New fields are a small change if the owner wants them apart.

## Tests (test_txprotect, commit 41a48276)

`txprotect: ok (0 failed)`. New `test_watt_time`: short key-ups at 21.5 W over 21 W (24 results each, the count
never reaching 25) trip at key-up 2's second result; the same with unknown readings; 40 key-ups at or under
21 W add nothing; 500 W trips at the 4th 50 ms result; one result never trips, the second does; 60 ms results at
21.1 W trip at the 21st; results under the limit fade it; 2.5 s unkeyed clears a near trip; during the scan it
adds; in a tune, 2 s of results under the floor keep the time (the 18th over trips, the count at 18) while results
under the limit and over the floor fade it; the time carries from a tune into the next key-up.
The new test uses the new field `watt_dose_ms`, so it does not build on the base commit; it was not run there.

Changed existing assertions (please review; none weakened in what they claim):
- `test_watt` lines 496 and 501 (the widest messages at 500 W): the trip now comes at the 16th result, and
  `out.tripped` is set only on the trip's tick, so the check reads the latch (`p.latch == TXPR_WATT_HIGH`) with
  `out.unkey`.
- `test_swr_watt` lines 544 and 547: 24.3 W over 21 W at 50 ms results now trips at the 23rd result, not the
  25th ((10 + 22 x 50 ms) x 24.3/21 reaches 1250 ms); the checks now want 23.

## Not run

No radio. No full host suite (the merge-check queue runs it). No firmware build: see Next.

## Process note

In call 14 a command held an empty heredoc (`python3 - edit2.py <<'X'`), against the rule for scripted edits; it
ran nothing and changed nothing.

## Next

Draft pull request #232 is open. The `firmware-pmr171` build was not run: at 13:50 UTC a merge check (check-222,
started 13:29 UTC) was running with 2 more queued, past this job's budget, so the build is left to the coordinator
(or to #232's merge check, which builds it).
