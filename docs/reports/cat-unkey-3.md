# cat-unkey-3: a link session never takes a CAT program's PTT off away

Branch `cat-unkey-3`, draft #489, from master at 0a6b5cc3a, 28 and 29 Dec 2026. No radio, no TX: host tests and reading only. The fault was found by reading and by `test_usbq` on `stlink-free` (`stlink-free.md`, M4); it has not been seen on a radio.

## What it does
- **A HELLO while CAT transmits over that port is refused** (ccf204659): ERROR 7, detail 1. The port isn't claimed, the key-up stays, and polls and the PTT off reach the CAT. FT-817 commands, the stock's packets and RTS count, and so does a PTT on that waits unread ahead of the HELLO. USB and Bluetooth, each for its own key-ups. The USB-A port takes keyboards and has no link.
- **RTS**: only RTS held 1 s or more before the HELLO counts. Sooner, it is the HELLO's own program opening the port, and the HELLO unkeys it as before.
- **A CAT PTT off inside a session unkeys** the link's key-up and the CAT's. The client is told (PTT_STATE reason 6), keeps control, and keys again only after a PTT off of its own.
- **Only whole frames keep a session open.** Its 5 s end unkeys what CAT keyed over that port. The claim a BYE leaves behind also ends after 5 s; that one leaves the CAT's over alone.
- **The app** says "Another program is transmitting over this cable", asks again every 2 s and connects after the over.

## The review's findings, and what was done (0a3a4005b unless another commit is named)
1. `test_btcat` builds and passes again. `make -n` over every test names 50 programs built from the changed files, and all 50 are run below.
2. **Data can't key the radio.** After a KISS frame the rest of its USB packet never goes to a CAT driver; two APRS frames sharing a FEND ran 4 commands before. A KISS frame joined behind CAT bytes went to the FT-817 driver on master too, and is now KISS's. Behind a frame of ours, polls and stops still reach the CAT, a PTT on doesn't. The table is below.
3. **The page** (690e471e3): while it waits, Stop transmitting sends both PTT offs, the FT-817's and the stock's, 50 ms apart, then asks again at once. The text says to press it or pull the cable when the other program has closed, as with the TX timer off the radio may go on transmitting. Disconnect and closing the page lower DTR as on master. Only a try the page makes by itself leaves the lines alone.
4. **Bluetooth**: a CAT PTT off ends the app's own over there too. In `test_pttend` the row "the other link's app" is, for CAT on Bluetooth, the app on the same link: it now checks that the over ends, and that a press on USB after it is an over of its own.
5. **Tests**: the review's six broken copies are all caught. The refusal is tested through the glue's own set-up code, cut from `Pmr171Oproto_Poll`, on both ports.
6. **A stop behind waiting bytes**: below. The search keeps counts, never bytes, as a key can pass by (0a00aa679).

One expectation in `test_usbq`'s `orders` changed: with a second HELLO and the stop in one pass, the stop now acts first, so that HELLO is taken instead of refused.

## Who gets which byte on the USB port
| Bytes | No session | In a session |
|---|---|---|
| Frame of ours (C3 5A), alone or behind whole CAT commands | link | link |
| KISS frame (C0 ... C0), alone or behind whole CAT commands | KISS | KISS |
| Behind a KISS frame, same packet | a next frame's own reader; anything else is dropped, but a PTT off stops | the same |
| Behind a frame of ours, same packet | as a new packet, an FT-817 PTT on taken out | link; a PTT off stops |
| Behind a BYE, same packet | (the BYE ends the session) | as the row above without one |
| Stock packet (A5 A5), and what follows until its frames are whole | stock CAT, which checks each CRC | dropped; a PTT off stops |
| Anything else | FT-817 driver | dropped; a PTT off stops |

GPS: the module is on a serial port of its own. On USB its data only goes out, in the link's stream 6.

`test_usbq` sends 1,050,000 random packets behind eight kinds of frame, with and without a session, over a quarter of them holding a PTT on: 0 key-ups asked. With the joined-frame rule taken out, 60,077 of 70,000 of one kind key.

## How long a stop takes
Counted in main-loop passes, as a busy pass is what stretches it (153 ms at the longest in `cpu-idle.md`, 205 ms in `ft8-stall.md`).

| A CAT PTT off on USB behind | Before | Now |
|---|---|---|
| 200 link frames | 25 passes: 8 frames a pass | the next pass |
| One SET_VALUE of 1,000 steps while TX is on | 63 passes: 16 steps a pass; many can queue | the next pass |
| A stock frame cut short | lost: the frame takes it, and 500 ms of quiet drops both | the next pass |

The test's passes last 6 ms, and it reads 2 ms in every case. 63 passes at the longest pass would be 9.6 s, so it was mended: the queue is searched for a PTT off as it comes in (`usbq.c`, `look`), and what a queued frame keys before the drain reaches that stop ends in the same pass. A stop on Bluetooth behind a cut stock frame acts at its last byte. Not mended: behind waiting frames on Bluetooth it still takes its turn, and so does the app's own PTT off on both ports, as on master.

## Tests
- On b287825d9, the merge with master (0a3a4005b had passed 50): every host program built from the changed files, 52 of them, passes: `test_usbq` 2,521 checks, `test_usbrx_glue` 1,411, `test_btcat` 14,478, `test_pttend` 9,739, and the rest. The full suite is the merge check's.
- `orders`: 2,800 runs of 17 orders of the two programs' bytes, both CAT kinds, cut at every byte, with and without a pass between: none left keyed after the stop.
- Web, on the same commit: every page test that loads `app.js`, `link.js`, `oproto.js` or `index.html`: 78 files, 874 tests, 0 failed.
- Broken copies: 62 of 62 caught, the review's six among them, one for each glue line that decides something. Six were missed at first for want of a case, and the cases were added: a PTT on from the serial port, a KISS frame queued behind a stock one, half a frame before a stop, zeros that don't stand together, and a new configuration. Six broke only the build and were cut again so that the test ran. One showed an exception in the code that did nothing, and it went (a40a02051).
- ARM syntax on b287825d9: release, dev and receive only, 0 errors.
- Not run: a development image. Its layout check reads `tools/devpeek-secrets.txt`, where this branch names its three new counters.

## Limits
- Five bytes alone in a packet, C0 first and BB or BC last, are the FT-817's EEPROM command, as on master. A program that cuts a KISS frame there has the rest read as CAT. So has one that shares a FEND between two frames when a packet ends on it.
- The second of two KISS frames that share a FEND isn't decoded, as on master.
- A stock PTT off on USB doesn't end an FT-817 program's over outside a session, as on master. The page's button sends both kinds.
- An FT-817 stop within 300 ms of a cut FT-817 command is read out of step, as on master. The next one acts.
- A program killed halfway through a frame of ours, with an FT-817 PTT off in the next 500 ms: those bytes are read as the frame's. A second PTT off acts.
- The app opens the port with RTS low, so a program that keys by RTS loses its over when the app opens.
- Not known: whether Chrome opens a port another program holds, and what Windows does to DTR when a program crashes.

## Next
#488's `cat_beside_link` asserted the old fault and went in the merge (386981af2); `beside` and `orders` cover the same port. `tools/swd/usbshare.py` can go on refusing a port in CAT use. The radio row is T3b in `docs/test-plan-usb.md` (a key-up: the owner's sitting). The firmware build is queued as `fwrx cat-unkey-3`.
