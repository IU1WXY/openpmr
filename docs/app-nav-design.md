# The app's navigation and layout

Design for `docs/app-review.md` job 4, job `app-nav`, 14 Dec 2026, on `6266f271`. No code changed. Facts about today's app come from the code (file:line) and from shots of the demo with control held, taken in headless Chromium at 1366x768 (laptop) and 390x844 (phone), kept outside the repository. Mock-ups: `docs/design/app-nav/` (§5).

## 1. Today's app, measured

- One page of about 20 sections in one column at most 60rem wide (`web/index.html:33`, `:201-850`). Laptop: the page is 10437 px tall; Settings starts at y=9229 and Update the radio at y=9906. Phone: 12352 px, Settings at y=10696.
- The strip is 158 px tall on the laptop and 241 px on the phone. The phone page scrolls sideways by 6 px (scroll width 396 at 390); my check did not find the element.
- Large text does not work. The body is fixed at 16px (`index.html:32`), so with the browser's default text at 24 px (set through Chromium's `Page.setFontSizes`) the body stays 16 px while rem sizes grow. The phone then scrolls sideways to 556 px, and Hold to transmit sits at y=1107-1163 on an 844 px screen, out of view. `tools/page-load.js` only checks the default size.
- The footer about when transmit stops (`index.html:434`) sits mid-page, before FT8 (`:437`) and twelve more sections.
- Your own call or grid is asked in six places: NBEMS (`:318`), CW settings (`:335-336`), FT8 (`:452-453`), Decoders (`:584`), Spot me (`:652`) and the Log (`:714-715`). Whether they share one stored value was not checked.
- Ten sections show only when the radio reports the capability (`ft8-ui.js:91`, `js8-ui.js:88`, `sstv-ui.js:106`, `wefax-ui.js:88`, `gps-ui.js:32`, `keys-ui.js:173`, `decoders-ui.js:142`, `sat-ui.js:110`, `olivia-ui.js:68`, `noise-ui.js:32`). The demo reports all of them (`demo.js:100-101`).

## 2. Today's sections and where they go

"Use" is a judgement from the task; there is no usage data.

| Today (`web/index.html`) | What it does | Use | Goes to |
|---|---|---|---|
| Header, 202 | Connect radio, Try the demo, Disconnect, Theme | once a session | Side list top; phone top line; Radio › Connection |
| Notices, 210-241 | No Web Serial, not secure, tune link, control, the demo radio's screen | first visit; control each session | One line atop the view; control in the side list |
| Strip and Step, 244-272 | Dial, −/+, mode, sideband, filter, power, meters, Hold to transmit | all the time | The strip |
| TX state, 273 | Readings for 1 s after unkeying (`app.js:325-327`) | each over | The strip's meters |
| Scope, 275-282 | Spectrum, waterfall, click to tune, spot marks | all the time | The scope |
| CW, 284 | Send queue and presets; keyer settings (332) | CW sessions | Operate › CW; call and grid to Settings › Station |
| RTTY and PSK, 297; NBEMS, 314 | Typed text from the decoders; forms | sessions; nets | Digital › Keyboard modes |
| Koch, 347 | CW practice | learners, daily | Operate › CW, a Practice part |
| Channels, 360 | Read, write, CSV, CHIRP, repeaters near a place, backup | programming; FM users more | Channels and memories › Channels |
| Keys list, 420; footer, 434 | Keyboard keys; when transmit stops | rarely | `?` list; Settings › This app |
| FT8, 437; JS8, 513 | Decode and send | whole sessions | Digital › FT8 and FT4; Digital › JS8 |
| SSTV, 471; WeFax, 490 | Pictures | now and then | Digital › Pictures |
| GPS, 550 | Position and time | a check now and then | Radio › GPS |
| Keys, 560 | Encryption key slots | set-up | Radio › Encryption keys |
| Decoders, 574 | NavTex, DSC, Hell, APRS | now and then; APRS users often | Digital › Decoders |
| Satellites, 590 | TLE sets, Doppler tracking | per pass | Operate › Satellites |
| Olivia, 618 | Olivia and Contestia | now and then | Digital › Keyboard modes |
| Spots, 638 | POTA and WWFF spots, Spot me | hunters, activators | Operate › Spots |
| DSP, 665 | NR, notch, NB | while listening | Operate › Receive |
| Log, 682; Contest, 722 | QSOs, ADIF, POTA export, contest, Cabrillo | each QSO; contests | Log › Log; Log › Contest |
| Settings, 758 | The radio's settings, backup; GitHub access (776) | now and then | Settings › Radio settings; GitHub access to Radio › Update |
| Front panel, 786 | The radio's keys from the app | AF and RF today (app-review §1) | Operate › Front panel |
| Update, 792 | Firmware update | rarely | Radio › Update |

## 3. The design

Six groups, each with a key: Operate (1): Receive, CW, Spots, Satellites, Front panel. Digital (2): FT8 and FT4, JS8, Keyboard modes, Decoders, Pictures. Channels and memories (3): Channels. Log (4): Log, Contest. Settings (5): Radio settings (the radio's 13 groups, `firmware/settings/settings.c:623-637`), Station, This app. Radio (6): Connection, Update, GPS, Encryption keys. Each view has an address (`#digital/ft8`), so back, reload and bookmarks work. The app opens on Operate › Receive; before connecting, on Radio › Connection.

Laptop (64rem and wider). The strip runs across the top in one row: dial, −/+ and Step, Mode, Sideband, Filter, Power, the meters, and Hold to transmit at the right end (73 px tall in the mock-up, against 158 today). Below it, three columns. The side list (13rem) holds the name, the link and control line, the UTC clock, Find, and the six groups with the current one open. The view sits in the middle. The scope sits beside it on the right (36%, at least 18rem); on Operate › Receive, whose view is short, the scope takes the wider share. Between 40 and 64rem (narrow laptops, and a 1366 px laptop at 150% text) the scope moves above the view, 12rem tall.

Phone (under 40rem). From the top: a line with the link, control and UTC; the scope, only on Operate and Digital, at most 10rem or 20% of the height; the view, with tabs for its group's views; the strip; a bottom bar of five: Operate, Digital, Channels, Log, Radio (Settings and radio upkeep share Radio). The strip has three rows: dial, −/+ and two meters; Mode, Filter and Power buttons; Hold to transmit across the width (157 px in the mock-up, against 241 today). Mode and Sideband share one Mode sheet. Sheets (Mode, Filter, Power, the frequency with its step, a setting's edit, a channel's edit) open in the view's area, above the strip, and never cover it.

While keyed. The strip gets a red edge and Hold to transmit becomes the stop button, filled red and named for what is sending ("Sending FT8. Stop", with Esc). The meters show Forward and SWR in place of Signal. Power stays in the strip on the laptop and one tap away on the phone, with the strip still below its sheet. Changing views never moves the strip. One stop for every kind of sending (PTT, FT8, JS8, the CW queue, SSTV) is new behaviour and gets its own job (§6, job 5).

Keyboard. Today's keys stay (`app.js:455-478`: Space held, arrows, M, F, G, C, Esc). New: 1-6 for the groups, `[` and `]` for the views in a group, `/` for Find (views and settings rows by name), `?` for the key list, L for a new QSO filled from the dial. The same guard keeps keys out of text fields (`app.js:456-458`). Esc stops transmitting first, and only then closes a sheet or Find.

Dark, light, large text. The colour tokens and the amber accent stay as they are (`index.html:9-30`); Theme moves to the side list's foot and Settings › This app. Sizes go to rem with the body at 1rem, and the breakpoints are in rem, so large text moves a laptop to the middle layout instead of breaking it. The bottom bar's labels stop growing at 4% of the width, so "Channels" fits at 150% text; that is the one place large text is capped.

## 4. Against professional programs

| Operators expect | Here |
|---|---|
| Panadapter and waterfall always in view, click to tune | The scope column; click to tune is there today (`index.html:277`) |
| A band map: spots on the waterfall and in a list | Spot marks today (`index.html:278`); Operate › Spots |
| VFO A/B, split, RIT and XIT on the main strip | Room in the strip between dial and Mode; needs review job 7 (firmware and protocol) |
| S units, SWR and power while keyed | S units in review job 11; Forward and SWR in the keyed strip here |
| Everything from the keyboard, with a key list | §3 Keyboard |
| Log entry one key away, filled from the radio | L |
| Find a setting by name | `/` Find over views and the settings table |
| Contest messages on function keys; memory recall from the strip; a second window | Later jobs, not in this plan |

## 5. Mock-ups

`docs/design/app-nav/operate.html` (Operate › Receive), `ft8.html` (Digital › FT8 and FT4 while sending, with the phone's Power sheet open) and `settings.html` (Settings › Radio settings). One page per view, responsive, so each shows both layouts; `mock.css` copies the app's tokens. Each was shot at 1366x768 and 390x844, light and dark, 16 and 24 px default text: 24 shots, none scrolls sideways, no panel inside scrolls sideways (the phone's view tabs excepted, as meant), and the transmit button is in view in all 24. Strip height: laptop 73-75 px, 198-200 px at 24 px; phone 157-159 px, 301-303 px at 24 px. At 24 px on the phone the view keeps little room; folding the two meters into the dial line is the follow-up. Values from the demo radio, except those the pages' notes call made up.

## 6. Build plan

Each job is one Opus high job of 40-60 calls, no radio unless named.

1. `nav-shell`: views and addresses, the side list and the bottom bar; every section moved into its view with its ids unchanged; `tools/layout-check.js` (from `page-load.js`: each view at both sizes, light and dark, 16 and 24 px; page and panel overflow; Hold to transmit in view). Tests: `web/test/nav.test.js` (address to view, capability hiding kept, every section id in exactly one view); `page-load.js` passes; layout-check's list of today's failures written down.
2. `nav-strip`: the one-row laptop strip, the three-row phone strip, the Mode, Filter, Power and frequency sheets, TX state in the meters, the notices in one line. Tests: `strip.test.js` additions; layout-check: strip at most 90 px (laptop) and 170 px (phone) at 16 px, sheets end above the strip.
3. `nav-scope`: the scope column and its two other places; canvases sized to their box on view and layout changes; click to tune and spot marks kept. Tests: layout-check canvas size against its box after each switch.
4. `nav-keys`: 1-6, `[`, `]`, `/`, `?`, L, and Esc's order, from one key table that also draws the `?` list. Tests: node tests for each key, the text-field guard, Esc releasing PTT before anything else.
5. `nav-stop`: one stop in the strip for every kind of sending. Tests: each source's stop is called; today's refusals unchanged. A radio check later, with the owner there.
6. `nav-station`: Settings › Station; first find how the six call and grid fields store today, then one store feeding them. Tests per field.
7. `nav-text`: rem sizes and rem breakpoints across `web/index.html`. Tests: layout-check at 24 px passes in every view.

Review job 5 (phone fit: channels list and its edit sheet, the panel grid) comes after job 2, since it uses the sheets.

## 7. What stays the same

Every element id the modules look up, so the `*-ui.js` files barely change; the PTT code, its refusals and its release rules (`index.html:435`); today's keys; capability hiding; the demo; the colour tokens; the desktop app loading `web/` as it is (`app/tauri.conf.json:7`, per `docs/app-review.md`); both `page-load.js` cases.
