# Report: layout-11 (flash design job 5), carried onto batch-10

24 Dec 2026, branch `layout-11-up` from `batch-10` (b13ca2b67) with `layout-11` (#300, fe73d659) merged in: 15 files in conflict, 56e87fc9e. The first two rounds (22 Dec) are in this file's history at fe73d659. No radio was used. **It goes in only after a release that carries the settings store (sectors 12-13).**

## What it does

The writer, the protocol's window, the linker, the MPU and the tools take an image in sectors 1-11 (1,441,792 B, 256 KB more). The image itself stays in sector 9 until `PAST_9` in `tools/check-pmr171-layout.sh` is set to 1 (below, "For the owner"). Commits: firmware e188deca4, app and `pmr171` and stick tools a3164fd0c, `run.py` 6cce8f1bc and 7b1fc1070, layout check 92924625e, docs c1060325a.

## What protects old settings

Releases to 0.1.0-test.13 keep settings and key slots in sectors 10-11. "Never moved" means one of their pages is in 10 or 11 and no good CHS2 header is in 12 or 13.

| Path | What happens with an image past sector 9 |
|---|---|
| The radio's writer, its rescue updater too | Refused at BEGIN (reason 6) while the settings never moved: `fw_room_why`. A writer from before this branch stops at sector 9 by itself |
| The running firmware (`Pmr171Update_SerialBegin`) | The same check |
| Web and desktop app, `pmr171 fw update` | Refused without HELLO_ACK bit 31 (writer takes 1-11), and without bit 30 (new store in use); nothing is sent. The updater has no bit 30: there the radio's own look decides |
| App, "make a stick" | Asks first |
| `tools/make-update.py`, `tools/release-files.sh` | Print what the release notes must say |
| The stock's own updater, from a stick | Can't check. The first start says once: "OLD SETTINGS AND KEYS LOST / TX LOCK OFF: RESTORE BACKUP" |
| The chip's USB updater (`dfu.js`) | Stops at sector 9, as before |
| `run.py flash-boot-test` | Refuses, also for a `--from` file whose settings never moved |

The migration reads the old pages again (#300 had dropped it): a page counts only in a sector the image doesn't reach (`_ebank2` in the linker script). So an image that ends in sector 9 still moves them. #300's layout tag is gone: the size decides.

The release notes must say, for the first image past sector 9: a radio on 0.1.0-test.13 or older needs the release that moves its settings first, started once, or a stick install loses its settings and keys. They must name that release, and the first one that can write this size over the cable.

## Found on the way, fixed

1. FLASH_READ to sector 11 would have given out the old pages, key slots included, in every backup. The running firmware now reads 10-11 only as far as its image goes. The same limit keeps it from reading a torn word there (a bus fault).
2. The writer erased every sector of 1-11 that wasn't blank, so an update would have wiped settings that never moved. An old page the image doesn't reach now stays.
3. A 1-9 backup of firmware that goes on into sector 10 counted as startable; now it doesn't.
4. After a failed `restore-store`, `run.py` named `restore-app` too; it names only what the failure needs (7b1fc1070).

## @aramder's review of #300 (at fe73d659)

1. The stick skips the check: the release notes, the app's question and the first start's message, as above.
2. Downgrade: the app and `pmr171` ask before an older image is written, and say that settings may start at defaults. The older build opens the store read only and erases nothing while the store is whole; over a damaged one it may erase, and the question says so. Read from the code, not tried on a radio.
3. `PMR171_PROBE_START` stays at sector 10, because the old pages are still read where the image doesn't reach; the comments say so.
4. `dfu.js` stops at sector 9: said in `docs/install.md`.
5. The firmware build is queued. There is no tag to find any more. `test_run.py`: see Tests.

## Bank 2 and check 5

- `tools/check-bank2ptr.py`, run by check 5, follows calls, the objects functions name, and the pointers in those objects from every handler, and fails on bank-2 code or data. It catches the review's broken image (`newamp1vq_cb` pointed into sectors 8-9), which passed before. It misses a pointer the running program writes later, and an object with no symbol.
- Nothing was moved. batch-10's image leaves 70,688 B free in bank 1 (5,152 over the 64 KB floor) and 8,240 B in sectors 8-9, so a large move crosses sector 9.
- First to move once 10-11 open: `fdv_cb_words` (43,624 B), the packed FreeDV 700D codebooks, read only by the main loop, which unpacks them into RAM. By subtraction, not a build: bank 1 114,312 B free, sectors 8-11 226,760 B.
- Both negative tests still run by hand (`docs/working.md`), not in the merge check. The romtab one was not run here.

## Tests

- C, on the content of e188deca4 (firmware C unchanged since): `test_fwwriter` 8,573 checks, `test_fwprog` 203, `test_fwrescue`, `test_serupd`, `test_diaglink`, `test_oproto`, `test_fwupdate_glue`, `test_restart_glue`, `test_streams_glue`, `test_uiapps`: 0 failed. `test_chan_glue` 31/31, `test_save_result` 22/22.
- `test_flash_store` 54/55. The one that fails, "every program dropped: one second issue, the first failure kept", fails on batch-10 alone too (53/54). Not fixed.
- Ten deliberate breaks of the new rules: all caught. Flash written by test.12's and batch 7's own code: moved, 0 bad.
- `node --test web/test/*.test.js` 826 pass; pytest `test_oproto.py` and `test_fwupdate_cli.py` 76 pass; make-update 14/14; release-files 10/10; bank-2 negative tests 33/33; the merge check's own test 37/37. ARM syntax check: 272 files, 0 errors. The panel simulator builds; its scenes were not run. These ran before their files were committed, not again on the last commit.
- `tools/swd/test_run.py`: the whole file at 6cce8f1bc gave 448 passed, 7 failed. All seven came from #300's restore advice and window. The restore-store ones are fixed in the code (item 4 above); **in three tests the expected values changed** from sectors 1-9 to 1-11, with the same assertions, and one case was added. The write and restore tests then passed on the content of 7b1fc1070 (48 of 48). The whole file was not run again.
- Not run: the firmware build (queued), cargo test for `app/src/stick.rs` (no build folder for it here).

## A radio must still show

1. This build by stick over test.13: settings, keys and channels moved.
2. A cable update across sector 9, on a radio with bits 30 and 31.
3. An image past sector 9 refused over the cable and by the rescue updater while test.13's settings never moved.
4. The first start's message after such an image goes on by stick over old settings.
5. Code and tables in sectors 10-11 run with no fault (the MPU region).
6. The store turning over with a bank-2 screen open: sound unbroken; the longest interrupt gap measured.
7. Stock V3.7.7 by stick and back: settings and channels kept.

## For the owner

When may the image go past sector 9 (`PAST_9`)? No radio takes such an image by cable until it runs a release with this writer. Recommended: the first release with this branch ends in sector 9, and the next one may go past it. Turning it on at once saves a release, but every radio then needs the stick for that step.

## Next

The queued build's result, one whole run of `test_run.py`, cargo test, then the review.
