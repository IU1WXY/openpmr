# revert-stock: going back to the stock firmware from the app

Brief `revert-stock` (22 Dec 2026). Branch `revert-stock`, from `origin/master` 845abc2b. No radio, no key-up, no firmware build.

## Measured (local copies, sizes and addresses only; nothing stock in the repository)
- The maker's update files kept locally: PMR-171 V3.7.6, 1,134,380 bytes, last byte at 0x08134F2B; the file on the stick that came with this unit, 1,127,552 bytes, last byte at 0x0813347F; TBR-119, 1,134,380 bytes; Q900, 1,134,372 bytes. All four end in sector 9, with stack pointer 0x2407FFF8 and a reset vector inside the file.
- The unit's flash backup: sectors 0-9, 14 and 15 hold data, 10-13 are blank. Its app ends at 0x0813347F and equals the stick's file byte for byte.
- The TBR-119 file and the PMR-171 V3.7.6 file are the same size and differ in 3 of 277 4 KB blocks (Q900: 221). Size and shape can't tell the models apart.
- Words in every stock file that fall in 0x08140000-0x081BFFFF (sectors 10-13): 15. In Hz that range is also 135.53-136.05 MHz, and 136 MHz is a band edge, so the count can't say whether the stock reads sectors 10-13: not known.

## Design
1. **Where the image comes from.** The person's own file: the maker's update file (FW-NEW.bin) for the model, a copy of sectors 1-9 (1,179,648 bytes), or a whole 2 MB flash read made with an ST-Link, cut to sectors 1-9.
2. **Recognition** (`web/stockimage.js`). Only by size and SHA-256 against a list of the maker's releases, each tied to one model (HELLO_ACK's model id). A file must equal an entry's size; a copy or a flash read must hold an entry's bytes from its start (the stick leaves up to 31 stale bytes after the file's end; they aren't written). A match for another model is refused by name, anything else is refused. A match must also pass `checkImage` (stack pointer, Thumb reset vector inside, end inside sector 9). The list ships empty until question 1 is answered, so today every file is refused.
3. **How far.** Sectors 1-9: every file measured ends in 9, so the writer's update guard (1-9) holds it unchanged. No stock-image mode in the firmware and no guard change; sectors 0 and 10-15 and the EEPROM stay out of the writer's reach. A file past sector 9 is refused by `checkImage` and again by the writer's BEGIN check.
4. **The writer** (`docs/serial-update.md`): the backup of the running OpenPMR first (the way back, by stick), BEGIN with the list's model stated (the writer refuses another model) and the variant not stated, then the radio's 5 s notice, sector 1 erased first, chunks with CRC-32 and read-back, SHA-256 before the vectors, vectors last, the whole image hashed again, the reboot mark, the reset. Every refusal (TX, TX waiting, battery, floor, model, image) holds as it is.
5. **The end.** The stock firmware has no open protocol, so the page can't check it after the restart. The writer's done state, with the job's size and SHA-256, ends the job and clears the mark (`stockDone`). If the link goes after UPDATE_END and nothing answers, the page says how to tell (the stock starts, or the radio switches off) and keeps the mark.
6. **A cut or a failure.** As the serial update: a cut before word 0 leaves a radio that switches off at power-on; the stick (FW-NEW.bin, `docs/install.md`) or the ST-Link puts an image back. Sector 0 is never touched.
7. **What the stock finds.** Sector 14 (its channels and settings) as it left it: OpenPMR never writes 14, and a stick install of OpenPMR erases only up to its own last sector. Whether an ST-Link install of OpenPMR wrote 14 depends on the range used: not checked here. Sectors 10-13: OpenPMR's store, left as it is (question 2). The EEPROM calibration: untouched.
8. **Part 2: the stock backup written back over the stock CAT.** Designed in `docs/reports/stock-backup.md` § Part 2: 0x53 model check, a fresh "before" read saved first, channels by 0x40 and 0x43 with a read-back, 0x43 never above channel 255, settings only through a per-byte table of setter and value proven on a stock radio, 0x1D never sent, untraced bytes never written. It writes only what the backup holds, through the stock's own commands: never flash, the EEPROM or calibration. Not built: each setter row needs a stock radio run.
9. **What the person sees** (radio on OpenPMR, connected, control taken): Update the radio › step 1 backs up › open "Go back to the stock firmware" › pick the file › the page names it ("FW-NEW.bin is …") or says why not › "Write the stock firmware" › a confirm naming the stick as the way back › the radio's 5 s notice › erasing, writing, checking › "Done … press Disconnect". Later, part 2 offers the stock backup file.

## Questions for the owner
1. May the app carry the size and SHA-256 of each maker's release it accepts (PMR-171 V3.7.6 and the stick's file now; TBR-119 and Q900 when those models come)? A hash holds no stock bytes, but it is taken from the maker's files. Recommend yes. If no answer: the list stays empty and every file is refused.
2. Should OpenPMR erase its own store (sectors 10-13) before the stock image goes on, so the stock finds them blank as it left them? Recommend yes: whether the stock reads them is not known. If no answer: they stay, and a later reinstall of OpenPMR finds its settings. Needs a new request; the store's guard already allows 10-13.
3. Should a well-formed file the list doesn't know be written after a second confirm? Recommend no: TBR-119 and PMR-171 files differ in 3 blocks, so a wrong model's file can't be caught any other way. If no answer: refused.

## Built
- `d205b20c`: `web/stockimage.js` (new); `web/serial-update.js` stock mode (`stock: true`: done ends the job, `STOCK_LOST` when the link goes after the end); `web/dfu-ui.js` and `web/index.html` ("Go back to the stock firmware" in the update panel); `firmware/test/test_fwwriter.c` `test_stock_size` (a 1,134,380-byte made-up image with the model stated: only sectors of 1-9 erased, 0 and 10-15 untouched; another model refused, nothing erased). No firmware source changed.
- Failing before: the new test "back to the stock firmware: the writer's done ends it" against master's `web/serial-update.js` (845abc2b) fails with "The radio hasn't come back after the update"; it passes on d205b20c. `stockimage.test.js` and `test_stock_size` are new tests of new or unchanged code, so no failing run before them.
- Defaults chosen: the list empty; the variant not stated; the mark kept when the end isn't seen. No dependencies added, no permission changes.

## Checks (on d205b20c)
- `node --test web/test/stockimage.test.js web/test/serial-update.test.js`: 22/22 pass.
- `build/test_fwwriter`: ok, 587 checks, 0 failed (4,228 power cuts, 137 link drops).
- Not run here: the full web suite, web-smoke and the host suite (the merge-check queue runs them).

## Left
- Question 1's entries in `KNOWN` (the coordinator computes them from the local copies), question 2's store erase.
- A way to drop a stock job's mark once the stock is seen running (today it stays after a lost done).
- `.github/CODEOWNERS`: `web/stockimage.js` beside `web/serial-update.js` (a rules file, so left to the coordinator).
- Docs made out of date: none; `docs/install.md` could gain the way back.

## Device steps (each with the owner's OK and an SWD backup first; no key-up)
1. With a filled list: write the maker's file over USB from the app; the stock starts with the channels it had.
2. Over Bluetooth, the same.
3. Cable pulled mid-write: Continue finishes it.
4. Back to OpenPMR by stick, and its settings in 10-13 as question 2 decides.

Next: the owner's answers, then the coordinator fills `KNOWN` and runs step 1.
