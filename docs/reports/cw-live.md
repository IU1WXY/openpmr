# cw-live: why the radio read no Morse from seven signals

25 Dec 2026, branch `cw-live` from `batch-11` (57f44ec8d). Receive only. Recordings, texts and scripts stay on the computer (`~/.local/state/openpmr/cw-live/`).

**Result.** One fault is certain and mended in code: the radio's CW filter did not pass its CW pitch, so no station on the dial could reach the decoder. It is not shown to be the only cause: with the pitch at 750 Hz, inside the filter, the radio still gave 0 or 1 letter a peak. In the recordings measured so far no tone stands out at the pitch. Whether any peak was Morse is not known.

## The filter

- The CW pitch (setting 80) is 1500 Hz, not the default 750, in every saved snapshot since 23 Dec. Who set it is not known. A station on the dial is heard at the pitch (`txc_cw_rx_offset`), and the decoder listens there.
- The filter in use, read on the radio, is path 14: 500 Hz wide around 550 Hz, so 300 to 800 Hz. The 300 and 500 Hz paths have fixed middles from 500 to 950 Hz and end at 1200 Hz at most.
- On the radio, the decoder's own noise level was 23 to 40 dB lower at 1500 Hz than at 750 Hz, on the seven peaks compared.

## The rest of the path, from the code

- The runner puts the peak on the dial, which is right; CW has one side (USB); the decoder is on; its text is read from stream 4, the right one. Its peak frequency was 47 Hz low (below).
- The decoder needs six marks and gaps to find the speed, then waits 16 dits or 1.2 s, the longer. 15 s is enough if the station sends in it.
- Block 88 and noise cut on are the defaults: the new decoder ran, not the old threshold one.

## On the radio, 02:35 to 02:48 UTC, 57f44ec8d

Nine peaks, the best eight heard for 30 s at each pitch, the best two again for 60 s, 20 recordings. All put back: pitch 1500, dial, mode, squelch 12, TX lock on.

| Peak, kHz | Over the noise | Radio at 1500 Hz | Radio at 750 Hz | Tone near the pitch at 750 Hz | Our decoder on the recording at 750 Hz |
|---|---|---|---|---|---|
| 7029.24 | 23 dB | 0; 60 s: 0 | 1 letter; 60 s: 1 | +4 dB: none | 1 letter |
| 7028.42 | 15 dB | 0; 60 s: 0 | 0; 60 s: 1 | +3 dB: none | 0 |
| 7045.76 | 14 dB | 0 | 1 | +3 dB: none | 0 |
| 14047.84, 14043.02, 7043.67, 14039.84, 14043.79 | 11 to 6 dB | 0 | 1, 0, 0, 0, 0 | not read yet | not read yet |

For scale, made-up Morse through the same script showed a tone of +32 dB and was read. The tone measure is over the middle of the 200 Hz around the pitch.

## Known signals, 03:02 to 03:10 UTC, 57f44ec8d

- **The runner's frequency was 47 Hz low.** Broadcast stations found in an earlier row of this image (01:50 UTC) read 40 to 60 Hz under their 10 kHz channels, and WWV on 5.000 MHz 47 Hz under. That is half of a spectrum bin (93.75 Hz). `Pmr171Spectrum_Read` puts the dial on point 255 of 512, not in the middle between 255 and 256, where the runner counts it. A station it "put on the dial" was then heard at 797 Hz, at the filter's edge (800 Hz) and past the 40 Hz the decoder is made for.
- **The CW offset is right.** WWV on 5.000 MHz with the dial on it, pitch 750: a tone at 748.0 Hz, 31 dB over the noise in 1 Hz.
- **W1AW's code practice was not heard**: 120 s on 3.5815 and 120 s on 7.0475 MHz at pitch 750, 60 s on 3.5815 at 1500. No tone that stands out (+2 and +6 dB in 1 Hz), radio 4, 1 and 0 letters, fldigi 0. CHU on 3.330 and 7.850 MHz was not heard either, so whether W1AW was sending is not known.

## Mended (be3de6af7)

A CW filter path that doesn't pass the pitch with 50 Hz to spare is replaced by the "Custom" path's FIR, as wide and centred on the pitch (`afx_cw_edges`, `Pmr171Afx_SetEdges`), and set again when the pitch changes. The scope's passband and the S-meter's band follow. The 500 Hz paths at pitch 750, and other modes, are as before.

- `test_cwfilt`: 32 CW paths, pitches 400 to 2000 Hz: 2,595 checks, 0 failed; without the follow line 439 of 2,117 fail. `test_afxbp`: 40, 0 failed. ARM syntax, 747 files: one error, the missing `js8_tables.c`, which the full build makes.
- Not done: a firmware build, panelsim (its settings check and a stub changed), and any run of the mend on the radio.
- For review: at pitch 750, six choices change (300 Hz at 500, 550, 600, 900 or 950 Hz, and 1.8 kHz at 1.7 kHz). The filter's name still gives its old middle. "Custom" keeps the user's edges, so it can still miss the pitch.

## Next

1. `results.txt`: `chain2.sh` is reading the other recordings with our decoder, then all of them with fldigi. fldigi has read none yet. Fill the table from it.
2. With the frequency mended in the runner's copy (`cwm.py`): beacons and the CW bands again, then W1AW's bulletin at 04:00 UTC.
3. Firmware build and panelsim through the queues, then this row again at 1500 Hz.
