# stock-restore: putting a stock backup back on a stock radio (revert to stock, part 2)

Brief: `~/.local/state/openpmr/briefs/stock-restore.md`. Branch `stock-restore`, from `origin/revert-stock` (5c97159e). Design: `docs/reports/stock-backup.md` § Part 2.

## Stopped early: disk
`df -h ~` showed 1.3 GB free at the start, 992 MB and then 980 MB (04:57 UTC) after the worktree (159 MB) was made. The brief says stop below 1 GB, so the job stopped there. One test run started in the same command as the 992 MB reading, before it was seen; it printed no result lines, so whether the tests pass is not known.

## Done
- `ec2dc403`: `web/stockrestore.js` (new) and `web/test/stockrestore.test.js` (new, 6 tests, not yet run to a result).
  - Writes only from a frozen list of three: 0x40 (32 data bytes: number, then 0x41's 24 bytes, then 6 zeros, as `firmware/channel`'s `chan_write_wire` takes it), 0x43 (number d0 0, d1 n, then 0x44's 24 bytes; refused above channel 255), 0x54 with d0 1 (region 0-4). Reads go through `stockbackup.js`'s StockLink.
  - Order: 0x53 must report the backup's model, else nothing is written; a fresh read (the "before" file) goes to `saveBefore`, and nothing is written until it resolves; each channel whose 0x41 or 0x44 bytes differ is written, then read back by 0x41 and 0x44; the first difference stops the job with the field named (modes, frequencies, tones, name, DMR fields), what was written so far, and the before file; the region last, read back by 0x54 d0 0.
  - DMR fields that differ above channel 255 are left as they are and listed. Settings that differ are listed, never written (`SETTERS` is empty: no setter row is proven on a stock radio).
  - Tests against a stand-in stock radio: model refusal; before file saved first and a failed save writing nothing; differ-only with the radio matching the backup after and a second run writing nothing; read-back mismatch stop and a silent write; the 0x43 bound (255 written, 300 left); no calibration, model, factory, TX or setting frame can be built, and every frame sent is on the list.

## Defaults chosen
- 0x40 with 32 data bytes (what our firmware takes). What the stock does with more than 16 is not settled (design's "to prove" list).
- The region is written (the design's step 4), though "0x54 set and read back" is still on the design's to-prove list.
- Write retries: the link's tries (3 on the page); a write repeats the same values.

## Not done (left)
1. The page: `web/stockrestore-ui.js` in the "Back up the stock radio" section (pick a backup, `openBackup`, confirm, the TX-EN box, `connectSerial` as the backup does, save the before file as a download, progress line, `summary`), the script tags in `web/index.html`, and the section's "planned, not built yet" line.
2. A way to clear a stock job left marked unfinished: `SerialUpdate.stockStarted()` in `web/serial-update.js` (clears the mark only when `mark.stock`), a button in the update panel shown when `upd.waiting() && upd.mark.stock`, and a test in `web/test/serial-update.test.js`.
3. `.github/CODEOWNERS`: `web/stockimage.js`, `web/stockrestore.js`, `web/stockrestore-ui.js` beside `web/serial-update.js` (a rules file: its own commit).
4. The draft pull request "App: put the stock backup back on a stock radio", base `revert-stock`.

## Next
Free disk first (over 1 GB). Then in `~/Work/pmr171-wt/stock-restore`: `nice node --test web/test/stockrestore.test.js` and fix what fails; then items 1-4 above, in order.

## Device steps (later, on a stock radio, each with the owner's or Aram's OK; no key-up)
1. Back up twice and compare; then restore one spare channel with made-up values, read it back, power off, read again.
2. 0x43 below and above 256; 0x54 set and read back.
