# vu-uncal: an unknown V/UHF watt reading at the lowest step

17 Dec 2026. Brief: `~/.local/state/openpmr/briefs/vu-uncal.md` (local). Branch `vu-uncal` from master f8543685. No radio, no key-up.

## Result
The watt protection now lets an unknown (NaN) V/UHF reading pass, but only when every condition below holds. Anything else trips after 25 results, as before. In practice the pass is likely to stay closed until the V/UHF meter factor is measured, because the SWR trip probably has no live reading on V/UHF at the lowest step (see Finding).

Conditions for the pass (`firmware/txprotect/txprotect.c`, the watt block):
- the forward reading is NaN (the V/UHF factor `limit_x100[1]` is 0) and the TX frequency is at or above `vu_from_hz` (100 MHz). 6 m, HF and a frequency of 0 never pass;
- the power is at the lowest step: `ts.power_level == RadioManagement_PowerLevelMin()` in the glue, with tune's level counted as the level then in use;
- the SWR trip is on (threshold 2-10) and outside the scan and tune;
- the SWR trip is live: the result's SWR comes from a forward of at least 0.08 W in the stock's own watts (`METERS_SWR_FWD_MIN_W`, the floor where the meter computes the SWR from the two detectors; `meters_t.trip_swr_live`);
- the TX timer is on (40-60 s; off closes the pass).
- What stays on: the SWR count, the timer, the PA temperature, the watchdogs and the battery bounds (each one tested with the pass open). A known reading over the 6 W cap still trips at the lowest step.
- `PMR171_VU_CONFIRM` stays 0, and holds b, c, d and e of the assessment are untouched, so V/UHF TX stays refused by those holds.

## Finding: the SWR trip on V/UHF with an uncalibrated factor
- It reads the same two inputs as on HF (ADC3 inputs 1 and 2), on HF's curve, with a coupling of x1 (no coupling band above 60 MHz, `pmr171_meters_glue.c`). It does not use the watt factor, so its value is never NaN for that reason.
- Its floors are in the stock's own watts F. Under 0.05 W it reads 1.0 ("no carrier") unless the fault rule fires (reflected of 0.08 W or more, raw), which reads as the maximum and trips. From 0.05 to 0.08 W it keeps the last SWR. At 0.08 W and above it computes the SWR. Master has no 0.25 W floor. PR #118 adds one (0.25 W in F), but only for its weighted time; its count still works from 0.08 W up.
- What the inputs read on V/UHF at the lowest step: not known. No keyed V/UHF reading is on record.
- From the stock's code (stock-meter.md line 8, roles inferred), the stock shows V/UHF watts as F x 88 (k 100) or F x 176 (k 200), against F x 14.12 on HF. If our F behaves the same way, the 0.08 floor sits at about 7 W or 14 W on V/UHF. That is above the 6 W cap and far above the lowest step's drive (UHSDR's 0.5 W placeholder, assessment gate g). In that case the SWR reads 1.0 or the kept value, the trip can't see a mismatch, and the pass stays closed by the `swr_live` condition. Confidence: medium (the roles are inferred, nothing measured).
- So I wrote the pass to open only when the SWR trip is live, rather than hard-closing it. If the coordinator wants it shut outright until a reading exists, that takes a flag in the txprotect row.

## On screen
- While the pass holds during a TX, it shows (proposed): `WATT READING NOT KNOWN` / `V/UHF: LOWEST STEP ONLY`. This is two red lines through `UiDriver_ShowTxProtect`, the same style as the watt trip. It is redrawn every 900 ms so the 1 s note doesn't clear it, and it clears at unkey. How often the main loop calls the tick was not measured.
- A watt trip on an unknown reading now shows `WATT READING NOT KNOWN > 6 W` / `TX OFF: V/UHF CAP, LOWER POWER` instead of `99.9 W`. On HF the same first line is used with the HF second line. Each line is at most 32 characters (tested). The stored reading is `TXPR_WATT_READ_NONE` (0xffff).
- The NaN reading reaches no other text: the meter and the links show `pwr.fwd_w`, which is never NaN. Panelsim stubs `Pmr171TxProtect_Tick` (it returns NULL), so no scene shows either text.

## Commits
- 8f22c9a5: the code and the tests (test_txprotect `test_vu_uncal`, test_meters live checks). The new tests use fields master lacks, so they don't build on master. On master an unknown V/UHF reading trips at 25 results, and the closed-pass cases still check that.

- ab81610e: the `meters.h` field moved after `vu`, away from #118's line.

## Conflicts with PR #118 (swr-trip)
- At 8f22c9a5, `git merge-tree` against origin/swr-trip found one conflict, in `meters.h` (both add a field after `trip_swr, trip_fwd_w`). At ab81610e it finds none. All seven shared files auto-merge: txprotect.c/.h, meters.c/.h, test_txprotect.c and both glue files. Both PRs change the input struct in the txprotect glue and the watt block's neighbourhood, so a review of whichever merges second should reread the watt block.

## Tests (ab81610e)
- Host: test_txprotect, test_meters, test_eepromcal, test_rtsrule, test_txcarrier, test_txchain: 0 failures each (the same on 8f22c9a5).
- `tools/build-uhsdr.sh firmware-pmr171`: rc=0, 0 errors on 8f22c9a5 (265 s). On ab81610e: rc=0, 0 errors (276 s), with the layout, eeprom, nor and legacy checks ok.
- Panelsim: not run. No scene shows either text (the tick is stubbed), and no call was added to a file panelsim links (`Pmr171Meters_SwrLive` is called only from the txprotect glue, which panelsim stubs).
- Docs now out of date: `docs/reports/power-limit.md` names the 99.9 W text (a past report, left as it is). The local `vu-tx-assess.md` gate h is out of date too.

## Next
- Draft PR #134. Waits on the coordinator's review and merge check, and on @picocryptfan's approval (protections path). A decision is open: keep the `swr_live` condition, or close the pass outright until a V/UHF reading exists.
