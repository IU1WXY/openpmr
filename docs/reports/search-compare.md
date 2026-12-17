# search-compare: a radio row comparing the two tuner searches (17 Dec 2026)

Brief: `~/.local/state/openpmr/briefs/search-compare.md` (tuner-gap J2). Branch `search-compare`. No radio used.

## Done
- `tools/swd/tunecompare.py`, reached as `run.py tune-compare ELF --owner-watching --write --antenna TEXT`: for the stock's search then ours, writes the RAM byte `pmr171_tuner_search` (0 stock, 1 ours) by SWD, waits for the owner's long TUNE press (the row never keys), polls `tn.state`, `tn.reads`, `tn.result`, `tn.relays`, `last_swr`, and records readings, time, end SWR, result and relay bits. The byte is put back as it was, also after a failure. The settings row (id 877) is never written, so nothing is saved as the default.
- Refuses without `--owner-watching`, without `--write`, without `--antenna`, when the image has no `grp` table (relays off), when the radio keys, a tune runs, the byte is not 0 or 1, or the dial is outside 40 m, 20 m or 2 m.
- The owner's meter SWR: `run.py tune-compare --owner-swr-stock X --owner-swr-long Y --row-file FILE` adds it after.
- `run.py` dispatches `tune-compare` as it does `tx-row`; `standin_openocd.py` gained `mwb` (it had none). Row 9 added to `docs/reports/tuner-plan.md` § 2.
- Tests (`tools/swd/test_run.py`, `-k tune_compare`): 10 pass on the fake target: both searches and the write sequence (set stock, set ours, put back), seven refusals with no write, `--write` and dry run, a no-start failure that still puts the byte back.

## Not known, and what would settle it
- Whether `grp` survives in a relays-on ELF's symbol table (LTO may rename or drop it; the row accepts `grp` and `grp.lto_priv.N` of 24 bytes). No relays-on ELF exists yet (#113 is open; the master image in `build/` is older). `run.py tune-compare ELF --owner-watching --dry-run` on the first #113 build settles it; if it refuses, the marker needs a one-line exported const in the glue.
- Whether gdb finds `tn.*` and `last_swr` (file statics) in the LTO image: the same dry run prints each field's address or "not found".
- Whether a RAM write to the byte takes effect: `cfg_now` runs in the glue's idle tick (`pmr171_tuner_glue.c` ~l.368), so it should after the row's 500 ms wait; the row reads the byte back but not `tn.cfg.search`.
- The time is to the poll that saw the end; each poll is one openocd session (about a second, not measured). A tune shorter than one poll gap shows only its end.
- The `tn.relays` bits at the end are the set the tune left switched in (bypass after a failure).

## Next
Run the dry run on #113's build, then the row at the radio with the owner (40 m, ATU, two long TUNE presses).
