# Report: layout-11 (flash design job 5)

22 Dec 2026, branch `layout-11` from `origin/fix-store-v3` (#6, d2465950). Stacked on #6: by `docs/flash-design.md` § 4.2 it merges only into a release after R1. No radio, no merge of master (the brief names none; master has 17 commits #6 lacks).

## What changed (6db0b0e7; app-sizes labels 266eceeb; run.py test expectations e536119c)

1. Linker `arm-gcc-link_h7_pmr171.ld`: `rom2` 256k to 512k (sectors 8-11); comments.
2. `basesw/ovi40-h7/Src/main.c` `MPU_Config` region 3: `SubRegionDisable` 0xF0 to 0, so 8-11 are cacheable and executable (bank2-code had left 10-11 off for this job).
3. `tools/check-pmr171-layout.sh`: `APP_HI` and check 5's `B2_HI` to 0x08180000; texts say 1-11, 8-11, store 12-13. `tools/layout-negtest`: `SECTOR10` now passes, new `SECTOR12` fails ("section .s12 0x08180000-0x0818000f outside"), `CODE_B2`'s text.
4. Firmware writer `fwwriter.h/.c`: `FW_APP_END` 0x08180000 (`FW_IMAGE_MAX` 1,441,792), guard sectors 1-11, erase list over 1-11 (a non-blank 10 or 11 past the image is erased, as 1-9 were), erase cap 11 tries. `serupd.c` `su_held` bits 1-11. `oproto.h` `OPROTO_UPD_END` 0x160000 (UPDATE_* and FLASH_READ inside 1-11).
5. Protocol window in `pmr171/pmr171/oproto.py` and `web/oproto.js` (`UPD_END` 0x160000), `firmware/oproto/vectors.json` written again by `pmr171/tests/test_oproto.py` (8 vectors renamed `*_11`, `*_sector_12`).
6. Stick: `tools/make-update.py` `APP_END` 0x08180000; `tools/test-make-update.py` (largest 0x160000, one word past 11 refused, too big 0x160001; the stock-size case, 1,370,000 B, is now accepted: the design's own change). `tools/release-files.sh`: FW-NEW.bin up to 1,441,792 B.
7. `tools/swd/run.py`: `IMG_HI` (end of sector 11) for verify-app's read-back, the address checks of the dtcm-reset and store-fault rows, and dtcm-reset's reset-vector check; tests updated.
8. `tools/app-sizes.py`: bank-2 window 8-11 and its labels.
9. Store guard `pmr171_flash_guard.h`: already 12-13 on #6 (writable 0x08180000-0x081BFFFF; `test_flash_store` refuses 0x08140000 and 0x08160000). Not changed.

## The v1 settings reader (goal 2)

§ 4.2 ties the drop to the release whose image may run into 10-11 ("R2 ... drops the v1 settings reader (10-11 then hold image)"); this branch is that change, so the migration no longer reads 10-11: `pmr171_chan_glue.c` passes no settings or key source (the stock channels still import). Reading image bytes as a settings page could load wrong settings. Kept: `Pmr171Flash_V1Setting`/`V1Key` in `uhsdr_flash.c` (used by `tools/swd/storedump.c` and `test_flash_store`), and the read probe window from sector 10 (`PMR171_PROBE_START`); the design's "read probe from sector 12" is left with them.

## Findings for the coordinator

1. The CHS2 bit (30) does not tell an app that the radio takes an image past sector 9: R1 (#6) reports CHS2 but its writer and FLASH_READ stop at sector 9 (`FW_APP_END` 0x08140000 on d2465950). So the web app's and the CLI's image limits (`web/fwimage.js`, `serial-update.js`, `dfu.js`, `pmr171/pmr171/fwupdate.py`) stay at sector 9 here: every image past 9 is refused by every page, which is safe. Widening them needs a bit meaning "update window 1-11" (bit 31 is free), set by this branch's glue: a design choice, not made here.
2. Skipping R1 by cable with a layout-11 build that still ends below sector 10: no page refuses it (it isn't past 9), and with the v1 reader gone the radio's settings and key slots go to defaults. § 4.3 covers only images past 9. R1 shipping first (as planned) keeps this rare; a refusal needs finding 1's bit too.
3. `run.py restore-app` still writes 1-9 only; restore-all and flash-boot-test write 10-13 then 1-9, so they cover 1-11.

## Tests on 6db0b0e7

make-update 12/12; bank2 negtest 13/13; `test_fwwriter` 583 checks, 0 failed; `test_serupd` pass; `test_oproto` 0 failed (6 failed before vectors.json was written again); `test_chan_glue` 12/12; `test_flash_store` 50/50; pytest `test_oproto.py` and `test_fwupdate_cli.py` 56 passed (`test_cli_backup_skips...` failed until its backup size was taken from `fwupdate.APP_END`, still 1-9, not `UPD_END`); `node --test` oproto, serial-update, dfu, aprs, send: 95 pass. `tools/swd/test_run.py` (verbose, stopped at the call budget, 06:26 UTC): 176 passed, 2 failed, the rest not run. The two (`test_verify_app_match_and_mismatch`: now sectors 1-11 differ; `test_reset_rows_send_only_their_own_commands`: its refused breakpoint at 0x08140000 is now inside the image, moved to 0x08180000) are fixed in e536119c, not run again. None run on the base for comparison.

## Not run

Firmware build: merge checks were running (06:12 UTC), and the rules hand it back: `tools/build-uhsdr.sh firmware-pmr171` on this branch's last commit. Room gained: rom2 grows by 262,144 B (256 KB); the new free figures come from that build. Disk: 2.0 GB free on /home.

## Radio steps owed (design job 7, with the owner's OK)

1. Stick install of an image reaching sector 11, then stock V3.7.7 by stick and back: settings and channels kept.
2. Cable update across sector 9 (needs finding 1's bit, or the CLI's limit raised for the test).
3. A store copy (sectors 12-13) with a bank-2 screen open: no stall seen.
4. Longest interrupt gap during an erase (DWT counter in the audio interrupt, read over SWD), audio unbroken.
5. MPU: code in 10-11 runs (subregions on), no fault.

## Docs now out of date (design job 6)

`docs/install.md`, `hardware-reference.md`, `serial-update.md`, `protocol.md` (UPDATE window 1-11), `hop-crypt-design.md`, `working.md` (bank-2 floor), the uhsdr_flash.c comment at line 110 (10-11 "read once by the migration").

## Round 2 (layout-11-2, 22 Dec 2026)

1. HELLO_ACK bit 31, `OPROTO_CAP_UPD11` (56dfacd4): the glue's `link_caps` sets it, reading the tag `fw_layout_tag` ("OpenPMR flash layout 11", `fwwriter.h`) so the image keeps it. Web (`fwimage.js` `radioRefusal`, called in `serial-update.js` `begin`) and CLI (`fwupdate.py` `radio_refusal` in `begin`): an image past sector 9 goes only to a radio with bit 31, an image holding the tag only to one with CHS2 (bit 30); each refusal is in words, before UPDATE_BEGIN, the mark cleared. Not checked once the radio's writer runs (release "updater"): its own window holds. Backups read 1-11 from a bit-31 radio. `dfu.js` (ROM updater) stays at sector 9: it has no HELLO_ACK. `protocol.md`: 58fded55.
2. `restore-app` writes 1-11 from the backup (`IMG_HI`), never 0 or 12-15 (the test checks all 16 sectors) (56dfacd4).
3. Skip-R1 gap: closed by cable by the tag refusal; by stick nothing can check (design §4.3), now said in `install.md`. A page or CLI from before this branch still sends a small tagged image to an old radio.
4. Docs (54e090f3): install guide paragraph, `hardware-reference.md`, `hop-crypt-design.md` (key slots in 12-13), `serial-update.md` window. Left: `working.md`'s bank-2 floor, README's what works, the `uhsdr_flash.c` comment at line 110; whether a separate manual file needs lines is not known (not looked up).
5. Test expectations changed with the rule: `test_image_checks` (Python) and dfu.test's bad-image case asked the image check, with no end, for "past sector 9"; the image-only limit is now sector 11, so both pass the sector-9 end (`APP_END`) and the Python one also checks "past sector 11". `test_image_checks` failed before that (1 failed, 58 passed).

Tests, on the tree committed as 56dfacd4 (no change between run and commit): `test_oproto` 0 failed; `test_fwwriter` 585 checks, 0 failed; pytest `test_fwupdate_cli.py` 36 passed (3 new), `test_oproto.py` passed (23); `node --test web/test/*.test.js` 345 pass, 0 fail (3 new). `tools/swd/test_run.py`: the whole file, stopped by me at 37% (its 25-minute cap would have cut it; 3 F by then, names not printed by -q); then `-k 'restore or dry_run or write_rows'` on 56dfacd4: 3 failed (the next-row words after a failed restore-app, from the 1-11 change: `restores()` now names restore-app for 1-11, the store restore for 12-13), fixed in 06b08583; on 06b08583: 5 failed, 38 passed, 340 deselected in 186.10s (0:03:06) (failed: test_run.py::test_readback_differs_names_the_restore_by_sectors[chunks1-run restore-store --write], test_run.py::test_readback_differs_names_the_restore_by_sectors[chunks2-run restore-store --write then restore-app --write], test_run.py::test_write_failure_names_the_next_row[restore-store-reset halt-no write confirmed; an erase of sectors 10,11,12,13 may have begun: the core may be left halted with a part-written image; run restore-store --write], test_run.py::test_write_failure_names_the_next_row[restore-app-flash write_image-no write confirmed; an erase of sectors 1,2,3,4,5,6,7,8,9 may have begun: the core may be left halted with a part-written image; run restore-app --write], test_run.py::test_write_failure_names_the_next_row[restore-store-verify_image-an erase or write of sectors 10,11,12,13 began: the core may be left halted with a part-written image; run restore-store --write]). The whole file is queue-worthy: `cd tools/swd && python3 -m pytest -q test_run.py`.

Not run: the firmware build (queue-worthy: `tools/build-uhsdr.sh firmware-pmr171` on the last commit, then `grep -c "OpenPMR flash layout 11"` on the image: the tag and bit 31 are untested on target).

Next: that build and grep; radio step 2 (cable update across sector 9) needs no CLI change now.
