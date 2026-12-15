# decoders-own: the CW, RTTY and PSK31 decoders rewritten as ours (kept-parts job 4, A2; phase 2, beside phase 1)

Agent: pmr171-dev, Opus high. Call budget 60, hard: 12 for reading, 35 for the code and host tests, 9 for checks, 4 for the report. Checks: the host tests for the files you change and one `tools/build-uhsdr.sh firmware-pmr171` build (rc 0, warnings at most 36, layout ok, bank 1 free, size against merge 28's); the coordinator's merge check runs the full set. The machine is shared: wait in calls of at most 280 s. Never guess (a hard rule since 8 Dec 2026): every claim with its source. No device. Written 14 Dec 2026 by the coordinator.

## Why
The owner, 9 and 14 Dec 2026: purge or rewrite every piece of the old UHSDR code. `docs/reports/kept-parts.md` row A2: UHSDR's `cw_decoder.c` (4,470 B), `rtty.c` (948), `psk_varicode` (512), `uhsdr_digi_buffer.c` (204) and `psk.c` decode on the radio; PSK31 chosen from a client showed no decode (`README.md:47`), cause not known. Ours go into `firmware/decrx` beside NAVTEX, DSC and HELL (`docs/reports/decoders-glue.md`). The TX encoders stay (with T1).

## Start
Worktrees `/home/user/Work/pmr171-wt/decoders-own` and its `uhsdr/`, branch `decoders-own` in both (main 4762befe, fork 08566dd3). Read `docs/reports/decoders-glue.md`, `decoders-mode.md`, `firmware/decrx/` (how NAVTEX, DSC and HELL are built and tested), then the four UHSDR decoders and their callers by search (sample rate, where they run: the audio interrupt or the main loop, what they print to and how the screen and the link get the text).

## What to do
1. Each decoder's inputs, outputs, settings (CW speed and its tracking, RTTY shift, baud and polarity, PSK31's AFC) and where it runs, with file:line. Why PSK31 from a client showed nothing, if the code shows it.
2. Ours in `firmware/decrx`: CW (speed tracking 5-50 WPM, a noise floor that holds in QRN), RTTY (45.45 and 50 baud, 170 and 450 Hz shift, both polarities, Baudot figures and letters), PSK31 (BPSK, AFC, varicode), behind the same glue lines so the screens and the link see the same text; the old files out of the PMR-171 build; the guard gets `RttyDecoder_demodulator`, `CwDecode_Filter_Set`, `psk_varicode`.
3. Host tests: each decoder on generated signals at SNR steps (and the old decoder's result beside it where it builds on the host), the settings each way, the text path; each fails with its key line taken out. Run time on the audio path no worse than the old (count it).
4. Radio rows for the coordinator: on-air CW, RTTY (e.g. a W1AW bulletin or a contest), PSK31 on 14.070, each against the old image.

## Leave alone
The band path and frequency apply (`bandpath-fix`), the scope (`scope-blank`), the screen and filters (`screen-diffs`), the knob (`dial-own`), the Si5351 (`osc-own`), the TX encoders and TX, calibration and the serial EEPROM, `STATUS.md`, `README.md`, `CHANGELOG.md`, `docs/public/`, `vendor/`, `swd/`. A new fork call the panel can reach gets a stub in `tools/panelsim/main/stubs.c`. Scratch under `$CLAUDE_JOB_DIR/tmp/dec-*`.

## Report
`docs/reports/decoders-own.md`, at most 25 lines: each decoder's old and new, tests and the SNR table, the build, bytes, the radio rows. Commit and push after each item, in both repositories (`git push -u origin decoders-own` the first time in each). No process of yours left running (check by session, not memory). Hand back at most 3 lines, naming every check not run.

## Part 2 (14 Dec 2026, the coordinator, after the report at fd3c8cc7)
Nothing the radio did before may be lost (the owner, 14 Dec: "We literally went backwards from the last release"; "Don't leave loose ends like that ever"). Call budget 35 more, hard: 25 for the code and tests, 7 for checks, 3 for a `## Part 2` in your report (at most 8 lines).
1. **PSK63 and PSK125** decode again, in ours, with host tests at SNR steps like PSK31's.
2. **PSK TX's characters 128-255**: sent as the old encoder sent them (the full varicode table), not '?'; a host test over all 256 against the old table's codes.
3. **The old CW decoder settings**: each one acts on ours as it did on the old (or, where it has no meaning in ours, the row is hidden and `development/hidden-settings.md` says which and why); tests per setting.
4. **RTTY polarity**: following the sideband is right as a base; if the old had a reverse setting, it still reverses on top; tests both sidebands both ways.
5. **The two keys no test catches** (`key: speed`, `key: qrn`): tests that fail with each taken out.
6. Checks: `test_textrx` and the tests for your files, one `tools/build-uhsdr.sh firmware-pmr171` build (rc 0, warnings at most 36, layout ok, bank 1 free). Commit and push in both repositories. Hand back at most 3 lines, naming every check not run.
