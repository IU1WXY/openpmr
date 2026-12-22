# Report: app-mode-demo (22 Dec 2026)

The owner, trying the web app's demo on GitHub Pages with no radio: "when selecting the mode nothing changes".

## What Pages served
Pages' last build (`gh api .../pages/builds`, 21 Dec 2026 18:20 UTC) is gh-pages commit b4cbe203, "Web app from master
81c55f29". Its web differs from master 1c40d33c, but the reproduction below gave the same results on both trees.

## Reproduction (headless Chromium, the way `tools/web-smoke.js` drives the page; desktop width)
1. Before connecting: the Mode list is disabled and shows "LSB" (its first entry). Nothing near it says why.
2. After Try the demo: the demo connects listen-only, as the radio does. The list shows FT8 and stays disabled. The only
   text that says why is the access notice ("Listen only ... not tune or transmit until the radio allows it").
   A person can't open a disabled list, so picking a mode does nothing.
3. A pick that gets through while listen-only (a script, or control lost while the list is open) is refused, but the
   list kept showing the refused mode (FM) while the radio stayed on FT8. After Ask for control, the strip's button read "FM USB".
4. With control (Ask for control, then Accept on the demo radio's screen) every row works: the demo's Mode row and
   STATE follow, the list and the sideband list show it (LSB, USB, CW, AM, FM, APRS on FM, digital rows on DIG-U).
   The frequency doesn't change on any pick. All digital rows (RTTY to WeFax, not APRS) sit on DIG-U in the demo, so
   moving between them changes only the list's own text. No decoder page follows the Mode row (`MODE_ROW` is used only
   by app.js, strip.js and demo.js).

Which of these the owner hit is not known: the reproduction fits steps 1 and 2, before control is held. Asking the
owner whether they pressed Ask for control and Accept would settle it.

## Fixes (commit 6fac5b95)
- A line beside the Mode list, `#mode-why`, also used as the list's hover text: "Connect the radio, or Try the demo, to
  pick a mode." before connecting, "Listen only: Ask for control to pick a mode.", "Waiting for the radio to accept:
  then pick a mode.", empty once control is held (`PmrStrip.modeWhy`, web/strip.js; shown by `showModeWhy`, web/app.js).
- A refused pick shows the radio's mode again (`ui.mode.onchange` calls `showMode()` before returning).

## Tests (failing before the fix: strip.test.js 1 of 17; web-smoke 4 new checks)
- web/test/strip.test.js: `modeWhy` for each access state, and the page's first text.
- tools/web-smoke.js: the line before connecting, listen-only and with control; a refused pick goes back; picking FM
  moves the demo radio to FM and the strip shows it, then FT8 USB again (these two passed before too).
- On 6fac5b95: `node --test web/test/` 341 pass, 0 fail; `tools/web-smoke.js` all pass but the Settings check below (1 failed, as on master).

## Found, not changed
- tools/web-smoke.js "the radio's menu reads into the Settings view" fails on master 1c40d33c too: it expects 48 rows,
  the demo now lists 68. The test or the demo menu needs a decision (coordinator).
- On a phone the Mode button is disabled with the list, so its sheet (and the new line) can't be opened before
  control; the access notice and the Connect and Try the demo buttons are the only cues there.
- Digital rows all map to DIG-U in the demo (`DEMO_ROW_STATE`, a stand-in), so moving between them shows no change
  but the list's own text.

## Next
Draft pull request open; the coordinator runs the merge check.
