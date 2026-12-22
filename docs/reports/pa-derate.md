# pa-derate: temperature derating and a duty budget (22 Dec 2026)

1.0 list item 23 (`docs/release-1-roadmap.md` on #59). Built ahead of the heat run (`pa-safety.md` §3 B), so every figure sits in the board table, marked for the heat run to set, with conservative values until then. No radio, no key-up.

## Design
- **Where.** The rules live in `firmware/txprotect` (host-tested). The glue (`pmr171_txprotect_glue.c`) turns the cap into a power level; `radio_management.c`'s level hold uses that level.
- **(a) Derating.** The row lists up to 3 points, each "from K °C under the PA TEMP LIMIT, step S at most". The cap is the lowest step of the points reached. It drops at once, keyed or not. It rises again only while unkeyed, once the reading is `derate_hyst_k` under the point. While keyed it only falls, for the rest of the key-up (as the step-down does). The points follow the PA TEMP LIMIT setting. Above them nothing changes: the step-down to step 1 at the limit less 5 and the trip at the limit are as before. An unknown reading leaves the cap as it was and refuses or trips, as before.
- **(b) Duty budget.** Keyed time over a sliding window: 30 buckets, 10 s each for a 300 s window. Every keyed tick counts (voice, CW, data, tune, any step). Keyed time leaves the window 290-300 s later.
  - At or over the cap share: the step cap below. Once it starts in a key-up it holds to the unkey, and it applies again from the next key-up while the share stays over.
  - At or over the stop share: the next key-up is refused, `TXPR_PA_DUTY`, until the share is at or under the clear share. The strip shows "NO TX: DUTY LIMIT, PA COOLING". `txrefuse` adds `TXR_PA_DUTY` with the text "TX off: duty limit, PA cooling", PTT_STATE code 64 (33-47 are full).
  - It never unkeys: only a latched trip unkeys, and the budget never latches. While keyed, `txpr_keyup` may read `TXPR_PA_DUTY` (as with low battery). The glue's key-up check uses the latch while in TX.
  - Order among refusals: after PA too hot, before the battery checks.
- **Applying the cap.** `txpr_out_t.step_max` is the highest step allowed now, keyed or for the next key-up.
  - The glue turns it into a level (step s is level 25 - s). Below step 2, or outside the power steps, it uses the lowest level, as a fail-safe.
  - `txpr_step` holds the level at or under the cap and gives the user's level back at the unkey. It changed from "any change is undone" to "a raise is undone": a user who lowers the power while capped keeps the lower power. The two rules differ only when the level is under the lowest, which can't happen in steps, so the existing `txpr_step` checks pass unchanged.
  - `Pmr171TxProtect_LevelHeld` now returns that level (0: none) rather than a flag. `RadioManagement_SetPowerLevel` holds a key-up's own power set, CAT, the open protocol and a channel recall at the cap at once, as band-drive-2/3 did for the step-down. It doesn't wait a tick at full drive.
- **TX range.** `txprotect` takes no TX range input. The protections hold in regional, filters and wide open alike, and a host test runs each choice.

## Table (`txprotect.c` rows[], PMR-171 model 6, any variant; TBR-119 and Q900 have no row, so key-up is refused as before)
| Field | Value now | Set by |
|---|---|---|
| `derate_k` / `derate_step` | 20/15/10 °C under the limit: steps 20/15/10 (limit 70: 50, 55, 60 °C) | heat run: rise rate, NTC lag (row 52) |
| `derate_hyst_k` | 3 °C | heat run: fall rate |
| `duty_window_s` | 300 s (the heat run's 5 minutes) | heat run: the time constant |
| `duty_cap_pct` / `duty_cap_step` | 50 % / step 10 | heat run |
| `duty_stop_pct` / `duty_clear_pct` | 80 % / 60 % (from 240 s keyed, about 110 s rest after a full run) | heat run |
FT8's pattern (12.6 s in 30 s, 42 %) stays under every threshold (tested).

## What the heat run must set
1. The PA temperature's rise per minute at the top step and its fall unkeyed (§3 B, step 6). These give the points, the hysteresis and the window.
2. How far the NTC lags the finals (row 52). That sets how far under the limit the first point goes.
3. Whether the budget should weigh keyed time by step. Today an hour of FT8 at step 1 counts the same as step 25. That is safe, but it may refuse low-power data sessions that run past 80 %.

## Sizes
Not measured yet: the firmware build waits for the merge check that was running.

## Tests
Not yet run on the final commit.

## Existing checks changed
- `test_txrefuse.c`: the loop over protection reasons. It keeps every old check for the reasons up to `TXPR_WATT_HIGH`. A later reason must land after `TXR_TUNER_RELAYS`, on its own code from 48 up. The `txrefuse.c` static assertion is extended the same way. This is a change of spec (33-47 are full), for the coordinator's review.

## Docs
- `docs/protocol.md`: PTT_STATE code 64 added.
- Out of date, left as they are: `pa-safety.md` §2, rows "A temperature derating" and "A duty-cycle limit" (now built, figures pending the heat run), and §4 job 8.

## Next
Firmware build for the sizes; the test counts on the final commit; the draft PR.
