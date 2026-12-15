# app-sizes: report

Brief `docs/briefs/app-sizes.md`, branch `app-sizes`. No device, no firmware change.

- `tools/app-sizes.py ELF [--base ELF] [--top N] [--markdown] [--unplaced N]` (0aa3dd60): each part's bytes in bank 1, sectors 8-9 and RAM, from `arm-none-eabi-nm -S -l` (the build writes no map file). A symbol's part comes from its source file in the debug info; a symbol with no file is looked up by name in `firmware/`, `uhsdr/mchf-eclipse/` and then `firmware/build/` (generated). On merge 28 the totals are the layout check's: bank 1 841,536 B, sectors 8-9 258,807 B.
- LTO: an inlined function counts in its caller's part; renamed symbols (`.lto_priv.N` and the like) keep their file and are looked up by base name. Overlapping symbols count once.
- Not attributed on merge 28: 69,845 B of 1,100,343 B of flash (6.3%); of 618,016 B of RAM, 131,543 B (the three not-attributed rows) (biggest `R.lto_priv.0` and `R`, 32 KB each).
- Host tests `tools/test_app_sizes.py` (made-up image: totals, attribution, aliases, folding, `--base`, the name index, regex time): 6 passed.
- `tools/merge-check.sh` (803334b8): prints the top 10 and the change against the newest `build/flash/merge*.elf`; not a gate (no rc). Run alone against today's build: 84 s, every row 0 against merge 29's ELF.
- `docs/app-sizes.md`: merge 28's table and how to refresh it.
- Defaults: glue joins `firmware/<x>` only when the names match (`dec`, `aprs`, `fm`, `chan` glue stand alone); an "a or b" row under 1 KB goes into "name defined in several parts"; `pmr171_fwprog_blob` named from layout check 7; `.fxarena` its own row.
- Run from a worktree, the name lookup misses `firmware/build/` (gitignored), so generated tables (JS8's, 94 KB in sectors 8-9) show as not attributed; the merge check runs in the main checkout and has them.
- Not known: which build variant `build/flash/merge*.elf` is; the line compares `fw-i40h7-pmr171.elf`, which matched merge 29's ELF row for row.
- Incident: a first test of the merge-check line, unguarded, ran `tools/merge-check.sh` from its start in the main checkout; it stopped at its lock (another merge check was running, 01:25Z) after opening `build/merge-check.lock` for writing. Nothing else ran.
- Next: none; for the coordinator to merge.
