# dash-cw-pictures: the CW and Pictures dashboards (app dashboard, build job 9)

Brief `dash-cw-pictures` (22 Dec 2026). Branch `dash-cw-pictures` from `dash-frame` (`09f43594`). No radio, no firmware build.
Design: `docs/app-dashboard.md` § 4. Structure as job 8 (`dash-text`): a script per dashboard hooked into `pmrViews`,
today's sections kept with their ids, CSS in a block of its own (the `dash-cw-pictures` comment in `web/index.html`).

## Done
- `b8977bb1` (`web/index.html`, `web/app.js`, `web/nav.js`, `web/sstv-ui.js`, new `web/dash-line.js`, `web/cw-ui.js`,
  `web/pictures-ui.js`):
  - CW (`#operate/cw`, address unchanged): radio line (frequency, mode, signal or Power and SWR while keyed, band),
    tabs CW and Koch practice, a state line, the panes, an audio waterfall 0-3000 Hz. The CW tab: decoded text with
    the send line and queue on the left; Presets and Keyer on the right (the old "CW settings" fold is now the Keyer
    box, same inputs and ids). Koch practice is the second tab, today's trainer unchanged.
  - Presets now fill the send line and never send (the brief); before, a press queued the slot for the keyer.
    `{NR}` fills in the serial; Next serial moves on only when a line a preset filled is sent (`pmrCwSent`, called
    from app.js's Send). The preset buttons, the slot read and the decoded text moved from `app.js` to `cw-ui.js`.
  - The Keyer line sets the radio's keyer speed (TEXT_STATE wpm, asked at connect) beside the page's pacing speed,
    and says which Speed to set when they differ. The state line says what the radio doesn't send (SNR, decoder speed).
  - Pictures (`#digital/pictures`, unchanged): radio line, tabs SSTV and Weather fax, the waterfall; each pane in three
    boxes: coming in, gallery, send. The SSTV gallery now draws each kept picture (`sstv-ui.js` `listSaved`).
    Weather fax has no gallery and no send in the app: those boxes say so ("This app keeps no charts yet...",
    "This app can’t send weather fax yet."). With no radio connected, one line says so in place of the panes.
  - `dash-line.js`: the radio line and waterfall shared by the two (the same code as `text-ui.js` on job 8's branch).
- `198463c4`: tests `web/test/cw-dash.test.js` (7) and `web/test/pictures-dash.test.js` (3), against the demo radio:
  tabs and their memory; CW text at the foot and the radio's queue in the state line; presets fill after what's
  there, cut at 200, the demo's keyer gets nothing; Next serial; the keyer's speed and the mismatch; the Koch tab's
  speed, spacing and sidetone; SSTV send from the demo (fitted, armed, 240 rows), the picture coming in, the gallery
  entry with its picture; the page holds every id once, in order.
- Found by the tests: a preset with `{CALL}` twice said "Set your callsign and callsign" (cw.js `expand` lists each
  use); the page now names each once. `web/test/shell.test.js` caught "web app" in the first fax wording: fixed.

## Tests on `198463c4`
- `node --test` on the 18 files in `web/test` that read the page, nav, CW, SSTV, fax or app.js: 167 of 167 pass.
- Not run (heavy, handed back): layout-check at the four sizes and web-smoke. Commands, from the worktree:
  `timeout 480 node tools/layout-check.js --size 1366x768,1920x1080,1280x800,820x1180` and
  `node tools/web-smoke.js <outdir>`. Whether layout-check's default page list includes `operate/cw` and
  `digital/pictures`: not checked. So "no page scroll at the four sizes" is not yet shown.

## Values from memory (brief item 3)
None added. The values on these pages were already in the code: Koch order (`cw.js` `KOCH`, matching the record in
`docs/reports/cw-text.md:24`; no public source checked in this job), speeds 5-60 wpm, sidetone 300-1200 Hz, SSTV modes
and sizes (`sstv.js` `MODES`), fax 60/90/120/240 lpm and IOC 576/288 (`wefax.js`). None of them checked against a
public source here: not checked.

## Defaults chosen
- Tabs open on CW and on SSTV; the choice is kept in the browser (`pmr.cw.tab`, `pmr.pictures.mode`).
- CW: text pane 3 parts to the side's 2 (side at least 17rem). Pictures: boxes 4:3:3 in landscape; in portrait the
  picture coming in across the top, gallery and send under it.
- The waterfall has no marks: the radio's CW pitch is its own setting and the app doesn't read it here.

## Not done, or out of date
- `web/README.md` and `docs/manual/08-the-app.md` still describe CW presets as sending at a press and the old page.
- `tools/web-smoke.js` was not checked for selectors this change moved (jobs 6 and 7 changed it for theirs).
- A rule slip: one empty heredoc was run on the command line (no file changed).

## Next
Coordinator: run the two heavy checks above on `198463c4` or later; then the README and manual lines.
