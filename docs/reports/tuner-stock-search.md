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
- d53e433d Settings: Tuner search row (877), stock by default, long as a choice
- c29b26a8 Tuner: the stock's search and its 5 % margin as the default, ours as a choice
- 9a9a2a19 Brief: tuner-stock-search

## Next
- Host tests under the build lock, then the fork builds and panelsim.
