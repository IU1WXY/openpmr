# dash-panel: the app dashboard, job 3, the front panel around the screen

Brief `dash-panel` (22 Dec 2026); design `docs/app-dashboard.md` § 2, § 8 job 3. Branch `dash-panel` from
`origin/dash-cw-pictures` at 256694eb (#282). No radio, no firmware build.

## Merges (carried until #81 and #99 merge)
- 974dc7db: `origin/app-panel-model` (#81, f66e2923, 17 commits), two conflicts. `tools/layout-check.js` header:
  kept the dashboard's usage line (`timeout 480`, `--size`) and added #81's sentence on the demo settings.
  `web/index.html` script list: kept both `screen.js` and `settings-table.js`.
- 0a9ac2f5: `origin/app-panel-pointer` (#99, b0af74f4, 10 commits), no conflicts.

## Done (16d797aa)
- `web/face.js` (new, no page code): `sides` (each `PANELS` block's side of the screen), `caption`, `Knob`.
- `web/settings.js` `PANELS['6/0']`: a `side` per block; `captions` for BAND (band), MODE, BW (filter), PA (power).
- `web/settings-ui.js`: wider than 40rem the keys go in `#face-l` and `#face-r` around the screen, else in the Front
  panel view as before (crossing 40rem lets every key go, then redraws). Same `keyButton` and #99's `PanelButtons`,
  so each key sends what it sent. Keys with no link id are dashed, reason on hover. The knob is a ring with KNOB as
  its cap; status lines also go to `#face-why` under it. No table: no keys, a line naming model and board.
- PTT: app.js's #ptt handlers are now its `bindPtt(b)`, text unchanged, given to the panel as `window.pmrPtt.bind`:
  the PTT key has #ptt's refusals, stop-first and release. A `MutationObserver` copies #ptt's disabled, pressed and
  on state to it. PTT never goes as a KEY.
- `web/screen.js`: `labels()` hands the status line's values to `window.pmrCaptions` (one line).
- `web/index.html`: `face.js` before `app.js`; `#face` after the scope; its CSS after dash-menu's. On Radio and
  Operate › Front panel, off a phone: in landscape over 64rem the columns are side, left keys, screen, right keys and
  knob, the view (18 to 24rem); in portrait and landscape under 64rem the blocks sit side by side under the screen.

## Defaults I chose
- Keys `clamp(2.75rem, min(6.5vh, 3.4vw), 4.5rem)` in wide landscape, `clamp(2.75rem, min(5vh, 6vw), 4rem)` else;
  2.75rem is 44 px.
- Knob: a drag from the ring turns by angle, 15 degrees a step; from the cap, after 4 px up or down, by distance,
  12 px a step (the dial's), taking the pointer from the cap. One mapping per drag: the two disagree on the ring's
  sides. Wheel a step a notch; arrows one, PageUp and PageDown ten; Enter and Space press. These keys stop at the knob
  (the page's arrows tune the dial, its Space is PTT).
- Captions "20 m", "2.7k" or "500", "5 W", the mode as shown; none before the radio has said.
- `#face` is a `div` with `role="group"`, not a `section`: `nav.test.js` puts every section in a view.

## Tests (on 16d797aa)
- `web/test/face.test.js` (new) 10 of 10: each of the 22 linked keys sends what `Panel.press` sends; dashed keys;
  captions; the knob by drag, wheel and keys; no table. PTT runs app.js's own `stopFirst`, `pressPtt`, `releasePtt`
  and `bindPtt` from its text: refused without control, a stop while another send is on, no right click.
- With `panel`, `panel-buttons`, `screen`, `txstop`, `pages`, `shell`, `nav`, `menu`, `settings`, `strip`: 96 of 96.
- Before the fix: not run on the base (it needs `face.js`, new here).
- Not run, heavy, a merge check running at 04:36 UTC. In `~/Work/pmr171-wt/dash-panel`:
  `tools/capped.sh timeout 480 node tools/layout-check.js` and `timeout 150 node tools/web-smoke.js OUTDIR`.
  The fit at the four sizes is not checked. From the CSS values, not measured: at 1280x800 with the side list open
  the screen column is about 264 px wide, which may fail it.

## For the next review (not changed here)
- Space on a focused panel key also reaches the page's Space-is-PTT handler (`app.js` keydown), as in the Front
  panel view before; on the dashboard more people will focus the keys.
- Wider than 40rem the Front panel view shows only its heading and line.
- TUNE stays dashed until it has a KEY id; it then needs the TX checks (design § 2).

## Docs now out of date
`docs/app-dashboard.md` § 8: the Front panel row and job 3 are done here. Device steps: none.

## Next
The coordinator runs the two commands above; the owner decides on #81 and #99, which this branch carries.
