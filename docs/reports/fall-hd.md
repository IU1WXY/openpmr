# A sharper waterfall: the receiver's I/Q to the app (fall-hd, 28 Dec 2026)

Branch `fall-hd`, on `look-waterfall` (#477) with `master` merged in (no conflicts). Part 1, what to send, is built and tested on the computer. Parts 2 and 3, the app's own spectrum and the clips, are at the end, on branch `fall-hd-app`. No radio was used.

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

# The app's part (branch `fall-hd-app`, 28 Dec 2026)

**First, a fault in part 1**: the radio refuses the request that switches the I/Q on. `oproto_decode` takes SUBSCRIBE for streams 1 to 6 only (`firmware/oproto/oproto.c` line 626, `OPS_GPS`; it should be `OPS_IQ`), and `pmr171/pmr171/oproto.py` line 609 says the same. `web/oproto.js` had it too and is mended here. With the firmware as it is on `fall-hd`, the app gets an error and keeps the 512 points. The tests of part 1 call the handler past that check, so none failed. This job changes no firmware: the one line, and a shared vector for it, are still to do.

## Built
- **`web/iq.js`**: each line of the screen's own pixels is worked out from the samples. A look is an 85 ms Hann window (43 ms at 48 kHz wide on a small screen, 171 ms on the FT8 and JS8 pages), at least two a line. Each bin's power goes to the pitch and the moment it came from (reassignment: Kodera 1978, Auger and Flandrin 1995), so a carrier is one or two pixels wide whatever the window. Zoomed in, half of the picture is the plain look, or the noise turns to threads.
- It runs in a worker, or in the page where there is none. The last 21.5 s of samples are kept (4 MB), so after a zoom the whole picture is worked out again, newest lines first. What a zoom uncovers shows blurred until then.
- **One owner of stream 7** (`Hub`): asked for while a picture is on the screen, let go 2 s after. The FT8, JS8, text and CW pages ask for the receive audio only when the I/Q hasn't come in 2 s.
- **`web/fall.js`**: such a line goes on the screen as it is, and the picture moves by whole pixels, the same number each frame (60 lines a second at 2 or 3 pixels to a CSS pixel; it was 48 with a blur between). That is 30 or 20 CSS pixels a second where 24 was asked for. Up to 3 real pixels; a slow screen steps down to 2, then 1.
- The dB scale is the radio's: the app compares the power of its own spectrum with the radio's points.
- **`web/zoom.js`**: 48 to 3 kHz by two fingers, the wheel, or + and -, about the pointer; 0 goes back. One finger dragged sideways tunes. It starts 24 kHz wide with the dial in the middle.
- While the radio sends, on Bluetooth and with older firmware: the 512 points, as before. They can be zoomed too, and stay soft.

## Tests, on 57d641990
`web/test`: iq, zoom, fall, ft8-dash, js8-dash, cw-dash, text-dash, oproto, pages, shell, look: 99 passed, 0 failed. The whole folder was not run (the merge check does). The app page also ran in Chromium with made-up I/Q through the real link, decoder and worker. No radio, no build. The tests found three faults, mended in e20a243a1: a noise level slow to settle, a picture that stood still after going back to 512 points, and old lines wiped too early by a fast zoom.

## Speed (laptop, i5-8365U, load 0.7 to 2.7, software drawing)
- The page: 60 frames a second at 2x and 3x with none late; at 1x the browser gave 50, 1.8 % late. Script 0.3 to 0.6 ms a frame. The worker: 3 to 6 % of a core, 36 % while a zoom is worked out again. Page memory 58 MB, the same as with 512 points; the worker's own was not measured.
- One look: 0.34 ms at 4096 points, 1.0 at 8192, 1.6 at 16384. A phone, and a real graphics chip: not measured.

## The clips (made-up signals; in the owner's `look-mock/v4/`, not in the repository)
`before-after-512.png` is the 512 points beside the new lines, same signals, same moment. The clips are the radio page in three looks, a phone upright and the FT8 page. Noise goes through a real window and transform; the older clips drew it as smooth blobs. The phone's key pads are folded away: with them open its waterfall is about 50 CSS pixels high.
`hd-night` was looked at after encoding: sharp at 24 kHz and zoomed in, and the sides are filled on the way back out. The other five were still being filmed at 20:22 UTC; only their stills were looked at. Zoomed in, the noise shows as short threads, not as grain.

## Still not sharp
- **FT8 tones are tight**: at the page's 5 CSS pixels a second a tone lasts 0.8 of one, so its steps show as a fine zigzag. At twice the speed on a taller strip each step is plain (`hd-ft8-taller`): the owner's choice, the page is unchanged.
- **At 3 kHz wide** a voice's upper harmonics smear where the pitch glides fast. **CW** dots have short bars at their edges, from the keying itself.
- **Bluetooth, older firmware and the app's demo**: 512 points, 94 Hz each, soft.
- Weak signals through the real receiver, its AGC and its spurs: not known until the radio run.

## Next
1. `fall-hd`: `OPS_IQ` in `oproto.c` line 626 and `Stream.IQ` in `oproto.py` line 609, with a shared vector, before its build.
2. The radio run, receive only, also shows: asked once, fine lines within 2 s, no jump in the levels; a known station under the dial's line; the FT8, JS8 and CW lines at the decoded pitch; the cable pulled and put back; Bluetooth.
3. To look up for SDR++, SDRangel and OpenWebRX (needs the internet): transform length, window, overlap, lines a second, averaging or peak hold, how a bin becomes a pixel, whether a zoom works out a longer transform or stretches, the default dB range, the licence. Nothing here is copied from them.
