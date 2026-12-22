# dash-all: do the dashboard pull requests combine on dash-frame?

Branch `dash-all` from `dash-frame` (#273, 09f43594). Written 22 Dec 2026, 04:04 UTC. No radio, no firmware build.

## State
Five of seven merged (dash-screen, dash-menu, nav-stop, dash-ft8, dash-js8), web tests pass on each; dash-text and
dash-cw-pictures not merged: the call budget ran out (see Next). layout-check and web-smoke not run (the brief).

## Merges (merge commits, in the brief's order)
1. `15ba5cd4` origin/dash-screen (#274): no conflicts. dash-screen sits on 0f03bf9d, two dash-frame commits back; the
   merge brings it up to the frame's tip with no conflict.
2. `36c0eca3` origin/dash-menu (#275): `tools/layout-check.js`, both add a check after `KEYED`: kept both (`SCREEN`,
   then `MENU(step)`), each closed by its own `})()`;. Both call sites auto-merged. `web/index.html` auto-merged.
3. `519c13ca` origin/nav-stop (#276): no conflicts.
4. `1fdb9ab1` origin/dash-ft8 (#278): `web/ft8-ui.js` (3 hunks), `web/index.html` (2). The panel is dash-ft8's; the stop is
   nav-stop's, as `docs/app-dashboard.md` § 1 and § 8 say (`#ft8-stop` goes) and dash-ft8's own report expects (its
   item 30, "removing it is job 5's"):
   - `#ft8-stop` dropped from the HTML, its CSS grid area (`"tx stop"` now `"tx tx"`) and `ready()`.
   - dash-ft8's stop handler moved, unchanged but for its wrapper, into `pmrTxStop.source('ft8', ...)` with nav-stop's
     `if (!session) return;`; dash-ft8's `showTx` reports to the hub (`'FT4'` or `'FT8'`) in place of the `on` class;
     `closed()` is dash-ft8's plus nav-stop's `report('ft8', false)`.
   - "Already sending: Stop sending ends it." now reads "Already sending: the transmit button (Esc) stops it." (dash-ft8's
     report, its step 2 after job 5).
   - CSS block before `</style>`: both sides kept (dash-menu's, then dash-ft8's).
   - `web/test/ft8-dash.test.js` (a fix for the combination, dash-ft8's): its stand-in page loads `txstop.js` before
     `ft8-ui.js`, and its 4 stop clicks on `#ft8-stop` are now `window.pmrTxStop.stop()`. Its assertions are unchanged.
5. `a8ad3f31` origin/dash-js8 (#279): `web/js8-ui.js` (3), `web/index.html` (2), `docs/manual/08-the-app.md` (1).
   - The same as FT8: `#js8-stop` gone (HTML, both its CSS rules, its grid area, `$('js8-stop').disabled`), its handler
     in `pmrTxStop.source('js8', ...)`, dash-js8's `showTx` reports to the hub; nav-stop's old `showTx` and old
     `enable()` dropped for dash-js8's (its own `enable()` stays; `closed()`'s `report('js8', false)` auto-merged).
   - CSS block: both kept. Manual: dash-ft8's FT8 line and dash-js8's JS8 line.
   - `web/test/js8-dash.test.js` (dash-js8's): loads `txstop.js` first; its 2 `#js8-stop` clicks are the hub's stop.

## Tests (`node --test web/test/`, tap counts)
dash-frame 09f43594: not counted (the run's output was not captured). 15ba5cd4: 350 pass. 36c0eca3: 357. 519c13ca:
366. 1fdb9ab1: 370. a8ad3f31: 375 pass, 0 fail. The two tests' edits went in with each merge's resolution, so no
failing run was seen: without them the stand-in pages had no `window.pmrTxStop` and no `#ft8-stop` or `#js8-stop` handler.

## Previewed, not merged (`git merge-tree` against a8ad3f31)
- dash-text (#280): conflicts in `docs/manual/08-the-app.md` and `web/index.html`; its diff has no stop lines.
- dash-cw-pictures (#282): conflicts in `web/app.js` and `web/index.html`; nav-stop moved `#cw-clear` and `#kbd-stop`
  into the hub, and dash-cw-pictures rewrites `app.js`'s CW code: expect the same stop work as FT8 and JS8.

## Merge order for the real pull requests
#273 first, then the brief's order. What each needs when its turn comes:
1. #274 dash-screen: merge master in (it is two frame commits behind); no conflict expected.
2. #275 dash-menu: `tools/layout-check.js`, keep both checks as in 36c0eca3.
3. #276 nav-stop: none seen.
4. #278 dash-ft8: the stop work in 1fdb9ab1 (drop `#ft8-stop`, hub source and report, test's page loads `txstop.js`).
5. #279 dash-js8: the same for JS8 (a8ad3f31), and the manual's two lines.
6. #280 dash-text, 7. #282 dash-cw-pictures: not known until merged (Next).
`git rerere` recorded every resolution above in this repository, so a merge of the same hunks reuses them.

## Not run (hand back)
- `cd ~/Work/pmr171-wt/dash-all && timeout 480 node tools/layout-check.js`
- `cd ~/Work/pmr171-wt/dash-all && node tools/web-smoke.js ~/.local/state/openpmr/jobs/dash-all/smoke`

## Next
Done: merges 1-5, pushed. Left: dash-text, dash-cw-pictures. Exact next step: in this worktree,
`git merge --no-ff --no-edit origin/dash-text`, resolve keeping both sides, commit, `node --test web/test/`, push; then
the same for origin/dash-cw-pictures, moving its CW and keyboard stops into `pmrTxStop.source('cw' / 'text')`.
