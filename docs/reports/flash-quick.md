# flash-quick: flash room without a behaviour change

Brief `flash-quick` (22 Dec 2026). Branch `flash-quick` from `origin/batch-1` (9ed1161f). Commits: b04cff64 (13 more files at -Os), a96f0aef (`pmr171_fm_glue.c` back to -O2).

## Result: 11 KB, not the 40 KB asked for
| Region | Before | After (b04cff64) | Back |
|---|---|---|---|
| Bank 1 used / free | 833,348 / 84,156 B | 822,096 / 95,408 B | 11,252 B |
| Sectors 8-9 used / free | 260,899 / 1,245 B | 260,791 / 1,353 B | 108 B |
- Before: the build of check-287 (c41c1df2, 05:09 UTC). Its tree differs from 9ed1161f only in `app/`, `web/` and docs (12 files), none of which feed the image. The layout check run again on its ELF gives the figures above.
- After: `tools/build-uhsdr.sh firmware-pmr171` on b04cff64 (05:40 UTC): rc=0, 36 warnings, 0 errors; flash guard 59 of 59; layout, legacy, eeprom, nor, pins and SAI checks ok.
- a96f0aef is not built. Its build waited on a merge check that started during it, and was stopped (the brief: don't wait). In b04cff64, `pmr171_fm_glue.c` gave 1,032 B of the 11,200 B code saving; a96f0aef's own figure is not known until it is built.

## What changed
- `uhsdr/mchf-eclipse/Makefile`: #64's lists gain `js8/js8_msg`, `sat/sat`, `sat/sat_look`, `chanstore`, `memmap`, `t9`, `btmod`, `mainview`, and `pmr171_js8_ui`, `wspr_ui`, `sat_glue`, `chan_glue`, `modekey_glue`. Their code: 40,916 B before, 30,748 B after (b04cff64 build, `fm_glue` left out of both figures).
- How they were picked: none has a function reached from an interrupt handler by direct calls (the layout check's walk, done over the whole ELF), none is TX switching, TX protection, DSP or audio, and a search of each for TX and PTT calls found only `Ptt_Presses` (in `fm_glue`).
- Left at -O2, with their code in bank 1: `pmr171_ft817.c` 3,568 B (the USB receive callback calls `CatDriver_InterfaceBufferAddData`); `acall_glue` 5,774 B (`stop` reached from an interrupt); `ui_configuration.c` 2,036 B (calls `Pmr171TxPolicy_BandFollow`); `fwupdate_glue` 3,240 B (the update path); `main.c` 10,904 B (start-up and the main loop); `scope_glue` 5,240 B (drawn every frame); `eepromcal_glue` 2,428 B (TX power calibration); the FT8, decoder, tuner, JS8, keyer, CW text and APRS glue (they key TX).
- No unused UHSDR code was found to drop: LTO and `--gc-sections` already leave UHSDR's menu code out. No fonts are in bank 1; its objects over 1,500 B were not checked for duplicate contents.

## Open: TX code changed through LTO inlining (don't merge as is)
In the b04cff64 build, 97 functions outside the 13 files changed size: LTO inlines differently across the -O2 and -Os boundary. These are on TX paths:
- `txc_refused` (`firmware/txcarrier/txcarrier.c`): 364 to 408 B, and calls `si5351_tx_plan` three times where it called it once. Cause not found.
- `RadioManagement_FmClose` (in the FM app's TX ops table): 160 to 6 B, a tail call into `pmr171_fm_glue.c` built at -Os. a96f0aef puts that file back at -O2; not checked, since a96f0aef is not built.
- `Pmr171EepromCal_TxBandIndex`: 112 to 116 B, the same calls. Cause not checked.
- A new out-of-line copy of `Pmr171Tune_Limits` (the board's tune range, `pmr171_tune_glue.h`).
No build flag of a TX file changed, so the Safety box is not ticked. But the brief's "no TX code changed" does not hold in the build measured.

## Tests
- Host tests, built at -Os and at the Makefile's -O2: `test_sat`, `test_chanstore`, `test_memmap`, `test_t9`, `test_btmod`, `test_mainview`, `test_js8_words`, `test_js8` (535 checks): 16 of 16 runs pass. At -Os: `test_chan_glue` (2 of 2), `test_modekey_glue`, `test_modeset_glue` pass. Run on b04cff64's sources; a96f0aef changes only the Makefile. No full host suite (the merge-check queue runs it).
- The flash guard and the layout check pass on b04cff64.

## Where 40 KB could come from (not done)
- FreeDV 700D: `codes0` and `codes1`, the Codec2 700C codebooks, take 81,920 B of bank 1. Dropping 700D changes what the radio does: the owner's call.
- The store move (#6), then layout-11, as flash-room-now says.

## Docs
- `docs/flash-design.md` and `docs/reports/flash-room.md` may list the -Os files: not checked.

## Next
1. Build a96f0aef: `tools/build-uhsdr.sh firmware-pmr171`, then the layout figures, then `python3 -I ~/.local/state/openpmr/flash-quick/files.py build/uhsdr/fw-i40h7-pmr171.elf 999999 after3-b1.tsv` and `compare.py before-b1.tsv after3-b1.tsv` with the 13 names (both in that folder, with the before data). Check `txc_refused`, `RadioManagement_FmClose` and `Pmr171EepromCal_TxBandIndex`.
2. If `txc_refused` still differs, find which file's function now inlines into it differently (its callees are in `firmware/si5351` and `firmware/bk4819`), take that file off the list, and build again.
