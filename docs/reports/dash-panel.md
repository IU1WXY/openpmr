# dash-panel: the app dashboard, job 3, the front panel around the screen

Brief: `dash-panel` (22 Dec 2026). Design: `docs/app-dashboard.md` § 2 and § 8 job 3, `docs/design/app-dashboard/dashboard.html`.
Branch `dash-panel` from `origin/dash-cw-pictures` at 256694eb (#282). No radio, no firmware build.

## Merges (carried until #81 and #99 merge)
- 974dc7db: `origin/app-panel-model` (#81, f66e2923, 17 commits). Two conflicts:
  - `tools/layout-check.js`, the header comment: kept the dashboard's usage line (`timeout 480`, `--size`, the grouped
    failures) and added #81's sentence that the demo radio's settings are read first.
  - `web/index.html`, the script list: kept both `screen.js` (dashboard) and `settings-table.js` (#81).
- 0a9ac2f5: `origin/app-panel-pointer` (#99, b0af74f4, 10 commits). No conflicts.

## Done (16d797aa)
- `web/face.js` (new): `sides` (which side of the screen each `PANELS` block sits), `caption` (a key's state under its
  label), `Knob` (drag, wheel, keys). No page code, so the tests run it with stand-ins.
- `web/settings.js` `PANELS['6/0']`: each block has a `side`, and `captions` names BAND (band), MODE (mode), BW (filter)
  and PA (power). Nothing else in the table changed; any model gets its own row the same way.
- `web/settings-ui.js`: wider than 40rem the keys are drawn into `#face-l` and `#face-r` around the screen, else into the
  Front panel view as before (a 40rem crossing lets every key go, then redraws). Same `keyButton` and `PanelButtons`
  (#99) as the view, so each key sends what it sent. Keys with no link id are dashed with their reason on hover. The
  knob block is a ring with the knob's key (KNOB) as its cap. Status lines go to the view's line and to `#face-why`
  under the knob. A model with no table: no keys, and a line naming its model and board.
- PTT: app.js's `#ptt` handlers are now its `bindPtt(b)`, text unchanged, bound to `#ptt` and given to the panel as
  `window.pmrPtt.bind`. So the PTT key has #ptt's refusals (control, `session.pttOn()`), its stop-first and its release.
  A `MutationObserver` copies #ptt's disabled, `aria-pressed` and `on` to it. PTT never goes as a KEY.
- `web/screen.js`: `labels()` hands the status line's values to `window.pmrCaptions` (one line).
- `web/index.html`: `face.js` before `app.js`; `#face` (a `div`, `role="group"`) after the scope; its CSS block, after
  dash-menu's. On Radio and Operate › Front panel only, off a phone: in landscape over 64rem the columns are side, left
  keys, screen, right keys and knob, then the view (18 to 24rem); in portrait and in landscape under 64rem the two
  blocks sit side by side under the screen. Under 40rem nothing changes.

## Defaults I chose
- Key size: `clamp(2.75rem, min(6.5vh, 3.4vw), 4.5rem)` in wide landscape, `clamp(2.75rem, min(5vh, 6vw), 4rem)` in
  portrait. 2.75rem is 44 px, the touch target. Not measured in a browser (below).
- Knob: a drag that starts on the ring turns by angle, 15 degrees a step (24 a turn). One that starts on the cap and
  moves 4 px up or down turns by distance, 12 px a step (the dial's `DRAG_PX`), and takes the pointer from the cap.
  One mapping per drag, because around and up-and-down give opposite signs on the ring's sides. The wheel turns a step
  a notch; arrows one, PageUp and PageDown ten; Enter and Space press it. These keys never reach the page's own
  handlers (the arrows tune the dial, Space is PTT).
- Captions: the band as "20 m", the filter as "2.7k" or "500", the power as "5 W", the mode as the status line shows
  it; none before the radio has said.
- `#face` is a `div` with `role="group"`, not a `section`: `web/test/nav.test.js` puts every `section` in one view, and
  the keys need no landmark of their own.

## Tests (on 16d797aa)
- `web/test/face.test.js` (new): 10 of 10. Covers each linked key (22) sending what `Panel.press` sends, the dashed
  keys, captions, knob, PTT and no-table cases. PTT runs app.js's own `stopFirst`, `pressPtt`, `releasePtt` and
  `bindPtt`, taken from its text: refused without control, a stop while another send is on, no right click.
- Run together with `panel`, `panel-buttons`, `screen`, `txstop`, `pages`, `shell`, `nav`, `menu`, `settings` and
  `strip`: 96 of 96 (`node --test`).
- Before the fix: `face.test.js` was not run on the base (it needs `face.js`, new here).
- Not run: `tools/layout-check.js` and `tools/web-smoke.js`, heavy. A merge check was running (`pgrep` found 5) at
  04:36 UTC. Commands, in `~/Work/pmr171-wt/dash-panel`:
  `tools/capped.sh timeout 480 node tools/layout-check.js` and
  `timeout 150 node tools/web-smoke.js ~/.local/state/openpmr/jobs/dash-panel/smoke`.
  So the fit (no page scroll at the four sizes, targets of 44 px) is not checked. From the CSS values, not measured:
  at 1280x800 with the side list open the screen column is about 264 px wide, which may fail the fit.

## For the next review (not changed here)
- Space on any focused panel key also reaches the page's Space-is-PTT handler (`app.js` keydown), as it did in the
  Front panel view before. With the keys on the dashboard, more people will focus them.
- Wider than 40rem the Front panel view shows only its heading and line: its keys are around the screen.
- TUNE stays dashed until the firmware gives it a KEY id; it then needs the TX checks (design § 2).

## Docs now out of date
- `docs/app-dashboard.md` § 8: the Front panel row and job 3 are done on this branch.

## Device steps
None.

## Next
The coordinator runs the two commands above. The owner decides on #81 and #99. This pull request carries both until
they merge.
