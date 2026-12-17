# Report: app-panel-model (A-8, the A-5 panel grid; #77 round 3's brightness rows)

16 Dec 2026, branch `app-panel-model` from #77 (`0491aa99`). Code commit `4769bc4b`.

## Done
1. The front panel is a table keyed by model and board variant from HELLO_ACK (`web/settings.js` `PANELS`, `panelFor`). The PMR-171 is `6/0`: model 6 is `pmr171_rfpath_model` (`pmr171_rfpath_glue.h`), variant 0 as `pmr171_oproto_glue.c:1587` opens the link. The TBR-119 and Q900 get their own rows later.
2. Keys: every key KEY carries (`oproto.h` enum `oproto_key`, mapped in `pmr171_oproto_glue.c` `key_code`): digits 0-9, MODE, BAND, MENU, RF, BW, AF, PA, UP, DOWN, LEFT, RIGHT and the knob press (KNOB, shown as "Knob press"); the knob's turn stays as its two buttons. Groups of three-key rows (keypad, function keys, arrows and knob) fit at 390 px; the KNOWN line in `tools/layout-check.js` is gone.
3. A model and variant with no table shows no keys and no turn buttons, with a line naming the model and board.
4. Brightness and LED brightness: `tools/settings-table.js` writes a rev column (settings.h `ST_F_REV`) into `web/settings-table.js`. `shownValue` and `controlOf` use it: the field shows the top minus the stored value, its range is 0 to hi - lo, and a typed value stores hi - typed. The +/- buttons send SET_STEP, which the radio steps up as shown (`settings.c:760`); the demo radio now does the same and shows its text reversed.
5. The demo radio reports model 6 (it stands in for the PMR-171), so the demo shows the panel.

## Brief against the code
- `app-gaps.md` job 2 says KEY carries every key already. It does not: SPLIT, R/X, DSP, A/B, `.` and the four keys with no name (codes 11, 14, 16, 30, `keys_map.c`) have no KEY id, so the app can't press them. Left out; adding them needs new KEY ids in the firmware.

## TX keys
None on the panel. KEY has no PTT or TUNE id (`oproto.h:216-221`); `key_code` maps none, and `Panel.send` refuses a name not in `O.KEYS` (tested with PTT). TUNE is the mic's `*` (code 14, likely) and has no KEY id. PA is the power key, not a key-up.

## Not known
- Where each key sits on the radio: not in `docs/hardware-reference.md` or `firmware/keys/keys_map.c` (matrix pairs only), so the keys are grouped by what they do, not laid out as on the radio. A photo of the front panel or the manual's panel drawing would settle it.
- The key names are "likely" in `keys_map.c` (digits a guess by matrix position); the link sends codes the firmware acts on by name, so what each button does follows the firmware, whichever physical key it is.
- Before the radio knows its model, `pmr171_rfpath_model` is 0xFF; the app then shows no panel. Whether a HELLO can arrive before it is set: not checked.

## Radio row (receive only)
1. Connect the app over USB; the panel shows 3 groups and 22 keys. Read HELLO_ACK's model and variant (6, 0 expected).
2. Press MODE, BAND, MENU, the knob press and one digit from the app; each acts as the radio's own key does. Note any that differs.
3. Settings › Display › Brightness: type 5, the screen goes brightest and the radio's page shows 5; press - once, it shows 4.

## Tests (on `4769bc4b`)
- `node --test web/test/`: 315 of 315 pass; new `web/test/panel.test.js` (4 tests: the PMR-171 table, unknown models, each key's KEY code with press, hold and release, the two brightness rows both ways).
- `tools/page-load.js`: pass, 2 cases. `tools/layout-check.js`: pass in 152 cases of 19 views, 0 known failures. `tools/settings-table.js --check`: up to date.

## Defaults chosen
- Exact match on model and variant, no fallback to another variant: a variant with no row shows no panel.
- No dependencies added; no permission changes. Docs made out of date: `app-gaps.md` A-8 and A-5 (the panel grid), `docs/app-nav-design.md` §6's review job 5 for the panel grid.

## Round 2 (17 Dec 2026): the panel as on the radio
- Merge of `origin/master` (79 commits, no conflicts, no rerere resolution): `d2ef2f66`. It made `web/settings-table.js` out of date (settings.c changed on master); written again in `34fb2b45` (5 rows added).
- `34fb2b45`: `PANELS['6/0']` now holds the radio's layout (the front-panel photo's text, `docs/hardware-reference.md` Front panel): two blocks of 3 x 5 and the knob beside R/X, 30 keys and the knob press. Keys with no KEY id (power, SPLIT, R/X, `.`, PTT, TUNE, A/B, NR, DSP) are drawn dashed, never enabled by control, send nothing, and their hover text and click say the app has no link id for them; PTT and TUNE say they key up and the app has no key for them. `Panel.send` still refuses any name not in `O.KEYS`.
- Aram's first point (two fingers: the first key's release never sent): fixed in `34fb2b45`. The hold timer and held key were one shared pair, so a second key's hold overwrote the first; each button now keeps its own timer and hold. The firmware holds one link key at a time (`pmr171_oproto_glue.c:774`, `lk_code`), so the second hold lets the first key go there anyway; the app's release of the first is then answered at once. No automated test: the web tests have no DOM; the radio row below covers it.
- Aram's second point (a slow tap counts as a long press): not changed, the fix is not clear. The app sends HOLD 500 ms into a touch, and the radio's long press is 1500 ms of hold (`keys.c:4`, `long_ms`), so by the code a 0.6 s tap holds the key about 0.1 s on the radio, a short press. A radio row settles it (row 4).
- Aram's third point (390 px not checked): `tools/layout-check.js` below.
- `3fd72cd7`: `docs/hardware-reference.md` Front panel, in our own words from the layout text only.

Radio rows (receive only), added:
4. Hold MENU in the app for 0.6 s, then for 2.5 s; note which one does MENU's long-press action.
5. Hold BAND with one finger, then hold MODE with another, let go of both; the app says "Let go of" for each, and the radio holds no key after.

Tests on `34fb2b45`: `node --test web/test/` 316 of 316 pass (`panel.test.js`: the layout row by row, and a new test that the 9 unlinked keys send nothing); `tools/page-load.js` pass, 2 cases; `tools/layout-check.js` pass in 152 cases of 19 views, 0 known failures (the 390 px panel looked at in its screenshot: three keys a row, both blocks and the knob fit).

Next: the coordinator's review of the draft pull request; then the radio row above.
