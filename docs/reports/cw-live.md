# cw-live: why the radio read no Morse from nine signals

25 Dec 2026, branch `cw-live` from `batch-11` (57f44ec8d). Receive only. Recordings, texts and scripts stay on the computer (`~/.local/state/openpmr/cw-live/`).

**Result.** The radio reads Morse, W1AW's callsign included, once two faults are out of the way: the test runner put the dial 47 Hz low, and the CW filter does not pass this radio's CW pitch of 1500 Hz. The first is mended in the runner's copy. The second is mended in code (be3de6af7) and has not run on the radio yet. No fault was found in the decoder. W1AW's scheduled code practice on 3.5815 and 7.0475 MHz was not heard.

## On the radio, 57f44ec8d, 25 Dec

| UTC | What | Pitch | Strongest tone near the pitch, over the noise in 1 Hz | Radio | Our decoder on the recording | fldigi 4.2.06 |
|---|---|---|---|---|---|---|
| 02:35 | Eight peaks, dial 47 Hz low, 30 s | both | nothing stands out but one, at 800 Hz | 0 or 1 letter | 0 or 1 | 0 |
| 03:04 | WWV 5.000 MHz, a carrier, 8 s | 750 | 31 dB at 748.0 Hz | - | - | - |
| 03:04 | W1AW practice, 3.5815 MHz, 120 s | 750 | 2 dB: none | 4 letters, noise | 4 | 0 |
| 03:06 | W1AW practice, 7.0475 MHz, 120 s | 750 | 6 dB: none | 1 | 0 | 0 |
| 03:22 | **W1AW/1 calling CQ, 3.5280 MHz, 40 s** | 750 | 33 dB at 748.0 Hz | **34, W1AW 4 times** | 32, W1AW 4 times | 14, no W1AW |
| 03:25 | A station calling CQ, 3.5110 MHz, 40 s | 750 | 29 dB at 751.0 Hz | 24: CQ 3 times, DE, its call 3 times, PSE K | the same text | 13 |
| 03:35 | The same station in a contact, 60 s | 750 | 26 dB at 751.0 Hz | **54** | 54 | 2 |
| 03:36 | The same station, 60 s | **1500** | 24 dB at 1503.5 Hz, outside the filter | **0** | 0 | 0 |

- Radio against our decoder on the recording: 4 edits over 46 characters, 0 over 32, 10 over 89. fldigi read too little of these to count errors against, so there is no error count against an outside text yet.
- Five more peaks at 03:21 to 03:25 (three on 40 m, one each on 80 and 20 m) gave no text in any of the three. W1AW/1 had no tone left at 03:34.
- CHU on 3.330 and 7.850 MHz was not heard. Whether W1AW was sending its practice, or this antenna did not hear it, is not known.
- Six lines from 220 to 338 kHz, tried 400 Hz above as aeronautical beacons, gave no text. What they are is not known.

## The runner's frequency

- Broadcast stations in this image's squelch row (01:50 UTC) read 40 to 60 Hz under their channels, WWV 47 Hz under: half of a spectrum bin (93.75 Hz).
- Cause: `Pmr171Spectrum_Read` puts the dial on point 255 of 512; the runner counts it midway between 255 and 256. A peak "put on the dial" was heard at 797 Hz, at the edge of the filter (300 to 800 Hz) and past the 40 Hz off the pitch the decoder is made for.
- `cwm.py` adds the half bin; both stations then came within 2 Hz of the pitch. `b11-run/rx.py` itself is not changed: its CW, PSK31 and RTTY rows still dial 47 Hz low.
- The web page places the points as the runner did, so its scope should show stations half a bin low. Read in the code only: not measured, not changed.

## The filter

- The CW pitch (setting 80) is 1500 Hz, not the default 750, in every saved snapshot since 23 Dec. Who set it is not known. A station on the dial is heard at the pitch, and the decoder listens there.
- The filter in use is path 14, 300 to 800 Hz. The 300 and 500 Hz paths end at 1200 Hz at most.

## Mended (be3de6af7)

A CW filter path that doesn't pass the pitch with 50 Hz to spare is replaced by the "Custom" path's FIR, as wide and centred on the pitch (`afx_cw_edges`, `Pmr171Afx_SetEdges`), and set again when the pitch changes. The scope's passband and the S-meter's band follow. The 500 Hz paths at pitch 750, and other modes, are as before.

- `test_cwfilt`: 32 CW paths, pitches 400 to 2000 Hz: 2,595 checks, 0 failed; without the follow line 439 of 2,117 fail. `test_afxbp`: 40, 0 failed. ARM syntax, 747 files: one error, the missing `js8_tables.c`, which the full build makes.
- For review: at pitch 750, six choices change (300 Hz at 500, 550, 600, 900 or 950 Hz, and 1.8 kHz at 1.7 kHz). The filter's name still gives its old middle. "Custom" keeps the user's edges, so it can still miss the pitch, and nothing says so: the one case found left.

## The radio's link

At 03:30 UTC the radio closed the session in the middle of a row, and again in the check after it, with the computer's load at 16 to 29. The cause is not known. Pitch, dial and mode, left as that row had them, were put back at 03:34; TX lock stayed on.

## Next

1. W1AW's bulletin: the unit `openpmr-cwm-w1aw` runs at 04:00 UTC and puts the radio back by itself (`livem-w1aw.log`); `kread-w1aw.txt` gets the comparison. Bring its row in here.
2. Firmware build: `fwrx cw-live test_cwfilt test_afxbp`. Then `python3 tools/panelsim/check.py`, not run yet: a merge check was running each time.
3. On that build: a station that reads at 750 Hz, again at 1500 Hz.
