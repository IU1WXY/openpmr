# cat-b9: the small CAT mends left after #489, and what the stock does with CAT 0x08

**A done, 3f86e8cdb** (draft #496; the last firmware change is 64614b318, two test cases came after; then the second look's mend, below). Part B, CW text by CAT 0x08, has no code yet: its plan is under Next.
Branch `cat-b9`, from master at 8b4124476, 29 Dec 2026. No radio, no TX: host tests and reading only.

## Part 1, with the transmit review's findings in
1. **A stop behind KISS frames** (4c9493cf0, 58bd35cd4). A FEND ends one frame and may start the next, so the bytes behind it are looked at as both. There, four zeros and 88 is a stop anywhere, as before. A PTT off with other bytes in it counts only when whole commands fill the place: up to the end of a packet that isn't full, or up to the next FEND within 15 bytes. A PTT on behind it takes it back.
2. **A CAT change joined with a KISS frame** (4c9493cf0, 58bd35cd4). Right behind a full packet that ends on a FEND, 5, 10 or 15 bytes before the next FEND go to the CAT, but not with a PTT on in them. Any other number is KISS's.
3. **CW reads back as told** (3e388df95, 6636daa15), each VFO and each kind of CAT by itself: the stock's CAT, the link, and now the FT-817's (CW-R was read back as CW). CW picked on the radio reads as 3 on the stock CAT, which Hamlib calls CW (the coordinator's choice), and as 2, CW, on the other two. A told 2 stays 2.
4. **The page** (0a510e80b, a5284ccdc): it goes on reconnecting when any try of a round was refused as another program transmits. The FT8, JS8, CW and Pictures tabs name the mode by STATE's own list: AM showed as FM.
5. **The JS8 listener** (a5284ccdc) can put back a radio it found in CW reverse.

## The review's patch, read as its second reader
- **Its two lines in `kiss_goes_on`: taken as they are.** They trade a PTT on that a program joined with a KISS frame there (not heard, as on master) for data that would key. A stop in the same bytes is still found.
- **The D of a call sign: not taken as it was.** It ignored every 88 behind a shared FEND. That loses a PTT off with other bytes in it when it is joined to a frame in one write: 674 of 679, where master and the head before lose none. My rule in 1 keeps both.
- **The frame that ends with its write: taken**, and the count of a command cut there goes on.
- **New:** a full packet that ends on the shared FEND, its queue empty before the next one came, made the look forget the FEND. That was what was left of both the lost stops and the false ones.
- The pages and `listen.py`: taken as they are, with tests. `web/text-ui.js` line 40 had the same fault (AM as FM on the Text tab): mended with the second look.

The same random input for each (the review's runs, and one of mine for a stop joined to the frames):

| | master | head 82b0d9737 | review's patch | now |
|---|---|---|---|---|
| Stops lost, of 36,000 | 30 | 0 | 0 | 0 |
| Data asked for a key-up, runs of 24,000 | 249 | 249 | 249 | 249 |
| Changes lost, of 86,400 | 21,870 | 11,052 | 11,052 | 11,052 |
| Key-ups on the old frequency | 18,476 | 7,658 | 7,657 | 7,657 |
| Text taken for a stop, FENDs shared, of 1,466 | 321 | 499 | 6 | 0 |
| The same, own FENDs, a poll between | 0 | 239 | 4 | 0 |
| PTT off with other bytes, a write behind, own FENDs and a poll | 0 of 2,000 | 702 of 1,916 | 45 of 2,000 | 0 of 2,000 |
| The same, shared FENDs | 1,274 of 1,739 | 1,047 of 1,601 | 1,321 of 1,994 | 0 of 2,000 |
| The same stop joined in the frames' write, own FENDs, alone | 0 of 679 | 0 of 679 | 674 of 679 | 10 of 679 |
| A full packet that ends on a FEND, then a stop | 84 of 4,000 | 5 | 5 | 0 |

- The 10 of 679: the stop's last byte fills a 64-byte packet, so it may be a frame's data. The next command or poll shows it. No program known to me sends such a stop: whether one does is not known.
- Data with many zeros is still taken for a stop often (own FENDs with a poll between: 675 of 1,466, master 5). Four zeros and 88 is the stop programs do send, so there I kept the stop too many.
- 8 stops of 5,362 in the mixed runs stay unheard for 2.5 s. Master loses the same 8 (22 in all). Each has a stock CAT frame between an FT-817 key-up and its stop. Two are traced: see the second look.
- A short frame's key-ups (4 to 15 bytes, any or zeros) are master's within 11 in 96,000. Any-byte frames of 5, 10 or 15 bytes can still set the dial (183 and 207; master 0), as the review said.

## The second look (29 Dec 2026)
- **A stop lost where master hears it, mended.** A write that isn't a full packet could cut a KISS frame that comes behind another frame or a CAT command. Its last FEND was then taken for a first one, and the stop behind it for data. Written in blocks of 1 to 200 bytes, as a serial bridge over the network might: 76 of 1,480 lost, master 2 of 1,497, now 3 of 1,479 (a FEND at each end); with shared FENDs 393 of 1,456, master 348 of 1,402, now 47 of 1,442.
- **A fifth page:** the JS8 page looked for a mode number the radio never sends, so a radio in DIG-U was moved to USB by the band list. `mode-names.test.js` now reads every page.
- **Left, on master too, a job of its own:** two of the 8 mixed runs were traced: a stock CAT frame, then a KISS frame of several packets, leaves two stray bytes in the FT-817 driver, and the next stop is read wrongly. DTR (not in CW) and the TX timer end that over. And a CAT command and a KISS frame that together fill a packet, ending on a shared FEND, send the next frames' bytes to the FT-817 driver. Text can't key there; other data could.
- With it: `test_usbq` 2,674 checks, `test_usbrx_glue` 6,842, `test_pttend` 9,739, `test_btcat` 14,478, 41 page tests, ARM syntax of 20 files: 0 failed.

## Tests, on 64614b318
- The 43 host programs built from the changed files pass: `test_usbq` 2,671 checks and `test_usbrx_glue` 6,842 (both on 3f86e8cdb), `test_btcat` 14,478, `test_pttend` 9,739, `test_catmode` 98,311.
- `tools/js8/test_listen.py`: 236 pass on master, 239 on this branch, at a load of 6 to 13. So the two failures in the review's copy, at a load of 26, didn't come back; their cause is not known.
- Page: the FT8, JS8, CW and Pictures dashboards and `relink.test.js`, 58 pass.
- Broken copies of what is new: 26 of 26 caught. Two were missed at first, and a case was added for each (3f86e8cdb).
- ARM syntax: 20 files, 0 errors.
- Not run: the full suite, `tools/usbctl` (one comment changed), a browser. The firmware build of 82b0d9737 passed; this one is queued as `fw cat-b9 test_usbq test_modeset_glue`.

## Part 2: what the stock does with CAT 0x08
V3.7.2, the SWD backup, read in code; nothing tried on a radio. `cat-ptt-cwtext.md` (#441) reads V3.7.6 and holds no code.
- **Shape:** the first data byte is the keyer speed, held to 5-48 and kept as the keyer's own; the rest is text, 101 characters at most. A frame with the speed alone sends nothing. The answer is the frame's echo.
- **When:** in CW only, with the keyer set to KEY (`ts+0x11a` is 2) and a busy byte (`ts+0x5d`) at 0.
- **Characters:** a byte over 0x7A drops the whole text. A to Z in either case, 0 to 9, space, and ! " $ ' ( ) , - . / : ; = ? @ _ have a code. What goes out for the others is not known.
- **Speed:** a dash is 48 less the speed, in ticks of the counter at `ts+0x1e8`, so it isn't words a minute. The tick's length was not measured.
- **How it runs:** one call takes one step, and the dispatcher marks the command done after each. One frame would key the radio and leave the key down, and nothing found in it ends TX. Ours must not copy that.
- **A second frame while one sends** takes the first one's place, at the character it had reached.

## Next
Part B, a fresh job, branch `cat-cwtext` from this one in its own worktree. By reading, `Pmr171CwText_Send`, `cwtext.c` and the PTT road need no change; all of it fits in `cat_dispatch.c` (handler 7) and `pmr171_cat_glue.c`:
1. Handler 7 sets the speed, then hands the text over once, to a new `ops` entry. The whole text is refused on a byte `cwt_code` has no code for (space apart), over 101 characters, out of CW, with Crypt on, while anything sends or is keyed, or late (as `Pmr171Cat_PttLate` judges a PTT on). Then `Pmr171CwText_Send(-1, 1, OPROTO_TS_NOW, ...)`: it checks TX policy, and TX goes on by `RadioManagement_Request_TxOn`. It ends by itself, by the break timer.
2. A flag "CAT's text", with its port. Owner -1 is A-CALL's, so the sender watches neither the session nor Crypt for it: the CAT glue does so in each pass.
3. Every stop calls `Pmr171CwText_Cancel` while the flag is up: CAT's PTT off of either kind, the cable, DTR, the link's stop. **`cat_dtr_gone` returns at once in CW**, so a fall of DTR ends nothing there today; the text needs its own look, before that line.
4. `Pmr171Cat_KeyedOn` counts the text too: a HELLO is then refused while it sends, and `opq_stop` acts at once.
5. To decide: the "USB control" setting gates the link only (`opctl_usb_control`); CAT's PTT isn't under it. Does the text follow CAT's PTT, or the setting?
6. Tests: random bytes in KISS, link and cut frames start nothing; a broken copy for each guard; the row in `docs/test-plan-usb.md`, for the owner's sitting.
