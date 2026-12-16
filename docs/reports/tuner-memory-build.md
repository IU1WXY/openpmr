# tuner-memory-build: a tuner match for each part of a band (16 Dec 2026)

Brief `~/.local/state/openpmr/briefs/tuner-memory-build.md`; design `docs/reports/tuner-memory.md`. Branch `tuner-memory-build`: #38 with #64 merged in (made for the job, no merge of my own). Host tests and one build; no radio.

## Done
1. Core, `firmware/tuner` (c76517c5). 24 matches (`tun_t.mem`): band, position in the band's unit, side, L and C; the SWR at the store is dropped (goals 1, 2). Reach: `reach_ppm` in the layout row keyed by model and variant, 5000 (±0.5 %) for the PMR-171. Recall: the match in use while the dial is in its reach (nothing moves), else the nearest on the band, else the band's carried-over match, else bypass. Store: the band's carried-over match or one within reach, else an empty slot, else the higher-frequency one of the two closest on one band (in reaches).
2. Try-first (goal 3, c76517c5): a tune at a miss reads the nearest match first; at or under `tun_accept_x100` (VSWR-TUNER, +5 % with the stock search) it is stored for the new part, no search; else the selected search runs from its own start (the stock's reads bypass first). The try is a reading inside `tun_tick`: trips, PTT, stop, power, the 40 s cap, TOT and the step limit all hold; `tun_swr_trip_held` is 1 only while the tune runs. A tune within reach of a match clears it first and searches, as the band's match was cleared before. Auto trigger: once per part.
3. Old stores (goal 5, c76517c5, 40c800d4): mark `EEPROM_PMR171_TUNER_MEM` 879; without it, band b's record (ids 571+4b..574+4b) becomes a carried-over match in slot 2b, slot 2b+1 emptied; ids written highest first, the mark last; a band carried already (a power cut) is read as it is. An older build reads every new entry as no match. `EEPROM_FIRST_UNUSED` 880.
4. Glue (40c800d4): load and carry-over, save of changed ids only and never in TX; a dial move recalls only when the match to switch in changes; status shows the last reading's SWR (none is stored); `Pmr171Tuner_ClearMemory(slot or -1)` (refused in TX and during a tune) and `Pmr171Tuner_MemEntry(k, ...)` for the link.
5. Radio row "Clear tuner memory" (goal 4, 40c800d4): action row `ST_KEY_NONE + 50` in the tuner group, ST_F_TX like the other tuner rows; the second press clears (the channel import's "press again"), any other key takes it back; refused in TX and during a tune.

## Ids (goal 5)
879 is free on this branch, master, `origin/pwr-watts` (its test checks 879 untouched) and `origin/pa-temp-limit` (878 there): checked by `git show` and `git grep` (one hit, a T9 table number). Only one new id was needed; 500-504 and 508-512 not used: `EEPROM_PMR171_FM_FREQ`'s comment says 495-512 are other jobs', not checked further.

## Tests (code on 40c800d4)
test_tuner 949 checks, 0 failed (918 before; new: store and recall by part, quantized position, reach, overlap holds, fallback, a part replaces it, clear one and all, eviction when full, try-first keeps, falls back to the stock and long searches, in reach no try, a trip during the try, auto once per part, the key, old store load, power-cut half-way, the mark, save round trip). test_settings 6,426,209, 0 failed. test_fmapp passed. test_uiapps 66,919, 0 failed. test_menuwalk ok. settings-rows-check 0 failing. `node --test web/test/` 302 pass, 0 fail.
- test_fmapp pins `EEPROM_FIRST_UNUSED`: it said 877 while this branch's base had 878 (#38 left it), so it failed on the base; now 880. test_settings' TX-flag list now runs to `ST_R_TUNER_CLEAR`.

## Build
`tools/build-uhsdr.sh firmware-pmr171` on 40c800d4, through the lock: `layout ok`; no `warning:` or `error:` line in the log; its checks print 0 failing. Bank 1: 807,440 B used, 110,064 B free; sectors 8-9 257,415 B. #64's report: 112,708 B free at 016a2de4, so 2,644 B less here; this branch also holds #38, so how much of that is this job's is not known (not built without it).

## Defaults I chose
- The search after a failed try runs from its own start ("as now", the brief), not from the neighbour's point through `begin_at` (the design report's idea).
- A carried-over match stays when a tune at a miss on its band fails (it is not that part's match); a positional match is preferred to it.
- When full, of the closest pair the higher frequency gives way.

## Not done (goal 4, the app's half)
- The link messages (list the 24 matches: band, kHz, side, L, C, carried-over flag; clear one or all, refused in TX and a tune) and the app page. The glue's `Pmr171Tuner_MemEntry` and `Pmr171Tuner_ClearMemory` are ready for them. Message ids and frames: not chosen; they follow `docs/protocol.md`'s rules.

## Device steps (goal 6; with the owner there, each key-up OK'd, ham bands, lowest step, once the relays are allowed)
1. Reach, 80 m and 20 m: tune at one frequency, then 3 s key-ups at 0.25, 0.5, 1 and 2 % above and below with no tune, reading the SWR each time; sets `reach_ppm`.
2. Carry-over: with a band match saved by today's build, flash this one, check the band's match comes back anywhere on the band, then "Clear tuner memory" and check bypass.

## Docs made out of date
`docs/settings-app.md` row added (this branch). `docs/protocol.md`: nothing yet. The design report's "Whether the settings table takes an action row: not checked": it does.

## Next
The link messages and the app page (a job of its own: `firmware/oproto`, the glue, `web/`, `docs/protocol.md`, test_oproto and node tests).
