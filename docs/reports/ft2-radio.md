# ft2-radio: FT2 on the radio

Branch `ft2-radio` (both repositories), brief `docs/briefs/ft2-radio.md`. Running record; final at the end.

- Main: `firmware/ft2` gains a sliced decode (`ft2_decode_step`, the search 4 rows a call, then candidates), `ft2_set_offset`, the epoch phase (`ft2_days_from_civil`, `ft2_day_phase_ms`) and the decode-time counter (`struct ft2_time`); `FX_FT2` (fx_run and the 3.8 s period only), `OPROTO_FT8_FT2` 9, the settings list's "FT2". Host: test_ft2 132 checks, test_fxrun 131, 0 failed.

Next: the fork glue (`pmr171_ft8_glue.c`), the screen, `docs/protocol.md`, run.py diag, the build.
