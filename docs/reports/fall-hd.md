# A sharper waterfall: the receiver's I/Q to the app (fall-hd, 28 Dec 2026)

Branch `fall-hd`, on `look-waterfall` (#477) with `master` merged in (no conflicts). Part 1 of the brief, what to send, is built and tested on the computer. **Parts 2 and 3, the app's own spectrum and the clips, are not started**: the waterfall looks the same as before until they are. No radio was used.

## Decided: the I/Q itself, not a larger FFT in the radio
| | I/Q, 48 kHz (built) | 4,096-point FFT in the radio |
|---|---|---|
| Fineness | the app's choice, by zoom: 11.7 Hz a bin at 4,096 points, 5.9 at 8,192, 2.9 at 16,384 | fixed at 11.7 Hz |
| Cable | 197,200 B/s, whatever the app draws | 4,096 B a row: 82 KB/s at 20 rows a second, 197 KB/s at 48 |
| RAM | 21.9 KB ring, 2 KB more in the USB buffer | 32 KB for the samples alone, as floats, and the same again if it can't work in place |
| Main loop | copies and a checksum | a transform for each row, in one piece |
| Also gives | overlap, window and zoom without a new image; FT8, JS8 and CW pages can use it | one picture |

Bluetooth keeps the 512 points: it carries 11,520 B/s. The firmware has no LAN port yet (its link has two ports, USB and Bluetooth), so only USB carries the I/Q today.

## Built
- **The stream** (`firmware/oproto/opiq.[ch]`, 7c0daa93d): message 0xDC on stream 7, second capability word bit 9 (claimed in the coordinator's list). 224 pairs a frame, 214.3 frames a second, 920 bytes each.
- **Weak signals in 16 bits**: each block of 32 samples has its own scale, up to 256 times. In the test a tone of 0.3 of a 16-bit step stands 46 dB over what the rounding adds.
- **Where it is taken**: after the I/Q correction and before the shift to the dial, so its middle is the local oscillator, 12 kHz off the dial. Each frame carries that frequency.
- **Replies come first**: a frame goes out only when the largest reply (1,032 bytes) still fits beside it, and after the receive audio. The radio never waits for the host; with nobody reading, whole frames are lost and counted.
- **The USB buffer went from 2,048 to 4,096 bytes** (`usbd_cdc_if.c`). The radio starts a load every third USB frame, 3 ms. The old buffer held one I/Q frame beside a reply, about 211 KB/s by calculation against the 197 KB/s needed. Now three go in a load.
- **The checksum** works four bits at a time instead of one. Same results on all 356 shared vectors.
- **While sending** nothing goes out and what waited is dropped. The receive code that fills the ring doesn't run then. No TX path is changed.
- **A flash backup** pauses it, as it does the receive audio.
- **Protocol text**, the same message in `web/oproto.js` and `pmr171/oproto.py`, shared vectors, and `tools/record-iq.py` (8b25a58cb).

## Cost
- RAM: 21,920 bytes and 2,048. The map of another branch's build today (499586495) has 91 KB between the end of `.bss` and the top of RAM, which the stack shares. The stack's own need is not known; the build's checks and the radio's stack reading settle it.
- Flash: 844 bytes for `opiq.c` at -O2, plus the glue, not measured.
- Audio interrupt: 2,000 instructions a block at most, counted in the compiled code (18 and at most 40 for each of 32 pairs), 1,500 blocks a second. That is 3 million a second on a 400 MHz core. The time it takes is not measured.
- Main loop: not measured. The ring holds 107 ms; the longest pass measured on Aram's radio was 83 ms with FT8 open and 153 ms once as FT8 closed (`cpu-idle.md`), so a gap can happen there.
- Cable beside it: receive audio 24.5 KB/s, 512 points at 30 a second 16 KB/s, the USB sound card on its own endpoints. Together with the sound card at full rate: not measured.

## Tests, on 8b25a58cb
`test_opiq` 23 checks, `test_streams_glue` (its new I/Q rows), `test_restart_glue`, `test_helloack_glue` and its receive-only twin (112 each), `test_oproto`: 0 failed. `pmr171/tests/test_oproto.py` 29 passed. `web/test/oproto.test.js` 23 passed; the whole `web/test` folder ran just before the last one-word mend to that file, 978 passed and that one failed. `record-iq.py --check` passed. ARM syntax: 45 files, 0 errors. The commit between, c0c9b6316, fails three tests (counts and a byte field in the tests); 8b25a58cb mends them.
Firmware build: queued, not seen.

## What the radio run must show (receive only)
1. `cpu` line before, then `python3 tools/record-iq.py /dev/ttyACM0 60 band.cf32`: `lost` 0, `bad_checksums` 0, about 197,000 bytes a second, the shift seen.
2. The `cpu` line during it: free time, the longest audio block (under 667 us), the longest pass.
3. The same with FT8 open, and while the scope is drawn at its widest.
4. In the file: a known station on its right side and frequency. That proves I and Q aren't swapped and the centre is right.
5. The floor of a quiet band in the file against the rounding.
Real I/Q stays on the computer, outside the repository.

## Next (a fresh job, on this branch)
1. `web/iq.js`: a class that takes IQ bodies and gives rows `{ centre, span, db }`, run in a worker, or in the page where there is none. Zero the gaps by the counter. 4,096 points for a view over 24 kHz, 8,192 to 12 kHz, 16,384 under it; about 47 rows a second; Hann or Blackman-Harris. Take out each block's mean (the oscillator's own line at 12 kHz off the dial). Per pixel, the larger of the mean power and the peak less 3 dB: noise gets even, a carrier stays.
2. One owner of stream 7 for all pages, as `share` in `fall.js` is for stream 5: asked for while a picture is on the screen, let go 2 s after.
3. `fall.js`: rows marked fine skip `calm()`, which makes the blobs; `fit()` stops at 2 pixels a point, let it use 3; `pace()` steps down 3, 2, 1. Measure the frame time at 1x, 2x and 3x first; WebGL only if the canvas misses 60 a second.
4. View: 24 kHz around the dial to start with, all of it real. The radio's 512 points at 48 kHz wrap round: a quarter of them, at one end, belong to the other end. At 48 kHz the I/Q's own middle is the picture's, and the dial line stands off it. Clamp the view to the centre plus and minus 24 kHz.
5. Zoom to 3 kHz by pinch, wheel, and + - 0 keys, about the pointer. One finger dragged sideways tunes, two zoom. A click after a drag does nothing.
6. `AudioFall`: the same rows for the FT8, JS8 and CW pages, 16,384 points.
7. Made-up I/Q through `iq.js`, the same signals at 512 points beside it, the clips at 2x in `look-mock/v4/`, and the comparison with SDR++, SDRangel and OpenWebRX. None of it is looked up yet.
