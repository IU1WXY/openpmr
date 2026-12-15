# sideband-free: every mode on USB or LSB, the user's choice; USB the digital modes' default (firmware)

Agent: pmr171-dev, Opus high (the encoders' TX audio follows the sideband). Call budget 50, hard: 12 for reading and tracing, 26 for the code and host tests, 9 for checks, 3 for the report. Checks: the host tests for the files you change and one `tools/build-uhsdr.sh firmware-pmr171` build (rc 0, warnings at most 36, layout ok, bank 1 free); the coordinator's merge check runs the rest. No device. Never guess (a hard rule since 8 Dec 2026). Written 15 Dec 2026 by the coordinator.

## Why
`CLAUDE.md`, the owner, 15 Dec 2026: "people need the ability to change the sideband if they choose to. I've said this already, USB as default is perfect though." Today the radio's Mode row (`settings.c:29` by search) ties FT8, FT4, JS8, WSPR and Olivia to USB, and picking LSB on FT8 left FT8 for plain LSB (`docs/reports/app-strip.md` line 11, radio-check-15 by search); `mode-row-push` (merged) locked the app's Sideband on those modes. The app side is done in the app's own job (`nav-merge`); this job is the radio's.

## Start
Worktrees `/home/user/Work/pmr171-wt/sideband-free` and its `uhsdr/`, branch `sideband-free` in both (master df1c5c91, fork bdbb13ef). Read by search: the Mode row and how each digital mode sets its demodulator and sideband; how STATE_SET, SET_VALUE, CAT and the MODE key set the sideband; the decoders and encoders (`firmware/ft8`, `firmware/js8`, `firmware/decrx`, WSPR, Olivia, the TX encoders) and where audio orientation matters; `decoders-own`'s RTTY rule (polarity follows the sideband) on branch `decoders-own`.

## What to do
1. **Design, stated in the report first**: picking LSB keeps the mode; the passband sits below the dial on LSB and above it on USB; the decoders and encoders follow the sideband, so what goes on air is the standard signal in either sideband (tones in their normal order), and what is decoded is the same text. Say where that rule lives (one place) and which modes it covers.
2. The firmware: every mode's sideband settable by every way in (MODE key, the Mode row, STATE_SET, SET_VALUE, CAT), USB the default each time a digital mode is chosen fresh, the user's last pick per mode kept; the Mode row stays on the mode when the sideband flips; the pushed SETTING and STATE carry both.
3. Host tests per mode and sideband: decode of a generated signal heard on LSB; the encoder's tones on LSB land at the right audio frequencies and order; the Mode row and sideband after each way in; each fails with its key line taken out.
4. Radio rows for the coordinator (receive only): FT8 on 14.074 with LSB picked (the passband below the dial: tune to 14.077 LSB to hear the usual signals and decode them), back to USB.

## Leave alone
The app (`nav-merge` does it), the band path and the TX rules and protections, calibration and the serial EEPROM, `STATUS.md`, `README.md`, `docs/public/`, `vendor/`, `swd/`. A new fork call the panel can reach gets a stub in `tools/panelsim/main/stubs.c`.

## Report
`docs/reports/sideband-free.md`, at most 20 lines. Commit identity trashphyer <trashphyer@pm.me>; commit and push after each item in both repositories (`git push -u origin sideband-free`). No process of yours left running. Hand back at most 3 lines.
