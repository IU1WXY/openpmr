# bw-cycle: the BW key doesn't step through the filter widths (the owner at the radio, 15 Dec 2026)

Agent: pmr171-dev, Opus high (the receive filter chain). Call budget 40, hard: 12 for reading and tracing, 16 for the fix and tests, 9 for checks, 3 for the report. Never guess (a hard rule since 8 Dec 2026): every claim with its source; what you can't settle is "not known". No device: the radio is in the owner's test session; you write the radio row. Written 15 Dec 2026 by the coordinator.

## Why
The owner, testing merge 30 (main ff385bf9, fork 69d256ed): "Pressing bw button doesn't allow me to change bandwidth." The plan (`docs/button-test-2026-12-07.md` lines 36-37, `firmware/uikeys/uikeys.c:23`): BW press = the next filter, BW hold = the Spectrum panel. The coordinator's test at 02:54 UTC, FM at 150.05 MHz, BW pressed four times over the link (KEY 0x13 down then up, `KEY_DONE` each time), STATE's filter width after each: 1400 before, then 500, 500, 500, 500: one step, then stuck, never wrapping round.

## Start
Worktrees `/home/user/Work/pmr171-wt/bw-cycle` and its `uhsdr/` (branch `bw-cycle` in both, from local master ff385bf9 and fork 69d256ed). Read by search: what `NEXT_FILTER` calls (uikeys to the fork), UHSDR's filter path chain in `audio_filter.c` (around 1046-1083: "the next applicable path after the current one"), `screen-diffs` part 2's change (a mode with no remembered path gets its own default: `docs/reports/screen-diffs.md` § Part 2), which paths each mode (LSB, USB, CW, AM, FM, DIGI) may use and which are enabled by default, and what the stock's BW does per mode (`docs/stock-firmware.md`, search BW or filter).

## What to do
1. The cause with file:line: why the cycle stops at 500 Hz in FM, and what it does in LSB, USB, CW, AM and DIGI from each mode's default (a host test per mode that presses BW enough times to come back round).
2. Fix: BW steps through every width the mode offers, narrow to wide or as the stock orders them (say which, with the source), and wraps round; the width shown on the screen, in STATE and in the pushed SETTING follows each press; a remembered width per mode is kept as today. Host tests, each failing with the fix taken out.
3. The radio row for the coordinator: at 14.074 USB, 3.503 LSB, 7.030 CW and 146.520 FM, BW pressed until it comes round, the widths in order.
4. Checks: the host tests you change, then one `tools/build-uhsdr.sh firmware-pmr171` (rc 0, warnings at most 36, layout ok, bank 1 free). The coordinator's merge check runs the full set. Never run a script of the main checkout.

## Leave alone
The encoder press and the tuning step (`enc-step`, running), the band path, TX and its protections, calibration and the serial EEPROM, `STATUS.md`, `README.md`, `CHANGELOG.md`, `docs/public/`, `vendor/`, `swd/`. A new fork call the panel can reach gets a stub in `tools/panelsim/main/stubs.c`. Scratch under `$CLAUDE_JOB_DIR/tmp/bw-*`.

## Report
`docs/reports/bw-cycle.md`, at most 20 lines. Commit identity trashphyer <trashphyer@pm.me>; plain one-line commit messages, no trailers; commit and push in both repositories (`git push -u origin bw-cycle` the first time in each). No process of yours left running. Hand back at most 3 lines, naming every check not run.

## Part 2 (15 Dec 2026, the coordinator: the owner's answer)
Part 1 (`docs/reports/bw-cycle.md`, main 4e78a058, fork cb268f31) steps every width narrow to wide and wraps, but SSB and DIGI take 31 presses to come round. The owner, asked whether a BW press should open the width so the knob turns it either way and another press closes it, like the step: "yes to your bw button question". Call budget 25 more, hard: 4 for reading, 13 for the change and tests, 6 for checks, 2 for a `## Part 2` (at most 6 lines).
1. BW press opens the filter width on the screen (shown as the step's underline is, or the way the panels show a value being turned: say which and why); the knob then moves one width per detent, up or down, through the same list as part 1, stopping at the ends or wrapping as the stock did (`docs/stock-firmware.md:186`: say which); BW pressed again, or a few seconds with no turn (the time the code uses elsewhere for such a timeout, if any), closes it. BW hold still opens the Spectrum panel. While it is open the knob doesn't tune.
2. The link and the app: unchanged (they set a width directly); STATE and the pushed SETTING follow each detent.
3. Host tests (press, turn both ways, the ends, close by press and by time, hold), each failing with its line taken out; the radio row updated. Checks as part 1 (your tests, one firmware-pmr171 build). Commit and push in both repositories.
