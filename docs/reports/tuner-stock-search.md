# tuner-stock-search: the stock's tuner search as the default, ours as a choice (16 Dec 2026)

Brief: `docs/briefs/tuner-stock-search.md`. Branch `tuner-stock-search`.

## Done
- Core (`firmware/tuner/`): `tun_cfg_t.search`, `TUN_SEARCH_STOCK` (default) and `TUN_SEARCH_LONG` (ours, unchanged). `tun_accept_x100()`: VSWR-TUNER x 1.05 rounded down for the stock search (3.0 keeps up to 3.15, 1.5 up to 1.57), the limit itself for ours.
- The stock search, from `docs/stock-firmware.md` (tuner bullet, SF:51, medium): on a side, each inductor alone, keep the lowest; then from it each capacitor from the largest value down added in turn, kept when it lowers the reading; the first reading within the limit plus margin ends the tune and stores that set. Nothing found: bypassed, grey T, no trim (the owner's no to the failed-tune trim).
- Settings row `Tuner search` (id 877, `EEPROM_PMR171_TUNER_SEARCH`, `stock` / `long`, default stock) in `firmware/settings`, the fork's config table and glue, panelsim's row lists; `EEPROM_FIRST_UNUSED` 878. Not hidden, so no `development/hidden-settings.md` entry. The app reads rows from the radio's table; `web/settings.js` maps stock menu labels only, and this row has no stock label.
- Kept as they were (the owner's yes): matches saved across power-off (ids 571-618), the tune at the lowest power step.

## Not clear from the docs (copied only what is clear; defaults I chose)
- Which configuration sides the stock's search tries, and in what order: not known. Here every side of the layout's row, in its order (at most 2 x 16 = 32 readings on the PMR-171), each side starting over from its inductors.
- "About 44 readings" in the doc does not match 8 + 8 per side; why is not known.
- "Largest capacitor": by the layout's values, which are a guess (`tun_layout_t` comment); equal values, the higher index first.
- Whether the search's own stop uses the 5 % margin or the plain limit (the doc: the tune step stores at 1.05 x, the search stops "under the limit"): the brief's rule taken, the margin on both.
- Not copied: the bypass reading and the float > 0.1 gate before the search (the float's meaning is not known), the stock keeping its best set on a failure.

## Commits
- Code: `d53e433d`: Settings: Tuner search row (877), stock by default, long as a choice; `c29b26a8`: Tuner: the stock's search and its 5 % margin as the default, ours as a choice.
- d7ddeb47: `origin/master` merged (0 commits behind after, no conflicts).
- Draft PR #38. Its body says "Part of #16"; #16 is the tuner plan's draft PR, not an issue: the coordinator may want that line changed.

## Tests: none ran on this branch
- The build lock (`pmr171-build.lock`, the coordinator's machine note) had 6-8 jobs queued. Two runs under `flock -w 1500` gave up or were stopped before getting it: `make run-tuner` (25 min, no output) and `make check test` on d7ddeb47 (stopped by me at 21 min, still queued, at the call budget's reserve). An earlier `run-tuner` outside the lock was stopped by me when the note came, before it printed anything.
- So: `test_tuner`'s new cases, `test_settings`, panelsim, `tools/settings-rows-check.py`, `web/test`, `tools/txtick` and the fork builds `firmware-pmr171` and `firmware-pmr171-rx` are all not run. Whether the code compiles is not known either.

## Docs made out of date
- `docs/settings-app.md` § 1 (line ~106, the tuner row) does not list `Tuner search`; `tools/settings-rows-check.py` may want it there. Not changed: not run, not checked.
- `docs/stock-firmware.md` tuner bullet: still right; nothing changed.

## Next
1. `flock -w 1500 "${XDG_RUNTIME_DIR:-/tmp}/pmr171-build.lock" tools/capped.sh make -s -C firmware check test` on the branch head; fix what fails (test_tuner's new blocks: the model match, the 64 stop points, the margin edges, the choice).
2. `tools/settings-rows-check.py`, `tools/panelsim/check.py`, `node --test web/test`, then `tools/build-uhsdr.sh firmware-pmr171` and `firmware-pmr171-rx`, and `tools/txtick`.
3. At the radio, once tunes are allowed: a tune with each search on a few bands, readings and results compared.
