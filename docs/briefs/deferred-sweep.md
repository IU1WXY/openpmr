# deferred-sweep: every feature left out for now, in one list

Agent: pmr171-dev, Sonnet. Call budget 25, hard: 14 for searching and reading, 7 for the list, 4 for the commit and report. Never guess (a hard rule since 8 Dec 2026): every line with its source (file and line, or commit); what you can't settle is "not known". No device, no build. Written 15 Dec 2026 by the coordinator.

## Why
The owner, 15 Dec 2026: "do not forget any of the features we left out for now. Do not lose them !!!!!". `docs/deferred-features.md` (08e94493) holds the JS8, Subspace and bootloader ones so far. Others were left out earlier and live scattered in docs.

## Start
Worktree `/home/user/Work/pmr171-wt/deferred-sweep` (branch `deferred-sweep`). Read `docs/deferred-features.md` first. Then search (grep, never whole files): `docs/` (not `docs/public/`), `development/`, `STATUS.md`'s Parked and Decisions in force sections, `docs/status-archive.md`, `docs/coverage.md`, `docs/work-plan.md`, `docs/release-1-roadmap.md`, `development/hidden-settings.md`, `docs/design/`, `docs/reports/` for: "later", "left out", "leave out", "defer", "not now", "for now", "after release", "parked", "phase 2"-"phase 5", "not built", "out of scope", "TODO".

## What to do
1. Add each feature that was left out for now and is not already built or already on the list, one line each in the list's format: what it is, where it was decided (date and doc:line), what brings it back. Group under the existing headings or new ones (Firmware, App, Radio, Digital modes, Tools).
2. Leave out: jobs that are merely queued (they are in STATUS.md's to-do), bugs, and anything the owner parked (Parked items stay in STATUS.md and nobody raises them again; list only a pointer line "Parked items: STATUS.md § Parked").
3. A feature hidden or removed on purpose lives in `development/hidden-settings.md`: one pointer line to it, not a copy.

## Leave alone
Everything but `docs/deferred-features.md` and your report. `STATUS.md`, `README.md`, `docs/public/`, `vendor/`, `swd/`. Never run a script of the main checkout (`~/Work/pmr171-open-source`).

## Report
`docs/reports/deferred-sweep.md`, at most 12 lines: how many lines added, from which docs, anything not settled. Commit identity trashphyer <trashphyer@pm.me> (`git config` first); plain one-line commit messages, no trailers; commit and push (`git push -u origin deferred-sweep`). Hand back at most 3 lines.
