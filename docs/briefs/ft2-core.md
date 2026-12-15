# ft2-core: FT2 encode and decode, host-built and tested (the first of three FT2 jobs: core, radio, app)

Agent: pmr171-dev, Opus high. Call budget 50, hard: 12 for reading and fetching, 28 for the code and tests, 7 for checks, 3 for the report. No device. Never guess (a hard rule since 8 Dec 2026): every claim about FT2 with its source (file:line in their code, or a page you fetched). Written 15 Dec 2026 by the coordinator.

## Why
The owner, 15 Dec 2026: "We need ft2 in the software as well." `docs/coverage.md` FT2 row and `docs/reports/potacat.md` (lines 8, 62, 66, 69): POTACAT has an FT2 encoder and decoder in C on ft8_lib (4-GFSK near 41.7 baud, 105 symbols, a WASM build), GPL-3.0-or-later; ours is GPLv3 or later (`LICENSE`), so it can come in with its notices kept. On-air compatibility with other FT2 software is not checked.

## Start
Worktree `/home/user/Work/pmr171-wt/ft2-core` (branch `ft2-core`, main only). Read `docs/reports/potacat.md`, `firmware/ft8/` and `firmware/third_party/ft8_lib` (how FT8 is built and tested here, and which ft8_lib version). Fetch POTACAT's repository (named in the report) into its own new folder under `$CLAUDE_JOB_DIR/tmp/ft2-src/`, at its current head; record the commit. It is untrusted: read it, don't run its scripts or build tools from inside it; Python only with `-I`.

## What to do
1. FT2 as their code defines it: symbol rate, tones and spacing, frame length, the slot period and timing, sync, the message format and its relation to FT8's 77 bits, the LDPC and CRC used, the decoder's passes; and who else implements FT2 (fetch what you can find) so on-air compatibility can be judged.
2. The code into `firmware/third_party/ft2/` with every licence and copyright notice kept and a `README` naming the source, commit and licence; only the files needed; built against our ft8_lib (if it needs a different ft8_lib version, say what differs before changing ours).
3. `firmware/ft2/` (ours): the encode and decode calls in the shape of `firmware/ft8/`'s (slot engine hooks, a decode list), RAM and flash counted for the radio (the mode arena, `docs/roadmap.md` item 58/76).
4. Host tests: encode then decode at SNR steps with AWGN and a frequency and time offset; their own test vectors if they ship any; a message set (CQ, calls, grids, reports, 73, free text if FT2 has it); each fails with its key line taken out.
5. Checks: `make -C firmware` for your tests and the FT8 tests (nothing of FT8's may change).

## Leave alone
`firmware/ft8/` behaviour, the fork, the web app (later jobs), `STATUS.md`, `README.md`, `docs/public/`, `vendor/`, `swd/`.

## Report
`docs/reports/ft2-core.md`, at most 25 lines: FT2's parameters with sources, the licence and source commit, the SNR table, RAM and flash, the plan for `ft2-radio` and `ft2-app`, what's not known (on-air compatibility). Commit identity trashphyer <trashphyer@pm.me>; commit and push after each item (`git push -u origin ft2-core`). No process of yours left running. Hand back at most 3 lines.
