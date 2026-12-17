# relays-on: the tuner's relays driven in the normal image (17 Dec 2026)

Brief `~/.local/state/openpmr/briefs/relays-on.md` (tuner-gap J1, `docs/reports/tuner-gap.md` §4 on PR #111). Branch `relays-on`, stacked on `origin/tuner-relay-safe` (#104) at 19cca997.

Draft PR #113 (base `tuner-relay-safe`). Merges only after tuner-plan rows 1 and 2 pass on the radio and #104 is in.

## Done
1. **The flag** (c1fa0884): `tools/build-uhsdr.sh firmware-pmr171` builds with `-DPMR171_TUNER_RELAYS`, and its `boolscan` takes the same flags. The hold in `pmr171_tuner_glue.c` stays as code; its comment now says which build sets the flag. The receive-only image (`-DPMR171_RX_ONLY`, driver compiled out), the boot image and panelsim keep the hold, so panelsim's T scene 1 (no exp 5 or 6 write while held) still tests the hold.
2. What the flag turns on, from the code: `TUN_RELAYS_ON` 1 (long TUNE may start a tune, `tun_key_in_t.allowed`; the auto trigger sets `auto_pend`, G:434; the recall wait in `Pmr171Tuner_KeyGate`); the relay driver `rly_step` with #104's no-expander give-up; and `Pmr171Tuner_SourceCode`, which then latches group 0 codes 6 then 4 at each HF key-up (`txswitch.c` 316, `PMR171_TUNER_SOURCE` 1 by default). That last one is the exp 5/6 strobe the glue's comment ties to the SWD check: rows 1 and 2 must cover it.

Default chosen: the flag in the build script, not a removed hold in the glue (the brief allowed either), so panelsim and the other images keep testing the held path.

## Tests on c1fa0884 (host, `firmware/`)
test_tuner 1048 checks, 0 failed; test_tune ok; test_txprotect ok; test_pttwait 0 failed. None of these compiles the glue; they test the tuner code the glue calls, `allowed` = 1 included (test_tuner 434, 740).

## Not done, owed
- Host tests through the glue with the relays on (the key texts on screen and in the record, the auto trigger starting a tune, a relay-write failure ending in bypass): the glue is compiled on the host only by panelsim, without the flag. It needs a panelsim build with `-DPMR171_TUNER_RELAYS` (`tools/panelsim/mainbuild.py` DEFS) and a relays-on T scene in `sim_main.c`. Not written: a merge check ran (5 processes at 11:02 UTC), so panelsim could not run, and the call budget was short.
- "Row 567" in the brief: not found in `firmware/tuner/*.c` or tuner-gap.md on this branch; the auto trigger is G:430-434 here. Which file it names is not known.
- The `firmware-pmr171` build and its bank 1 room: see Next.

## Next
Start `tools/build-uhsdr.sh firmware-pmr171` when no merge check runs (log under `~/.cache/openpmr-jobs/relays-on/`), note bank 1 room; then the panelsim relays-on scene above.
