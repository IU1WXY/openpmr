# tx-dots: dots on the waterfall after the first key-up

Agent: pmr171-dev, Opus high (the unkey path). Call budget 40, hard: 12 for reading and tracing, 8 for the row script, 12 for the fix and tests, 5 for checks, 3 for the report. Never guess (a hard rule since 8 Dec 2026): every claim with its source; what you can't settle is "not known" with what would settle it. Written 15 Dec 2026 by the coordinator.

## Why
The owner's test, 15 Dec 2026 about 03:05 UTC, merge 30 (`build/flash/merge30-69d256ed.elf`), 40 m FM into the antenna: dots on the waterfall near 7.148-7.150 MHz appear right after each PTT release and only after a key-up. The coordinator's SWD reads: expander 2's output was 0x1848 in receive from boot and 0x1840 after the first unkey (bit 3 high, then low). The stock's unkey sets exp 2 bits 3 and 4 low (`docs/hardware-reference.md:530-532`).

## Start
Worktrees `/home/user/Work/pmr171-wt/tx-dots` and its `uhsdr/` (branch `tx-dots` in both). Read by search: `docs/hardware-reference.md` on exp 2 (bits 3, 4, 11-13; lines 465, 500-532), `docs/stock-firmware.md` on key-up and unkey, the fork's key-up and unkey (`firmware/txswitch/`, the TX switch glue, where exp 2 is written at boot and at unkey). Stock code by `tools/stock-ana.sh` (disassembly only, nothing copied).

## What to do
1. What exp 2 bits 3 and 4 drive (from the docs, the stock's code and the board photos' notes), and what the stock leaves them at in receive: after its boot and after its unkey.
2. Radio rows, receive only, muted, as one script the coordinator runs (the owner is testing on the radio now: no radio access of your own): at 7.165 MHz FM, record the scope rows for 60 s with exp 2 as boot left it; then set exp 2 bit 3 low the way our unkey does (only the value our own unkey already leaves in receive; never a TX bit, never a key-up) and record 60 s again; then put it back; print whether the dots' bins rise above the floor in each. Its guards: the radio in receive, the expander write refused for any other bit. Host test for the script's guard. No flash write.
3. Fix so receive has one exp 2 state whatever came before: boot and unkey agree, on the value step 1 and 2 settle. Host test that fails with the fix taken out.
4. Checks: the host tests you add or change, then one `tools/build-uhsdr.sh firmware-pmr171` (rc 0, warnings at most 36, layout ok, bank 1 free; it waits on a lock while another build runs: start it and wait in calls of at most 280 s). The coordinator's merge check runs the full set.

## Leave alone
TX power, the protections, calibration and the serial EEPROM, `STATUS.md`, `README.md`, `docs/public/`, `vendor/`, `swd/`. Never run a script of the main checkout (`~/Work/pmr171-open-source`). Scratch under `$CLAUDE_JOB_DIR/tmp/txd-*`.

## Report
`docs/reports/tx-dots.md`, at most 20 lines: the bits, the radio rows' result, the fix, tests and checks, and the row for the coordinator and the owner (key up 3 s at step 5, then watch the waterfall). Commit identity trashphyer <trashphyer@pm.me>; plain one-line commit messages, no trailers; commit and push after each item in both repositories (`git push -u origin tx-dots` the first time in each). No process of yours left running. Hand back at most 3 lines, naming every check not run.
