# ft2-radio: FT2 on the radio

Branch `ft2-radio` in both repositories, brief `docs/briefs/ft2-radio.md`, 15 Dec 2026 UTC. Main from `ft2-core` 3e8c769a, fork from bdbb13ef.

- Added, main: `ft2_decode_step` (the whole-slot search 4 rows a call, then candidates, as `fx_decode_step`), `ft2_set_offset`, `ft2_list_slot`, the epoch phase (`ft2_days_from_civil`, `ft2_day_phase_ms`: a UTC day is 22736.8 cycles, so POTACAT's epoch-counted cycles need the date), `struct ft2_time` (the decode-time counter), `FX_FT2` 2 (fx_run and the 3.8 s period only), `OPROTO_FT8_FT2` 9, settings list "FT2" (a17dd51c, 66390806, ft2_list_slot commit). Diag: `run.py diag` prints `ft2 decode time` from `pmr171_ft2_time` (cycles, ms at 480 MHz, wall ms, longest slice) (258d05ea). App: `oproto.js` takes mode 9, `ft8.js` names it FT2 with a 3.8 s slot (258d05ea). Protocol doc: FT8_CTL and FT8_LIST mode 9, FT8_SEND parity on FT2.
- Fork 0c7b8d6c3: `pmr171_ft8_glue.c` opens FT2 in the arena as mode 9 (`FT2_MODE`, `FT8_MODE_MAX` 9), feeds, cuts, polls, decodes a slice a pass (`FT8_SLICE` 1 candidate, 4 search rows; FT2's rows are half FT4's width), sends through `fx_run` and `RadioManagement_Request_TxOn` as FT8 and FT4 (same TX check, refusals, watchdog); parity on 3.8 s cycles gives the idle cycle between sends. Cycle clock: the FT8 clock plus the date's phase from the RTC date register, latched with `rtc_off`, used only for a year from 2025 on (my default); without it the cycles count from the UTC day's start and don't line up with POTACAT. Screen: label FT2, 3.8 s countdown (without the date's phase: a gap), sends allowed. `pmr171_olivia_glue.c` owners[] gains "FT2" (ARENA_FT2 9 read past its end before).
- Sideband: `sideband-free` isn't on origin/master; FT2 matches FT8 today: receive tap and sends in USB only. LSB is not done.
- Flash and RAM: not measured (the build failed, below). Arena take 63 820 bytes on the host (ft2-core).
- Tests: test_ft2 133 checks 0 failed (test_sliced 74 search slices; test_clock; test_time), test_fxrun 131 0 failed, pytest `-k ft2` 1 passed. Taken out, each fails: the rows limit, the candidate slicing, the day phase, the slice-worst line, FX_FT2's period, diag's over-500 ms line.
- `node --test web/test/` on 258d05ea: 289, 287 pass, 2 fail, both tests that say 9 is no mode: `web/test/ft8.test.js:152` (`modeName(9)` 'mode 9') and vector `ft8_ctl_mode_9` (`firmware/oproto/vectors.json:149`, expects bad_value). Both are now wrong (9 is FT2); left to the coordinator: move them to 10.
- Build `firmware-pmr171` on fork 0c7b8d6c3: rc 2, warnings 23, errors 1: `drivers/audio/audio_filter.c:984: filtsel.h: No such file`. Not my change: the main base (`ft2-core`) lacks `filtsel.h`, which the fork at bdbb13ef includes; it needs main level with master. Layout and bank 1 not checked.
- Not known: decode time on the M7 against 3.8 s; whether the RTC date is set on this unit; on-air alignment with POTACAT and Decodium.

Radio rows (receive only, muted; coordinator):
1. Merge master into main, build, install the image; `run.py diag` shows no `ft2 decode time` line before FT2 is on.
2. FT8 MODE to FT2, USB, DIG audio. Dial: no FT2 band list from POTACAT or Decodium was read in this job; listen on noise for timing only unless one is found and cited.
3. `run.py diag` after 20 cycles (76 s): decodes ≥ 20, worst wall under 500 ms, longest slice no longer than FT4's `slice_cycles`.
4. The screen: FT2 label, the settings list shows FT2 after Olivia.
5. `run.py symbol` on the RTC date: not done; settles whether the epoch phase is used.
