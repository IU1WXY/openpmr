# tx-paths: every path that can key TX, against the gate and CODEOWNERS (issue #3)

Agent: pmr171-dev, Opus xhigh (a safety review). Call budget 45, hard: 32 for reading and tracing, 13 for the report and commits. Read only: no code change, no build, no device. Never guess (a hard rule since 8 Dec 2026): every claim with its file:line; what you can't settle is "not known" with what would settle it. Written 15 Dec 2026 by the coordinator.

## Why
PR #1 adds `.github/CODEOWNERS`, which (with the ruleset) makes a change to the TX gate wait for the other maintainer's review. Our review of it said: "Not checked yet: whether every other path that can key TX (CAT, the CW generator, VOX, the operator protocol) goes through the covered gate." The changeover (#3) adds whatever this finds. A path that keys TX without the gate is a safety bug, not only a CODEOWNERS gap.

## Start
Worktree `/home/user/Work/pmr171-wt/docs-3-tx-paths` (branch `docs-3-tx-paths`, main only). The fork's code is at `/home/user/Work/pmr171-open-source/uhsdr` (fork `pmr171` at eaf48bce4, the same tree test.11 built): read it there, change nothing. CODEOWNERS as PR #1 has it: `git show origin/docs-contributing:.github/CODEOWNERS`. Ours by search: `firmware/txpolicy/`, `firmware/txswitch/`, `firmware/txprotect/`, the fork's `mchf-eclipse/drivers/pmr171/pmr171_tx*_glue.c`, `RadioManagement_SwitchTxRx` and its callers in `mchf-eclipse/`, `docs/reports/ptt-trace.md`.

## What to do
1. Find every caller that can request a key-up or put RF out: the mic PTT pin, the PTT key, TUNE and the tuner's carrier, CAT (each command and the RTS/DTR lines, the latching Aram noted), the operator protocol over USB and Bluetooth, the CW keyer and paddles, VOX if any, every digital mode's send (FT8, FT4, FT2, JS8, Olivia, RTTY, PSK, the beacon and Koch), the TX test tools, anything in UHSDR left reachable. Search for the switch function and for writes to the TX bits, not only for the names above.
2. For each: the entry (file:line), the gate it passes (`Pmr171TxPolicy_Check` or the TX switch, file:line), whether the protections (SWR trip, watt limit, TX lock, TX range) hold on it, and whether its files are on a CODEOWNERS path.
3. List the CODEOWNERS lines to add (exact path patterns), and separately any path that reaches the TX bits without the gate, with how it does.

## Leave alone
All code, `.github/`, `CLAUDE.md`, `STATUS.md`, `vendor/`, `swd/`. Never run a script of the main checkout. Scratch under `$CLAUDE_JOB_DIR/tmp/txp-*`.

## Report
`docs/reports/tx-paths.md`, at most 50 lines (the table may take most of it). Commit identity trashphyer <trashphyer@pm.me>; plain one-line commit messages, no trailers; commit and push (`git push -u origin docs-3-tx-paths` the first time). Hand back at most 3 lines: the count of paths, any not gated, the CODEOWNERS lines to add.
