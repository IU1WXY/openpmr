# fw-re-intake: a collaborating project's TX findings, checked against ours

Agent: pmr171-dev, Opus high (TX and hardware facts). Call budget 40, hard: 14 for reading (theirs and ours), 14 for our docs, 6 for the run.py option and its test, 6 for the commit and report. Never guess (a hard rule since 8 Dec 2026): every claim with its source; what you can't settle is "not known" with what would settle it. No device. Written 15 Dec 2026 by the coordinator.

## Why
Aram (aramder, the author of the PMR-171 teardown we credit in README.md) wrote us a TX hand-off on 15 Dec 2026, shared privately: SWD failing at key-up from RF on the debug link (fixed for them at 1 MHz), the HF PA holding an RD06HHF1 and both RD15HVF1s, the stock keyed on VHF/UHF, expander roles (exp 0 bit 3 a receive/transmit front-end relay that the stock leaves in receive during CW; exp 2 bits 3 and 4 a receive filter A/B), CW on the stock (receive 750 Hz below the dial, transmit above), the stock's TX audio source byte, and safety notes (CAT PTT latching, RTS edges). Their measurements are on their unit, not ours.

## Start
Worktree `/home/user/Work/pmr171-wt/fw-re-intake` (branch `fw-re-intake`). Read the hand-off (the coordinator gives the path), then only the notes it cites for a point you are checking. Ours by search: `docs/hardware-reference.md`, `docs/hardware-unknowns.md`, `docs/stock-firmware.md`, `docs/reports/pa-study.md`, `docs/tx-power-plan.md`, `docs/reports/tx-meter.md`, `docs/reports/cw-drive.md` (branch `cw-drive`, a557dcf6), `tools/swd/run.py` (how OpenOCD is started).

## What to do
1. A table in `docs/reports/fw-re-intake.md`: each of their points, what ours says (file:line), and agree, disagree, new to us or not known. Their evidence label kept (measured, disassembly, teardown, inference).
2. Our docs updated in our own words, each fact marked as a collaborator's measurement or reading on their unit, to be checked on ours: `hardware-reference.md` (PA parts, expander roles), `hardware-unknowns.md` (new rows for what neither of us has settled, each with how ours will settle it; rows they answer marked), `pa-study.md` (the 21 W question), `stock-firmware.md` (CW offsets, the TX audio source byte). Where ours disagrees, keep both and say what would settle it.
3. `tools/swd/run.py`: an option for the SWD clock (OpenOCD's `adapter speed` after the target file), default unchanged, so keyed reads can run at 1000 kHz; host test.
4. A list of the radio rows their findings call for on our unit, each receive-only or marked as needing the owner's key-up (CW with exp 0 bit 3 as the stock leaves it against cleared; a receive sweep watching exp 2 bits 3-4; a keyed read at 1000 kHz).

## Leave alone
Their notes: read only, nothing sent to them. No copying of their text: our own words, with nothing that names a person. The firmware, TX, calibration and the serial EEPROM, `STATUS.md`, `README.md`, `docs/public/`, `vendor/`, `swd/`. Never run a script of the main checkout (`~/Work/pmr171-open-source`). Scratch under `$CLAUDE_JOB_DIR/tmp/fri-*`.

## Report
`docs/reports/fw-re-intake.md`, at most 40 lines (the table may take most of it). Checks: `tools/capped.sh python3 -I -m pytest -q tools/swd/test_run.py -k <your test>`. Commit identity trashphyer <trashphyer@pm.me>; plain one-line commit messages, no trailers; commit and push after each item (`git push -u origin fw-re-intake` the first time). No process of yours left running. Hand back at most 3 lines, naming every check not run.
