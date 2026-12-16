# tuner-memory-build: a tuner match for each part of a band (16 Dec 2026)

Brief `~/.local/state/openpmr/briefs/tuner-memory-build.md`; design `docs/reports/tuner-memory.md`. Branch `tuner-memory-build` (#38 with #64 merged in). Host tests only; no radio.

## Done
- Core (`firmware/tuner`): 24 matches (`tun_t.mem`), each band + position in the band's unit + side + L and C; the SWR at the store is dropped. Reach `reach_ppm` in the layout row (5000, +-0.5 %). Recall: the match in use while in its reach, else the nearest on the band, else the band's carried-over match, else bypass. Store: the band's carried-over match or one within reach, else an empty slot, else the higher of the two closest on one band (in reaches). Try-first: a tune at a miss reads the nearest match first, keeps it at or under `tun_accept_x100` (stores it for the new part, no search), else runs the selected search from its own start (stock: bypass first); every check in `tun_tick` (trips, PTT, stop, power, the time cap, TOT, the step limit) holds through the try. A tune in reach of a match clears it first, as the band's match was cleared before. Auto trigger: once per part. Clear one or all, refused while tuning. Store form: the report's (2 ids a slot, A: band+1, side, position; B: L, C); old records carried over in place, power cut safe. Commit: see log.

## Defaults I chose
- The try-first search runs "as now", from its own start (the brief's words), not from the neighbour's point through `begin_at` (the design report's idea).
- A carried-over match stays when a tune at a miss on its band fails (it is not that part's match).
- When full, of the closest pair the higher frequency gives way.

## Next
- Glue (load/save, mark id 879, dial-move recall), the "Clear tuner memory" row, the link messages and the app, docs, one firmware build.
