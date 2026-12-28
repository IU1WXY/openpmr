# cat-unkey-3: a link session never takes a CAT program's PTT off away

Branch `cat-unkey-3`, from master at 0a6b5cc3a, 28 Dec 2026. No radio, no TX. The fault was found by reading and by `test_usbq` on `stlink-free` (`stlink-free.md`, M4); it has not been seen on a radio.

## What it does now
- **A HELLO while CAT transmits over that port is refused** (ccf204659): ERROR 7, detail 1. The port isn't claimed, the key-up stays, and polls and the PTT off reach the CAT. FT-817 commands, the stock's packets and RTS count, and so does a PTT on that waits unread ahead of the HELLO. USB and Bluetooth, each for its own key-ups: one from the serial port doesn't refuse USB's HELLO. The USB-A port takes keyboards and has no link.
- **RTS**: only RTS held 1 s or more before the HELLO counts. Sooner, it is the HELLO's own program opening the port, and the HELLO unkeys it as before; refusing that one would leave the radio keyed by the app itself.
- **A CAT PTT off inside a session on USB unkeys** the link's key-up and the CAT's, in the pass it is read. The client is told (PTT_STATE reason 6), keeps control, and keys again only after a PTT off of its own. An FT-817 PTT off counts outside our frames and KISS's; the stock's anywhere, by its CRC.
- **Only whole frames keep a session open.** Its 5 s end unkeys what CAT keyed over that port, Bluetooth too. The claim a BYE leaves behind also ends after 5 s; that one leaves the CAT's over alone.
- **Joined and cut packets**: a frame of ours joined behind CAT bytes goes to the link (as FT-817 bytes it could key), CAT bytes behind a frame of ours go to the CAT, and a stock frame cut after its first byte is whole again.
- **The app** (7a26aa0fc) says "Another program is transmitting over this cable", keeps the port open, sends HELLO every 2 s and connects after the over. Disconnect stops the wait and, in a browser, leaves DTR alone.

## Tests
- On b5e2cf258: `test_usbq` 526 checks, 0 failed; 2,800 runs of 17 orders of the two programs' bytes, both CAT kinds, cut at every byte, with and without a pass between: none left keyed after the stop.
- On 125b68569, all passed: `test_usbq` and 28 more that use the changed files (usbrx_glue, pttend, catptt_glue, opctl, oproto, rtsrule, stopkeys and others). On e7172f27f, before the web part and two test cases: 15 more. On 7a26aa0fc: the web's session, link-serial, relink, native-transport, hub-page, pages and refusal-texts. The full suite is the merge check's.
- Broken copies: 26 of 26 caught (22 on 7a26aa0fc, 4 on b5e2cf258 after two cases were added for the two first missed).
- ccf204659 was pushed with 8 `test_pttend` checks failing; e7172f27f mended it (next item).
- ARM syntax, 703 files, 0 with errors: release and receive only on 125b68569, dev on e7172f27f (no firmware code changed since).

## For the coordinator to decide
- On Bluetooth, a CAT PTT off does not end the link's own key-up. `test_pttend` ("the other link's app") says a CAT release on Bluetooth leaves the app's over there, and the CAT's PTT off was never lost on Bluetooth, so that test stands and the code follows it. The brief's item 2 read widely would change both.

## Limits
- The app opens the port with RTS low, so a program that keys by RTS loses its over when the app opens, before any HELLO.
- The desktop app's hub lowers DTR as it closes (`app/src/hub.rs`), so Disconnect there while waiting can end the other program's over (not in CW). Whether its serial library shares a port at all is not known.
- Not mended: a program killed halfway through a frame of ours, with an FT-817 PTT off in the next 500 ms: those bytes are read as the frame's. A second PTT off acts.
- A HELLO that comes while a stock frame waits unread goes to the CAT, as on master: no answer, so the page says the radio didn't answer.

## When `stlink-free` merges
Its `cat_beside_link` in `test_usbq` asserts the old fault: the PTT off lost, CAT packets keeping the session, the 5 s end leaving the key-up on. Those checks will fail. Take the function and its two calls out; `beside` and `orders` here cover the same port with the new behaviour. `tools/swd/usbshare.py` can go on refusing a port in CAT use.

## Next
The radio row is T3b in `docs/test-plan-usb.md` (a key-up: the owner's sitting). The firmware build is queued as `fwrx cat-unkey-3`.
