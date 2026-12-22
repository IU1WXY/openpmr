# dash-screen: the app dashboard's virtual screen (job 2)

Branch `dash-screen` from `dash-frame` `0f03bf9d` (#273), brief `dash-screen` (22 Dec 2026), design `docs/app-dashboard.md` § 2 and § 8 job 2. No radio, no firmware build. Code commit `367d593e`.

## Done (`367d593e`: `web/screen.js` new, `web/index.html`, `web/app.js`, `web/noise-ui.js`, `web/test/screen.test.js` new, `web/test/strip.test.js`)
- Wider than 40rem the strip is the top of the radio's screen and the scope its lower part, one box. Landscape: the side list, the screen in the middle column, the view on the right (`"dash dash dash" "side strip col" "side scope col"`; the DSP view keeps 18-26rem). Portrait, and landscape under 64rem: the screen across the width, the scope 2 parts to the view's 3.
- Status line, each item a button: the mode (opens the Mode sheet), VFO A or B (STATE flag 2; opens the frequency and step sheet), the filter (Filter sheet), NR and NB (on or off from NOISE_STATE; open the DSP view, `#operate/receive`), PA (Power sheet); the battery at the right end. The sheets open as popups under the status line, through `strip.js`'s `show`, so Esc, a tap outside and a second tap close them as before.
- The dial by digit (`#dial`, a spinbutton): a click or tap picks a digit (underlined), the wheel or a vertical drag (12 px a step) over a digit tunes that digit, and with the dial focused the up and down arrows tune the picked digit, left and right pick another, and a typed digit or `.` opens the frequency field with it, where Enter sets it (today's parser). The picked digit follows the step when the step changes. G opens the field on the screen. Wheel bursts tune from the last frequency asked for, for 1.5 s or until the radio answers it. Without control nothing tunes and the dial is `aria-disabled`.
- Under the dial: the VFO, the step (a button: the step sheet) and split on or off (STATE flag 1); a split's TX frequency stays under the dial.
- The S-meter: S units (6 dB each; S9 at -73 dBm up to 30 MHz, -93 dBm above, IARU Region 1's R.1), a bar with S9 at 60 % and marks 1-9, +20, +40, +60, and dBm beside it. While keyed (`#strip.tx`, as before) Forward and SWR take its place.
- The scope's spectrum and waterfall fill the screen's lower part (2 to 3); `fit()` already sizes the canvases to their boxes each frame.
- Under 40rem nothing changed: every new part is `.scr`, hidden there, and the phone's strip, sheets and meters are as they were.

## Defaults I chose
- AGC, RIT and the tuner are not on the status line: STATE, METERS and NOISE_STATE carry none of them (`docs/protocol.md`), and the idle VFO's frequency is not carried either, so "VFO B" shows which VFO is in use, not B's frequency. Each needs a protocol field first.
- The status line opens today's sheets; `dash-menu` (job 4) replaces them with the popups of § 3.
- The scope stays its own element (the phone shows it on its own); the grid puts it in the screen's box.

## Tests changed
- `web/test/strip.test.js` line 111 asserted dash-frame's landscape areas (`"strip strip strip" "side col scope"`); it now asserts the screen's (`"side strip col" "side scope col"`), the same strength. The design moves the scope into the screen.

## Tests (on `367d593e`, under nice, a merge check running elsewhere)
- `web/test` (48 files): 350 tests before the strip.test.js change, 349 pass, the one failure the line above; after it, `strip.test.js` and `screen.test.js` 25 of 25.

- `tools/layout-check.js --size 1366x768,1920x1080,1280x800,820x1180`: not finished. A first run under my `timeout 480` was cut off at 8 minutes (load from a merge check; 1366 and part of 1920 shot, no results printed: the tool prints at its end). The second, under `timeout 1800`, was still running at 02:14 UTC (178 shots): pid 1413736, log and shots in the session scratchpad `dash-screen/lc2.log`, `shots2/`. Its result is not known.
- `tools/web-smoke.js`: not run (one run at a time in this worktree, and the call budget ran out).
- Looked at one shot (1366x768, light, Receive, demo): the status line "FT8 USB, VFO A, 3 kHz, NR off, NB off, PA 5.0 W" with 12.10 V at its end; 14.074.000 with the 1 kHz digit underlined; the S-meter at S1, -121 dBm; VFO A, step 1 kHz, split off; the spectrum and waterfall filling the box under it; the DSP view on the right. No page scroll seen in that shot.

## For job 3 (`dash-panel`)
- The screen is `#strip` (top) and `.scope-col` (bottom) in the grid's `strip` and `scope` areas, middle column in landscape: the keys go in columns beside both. The key line at the screen's foot (§ 2) is not built.
- The knob can tune through `window.pmrTune.set({ rx_hz })`, or through the dial: `PmrScreen.wired.sel()` is the picked digit.

- Update, 02:15 UTC: that run ended (on `367d593e`): "layout: FAIL, 178 new failures in 200 cases of 20 views". The tool prints 12 of them: all "strip 141 px tall, over 90" at 1366x768 light. That cap (`tools/layout-check.js:207`: 90 px above 1024 wide, 130 under) is dash-frame's for a one-row strip; the screen is taller by design (status line, dial, VFO line). The other 166 failures were not printed, so what they are is not known: they may be the same cap at the other sizes, or real (page scroll, 44 px targets). I did not change the check.

## Next
- Decide the strip-height cap for the screen (coordinator: raise it for the screen, or count the screen's height another way), have the tool print every failure, then run `nice node tools/layout-check.js --size 1366x768,1920x1080,1280x800,820x1180` with no merge check running (it took over 20 minutes beside one), then `node tools/web-smoke.js` once.
