# app-sizes: what each app and part takes of the radio's flash, in every merge check

Agent: pmr171-dev, Opus high. Call budget 30, hard: 8 for reading, 15 for the tool and tests, 5 for checks, 2 for the report. No device, no firmware change. Never guess (a hard rule since 8 Dec 2026). Written 15 Dec 2026 by the coordinator.

## Why
The owner, 15 Dec 2026: "keep tabs on what apps take up the most space on the radio." Bank 1 (sectors 1-7) has a 64 KB floor (check 5); sectors 8-9 hold read-only tables and cold code; `layout-11` will add 10-11. LTO inlines across files, so a symbol's file isn't always its app.

## Start
Worktree `/home/user/Work/pmr171-wt/app-sizes` (branch `app-sizes`, main only). Read `tools/check-pmr171-layout.sh`, `tools/merge-check.sh`, `docs/flash-design.md` § 1, `docs/reports/kept-parts.md` (sizes by part), and how the radio's apps are laid out in the source (`firmware/*/`, the fork's `drivers/pmr171/pmr171_*_glue.c`).

## What to do
1. `tools/app-sizes.py ELF [--base ELF]`: each app and part (FT8, JS8, APRS, DMR, FreeDV, the decoders, the scope, the store, fonts, UHSDR's kept parts, ST's libraries, ...) with its bytes in bank 1, in sectors 8-9 and in RAM, from `arm-none-eabi-nm --size-sort -l` and the map file if the build writes one (say how LTO's merged symbols are attributed, and what share stays "not attributed"); with `--base`, the change per row. A table in that order, biggest first, and a total that matches the layout check's.
2. Host tests on a small made-up symbol list: attribution, the totals, `--base`.
3. A line in `tools/merge-check.sh` printing the top 10 and the change against the last merge's ELF (`build/flash/merge*.elf`, newest), and `docs/app-sizes.md` written by the tool for merge 28's ELF (`build/flash/merge28-08566dd3.elf`), with a note on how to refresh it.

## Leave alone
The firmware, `STATUS.md`, `README.md`, `docs/public/`, `vendor/`, `swd/`.

## Report
`docs/reports/app-sizes.md`, at most 15 lines. Commit identity trashphyer <trashphyer@pm.me>; commit and push after each item (`git push -u origin app-sizes`). Hand back at most 3 lines.
