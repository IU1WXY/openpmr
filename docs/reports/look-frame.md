# The app's new frame, tuning tape, looks and mode pages (29 Dec 2026)

Two of three jobs done. Branch `look-frame`, from `bfdb8ee96`, draft #516. No radio was used. `tools/layout-check.js` was not run after the second job and still has the old layout's rules, so this isn't ready to merge.

## Done
| What | Commit |
|---|---|
| First job: Dark or Light and four colours; strip on top, band, bar below; the tuning tape in place of the knob's ring | `5088351be` to `33ebb21f5` |
| FT8 and JS8 as drawn; the waterfall in view on FT8, JS8, CW, Text and Pictures; the strip that grows; Compact; "Crypt" and "Hop" only while on | `c5756a351` |
| Pictures on the bars' keys; the phone's strip fits its width; the spectrum's words on a plate. Also puts back the Receive and WSPR rows' styles, which `c5756a351` had taken out by mistake | `d2386d476` |
| The control note opens from the strip on top, and shuts when control goes | `b02ded58c` |
| FT8's keys under the list stay in one row at 1024 wide | `65c2e3d7e` |
| Inside another program (Dashboard) the control note stays on the page: the strip on top is hidden there, so nothing could open it | `e068e5fdd` |

Measured at 1280x800 in a browser: the waterfall is at 677 to 744 px and the bar starts at 744, on FT8, JS8 and CW. It stays there when the note on control shows; the list gives way.

## Where each control went
| Control | Was | Now |
|---|---|---|
| "You have control", Give control back, the demo's Take control back | a row on every page | "You have control" in the strip on top; a tap opens the row. Without control the row shows by itself |
| Crypt and Hop line | always | only the one that is on |
| Page tabs | FT8, JS8, CW, Text, Pictures | gone there, off a phone: the bar has those pages. WSPR is in Menu; Spots, Satellites and Front panel are on Radio's tabs |
| FT8 band, decode, clock, clear | a row on top | one row under the list, with Compact |
| Slot timer (FT8, JS8) | the page's row | the band, beside Power; a line of its own on a phone |
| - and +, NR, NB, VFO, step | the band | not on FT8 and JS8; on every other page. Split still shows there while it is on |
| My call and grid, DX call and grid, TX offset | the Send box | "Calls, grids and TX offset", which opens. A long press or right-click on the waterfall still sets the TX offset |
| FT8's RX frequency list | a box of its own | the second key beside the list ("1204 Hz and calls to ..."); a tap on the waterfall shows it |
| JS8 speed, offset, Set, band | a row on top | a row under the stations |
| JS8 status words | a column | beside the call sign, when a status was sent |

## How it works
- `web/lists.js`: distance and bearing between grids, the list that keeps your line in place, Compact and the strip's height (kept in the browser as `pmr.compact` and `pmr.strip.tall`).
- FT8's distance is to the caller: from the grid in the message, or the one that station gave earlier. Our grid is the FT8 station's. "Furthest" counts the last minute.
- Compact rows are 27 px, text 16 px. By touch in a browser, 42 taps on 14 rows, near each row's top, middle and bottom, all picked that row. While a finger is on the list it isn't redrawn.
- The strip: 67 px of waterfall, 203 when tall (less on a low window), 5 and 10 px a second. **The two taps are told apart by place**: Taller is a key beside the picture, and neither lies over the other. In a browser, a tap on the picture changed only RX, a tap on the key only the height.
- The phone's strip was empty because an older rule hid everything in it but the transmit key. The UTC clock is left out there: no room.
- The signal scale drops "+40" when it is narrow. The spectrum writes every other 10 dB when it is short. Radio's waterfall was 172 px high, now 226.

## For the transmit reader
No send handler, lock or hold rule was changed. What moved:
- Now 1 to 6: at the right end of each message's key. The rest of the key picks Next, as the round button did, and sends nothing. The six texts can't be typed in until Edit is pressed; Now and Enable TX send what they show.
- Enable TX and Log QSO: same handlers, under the ticks. JS8's Send is beside the message; CQ and Heartbeat come first in the row of keys and still send at once. The line that says so is under them.
- A tap on a line fills in the call, the messages and the offsets, as before.
- Give control back is one tap further away. The transmit key, Stop and Esc are untouched.

## Tests
- New: `lists.test.js` (grids, the list under a finger, Compact, the strip, the two taps apart, pictures on the keys, the phone's strip), `held-note.test.js`, one in `crypthop.test.js`.
- Changed because the drawing changed what they described: `ft8-dash.test.js` (newest on top, a line between periods in place of a period's title, "sent" for "TX") and `js8-dash.test.js` (columns, a status only when one was sent).
- All web tests in three groups on `e068e5fdd`, the last code commit: 267, 290 and 478 passed, 0 failed.
- Pictures: `look-mock/v6/` (`ft8-*`, `js8-*`, `cw-dark`, `radio-dark`, `phone-*`, `small-ft8`), made-up stations. The demo's sound has almost no signals in it, so the FT8 waterfall looks empty in them.

## Not checked
- The layout check at any size; Dashboard; the app's own window; a real tablet or phone; a radio that decodes; the pages while transmitting.
- Contrast on the drawn page. At 1024x600 FT8's send side has to be scrolled to reach Enable TX.
- On a phone FT8's waterfall is still far down the page (1080 px).
- Docs out of date: `docs/app-dashboard.md` § 4 describes the old FT8, JS8 and CW pages.

## Next (`look-build-4`)
1. Dashboard: keys 52 px high and 8 px apart, `data-units`, orange as lines only. There the control note still takes a row.
2. The layout check's new rules, then a run at all sizes in the four colours, dark and light.
3. The grids and colours nothing uses any more, out of `index.html`.
4. Then `ft8-marks`: the message cell and JS8's station cell have room for a mark beside the call sign.
