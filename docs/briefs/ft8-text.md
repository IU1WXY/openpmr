# ft8-text: FT8, FT4 and FT2 messages that don't come back as sent

Agent: pmr171-dev, Opus high (the message code every FT mode on the radio and in the app uses). Call budget 40, hard: 12 for reading and tracing, 18 for the fix and tests, 7 for checks, 3 for the report. Never guess (a hard rule since 8 Dec 2026): every claim with its source; what you can't settle is "not known" with what would settle it. No device. Written 15 Dec 2026 by the coordinator.

## Why
`docs/reports/ft2-core.md` line 25 (branch `ft2-core`, 3e8c769a): our ft8_lib 2.0 doesn't round-trip free text ("TNX BOB 73 GL" lists as "<...> <...> 73"), "CQ 123 K1ABC FN42" ("CQ 123 +00") or "CQ PJ4/K1ABC" ("CQ <...> "). FT8 and FT4 use the same message code, so the radio may show and send these wrong today. The owner wants every ham need met by the radio and a phone or laptop; free text and directed CQs are everyday FT8.

## Start
Worktree `/home/user/Work/pmr171-wt/ft8-text` (branch `ft8-text`; its `uhsdr/` only to read). Read by search: `firmware/third_party/ft8_lib/ft8/message.c` (pack and unpack: free text i3=0 n3=0, CQ with a number or directed CQ, nonstandard and compound calls i3=4, hashed calls), its version note, and every caller of `ftx_message_encode`/`ftx_message_decode` in `firmware/ft8/`, `firmware/js8/` and the fork's FT8 glue. Upstream: kgoba/ft8_lib's later `message.c` (the commits since our copy) and WSJT-X's `packjt77.f90` as the reference for what each message type must do.

## What to do
1. Each failing case's cause with file:line (encode side, decode side or both), and whether it shows on the radio today (what the FT8 list and the TX path do with it).
2. Fix in ft8_lib (taking upstream's fix where it exists, credited in the file and in `firmware/third_party/ft8_lib`'s notes), so these round-trip: free text up to 13 characters of the 42-character set; CQ with a 3-digit number and with up to 4 letters (CQ DX, CQ POTA, CQ TEST); compound calls with a prefix or suffix (PJ4/K1ABC, K1ABC/P, K1ABC/QRP where the format allows); i3=4 nonstandard calls and the hash shown as `<...>` only when the call was never heard. Anything the format itself can't carry, say so.
3. Host tests: each case above round-trips in FT8, FT4 and FT2's message path (`firmware/test/test_ft8.c` and the FT2 test's message set if `ft2-core` is merged when you start; otherwise FT8 and FT4, and name FT2 for the coordinator), each failing with the fix taken out.
4. Checks: the host tests for the files you change (`make -C firmware build/test_ft8 ...` and whatever links `message.c`: test_js8, test_fxrun), then one `tools/build-uhsdr.sh firmware-pmr171` (rc 0, warnings at most 36, bank 1 free). The coordinator's merge check runs the full set: don't run `make test check` or panelsim.

## Leave alone
`firmware/ft2/` and `firmware/third_party/ft2/` (`ft2-core`, waiting to merge), TX and its protections, calibration and the serial EEPROM, `STATUS.md`, `README.md`, `CHANGELOG.md`, `docs/public/`, `vendor/`, `swd/`. Never run a script of the main checkout (`~/Work/pmr171-open-source`). Scratch under `$CLAUDE_JOB_DIR/tmp/ft8t-*`.

## Report
`docs/reports/ft8-text.md`, at most 20 lines: each case's cause, the fix and its source, tests and checks, and the radio rows for the coordinator (receive only: a free-text and a directed CQ heard on air, listed right). Commit identity trashphyer <trashphyer@pm.me>; plain one-line commit messages, no trailers; commit and push after each item (`git push -u origin ft8-text` the first time). No process of yours left running. Hand back at most 3 lines, naming every check not run.
