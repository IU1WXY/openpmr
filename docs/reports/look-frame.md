# The app's new frame, tuning tape and looks (29 Dec 2026)

First of two jobs. Branch `look-frame`, from `bfdb8ee96`. No radio was used. The layout check still fails (see Checks), so this isn't ready to merge.

## Done
| What | Commit |
|---|---|
| Dark or Light and Colour (Blue, Orange, Grey, Grey and orange) as two choices, each colour in both, under Settings › This app; the page and every waterfall take their colours from `web/look.js` | `5088351be`. The page's script didn't load at this commit (a name declared twice); mended in `d254a540e` |
| The frame: strip on top, band, page, bar below; fonts in `web/fonts` (650 kB, OFL); the tape between spectrum and waterfall, with the arrow back and the pointer on the dial's line | `d254a540e` |
| Styles only go into a page with a head (16 JS8 tests failed before) | `07938d5e3` |
| The open menu covered the transmit key; now it opens above the bar, clear of it (seen by the layout check) | `436af2902`, `6dd6cbe2c` |
| The tape could stay blank until something moved; it now looks four times a second and draws when something changed | `33ebb21f5` |

## Where things are
- Colours: rows and choices in `look.js`. `data-look` on the root is `day` or `night`; `data-colour` is the person's. If a holding page sets `data-look`, it is followed and Dark or Light is off. Its own colour variables win over Blue only, not over a colour the person picked.
- Frame: the last part of the style block in `index.html`, from "look-frame". `#app`'s grid wins over the older grids above it, which are still there, unused off a phone.
- Tape: `web/tape.js`, set up in `app.js` after `hands`. Tests: `web/test/tape.test.js`.
- The knob: on Radio its ring is gone and its press is a plain key. A drag or the wheel on that key still turns the radio's knob. The Front panel view keeps the ring.

| Control | Was | Now |
|---|---|---|
| Mode, filter, power, dial, signal, step, split, NR, NB | the radio's screen, on Radio only | the band, on every page |
| VFO A button | status line | hidden; Step opens the same sheet |
| Pages, Menu | top bar | bar below, with Channels, Settings and a Dark or Light key added |
| Link line, supply, clock | top bar | strip on top, with local time added |
| Frequency, mode and signal on FT8, JS8, Text, CW, Pictures | each page's own line | hidden there; the band has them |
| - and + | beside the dial | the tape's ends on Radio; beside the dial elsewhere |

## For the transmit reader
No handler, lock or hold rule was changed. Moved or restyled:
- Hold to transmit (`#ptt`): from the top bar's right end to the band's right end, the same place on every page. On a phone it stays above the bar. Its place in the markup is the same. At rest it is no longer red; on the air it is red with white words.
- The panel's PTT key: same pad, now flat, at the left of the spectrum.
- FT8's Now keys, JS8's, CW's, Text's and Pictures' send keys, and Stop transmitting: same places in their pages.
- The tape calls the app's own `dragBy`, `tapAt` and `tune`, as the waterfall and the dial do. I didn't try it keyed or with a locked dial.

## Checks
- Web tests, all in three groups: 266, 336 and 419 passed, 0 failed, on `6dd6cbe2c`. On `33ebb21f5`, the last code commit, only six files ran: 58 passed. The full run on it is still to do: I stopped it at 90 seconds, in `iq.test.js`, with 221 results in and none failed, because the computer was busy with a merge check.
- `tools/layout-check.js`, 1280x800 on `6dd6cbe2c`: 45 failures. 44 are rules for the old layout: "scope not shown" 36, "screen not one box" 4, "a page keeps the strip" 2, "a page does not start under the bar" 2. The new layout has the band on every page and the spectrum on Radio only. The check needs new rules; I left it alone. The other one is JS8's text box, under 44 px.
- 390x844 on `07938d5e3`: 16 failures, all "ends into the strip": a phone's sheets now open downward from the band. Not run: 1366x768, 1920x1080, 820x1180.
- Contrast: tested in the table for all eight looks (4.5 to 1), not measured on the drawn page. Keyboard: the tape's keys by test only.
- Not checked: inside Dashboard, 1280x568, the app's window, a real tablet or phone.
- STYLE.md was not read for the new words on the page.

## Next (`look-build-3`)
1. FT8 and CW at 1280x800: the waterfall isn't in view without scrolling. FT8's runs from 715 to 830 px and the bar starts at 744; CW's from 739 to 830. JS8 wasn't measured. The control notes, the tabs and each page's own line take the room.
2. A phone: the strip on top is drawn empty while connected (no name, supply or clock). Cause not known. The bar has no pictures on its keys, as the drawing has.
3. The strip that grows with a tap; the Compact switch; FT8 and JS8 lists as drawn (distance, bearing, one contact at the side).
4. Dashboard: keys 52 px high and 8 px apart, `data-units`, orange as lines only. None of this is built. There the strip on top is hidden.
5. The layout check's new rules, then a run at all sizes in the four colours, dark and light.
6. The grids and colours nothing uses any more, out of `index.html`.
