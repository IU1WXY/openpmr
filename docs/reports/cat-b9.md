# cat-b9: the small CAT mends left after #489, and what the stock does with CAT 0x08

Branch `cat-b9`, from master at 8b4124476, 29 Dec 2026. No radio, no TX: host tests and reading only. Part 1 is done. Part 2 (CW text by CAT 0x08) isn't started in code; its trace of the stock is below.

## Part 1
1. **A stop behind KISS frames that share a FEND** (4c9493cf0). The look for a PTT off in the waiting bytes took a shared FEND for the end of one frame only, so its count slipped: after 2 or 4 such frames with a CAT poll behind them in one write, the next stop was read as KISS data and lost. It now takes a FEND as the end of one frame and the possible start of the next, and still looks for a stop in the bytes behind it. It is the third look's patch (`framed` in `usbq.c`), less two lines that did nothing: the only byte that reached them sets the same state anyway.
2. **A CAT change joined with a KISS frame** (4c9493cf0). Right behind a full USB packet that ends on a FEND, 4 to 15 bytes before the next FEND now go to the CAT: no KISS frame the radio would send is that short. Before, a frequency or mode change there was lost and the next key-up went out on the old frequency.
3. **CW reads back as told** (3e388df95; the link's `mode_out` and `set_state` are in 4c9493cf0). CAT 0x0A with 2 or 3 sets the radio's one CW, and 0x0B, 0x2D and the pushed status answer the same code while that VFO stays in CW. Each VFO has its own. The link does the same for STATE_SET and STATE with its own 2 and 3, apart from CAT's. The code is forgotten when the mode leaves CW, looked at in each pass of the main loop. CW has no side, as before: `ts.cw_lsb` stays 0.
4. **The page** (0a510e80b): the automatic tries go on when any try of the round was refused because another program transmits, not only when the last one was.
5. **The Limits** of `cat-unkey-3.md` (45f0212af): the results of 2b and 4 of the third look.

### Which code when no program named CW: 2, as before
The brief asked for 3 if Hamlib and the stock both call that CW. They don't:
- Hamlib (`rigs/guohetec/pmr171.c`, the mode table; `q900.c` the same): 2 is CWR, 3 is CW.
- The stock (V3.7.2, read in code): 0x0A with 2 clears its CW side byte (`ts+0x1f5`) and 3 sets it (`0x08054f28`); 0x0B answers 2 or 3 by that byte (`0x0805302a`). Its screen calls the two CWR and CWL. Neither is plain CW, and which of them it starts in is not known.

So a radio put in CW by hand still reads as CWR in Hamlib. Changing that to 3 is one line in `cat_rsel_to_cat`; it is the owner's choice.

## Tests
- The 49 host programs built from the changed files pass. All ran just before the two idle lines of `usbq.c` went; run again on 9e1453cee, the last code commit: `test_usbq`, `test_usbrx_glue`, `test_btcat`, `test_pttend`, `test_modeset_glue`, `test_setstate_glue` and `test_catmode`.
- `test_usbq` 2,650 checks (`fends`: 1 to 5 frames, own FENDs or shared, both stops), `test_usbrx_glue` 6,538 (3 to 16 bytes before the FEND), `test_catmode` 98,311, `test_modeset_glue` (`cw_codes`, both VFOs).
- Broken copies: 27 of 27 caught, one of them by a check in the Makefile. Three were missed at first, and one page copy too; the cases were added (9e1453cee). Three were cut again, as two broke only the build and one named two places.
- Page: `relink.test.js` 24 pass; with `session.test.js` 30 passed before the last case was added.
- `tools/usbctl`: 95 tests that name modes, CW, the rig or the link pass, and the 9 of R2 and the simulator. The other tests of the file were not run.
- ARM syntax on 9e1453cee: 20 files, 0 errors.
- Hamlib's `rigctl` on the simulated radio (`tools/catsim/hamlib.sh`): 38 rows pass, CW and CWR each read back as set; the 8 differing answers it names are between the simulator and the radio, not looked into here.
- Not run: the full suite, the connector's tests against the simulated radio.
- The firmware build: queued as `fw cat-b9 test_usbq test_modeset_glue`.

## Seen beside the work, not changed
- FT-817 CAT has the same fault the other way: CW-R (3) sets CW and reads back as 2.
- `web/ft8-ui.js`, `js8-ui.js` and `dash-line.js` name STATE's mode from `RADIO_MODES`, the Mode key's list, where STATE's own list is `MODES`: from 3 up the names differ (4, AM, shows as FM). Found by reading.
- The page's M key steps STATE's mode by one. From CW it sent 3, read back 2 and stayed there; it now goes on to AM.

## Part 2: what the stock does with CAT 0x08
V3.7.2, the SWD backup, read in code; nothing tried on a radio. `cat-ptt-cwtext.md` (#441) reads V3.7.6. #441 holds that report only, no code that sends CW text, so there is no "same way" of it to use: the road is the radio's own CW text sender.
- **Shape:** the first data byte is the keyer speed, held to 5-48 and kept as the keyer's own; the rest is text. A frame with the speed alone sends nothing.
- **When:** in CW mode only, with the keyer set to KEY (`ts+0x11a` is 2) and a busy byte (`ts+0x5d`) at 0. Otherwise nothing is sent.
- **Length:** the hand-off queues no frame with LEN over 0x69, so 101 characters at most.
- **Characters:** a byte over 0x7A (after `z`) drops the whole text. A to Z in either case, 0 to 9, space, and ! " $ ' ( ) , - . / : ; = ? @ _ have a code. The others (# % & * + < > [ \ ] ^ and the backquote) have an empty entry in the table (`0x080e8c94`); what goes out for them is not known.
- **Speed:** a dash is 48 less the speed, in ticks of the counter at `ts+0x1e8`; a dot is a third of that; the gap between letters is a dash long. So it isn't words a minute, and 48 gives 0. The tick's length on the stock was not measured.
- **How it runs:** one call takes one step (key down, wait, key up, the next element). The only caller found by a direct branch is 0x08's own case (`0x08057cae`), and the dispatcher marks the command done after each call (`0x08058b1c`). So in V3.7.2 one frame gives one step, and a text would need the frame sent again and again. Whether a program does that is not known, nor whether V3.7.6 differs here.
- **What ends it:** past the last character the sender clears its place in the text. It never calls the TX-off routine (`0x08094370`) itself; what does is not known. By this reading a single frame would key the radio and leave the key down, so ours must not copy it.
- **The answer:** the frame's echo, as for most set commands.
- **A second command while one sends:** there is no queue. The new frame takes the old one's place, and the sender goes on in the new text at the character it had reached.

## Next
1. The transmit review of part 1, then its merge check.
2. Part 2, a fresh job on a branch from `cat-b9`: `cat_dispatch.c`'s handler 7 (it sets the speed and drops the text) passes the text once to the radio's own CW text sender, behind every check that sender and its PTT have and the "USB control" setting. A second 0x08 while one sends is refused (the stock's own way mixes two texts). Refuse the whole text on a byte the sender has no code for, or over 101 characters. Every stop in the brief's item 5 throws the rest away. Then the random-byte tests, a broken copy for each guard, and the radio row in `docs/test-plan-usb.md`, for the owner's sitting.
3. For the owner: whether a CW picked on the radio should read as CW (3) or stay CWR (2).
