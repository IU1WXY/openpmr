# tx-rows: one runner call per TX radio row (16 Dec 2026)

Brief `docs/briefs/tx-rows.md`. Branch `tx-rows`. No radio run, no key-up, no write in this job.

## Done
- `8b57696d`: `run.py tx-row N ELF` (`tools/swd/txrows.py`, a 7-line hook in `run.py`'s `main`), one call per row of `tx-plan.md` § 2. It never keys and never writes: every session it sends is checked against `run.py`'s read forms. Rows 1-19 served; 20 and 21 refused (the stock firmware runs: our ELF's symbols don't apply, and the stock's power setting address is not known until job G).
- Guards, all before any key-up is asked for, each refusing with exit 2: the phone guard (`--phone SERIAL --app PACKAGE`: focus and no call, by `adb`, at the start and again just before the key-up); the probe guards; the power step read back from `ts.power_level` equal to the row's step; `ts.txrx_mode` 0 and `pmr171_txlast` not keyed; the dial (`df.tune_new`) equal to the row's frequency and inside the bands the rows use; the mode; the CW pitch for rows 14-15; the coordinator's key-up only at step 1 with `--owner-ok`; row 2 only at `--swd-khz 1000`; an image without `pmr171_txlast` refused.
- Per row: `diag` before, keyed and after (with the expander lines and each record's full text) into `build/tx-rows/row-NN-<stamp>.txt`; the key-up and unkey seen from `pmr171_txlast` (its count and keyed flag), polled with the expander shadow; the checks (row 5's exp 2 after the unkey, 10's watt limit flag, 11 and 13's exp 0 bit 3 keyed, 18's TX timer trip and no key-up again for 10 s, 19's SWR trip).
- The owner's meter after the row, no radio: `--owner-watts W --row-file FILE` adds the ratio; row 9 checks 10 %; row 8 works out the four ratios of rows 5-8 and the plan's scale; row 16 compares with row 12.
- Stand-in openocd: `mdb ADDR N` now prints N bytes (it printed one), and `persist` words change across sessions (a key-up seen over several polls).
- Tests: 22 new in `tools/swd/test_run.py` (the full flow; 13 guard refusals, each checked to send no poll; the phone guard both ways; the coordinator's step and no key-up; watt limit, timer and re-key; exp 0 bit 3; the owner's watts and ratios; row 1; the gdb cache). All passed on the first run after one test fix: the test's own poll check matched the state read (its shape was the same with no fields); it now looks for the poll's exact list.
- Docs: `docs/device-runs.md` § TX rows, each row with what it settles.

## Defaults I chose
- Field addresses from the ELF's debug info by `gdb` (no fork change): about 1 min 42 s on `fw-i40h7-pmr171-rx.elf` on this PC (measured 16 Dec 2026), so they are cached per ELF hash; `--dry-run` fills the cache before the owner is there.
- Bands: 7.000-7.200, 14.000-14.350, 144-146 MHz, the parts of 40 m, 20 m and 2 m allocated in all three IARU regions; the rows only use these. The dial must also equal the row's frequency exactly.
- Waits: key-up `--wait` 120 s (cap 600); unkey the row's hold plus 60 s; polls every 0.5 s.
- Row 18's trip window 38-42 s; row 3's key-up by CAT and 4's by the mic as the plan says; row 4 at 7.165 MHz (the plan's default, the row names none).
- The scale in row 8 is the plan's formula (mean of owner / peak forward, x 100, to 10), printed only: whether `peak forward` is already scaled is not known here, and job A decides which readers take the scale before anything is saved.

## Not known, and what would settle it
- `df.tune_new` taken as Hz: `pmr171_cat_glue.c:240-250` writes the CAT's frequency into it, but its unit was not checked on the radio. Row 2's state read settles it.
- The link's `sub[]` and CDC send state (row 2) and the tuner latch and PTT source bits (rows 3-4) have no global symbol I found; `--extra SYM` reads any once job E names them.

## Checks
- `tools/capped.sh python3 -I -m pytest -q -o tmp_path_retention_policy=failed tools/swd` on `8b57696d`: 367 passed (22 new), 9 min 48 s.
- `git merge origin/master` (`9bffa30e`): 8 commits, no conflicts, nothing under `tools/swd` changed by it (`git diff 9bffa30e~1 9bffa30e -- tools/swd` empty); the suite was not run again on the merge.

## Needs the owner at the radio
1. Per image, before the session: `run.py tx-row 1 ELF --dry-run` (fills the field cache, about 2 min).
2. Row 1 (no key-up), then row 2 with `--swd-khz 1000`: its state read shows whether the dial word reads in Hz.
3. Each key-up row: the coordinator runs `run.py tx-row N ELF`, the owner keys when it prints `the owner keys now`; then `--owner-watts` for rows 5-9, 12-17.

## Next
- The coordinator's review and merge of the draft PR. Then job E's symbols for row 2's link reads (`--extra`).
