# dash-all: do the dashboard pull requests combine on dash-frame?

Branch `dash-all` from `dash-frame` (#273, 09f43594). 22 Dec 2026, 04:04 UTC. No radio, no firmware build.
State: five of seven merged (dash-screen, dash-menu, nav-stop, dash-ft8, dash-js8), web tests pass on each; dash-text
and dash-cw-pictures not merged: the call budget ran out (Next). layout-check and web-smoke not run (the brief).

## Merges (merge commits, in the brief's order)
1. `15ba5cd4` dash-screen (#274): no conflicts. It sits on 0f03bf9d, two dash-frame commits back.
2. `36c0eca3` dash-menu (#275): `tools/layout-check.js`, both add a check after `KEYED`: kept both (`SCREEN`, then
   `MENU(step)`), each closed by its own `})()`;. Call sites and `web/index.html` auto-merged.
3. `519c13ca` nav-stop (#276): no conflicts.
4. `1fdb9ab1` dash-ft8 (#278): `web/ft8-ui.js` (3 hunks), `web/index.html` (2). The panel is dash-ft8's, the stop
   nav-stop's, as `docs/app-dashboard.md` § 1 and § 8 say (`#ft8-stop` goes) and dash-ft8's report expects (item 30):
   - `#ft8-stop` dropped from the HTML, its grid area (`"tx stop"` now `"tx tx"`) and `ready()`. Its handler moved,
     unchanged but for the wrapper, into `pmrTxStop.source('ft8', ...)` with nav-stop's `if (!session) return;`.
     dash-ft8's `showTx` reports to the hub (`'FT4'` or `'FT8'`) in place of the `on` class; `closed()` is dash-ft8's
     plus `report('ft8', false)`. "Stop sending ends it." now reads "the transmit button (Esc) stops it." (its step 2).
   - CSS block before `</style>`: both sides kept (dash-menu's, then dash-ft8's).
   - `web/test/ft8-dash.test.js` (fix for the combination, dash-ft8's): its stand-in page loads `txstop.js` before
     `ft8-ui.js`; its 4 clicks on `#ft8-stop` are now `window.pmrTxStop.stop()`. Assertions unchanged.
5. `a8ad3f31` dash-js8 (#279): `web/js8-ui.js` (3), `web/index.html` (2), `docs/manual/08-the-app.md` (1).
   - As FT8: `#js8-stop` gone (HTML, both CSS rules, grid area, `.disabled` line), its handler in
     `pmrTxStop.source('js8', ...)`, dash-js8's `showTx` reports to the hub; nav-stop's old `showTx` and `enable()`
     dropped for dash-js8's (`closed()`'s `report('js8', false)` auto-merged). CSS: both kept. Manual: dash-ft8's FT8
     line and dash-js8's JS8 line.
   - `web/test/js8-dash.test.js` (dash-js8's): loads `txstop.js` first; its 2 `#js8-stop` clicks are the hub's stop.

## Tests (`node --test web/test/`)
dash-frame: not counted (that run's output was not captured). 15ba5cd4: 350 pass. 36c0eca3: 357. 519c13ca: 366.
1fdb9ab1: 370. a8ad3f31: 375 pass, 0 fail. The two tests' edits went in with each resolution, so no failing run was
seen: without them the stand-in pages had no `window.pmrTxStop` and no `#ft8-stop` or `#js8-stop` handler.

## Previewed, not merged (`git merge-tree` against a8ad3f31)
- dash-text (#280): conflicts in `docs/manual/08-the-app.md` and `web/index.html`; its diff has no stop lines.
- dash-cw-pictures (#282): conflicts in `web/app.js` and `web/index.html`; nav-stop moved `#cw-clear` and `#kbd-stop`
  into the hub and dash-cw-pictures rewrites `app.js`'s CW code: expect the same stop work as FT8 and JS8.

## Merge order for the real pull requests
#273, then the brief's order: #274 (merge master in; none expected), #275 (layout-check: keep both, as 36c0eca3),
#276 (none seen), #278 (the stop work of 1fdb9ab1), #279 (the same for JS8 and the manual, a8ad3f31), #280 and #282
(not known until merged). `git rerere` recorded every resolution above in this repository.

## Not run (hand back)
- `cd ~/Work/pmr171-wt/dash-all && timeout 480 node tools/layout-check.js`
- `cd ~/Work/pmr171-wt/dash-all && node tools/web-smoke.js ~/.local/state/openpmr/jobs/dash-all/smoke`

## Next
Left: dash-text, dash-cw-pictures. In this worktree: `git merge --no-ff --no-edit origin/dash-text`, resolve keeping
both sides, commit, `node --test web/test/`, push; then origin/dash-cw-pictures, its CW and keyboard stops in the hub.
