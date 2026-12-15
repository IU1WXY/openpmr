# carry-across: ft2-radio and store-v3-fix-3 into the one repository (issue #2)

Brief `docs/briefs/carry-across.md`. Both branches from master 5615580f.

## feat-ft2-radio (old main e33da0f8, fork 0c7b8d6c3)
- Merge f790f7cf: 2 conflicts, both kept: `tools/swd/run.py` (master's knob, dial and last key-up diag lines and FT2's decode-time line, all read), `tools/swd/test_run.py` (both tests). swd tests on the merge: 293 passed.
- Port 41d626dd: fork base bdbb13ef. 3 files merged clean (ft8_glue.h, olivia_glue.c, uimodes_glue.c); 2 with conflicts, both kept: `Makefile` (master's sbflip and FT2's ft2.c, its include), `pmr171_ft8_glue.c` (master's sideband-free with FT2's engine: either sideband in the TX check and the run's stop test, `fx_tx_sideband` on FT2's send too, the feed through master's `feed_prep` into FT2 or FT8).

## Next
- Checks on feat-ft2-radio, then the fix-store-v3 carry.
