# search-compare: a radio row comparing the two tuner searches (17 Dec 2026)

Brief: `~/.local/state/openpmr/briefs/search-compare.md` (tuner-gap J2). Branch `search-compare`. No radio used.

## Done
- `tools/swd/tunecompare.py`, reached as `run.py tune-compare ELF --owner-watching --write --antenna TEXT`: for the stock's search then ours, writes the RAM byte `pmr171_tuner_search` (0 stock, 1 ours) by SWD, waits for the owner's long TUNE press (the row never keys), polls `tn.state`, `tn.reads`, `tn.result`, `tn.relays`, `last_swr`, and records readings, time, end SWR, result and relay bits. The byte is put back as it was, also after a failure. The row never writes the settings row (id 877) itself, but the byte is in the settings table (`ui_configuration.c:643`) and the autosave notices any change there: while the row waits for the second press, "ours" can be written to the store, and if the put-back fails it stays (Aram's review of #116). Code fix owed, below.
- Refuses without `--owner-watching`, without `--write`, without `--antenna`, when the image has no `grp` table (relays off), when the radio keys, a tune runs, the byte is not 0 or 1, or the dial is outside 40 m, 20 m or 2 m (2 m is wrong: the tuner's range ends at 74 MHz, `firmware/tuner/tuner.c:15`, and `tun_start()` refuses above it, so a 2 m run waits 120 s and then asks whether the press registered; code fix owed).
- The owner's meter SWR: `run.py tune-compare --owner-swr-stock X --owner-swr-long Y --row-file FILE` adds it after.
- `run.py` dispatches `tune-compare` as it does `tx-row`; `standin_openocd.py` gained `mwb` (it had none). Row 9 added to `docs/reports/tuner-plan.md` § 2.
- Tests (`tools/swd/test_run.py`, `-k tune_compare`): 10 pass on the fake target: both searches and the write sequence (set stock, set ours, put back), seven refusals with no write, `--write` and dry run, a no-start failure that still puts the byte back.

## Not known, and what would settle it
- Whether `grp` survives in a relays-on ELF's symbol table (LTO may rename or drop it; the row accepts `grp` and `grp.lto_priv.N` of 24 bytes). No relays-on ELF exists yet (#113 is open; the master image in `build/` is older). `run.py tune-compare ELF --owner-watching --dry-run` on the first #113 build settles it; if it refuses, the marker needs a one-line exported const in the glue.
- Whether gdb finds `tn.*` and `last_swr` (file statics) in the LTO image: the same dry run prints each field's address or "not found".
- Whether a RAM write to the byte takes effect: `cfg_now` runs in the glue's idle tick (`pmr171_tuner_glue.c` ~l.368), so it should after the row's 500 ms wait; the row reads the byte back but not `tn.cfg.search`, and the byte read back is the RAM, not what the core sees: `docs/device-runs.md` notes that debug reads go around the data cache, so if the core keeps the old value both runs are the same search. Code fix owed: read `tn.cfg.search` too.
- The time is to the poll that saw the end; each poll is one openocd session (about a second, not measured). A tune shorter than one poll gap shows only its end.
- The `tn.relays` bits at the end are the set the tune left switched in (bypass after a failure).

## Review corrections owed (Aram's review of #116, read at 32db0cee; none made here: they change `tools/swd/tunecompare.py`)
Until #113's bypass is fixed (the relays start from a bypass that is the inverse of the stock's, his review of #113), the row's results mean nothing.
1. Take 2 m out of `TX_BANDS` (above).
2. Keep the autosave off during the row, or check the byte after the put-back (above).
3. The SWR shown is `last_swr`, the last reading taken, which can be a candidate the search threw away. `tn.best_swr` is the match's and `tn.byp_swr` the bypass's.
4. A long TUNE on a band with a saved match can recall it without a carrier, and then the row says no tune started. Ask for the match to be cleared first, or report a recall as such.
5. Any PTT counts as a tune, because `txrx != 0` starts the clock (`tunecompare.py:172`), and the previous result is then written down as this one's. `state == 2` alone is safer, with `tn.reads` to catch a tune shorter than one poll.
6. Read `tn.cfg.search` as well as the byte (above).
The steps in `tuner-plan.md` row 9 now name the load and the band; the code points above wait for a code job.

## Next
Fix points 1 to 6 above in `tunecompare.py` (and its tests), then run the dry run on #113's build (after its bypass fix), then the row at the radio with the owner (40 m, ATU, two long TUNE presses).
