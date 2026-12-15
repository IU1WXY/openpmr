# carry-across: ft2-radio and store-v3-fix-3 into the one repository (issue #2)

Brief `docs/briefs/carry-across.md`. Both branches from master 5615580f.

## feat-ft2-radio (old main e33da0f8, fork 0c7b8d6c3)
- Merge f790f7cf: 2 conflicts, both kept: `tools/swd/run.py` (master's knob, dial and last key-up diag lines and FT2's decode-time line, all read), `tools/swd/test_run.py` (both tests). swd tests on the merge: 293 passed.
- Port 41d626dd: fork base bdbb13ef. 3 files merged clean (ft8_glue.h, olivia_glue.c, uimodes_glue.c); 2 with conflicts, both kept: `Makefile` (master's sbflip and FT2's ft2.c, its include), `pmr171_ft8_glue.c` (master's sideband-free with FT2's engine: either sideband in the TX check and the run's stop test, `fx_tx_sideband` on FT2's send too, the feed through master's `feed_prep` into FT2 or FT8).
- d6220e3a: `make -C firmware test` failed on the carried glue (`build/test_send_glue`: `ft2.h` not found); the send-glue tests now build `ft2/ft2.c` with `-Ift2`. test_send_glue 72/0, rx 7/0.
- Web tests (`node --test web/test/`) on 41d626dd: 302, 300 pass, 2 fail: the old branch's own two (9 is FT2 now, `ft8.test.js` and vector `ft8_ctl_mode_9`), left to the coordinator as its report says.

## fix-store-v3 (old main d0977f09, fork 2a4ff909a)
- Merge 7aff2929: 5 conflicts, all kept both sides: `docs/device-runs.md` (both sections), `firmware/Makefile` (master's sbflip, filtsel, bandfollow and osc-own tests with test_chs2 and the storedump flash-store rule), `tools/panelsim/check.py` and `sim_main.c` (master's note scenes and the rs scenes; both scene branches), `tools/swd/test_run.py` (both tests).
- Port df2193be: fork base 08566dd3, 16 files, all merged clean, none added or deleted.

## Next
- Checks on feat-ft2-radio, then the fix-store-v3 carry.
