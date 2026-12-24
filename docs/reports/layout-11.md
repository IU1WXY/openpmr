# Report: layout-11 (flash design job 5), carried onto batch-10

24 Dec 2026, branch `layout-11-up` from `batch-10` (b13ca2b67) with `layout-11` (#300, fe73d659) merged in: 15 files in conflict, 56e87fc9e. `batch-10-next` (d722ee4ce) merged in the same day, 0e0b71d8a, no conflicts. The first two rounds (22 Dec) are in this file's history at fe73d659. No radio was used. **It goes in only after a release that carries the settings store (sectors 12-13).**

## What it does
The writer, the protocol's window, the linker, the MPU and the tools take an image in sectors 1-11 (1,441,792 B, 256 KB more). The image itself stays in sector 9 until `PAST_9` in `tools/check-pmr171-layout.sh` is set to 1 (below, "For the owner"). Commits: firmware e188deca4, app and `pmr171` and stick tools a3164fd0c, `run.py` 6cce8f1bc and 7b1fc1070, layout check 92924625e, docs c1060325a. The fixes after the review: the last section.

## What protects old settings
Releases to 1.0-beta1-test.13 keep settings and key slots in sectors 10-11. "Never moved" means one of their pages is in 10 or 11 and no new store that can be used is in 12-13. A good CHS2 header alone doesn't show that: a power cut can leave one over a damaged copy.

| Path | What happens with an image past sector 9 |
|---|---|
| The running firmware (`Pmr171Update_SerialBegin`) | Refused (reason 6) while a page is there, or can't be read, and the firmware doesn't have the new store in use: `fw_room_why` |
| The radio's writer, handed over by the firmware | The same, for every UPDATE_BEGIN: the firmware says in the hand-off block whether its store is in use, and the writer looks at the header too. A writer from before this branch stops at sector 9 by itself |
| Its rescue updater | Refused whenever a page is there or can't be read, moved or not: no firmware has looked at the store. An image in sector 9 always goes |
| Web and desktop app, `pmr171 fw update` | Refused without HELLO_ACK bit 31 (writer takes 1-11), and without bit 30 (new store in use); nothing is sent. The updater has no bit 30: there the radio's own look decides |
| App, "make a stick" | Asks first |
| `tools/make-update.py`, `tools/release-files.sh` | Refuse without `--past-9`; with it, print what the release notes must say |
| The stock's own updater, from a stick | Can't check. The first start that moves the channels says, until a key: "SETTINGS, KEYS LOST / CHECK TX LOCK, USE BACKUP" |
| The chip's USB updater (`dfu.js`) | Stops at sector 9, as before |
| `run.py flash-boot-test` | Refuses, also for a `--from` file whose settings never moved |
| `run.py restore-app` | Refuses, until `save-store --span 10-13` has a copy of the same 10-11. `--keep-10-11` writes 1-9 only. Settings that moved: an old page in 10-11 is left there, or needs the copy first when the backup goes on into 10 |

The migration reads the old pages again (#300 had dropped it): a page counts only in a sector the image doesn't reach (`_ebank2` in the linker script). So an image that ends in sector 9 still moves them. #300's layout tag is gone: the size decides.

The release notes must say, for the first image past sector 9: a radio on 1.0-beta1-test.13 or older needs the release that moves its settings first, started once, or a stick install loses its settings and keys. They must name that release, and the first one that can write this size over the cable.

## Found on the way, fixed
1. FLASH_READ to sector 11 would have given out the old pages, key slots included, in every backup. The running firmware now reads 10-11 only as far as its image goes. The same limit keeps it from reading a torn word there (a bus fault).
2. The writer erased every sector of 1-11 that wasn't blank, so an update would have wiped settings that never moved. An old page the image doesn't reach now stays. A 1-9 backup of firmware that goes on into sector 10 counted as startable; now it doesn't.

## @aramder's review of #300 (at fe73d659)
- The stick skips the check: the release notes, the app's question and the first start's message, as above.
- Downgrade: the app and `pmr171` ask before an older image is written. It opens the store read only and erases nothing while the store is whole; over a damaged one it may erase, and the question says so. Read from the code, not tried on a radio.
- `PMR171_PROBE_START` stays at sector 10, because the old pages are still read where the image doesn't reach. `dfu.js` stops at sector 9 (`docs/install.md`).

## Bank 2 and check 5
- `tools/check-bank2ptr.py`, run by check 5, follows calls, the objects functions name, and the pointers in those objects from every handler, and fails on bank-2 code or data. It catches the review's broken image (`newamp1vq_cb` pointed into sectors 8-9), which passed before. It misses a pointer the running program writes later, and an object with no symbol.
- Nothing was moved. batch-10's image leaves 70,688 B free in bank 1 (5,152 over the 64 KB floor) and 8,240 B in sectors 8-9, so a large move crosses sector 9.
- First to move once 10-11 open: `fdv_cb_words` (43,624 B), the packed FreeDV 700D codebooks, read only by the main loop, which unpacks them into RAM. By subtraction, not a build: bank 1 114,312 B free, sectors 8-11 226,760 B.

## Tests
- On 020fccaff: `test_fwwriter` 8,873 checks, `test_fwprog` 368, `test_fwrescue` 756, `test_helloack_glue` and its receive-only build 80 each, `test_uiapps` 68,865, `test_cplload_glue` 5,558, `test_fwupdate_glue`, `test_serupd`, `test_oproto`, `test_restart_glue`: 0 failed. `test_chan_glue` 35/35, `test_fault` 22/22, `test_flash_store` 55/55. The app's update, stick and stock tests 137, `pmr171` update and protocol tests 79, the restore and write tests of `test_run.py` 92 of its 478. The ARM syntax check since 89e582922: 0 errors.
- The firmware built with the content of 3e2656654 before it was committed (the queue lists it as 263e31066 with 17 files changed): text 1,099,816 B. The build of the head is in the queue.
- The whole of `test_run.py`: 475 passed at 89e582922, not run whole since. Before the second review's fixes: layout negative tests 36/36, make-update 16/16, release-files 12/12, the stick tool's 20.

## A radio must still show
1. This build by stick over test.13: settings, keys and channels moved.
2. A cable update across sector 9, on a radio with bits 30 and 31.
3. An image past sector 9 refused over the cable and by the rescue updater while test.13's settings never moved.
4. The first start's message after such an image goes on by stick over old settings: up until a key, on the main screen and over an open page.
5. Code and tables in sectors 10-11 run with no fault (the MPU region).
6. The store turning over with a bank-2 screen open: sound unbroken; the longest interrupt gap measured.
7. Stock V3.7.7 by stick and back: settings and channels kept.

## For the owner
When may the image go past sector 9 (`PAST_9`)? No radio takes such an image by cable until it runs a release with this writer. Recommended: the first release with this branch ends in sector 9, and the next one may go past it. Turning it on at once saves a release, but every radio then needs the stick for that step.

## The review's fixes (24 Dec)
Each has a test: 13 breaks of the code for 1, 3, 5 and 8 to 11 were all caught, and the new cases for 4 and `_ebank2` fail against the old tools. `PAST_9` stays off. Docs: 7a2a0bf9a.

- 1 and 9 (0a6ce7a43, 640658ff6): `restore-app` reads 10-13 first. A failed flash of an image that ends in sector 9 names `restore-app --keep-10-11` when the backup's 10-11 are blank, as our backup's are. An image that reaches 12-13 is refused.
- 2: from batch-10-next.
- 3, 5, 11 (6615d2347): the table above; `run.py` checks the whole new store, not its header. An unreadable first word of 10 or 11 counts as a page. The updater gives out 10-11 as blank until it erased them.
- 4 and the second half of 8 (b4bc60c66): `--past-9`; a line when `BANK2_PAST_9` opened the check; check 5 fails when `_ebank2` is missing or not the image's end. The build of 9a2a95135 passes it.
- 6, 7, 10 (c5ba25bdd) and the first half of 8 (510549cfc): "Check TX lock", the release's real name, the note.

Different from the review's words:
- 10: not `APP_END` in `dfu-ui.js` and `dfu-flow.js`. The file picked there also goes to the radio's own writer, so that would have stopped every file past sector 9 over the cable. The ROM updater's own steps (restart, write) are shut with the reason instead.
- 11 needed one more change: a copy of 1-11 read in the updater would have passed as startable with 10-11 blank. `backupVerdict` now says no when sector 9 is full to its end and 10-11 are blank. `pmr171 fw backup` gives no such verdict.
- Tests changed: `test_chan_glue`'s "an older build's cut copy" had channels and no settings page, which no release leaves, so the new note came up; the page was added. Four `test_run.py` tests count sessions, and `restore-app` has one more; it is checked and left out of the count. No assertion was dropped.

## The second review's fixes (24 Dec)
89e582922 was reviewed. The fixes were undone one piece at a time, 23 pieces, and a test failed for each. `PAST_9` stays off.
- 1 (2af85a0e8, 844d6741f): plain `restore-app` on a radio whose settings moved leaves the old page in 10-11 and says so, so 1.0-beta1-test.13 still starts with it. When the backup itself goes past sector 9, it stops until `save-store` has a copy, then says that such a build starts on defaults until `restore-store --from` that copy.
- 2 (9a6d65c30): the app and `pmr171` write a backup with nothing in 10-11 as 1-9 (1,179,648 bytes). Both sizes are read.
- 3 (263e31066): `batch-10-next` (cf399f547) merged, three conflicts, both capability words kept; `test_helloack_glue` checks bit 31.
- 4 (3e2656654): the writer had taken "not a rescue" for "the store is in use". The hand-off block now carries `store_in_use`, read after the save, whatever the image; the default is no. `test_fwprog` sends the second BEGIN at the start, in the erase, while receiving, after a lost link and in a rescue.
- 5 (9a6d65c30, d08e85fe7): an update the updater refuses is marked so, also after a reload, and the page then takes another file beside "Continue the update". The backup from before the first write stays the one to keep.
- 6 (9a6d65c30): a picked copy with only part of a firmware is refused, in the app and in `pmr171 fw update`. One whose last 32 bytes of sector 9 happen to be 0xFF can't be told from a whole one.
- 8 (9a6d65c30): the app's ordinary update refuses a file past sector 9 with no model mark, as the stock V3.7.7 file, and names the page "Go back to the stock firmware". A smaller unmarked file is asked about, as before.

Tests changed: "the backup reads sectors 1-11" in `serial-update.test.js` now has data in sector 10 and a second case with none, since the size with none is what changed. 020fccaff compares firmware bytes without printing them.

Not done, outside this job: findings 7, 9, 10 and 11; `pmr171 fw update` still only asks about the stock V3.7.7 file; `make-update.py` takes a partial 1-9 copy; erasing 10-11 right after sector 1, which would shorten finding 5's window.

## Next
The queued build, then the next review, on 89e582922..HEAD.
