# cw-live: why the radio read no Morse from seven signals

25 Dec 2026, branch `cw-live` from `batch-11` (57f44ec8d). Receive only. Recordings, texts and scripts stay on the computer (`~/.local/state/openpmr/cw-live/`).

## Found on paper

- **The filter (the radio's path to the decoder).** The radio's CW pitch (setting 80) is 1500 Hz, not the default 750, in the run's own snapshot and in every saved snapshot since 23 Dec; who set it is not known. A station on the dial is heard at the pitch (`txc_cw_rx_offset`), and the decoder listens there (`Pmr171TextRx_Cw`). The CW default filter is 500 Hz wide, and the 300 and 500 Hz paths have fixed middles from 500 to 950 Hz (`FilterPathInfo`), so they end at 1200 Hz at most. With one of them the station is outside the filter: it can't be heard or decoded. Which filter the radio was on in that run was not logged, so this is the likely cause, not a proved one, until the radio run below.
- **The runner.** Right: the station goes on the dial, CW has one side (USB), the decoder is on, and its text comes on the link's stream 4, source CW, which the runner counts. A peak is placed to about half a spectrum bin (47 Hz). The decoder's own filter is about 30 Hz each side at 25 WPM, opening to 40 Hz for a station off the pitch, so a badly placed peak costs some signal but not 22 dB.
- **What the decoder needs.** Six marks and gaps to find the speed, then a wait of 16 dits or 1.2 s, whichever is longer. That is a few seconds of sending: 15 s is enough if the station sends in it. A steady carrier gives nothing, rightly.
- **Settings.** Block 88 and noise cut on, the defaults, so the new decoder runs, not the old threshold one.

## Mended (be3de6af7)

In CW, a filter path that doesn't pass the pitch with 50 Hz to spare is replaced by the "Custom" path's FIR, as wide as the path and centred on the pitch (`afx_cw_edges`, `Pmr171Afx_SetEdges`). It is set again when the pitch changes, from the settings or by CAT. The passband drawn on the scope and the S-meter's band move with it. The default (500 Hz at 750, pitch 750) and every other mode are as before. "Custom" keeps the edges the user set, so with it and a pitch outside those edges a station is still not heard.

`test_cwfilt` runs all 32 CW paths, read from `audio_filter.c`, at pitches of 400 to 2000 Hz through the lines of `pmr171_afx.c`: 2,595 checks, 0 failed. With the follow line put out of use, 439 of 2,117 fail. `test_afxbp`: 40 checks, 0 failed. ARM syntax over 747 files: one error, `js8_tables.c`, which only the full build makes. No firmware build, no panelsim run, and the mend has not run on the radio.

For review: with the pitch at 750, six choices change (300 Hz at 500, 550, 600, 900 or 950 Hz, and 1.8 kHz at 1.7 kHz): each missed the pitch or had under 50 Hz to spare, and is now centred on it. The filter's name on the screen still gives its old middle.

## On the radio

Not done yet: see Next.

## Next

1. `live.sh` waits for the merge check, then hears each peak for 30 s at the radio's pitch and at 750 Hz (the two best for 60 s), with the USB sound recorded, the filter path read, and the pitch put back. Log `live.log`, rows in `live-*.txt`.
2. `chain.sh` then reads the recordings with our decoder on the computer and with fldigi: `results.txt`.
3. Put the table here (peak, SNR, was it Morse, what each read) and say which cause it proves.
4. A firmware build and panelsim's settings check through the queues; then the same row on the radio at 1500 Hz.
