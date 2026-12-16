# Report: app-settings-rows (16 Dec 2026)

Brief: `~/.local/state/openpmr/briefs/app-settings-rows.md` (A-9, A-10 of `app-gaps`). Branch `app-settings-rows`.

## Done: A-10, the demo's table from settings.c
- `067cc426`: `tools/settings-table.js` reads `firmware/settings/settings.c` and `settings.h` and writes
  `web/settings-table.js`: 13 groups and 270 rows, the PMR-171's (model mask bit 0), with ids, kinds and flags as
  `firmware/menuwalk/menuwalk.c` gives them (`mw_row_id`, `mw_row_kind`, `mw_row_flags`, `mw_all_next`). It stops with
  an error on anything it can't read (an unknown macro, a preprocessor line inside the table, a missing choice list).
- `web/demo.js` builds the table part of its menu from that file; the UHSDR tree under "UHSDR menu" is kept as it was.
  Demo values for 12 rows (Brightness 5, Mode FT8, FT8 station, A-CALL slot 1 text, slots 1-4 on and others), every
  other row 0 inside its range. A list's text is its choice from lo (two lists have lo above 0); a number shows its zero
  text at 0, else value times mul plus unit. Info rows show "demo". `web/index.html` loads `settings-table.js` before `demo.js`.
- `b5a61136`: a test fix (below).
- Brief and code differ: the web tests have no build step (`tools/merge-check.sh` runs `node --test web/test/` as is),
  and the page loads static files. So the generated file is committed, and the new test
  `web/test/settings-table.test.js` runs the generator and fails when the file is out of date
  (`node tools/settings-table.js` writes it again). It also checks the demo has every group and row of the table with
  the radio's ids, kinds, flags, labels and ranges.

## Tests changed with the demo (strength kept, expected values now the radio's)
The tests below checked the old hand-made demo table; each failed after the change and passes with the radio's values:
- `pages.test.js`: 13 groups, not 8; Broadcast FM is page 12 and its rows are the table's; the Transmit group's first
  four rows (TX lock, TX range, Region, SWR trip) as before, from 68 TX rows now; choices "filters, regional, wide
  open" and "IARU region 1..3, United States"; Tuning step's 8 choices (50 Hz was missing); Region's help; TX range
  reads "filters"; the version 1 backup now finds Clock source (R(552)) instead of naming it missing; `search('swr')`
  holds R(426) and only table rows that say SWR.
- `settings.test.js`: the item count is UHSDR's 47 plus the table's groups and rows; `search('tx gain')` holds item 20
  and only rows saying both words.
For review: whether these keep what each test meant.

## TX rows
`web/settings-ui.js` is not changed, so every guard the app has today stays: control needed, the TX mark, the restore's
TX checkbox. The demo's TX rows carry the TX flag from `settings.c` (68 rows) and are refused while keyed, as before.

## Tests on b5a61136
`node --test web/test/`: 304 pass, 0 fail. `node tools/page-load.js`: pass. `node tools/layout-check.js`: pass in 152
cases, 4 known failures (front panel keys on a phone, review job 5). No firmware build, no radio. No screenshot made.

## Not done: A-9, one control per row (budget)
Left: in `web/settings-ui.js`, a list row with choices (`i.desc.choices`, table rows only) becomes a select (option
value `min + index`), a number row a stepper with a typed field, each sending SET_VALUE on change; on a refusal,
`settings.refresh` and write the radio's value back into the control even when it has focus (`showValue` skips a
focused input today), with the radio's message in `#set-why`. Kind 4 rows keep no control. Put the control choice and
the change handler in `web/settings.js` (no DOM in the tests) and test them on the demo: each kind sets on change; a
TX row while keyed gets ERROR 7 and its value back. TX rows: keep the typed value behind its Set button (no set on
blur), block the mouse wheel on number fields, and check 390 px with `tools/layout-check.js`.

## Next
A fresh job on this branch does A-9 as above, then marks this draft ready for review.
