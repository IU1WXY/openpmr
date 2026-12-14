# kept-parts: a plan to rewrite or keep each of the 14 UHSDR parts still in the build (work plan phase 2, item 2)

Agent: pmr171-dev, Opus xhigh (design of the work that replaces the radio's core). Call budget 45, hard: 35 for reading and tracing, 10 for the report. Read only: no code change, no build, no device. Past about 150k tokens of context with work left: write what you have and what's left, commit, push, stop. Never guess (a hard rule since 8 Dec 2026): every claim with file:line or a report; what you can't settle is "not known". Written 14 Dec 2026 by the coordinator.

## Why
The owner, 9 Dec 2026: "we really need to purge or rewrite every piece of the old firmware so it doesnt keep coming up and giving us problems"; 14 Dec: "you still have leftover uhsdr code I specifically asked you to remove multiple times". `docs/legacy-purge-plan.md` keeps 14 parts: the spectrum FFT and bins (D6), the meter readings (M2), the dial (K2), the band table (B1), TX switching (T1), the DSP core (A1), the decoders (A2), FreeDV (A4), the settings store shell (E1), CAT entry (C1), USB keyboard (K6), the display bus (D3), board and boot (H4), the Si5351 (H5). UHSDR's 12 kHz frequency shift goes with A1 and D6.

## Start
Worktrees `/home/user/Work/pmr171-wt/kept-parts` and its `uhsdr/` (branch `kept-parts`, main only for your report). Read first `docs/legacy-purge-plan.md` §1 and §4 (each part's files, bytes and why it was kept), `docs/reports/legacy-audit.md`, `legacy-trace.md`, `legacy-guard.md` (heads), `docs/work-plan.md` phase 2, and `docs/flash-design.md` § 1 (the room in bank 1). Then each part's code by search, enough to judge it.

## What to do
For each of the 14 parts:
1. What it does on this radio today, its files and size in the TX image (`arm-none-eabi-nm --size-sort` on `build/flash/merge28-08566dd3.elf`), and which of our code calls into it.
2. The faults it has caused or still causes, from the reports, `STATUS.md`'s known bugs and `README.md`'s known bugs (the 12 kHz shift, the S-meter, the scope, the dial's speed, the store), each with its source.
3. Rewrite as ours, or keep with a reason the owner can decide on: what ours would be (in one or two lines), its size against bank 1's room, the risk (receive, TX, settings, the protections), the tests it would need (host, panelsim, radio rows), and what it unblocks (the TBR-119 and Q900 tables, `layout-11`).
4. An order of jobs: smallest risk and most faults removed first; which can run beside phase 1's fixes without touching the same files; each job's model and a call budget.
5. The guard entries (`docs/legacy-purge-plan.md` §2) each job adds so nothing old comes back.

## Report
`docs/reports/kept-parts.md`, at most 70 lines: a table of the 14 (faults, rewrite or keep, size, risk, tests, order), then the job list, then the questions only the owner can answer (one line each, with your recommendation). Commit and push branch `kept-parts` (`git push -u origin kept-parts`). Hand back at most 4 lines.
