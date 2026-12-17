# store-v3-update: PR #6 brought up to master (17 Dec 2026 06:39 UTC)

Brief: store-v3-update (17 Dec 2026). Worktree fix-store-v3, base df2193be, master 244994ff.

## Done
1. Merge 70d2b648: `git merge --no-rerere-autoupdate origin/master`. 3 conflicts, one hunk each, as store-assess §2 said; no recorded resolution existed (rerere recorded fresh preimages). Both sides kept in each:
   - `firmware/Makefile` `test:`: master's line (with `test_pwrtab`) plus `build/test_chs2` at the end.
   - `tools/panelsim/main/stubs.c`: #6's side (Tick returns a scene's note, store stubs) plus master's `Pmr171TxProtect_DriveOn` stub.
   - `tools/swd/test_run.py`: #6's 14 store-run tests, then master's 6 probe tests; no test name repeats (checked by script), file parses.
2. test_chs2 is slow, not hung. On df2193be: 91439 checks, 0 failed; real 622 s, user 481 s, sys 2 s, load average 16-17 on 8 CPUs. It printed its section lines all along when run under `stdbuf -oL`; the assess job saw an empty file because stdout to a file is block-buffered until exit. Why slow: each cut sweep (`t_migrate_cuts`, `t_copy_cuts` and the layout 2 and 3 migrations, 3,700-3,800 steps each) cuts power at flash op k, then restores the sectors, boots, migrates and boots again, so a sweep runs about k ops for each k: the work grows with the square of the steps. The Makefile allows 900 s. Aram's agent reported 172 s on df2193be (via the coordinator, 06:19 UTC); not checked here.
   - On 70d2b648 the test binary is byte-identical to df2193be's (`cmp`): the merge changes no store source and not the test. Its run: not done at hand-back
3. Images on 70d2b648 through `tools/build-uhsdr.sh`:
   - `firmware-pmr171`: rc 0, layout ok, bank 1 813,776 B used, 103,728 B free: 38,192 B above the 64 KB (65,536 B) floor.
   - `firmware-pmr171-rx`: rc-rx not done; not done at hand-back
4. `pytest tools/swd`: not done at hand-back
   `node --test web/test/` and panelsim: not run. The coordinator asked (06:40 UTC) that no new heavy run start while a merge check runs; the chain that would have started them was stopped before it got there.

## Not changed
No code beyond the merge. Radio rows stay as they are: the store writes on the radio need the owner's OK. No sector 0, 14, 15 or EEPROM path touched.

## Round fix-6-1 (17 Dec 2026 08:50 UTC): Aram's review of 4de4306b
1. A failed settings save showed as finished: `UiConfiguration_SaveEepromValues` set `retval = HAL_OK` under `PMR171_BOARD` after taking `Pmr171Flash_SaveEnd()`'s error. Removed, so the PMR-171 keeps the save's result (34c6a0d3). Test: `firmware/test/test_save_result.sh` (in `make test`), a source check: no `retval = HAL_OK` after the SaveEnd call. Passes here, fails on 4de4306b's file. No host test builds `ui_configuration.c`, hence a source check. Not checked on a radio: an earlier write that returns an error on a good radio would now show every save as failed.
2. A good header over a damaged base was taken as a cut copy. `header_kind` now returns `H_DAMAGED` there. In `chs2_open`, a damaged copy newer than every good copy of ours (or with none) sets `damaged` and `readonly` and uses no copy: nothing is migrated, written or erased. A damaged copy older than a good copy is treated as before (an erase cut part way, or a fault in an old copy). The glue closes the store ("STORE DAMAGED, TX OFF"): no settings load, so the config store is ERROR and TX is refused, and Reset store (with its confirm) is the only way on (34c6a0d3). Test: `test_chs2 damaged` (t_damaged, also in the full run), 1089 checks, 0 failed; it doesn't build on 4de4306b (no `chs2_damaged`). `test_chan_glue` 11/11.
3. `restore-store --from` and `flash-boot-test --from` now refuse a file from another radio. What names the unit: the STM32H743's 96-bit unique ID at 0x1FF1E800 (RM0433), read in the guard session. `save-store` writes FILE.unit beside the file: the first 16 hex of the ID's SHA-256, never the ID itself. A mismatch or a missing FILE.unit is refused before any write; only `--allow-other-radio` writes it anyway (08fd9841). Not used: a hash of sectors 14-15, since sector 14 can change. Files saved before this have no FILE.unit and need the flag. Tests: 7 new in `tools/swd/test_run.py`; `-k "store or save or from or guard or other_radio"` 119 passed on 08fd9841's tree. The same tests on 4de4306b's `tools/swd` gave a collection error, so their failure there is shown by reading, not by a run. The stand-in's chip ID is made up. The real ID address is not yet read on a radio.
4. The web app's settings-store line now warns that going back to an older build and updating again changes settings (08fd9841; `web/test/serial-update.test.js` 18 pass, the new test fails on 4de4306b's words by reading). `docs/install.md`: settings, key slots and channels in 12-13, 10-11 only for older builds, and the warning (ab8343ad). Owed: the release notes (`docs/flash-design.md` step 4).
Not done: the follow-ups in the review, panelsim. The firmware build was started on fc959d2b at hand-back (log `~/.cache/openpmr-jobs/fix-6-1/build-fc959d2b.log`); its result is not known here.

## Next
Owed (the coordinator runs them): `node --test web/test/`, `python3 tools/panelsim/check.py`, and whatever above says "not done at hand-back", on 70d2b648. Then the full suite in the merge-check queue, and store-review-1-0.
