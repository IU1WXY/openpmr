# scope-blank: why the scope pane shows no trace (work plan phase 1, item 2)

Branch `scope-blank`, main only (docs); fork unchanged at 08566dd3. No code changed: the cause is not proven off the radio, so step 4's reads are below. Symbols and offsets from `build/flash/merge28-08566dd3.elf` (gdb, nm); which ELF is on the radio is not known from the records (radio-check-15 left "the bank2-code image"): re-take the addresses with gdb if it differs.

## Changes since test.10 (fork 43334864..08566dd3, main f3058a20..fa938dc4) and verdicts
- `ui_spectrum.c:26,389,392`: `von_Hann_512/1024` to `.bank2_ro` (0x08106b4c, 0x08105b4c); read by the Hann window, `:439`. **Can blank it**: an erased or wrong word (0xFFFFFFFF is a NaN) makes every FFT bin NaN. ELF contents checked: 0, 9.43e-6, ... 0.99998, ... 0 as the source.
- `waterfall_colours.h`: the 5 palettes to `.bank2_ro`; `memcpy`'d at waterfall set-up. Could change waterfall colours only, not the trace.
- `pmr171_scope_glue.c:245-253`: `blank` to `.bank2_ro`; read only by the zoom row. Cannot blank the trace.
- Linker `.bank2_text` and `basesw/ovi40-h7/Src/main.c:461-479` MPU region 3 (8-9 cacheable, executable). Only matters if 8-9 hold the wrong bytes.
- `firmware/scope/`: no change. `ui_spectrum.c` FFT, averaging, `Pmr171Scope_Columns/Draw`, the redraw states: no change beyond the tables. `ui_driver.c` (link counters, link encoder, meter copies, start-up apply), `pmr171_mainview_glue.c` (clock, RIT text), `uhsdr_main.c` (paddle): no scope path. `pmr171_data_only` (the draw gate, `ui_spectrum.c:263,2181`): no diff line. linked-off's staged close (`pmr171_uiapps_glue.c`, `Pmr171UiKeys_Uncover`): not traced to the end; it calls `UiSpectrum_Init`.

## Installs
`tools/swd/run.py` `flash-boot-test --write`: `elf_image` spans every PT_LOAD (8-9 included, segment 0x08100000 + 0x3f2f8), `split_banks`, then per chunk `flash write_image erase`, `verify_image`, `dump_image` read-back (`write_cmds`, run.py:917-928; `DUAL_BANK 1`, :264). radio-check-14 and -15: "sectors 1-7 and 8-9 ... read back ok". So the tables were right at install; whether they still are is not known.

## Off-radio reproduction (`$CLAUDE_JOB_DIR/tmp/sb-model/exp.c`: case 3's averaging and clamp, then the model's `scope_columns`, `scope_agc`, `scope_tops`, `scope_wf_line`, fast log10; 512 bins, 240x64 box, 300 frames)
- Strong, weak (1e4 vs 3) and zero input: a trace 10-29 rows high every time (the AGC rescales). A wrong band filter alone does not blank the scope in the model.
- One frame of NaN bins: all 512 `FFT_AVGData` bins stay NaN for good (the `< 1` clamp lets NaN through), every column fills to the top (63 of 64 rows, `fill_row` maps NaN to full), new waterfall lines take palette index 0 (black), `display_offset` runs off to -4e6. That is a plain filled pane, no trace edge, and a waterfall going dark under its old lines: it fits the photo (dark greys photograph pale, scope-fix). One inf bin latches that bin only.
- NaN sources: a NaN window word (bank 2), `1/ads.codec_gain_calc` with the gain 0 (`radio_management.c:2573`, bandpath-fix's file), a NaN or inf I/Q sample. Which one, if any, is not known.
- panelsim and the host tests: not run. The scope code is the same in both trees and the tables' section is empty off ARM, so panelsim cannot tell test.10 from merge 28 here.

## SWD reads that settle it (receive, scope blank, before any reset; `run.py symbol` / `mdw`)
1. `mdw 0x08105b4c 4` (von_Hann_1024): 0x00000000 0x371e38d9 0x381e3871 0x38b1fed0 (0.0, 9.43e-6, 3.77e-5, 8.49e-5, from the ELF); `mdw 0x08106b4c 4` (von_Hann_512): 0x00000000 0x381e87ca 0x391e8657 0x39b25426 (0.0, 3.78e-5, 1.51e-4, 3.40e-4). 0xFFFFFFFF = sector erased; then `verify-app`-style `verify_image` of 8-9 against the ELF.
2. `mdw 0x24015f84 8` (`sd.FFT_AVGData[0..7]`, sd+10240): finite floats >= 1.0 expected; 0x7fc00000 or 0xffc00000 = the NaN latch.
3. `mdw 0x24016b8c 3` (`sd.display_offset`, `agc_rate`, `db_scale`, sd+13320): finite; a huge negative offset = the latch. `mdw 0x24014784 8` (`sd.FFT_Samples`, the columns): NaN or >= 63 = filled pane.
4. `mdw 0x24009868 1` (`ads.codec_gain_calc`): non-zero, finite. `mdb 0x24016b81 1` (`sd.state`), `mdb 0x24020450 1` (`sd.RedrawType`), `mdb 0x24009380 1` (`ts.menu_mode`, 0), `mdb 0x2400943e 1` / `0x24009441` / `0x24009442` (`ts.spectrum_filter`, `spectrum_agc_rate` 1-50, `spectrum_db_scale` not 0).
Two reads of 2-3 a few seconds apart show whether the averaging still moves.

## Next
If read 2 shows NaN: the fix is a NaN/inf guard where `FFT_AVGData` is clamped (`ui_spectrum.c` case 3, `!(x >= 1)`) and in `scope_columns`/`scope_agc`, with a model test that feeds one NaN frame (fails today, per the run above), plus the source from reads 1 and 4. If 1-4 are all normal, the draw side (linked-off's uncover, `pmr171_data_only`) is next.

## Part 2: the NaN guard (fork b2903b30, main cdfe4a93)
- `firmware/scope`: new `scope_average` (state 3's average and clamp): a frame with any magnitude not finite, or k not finite, is dropped whole and the average kept; an average bin not finite goes back to 1. `scope_columns` gives a bin not finite the floor and no level; `scope_agc` restarts a non-finite offset at 0 and keeps the offset when there is no level or the result is not finite. Checking the magnitudes covers the samples: a NaN or infinite sample, gain or window word makes bins NaN or infinite after the FFT.
- Fork: `ui_spectrum.c` state 3 calls `Pmr171Scope_Average` under `PMR171_BOARD` (UHSDR's own code in the `#else`); the glue counts drops in new `pmr171_diag.scope_bad` (+88, saturating). `run.py diag`: `DIAG_WORDS_SC` 23, the line "scope: N FFT frames dropped", a problem when not zero; older images print no line.
- Tests: `test_scope.c` `test_nan_guard` (NaN and inf, one bin and a whole frame, at frame 100 of 103: dropped, no NaN bin, no full column, offset within 1 row of the clean run's; repair, k, AGC, columns). With the guard taken out (a copy of scope.c without it): 11 of 80 checks fail. `test_run.py` `test_diag_scope_frames_dropped`.
- Not guarded here: `1/ads.codec_gain_calc` (`ui_spectrum.c` window function; set at `radio_management.c:2573`, bandpath-fix's file). A gain of 0 now drops every frame and counts it, so the scope stops moving instead of filling. The guard it needs: `codec_gain_calc` kept finite and above 0 where it is set, or the scale skipped when it is not.
- Checks on main cdfe4a93, fork b2903b30: `make run-scope check-scope` 80 checks, 0 failed; `pytest tools/swd/test_run.py -k "diag or problems"` 26 passed; `build-uhsdr.sh firmware-pmr171` rc 0, warnings 36, layout ok, bank 1 75,728 B free, sectors 8-9 258,807 B. Not run (the coordinator's merge check runs them): full `make test check`, the rx build, panelsim, the full `pytest tools/swd`.
