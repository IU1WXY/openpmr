# protect-forced: a test-only image that forces each TX protection refusal (16 Dec 2026)

Brief: `~/.local/state/openpmr/briefs/protect-forced.md` (tx-plan §3 F, tx-protect device row 1). Branch `protect-forced`, stacked on PR #48 (`pa-temp-limit`, base `66ffc7f3`).

## Done
1. `8fd240e5` code:
   - `firmware/txprotect/txpforce.h` (header only): five cases, one per press: PA 71 degC, PA at the user's PA TEMP LIMIT (#48, setting 878), battery 5.50 V, battery 18.01 V, model unset. A case replaces one reading (or the model) before the protection's tick; each refusal shown is recorded for its case (`seen[]`) and moves to the next case. A case only adds a refusal: the other readings stay real.
   - `pmr171_txprotect_glue.c`: under `PMR171_PROTECT_FORCED` only. It is an `#error` without `PMR171_RX_ONLY`, so the image can't key whatever the cases do: the receive-only policy refuses every key-up, and the protection's reason is the one shown (`radio_management.c:1494-1500` asks the protection before taking the policy's reason). The state `pmr171_protect_forced` is a global for an SWD read. The normal build's source differs only by a macro `PROT_MODEL` that expands to `pmr171_rfpath_model`.
   - `tools/build-uhsdr.sh firmware-pmr171-protect`: the receive-only image's flags plus `-DPMR171_PROTECT_FORCED`, the receive-only image's checks (layout, legacy symbols, EEPROM, pins `--full --rx`).
   - `firmware/Makefile`: `build/test_txpforce`, in `test` and its run list.
2. Host test `firmware/test/test_txpforce.c`: the real readings alone allow a key-up (so each refusal is its forced value's); five presses on 40 m and on 2 m each refuse with the expected reason and text, record it, and none switches to TX; the sixth starts again; the user's limit at 50 degC refuses at 50; an unknown PA reading still refuses in the battery cases. No test failed before a fix: the feature is new.
3. tx-plan §2 row 22, written for the runner (docs commit).

## Defaults I chose
- One image, cases in turn per shown refusal, rather than one image per value: one flash for the row.
- A refusal shown for any key request moves the case on (an opctl request that asks the protection counts too).

## Limits found (by the host test)
- The PA within 6 degC of PA TEMP LIMIT keeps the hot state past the two temperature cases, so the 5.50 V case then shows HIGH_TEMP: row 22 needs the PA at least 6 degC under the limit.

## Tests on `8fd240e5`
- `test_txpforce` 0 failed, `test_txprotect` 0 failed (the touched binaries; the full suite is the merge queue's).
- Builds: see Builds below.

## Builds
Pending.

## Docs made out of date
None known.

## Next
Builds of `firmware-pmr171-protect` and `firmware-pmr171`, then a draft PR.
