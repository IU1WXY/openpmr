# photos-merge: the owner's Feb 2026 board photos into the hardware docs

Agent: pmr171-dev, Sonnet (a docs edit from two finished reports). Call budget 25, hard: 6 for reading, 15 for the edits, 4 for the report and push. Never guess (a hard rule since 8 Dec 2026): carry each finding over with its source and its confidence as the reports give them, and add nothing they don't say. No device, no code. Written 15 Dec 2026 by the coordinator.

## Why
Two reviews read the owner's new photos: `docs/reports/board-photos-cam.md` (127 camera photos) and `docs/reports/board-photos-mic.md` (186 microscope photos), both merged into this branch. The mic part found the set is of another unit than the 28 Nov photos (MCU "VQ249982 AA021 / TWN AA 326" against "AA097 VQ V / TWN AA 334"; straps R18, R46, R47 fitted). Which radio the set shows is asked of the owner.

## What to do
1. `docs/hardware-unknowns.md`: each row the reports name, settled, narrowed or contradicted, gets the finding in its evidence column with the photo's file name (short names C001-C127 and M001-M186 map to files in `/home/user/.claude/jobs/8d7d82b5/tmp/photos/index.txt`: use the file names, never the short names) and "Feb 2026 photo set, another unit (board-photos-mic)" unless a report shows it is this unit. A row is marked settled only for that unit; for the test radio it stays open, with "a photo of the test radio's MCU marking and U23 settles it" where that is true. The new unknowns both reports propose (the keypad board chip partly read "?D5165A" by a printed-antenna trace, the TX_BASE "TLV3253" if row 9 doesn't already hold it, the vented metal-lid part on the sensor module, the unreadable 10-pin chip in the LO section) as new rows, numbered after the last, each with how it will be found out.
2. `docs/hardware-reference.md`: where a report contradicts it (the Quectel MC25 at line 68 "not fitted here", the TX filter switch package, the strap pads), add the Feb set's finding beside the line, labelled with the unit; don't remove what was there about the test radio.
3. Where the reports disagree (cam: "BL24C512A" read; mic: "BL24C??" partly read), give both.

## Leave alone
Everything else. The photos themselves never go into the repository. `STATUS.md`, `README.md`, `docs/public/`, `vendor/`, `swd/`. Never run a script of the main checkout.

## Report
A `## Merged into the docs` section at the end of `docs/reports/board-photos-mic.md`, at most 6 lines: the rows changed, the rows added. Commit identity trashphyer <trashphyer@pm.me>; plain one-line commit messages, no trailers; commit and push (`git push -u origin photos-merge`). Hand back at most 3 lines.
