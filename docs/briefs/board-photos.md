# board-photos: what the owner's new board photos settle (two parts: cam and mic)

Agent: pmr171-dev, Opus high (reading parts and markings off photos against the hardware docs). Never guess (a hard rule since 8 Dec 2026): a marking is "read" only when every character is legible in your crop; otherwise "partly read: 'AB?12'" or "can't read", and every identification names the photo and what on it shows that. No device, no code. Written 15 Dec 2026 by the coordinator.

## Why
The owner, 15 Dec 2026: "we have some new board photos here. Tell me if they are helpful. Here are all of my phone camera and microscope photos!" The unit's unknown chips, pins and buses are `docs/hardware-unknowns.md` (78 rows; the owner, 8 Dec: "If there is hardware or interactions we don't know anything about it must be investigated").

## Start
- The photos (the owner's, local only: never commit them, copy them into a repository, or send them anywhere): `/home/user/Work/board-photos-20261215/Camera` (127 photos, 1 video) and `Microscope` (186). Short names and their files: `$CLAUDE_JOB_DIR/tmp/photos/index.txt` (C001-C127, M001-M186). Contact sheets, 20 to a sheet labelled by short name: `$CLAUDE_JOB_DIR/tmp/photos/sheets/grp-C-*.jpg` (7) and `grp-M-*.jpg` (10). Full photos: `$CLAUDE_JOB_DIR/tmp/photos/links/<name>.jpg`.
- Images are shrunk when read, so read markings from crops: `magick $CLAUDE_JOB_DIR/tmp/photos/links/M012.jpg -auto-orient -crop WxH+X+Y +repage -resize '1200x1200>' $CLAUDE_JOB_DIR/tmp/bp-<part>-N.jpg`, then read the crop. Each image costs about 2k tokens: read each sheet once, crop only what a row needs.
- Read by search, not whole: `docs/hardware-unknowns.md` (its notes 1-6 and the rows), `docs/hardware-reference.md` (the photo notes: search "photo"), `docs/reports/pa-study.md` §5, and `STATUS.md` line 56 (the U23 request: the empty 8-pin footprint U23 beside the coin cell, above-left of the MCU, and the unmarked 8-pin part near it; row 58, the SPI NOR flash).

## What to do
1. Your part's sheets: what the set shows, in groups (board, side, section, which unit if a board version or serial shows; these were taken Feb 2026, before this project, so whether it is the test radio is not known unless a photo shows it). A photo not of the radio is skipped and not described: list only its short name as "not of the radio".
2. Every row a photo settles, narrows or contradicts, by row number, with the photo's file name and the crop that shows it, and the row's new text proposed in one line. Look first at: U23 and the 8-pin part (row 58), the PA board (rows 8, 49), the TX filter bank and its switches (row 5), the receive LO chip (row 13, "MSi001"), the BK4819 count and the "LCX74" (row 16), the codec (row 15), the DMR module (rows 10, 28), a current-sense part (row 53), the motion sensor (row 21), anything LoRa (row 24), the coin cell (row 36), and any chip the docs don't name (a new row, with how it will be found out).
3. Don't edit `docs/hardware-unknowns.md`: the coordinator merges both parts' proposals.

## Budgets
- **cam** (worktree `/home/user/Work/pmr171-wt/board-photos-cam`, branch `board-photos-cam`, sheets grp-C-*): 45 calls, hard: 8 reading, 7 sheets, 24 crops or photos (the video only if the sheets suggest it shows the board: at most 3 frames with `ffmpeg -ss T -i FILE -frames:v 1`), 6 for the report.
- **mic** (worktree `/home/user/Work/pmr171-wt/board-photos-mic`, branch `board-photos-mic`, sheets grp-M-*): 50 calls, hard: 6 reading, 10 sheets, 28 crops or photos, 6 for the report.
Past about 150k tokens of context with work left: write what you have and what's left, commit, push, stop.

## Leave alone
Everything but your report. `STATUS.md`, `README.md`, `docs/public/`, `vendor/`, `swd/`. Scratch under `$CLAUDE_JOB_DIR/tmp/bp-<part>-*` (crops), deleted at the end. Never run a script of the main checkout.

## Report
`docs/reports/board-photos-<part>.md`, at most 40 lines: the groups (with the short-name ranges and file names), the rows settled, narrowed or contradicted with the proposed text, new unknowns, and two lines on whether the set helps and which photos are worth keeping. Commit identity trashphyer <trashphyer@pm.me>; plain one-line commit messages, no trailers; commit and push (`git push -u origin board-photos-<part>`). Hand back at most 3 lines.
