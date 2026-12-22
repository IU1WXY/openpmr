# stock-restore: putting a stock backup back on a stock radio (revert to stock, part 2)

Brief: `~/.local/state/openpmr/briefs/stock-restore.md`. Branch `stock-restore`, from `origin/revert-stock` (5c97159e). Design: `docs/reports/stock-backup.md` § Part 2.

## Done
- `ec2dc403`: `web/stockrestore.js` (new) and `web/test/stockrestore.test.js` (new).
  - Writes only from a frozen list of three: 0x40 (32 data bytes: the number, then 0x41's 24 bytes, then 6 zeros, as `firmware/channel`'s `chan_write_wire` takes it), 0x43 (d0 0, d1 the number, then 0x44's 24 bytes; refused above channel 255), and 0x54 with d0 1 (region 0-4). Reads go through `stockbackup.js`'s StockLink, so the port, DTR and RTS handling is the backup's.
  - Order: 0x53 must report the backup's model, or nothing is read or written. Then a fresh read (the "before" file) goes to `saveBefore`, and nothing is written until it resolves. Each channel whose 0x41 or 0x44 bytes differ is written, then read back with 0x41 and 0x44. The first difference stops the job, naming the field (modes, frequencies, tones, name or DMR fields), what was written so far, and the before file. The region goes last, read back by 0x54 d0 0.
  - DMR fields that differ above channel 255 are left as they are and listed. Settings that differ are listed but never written (`SETTERS` is empty: no setter row is proven on a stock radio).
- `f68de9ca`: the page and the stock job's mark.
  - `web/stockrestore-ui.js` (new): "Put a backup back" in the "Back up the stock radio" section. It needs the TX-EN box, as the backup does, and opens the port through `connectSerial`. The before file goes to Downloads, then the page waits for "Write the backup" (or Cancel, which writes nothing). It shows a progress line and a summary, and clears the TX-EN box after each run. Script tags and the section's text are in `web/index.html`.
  - `web/serial-update.js`: `stockWaiting()` and `stockStarted()` clear the mark of a stock write whose end was not seen. An OpenPMR update's mark is refused, so "Continue the update" keeps it. `web/dfu-ui.js` and `web/index.html` add "The stock firmware started" (shown only for a stock mark, behind a confirm), and STOCK_LOST names it.
- `12cbe544`: `.github/CODEOWNERS`: `web/stockimage.js`, `web/stockrestore.js` and `web/stockrestore-ui.js`, beside `web/serial-update.js`.
- Failing before: none to show. The tests cover new code (stockrestore, its page) and a new method (`stockStarted`).

## Tests (on 12cbe544)
- `nice node --test` over stockrestore, stockbackup, serial-update, stockimage, shell, nav and pages: 61/61 pass. stockrestore alone: 8/8.
- stockrestore covers: model refusal; the before file saved first, and a failed save writes nothing; only what differs is written, the radio matches after, and a second run writes nothing; a read-back mismatch stops there; a silent write stops; 0x43's bound (255 written, 300 left, never a truncated number); no calibration, model, factory, TX or setting frame can be built, and every frame sent is on the list; on the page: the TX-EN box first, nothing written before "Write the backup", and Cancel writes nothing.
- serial-update: one new test (a stock mark is cleared; an update's mark is kept).
- Not run here: the full web suite, web-smoke and the host suite (the merge-check queue runs them). No firmware build.

## Defaults chosen
- 0x40 goes out with 32 data bytes, the length our firmware takes. What the stock does with more than 16 is not settled (on the design's to-prove list).
- The region is written (the design's step 4), though "0x54 set and read back" is still on the design's to-prove list.
- Write retries: the link's tries (3 on the page). A retry sends the same values again.
- The before file is a download. The page can't confirm the browser wrote it, so it asks the person to check Downloads before "Write the backup".
- No dependencies added; no permission changes.

## Notes
- Stopped once at the disk limit (980 MB free at 04:57 UTC) and carried on after the coordinator freed disk.
- One command held an empty here-string (`python3 - <<< ""`), a no-op left in by mistake; the scripted edits ran from script files in the job folder.
- Docs out of date: `docs/reports/stock-backup.md` § Part 2 says "no code", and `docs/reports/revert-stock.md` § Left lists the mark and CODEOWNERS items done here.

## Device steps (later, on a stock radio, each with the owner's or Aram's OK; no key-up)
1. Back up twice and compare.
2. Put back one spare channel with made-up values, read it back, power off, read again.
3. 0x43 below and above 256.
4. 0x54 set and read back.
5. A stock write with the link cut after its end, then "The stock firmware started".
