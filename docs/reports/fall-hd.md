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
- **The USB buffer went from 2,048 to 4,096 bytes** (`usbd_cdc_if.c`). The radio starts a load every third USB frame, 3 ms. The old buffer held one I/Q frame beside a reply, about 211 KB/s by calculation against the 197 KB/s needed. Now two go in a load (three until the mend below).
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

## The mend (28 Dec 2026, 0dbe866d3 and 8f6e33324)
Master is merged in (c8fb5aff9, 35 commits, 6 conflicts, both sides kept).
1. **Nothing could start the I/Q.** The radio's parser refused SUBSCRIBE past stream 6 (GPS), so the request got ERROR 3; `oproto.py` and `web/oproto.js` stopped there too. The first job's tests began after the parser. All three now go by the end of the list of streams. Shared vectors: the request, stream 0, and the one past the last. The new tests send the client's bytes through decoder, parser and answer to the first 0xDC message: `test_streams_glue` (`test_wire`) and `pmr171/tests/test_record_iq.py`. Both failed on the old parsers.
2. **Who has it.** The receive-only build has bit 9 and gives the I/Q (the same test, built as `test_streams_rx`). Bluetooth, and a build without the receive audio (`test_streams_noaudio`), have no bit and answer rate 0. A radio from before the I/Q answers ERROR 3. `record-iq.py` looks at the bit first and says so. A client that never asks gets none.
3. **The desktop app's hub** (`hub.rs`) took an I/Q frame for an answer when its number matched a waiting request's, and gave it to that client alone: a hole in everyone else's picture. Now it goes to all, as SPECTRUM does.
4. **After sending.** The frame half filled at the key-up went on with samples from after it, with no sign of the break; and in split, the first frame afterwards could carry the TX dial's frequency. Now that frame is dropped, one number is skipped, and the middle stays the receiver's.
5. **Room for replies.** The I/Q left room for the largest reply (1,032 bytes), but the sound and a spectrum row could then take it: 577 bytes left at the worst in the test, and a reply that doesn't fit is dropped. It leaves 2,080 now: 1,631 at the worst, with every frame of all three streams through and the main loop held up 60 ms each second.

Each mend was taken out in a copy and its test failed: 12 broken copies in C, Python and JavaScript, one in Rust.

Read, and nothing found wrong:
- **Who sends through the USB buffer**: the link, the stock CAT and the FT-817 commands, each only when the whole frame fits, all from the main loop. No log or updater writes to it by another way. Full, a frame is dropped and nothing waits. The interrupt only takes; in the linked image each byte is stored before the pointer that shows it. The stock CAT waits up to 20 ms when under a quarter is free, 1,024 bytes now instead of 512.
- **The checksum** equals the old one on every length from 0 to 1,100 at 8 addresses (`test_oproto`).
- **Memory**: ring and buffer are in the 512 KB at 0x24000000 (D1), none in D2 or in a region with its own cache rules, and USB runs without DMA. The build of 405b18f67 leaves 67,276 bytes between the end of `.bss` and the top, which the stack has; how much the stack uses is not known.
- **While sending** the receive processor doesn't run, so nothing is worked out, and the main loop hands over none. What was in the USB buffer at the key-up, two I/Q frames at most, still leaves, by calculation within two loads (6 ms).

Tests on 0dbe866d3: `test_streams_glue`, `_rx`, `_noaudio`, `test_oproto` (163 good vectors, 200 bad), `test_opiq` 23, `test_helloack_glue` and `_rx` 112 each, `test_restart_glue`: 0 failed. `test_oproto.py` and `test_record_iq.py` 34 passed. `web/test` 993 passed. The hub's 58 tests passed with `rustc` on a copy without the window's commands; `cargo test` itself is not run. ARM syntax, both builds: 45 files, 0 errors. Firmware builds: queued, not seen.
For the radio run, besides the list above: first that SUBSCRIBED says 214, then one key-up during a recording, the owner's rules for it kept: one frame lost there, and none sent until it ends.

# The app's part (branch `fall-hd-app`, 28 Dec 2026)

The request that switches the I/Q on was refused by the radio's parser when this was written; the mend above has it.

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
1. Done (the mend above).
2. The radio run, receive only, also shows: asked once, fine lines within 2 s, no jump in the levels; a known station under the dial's line; the FT8, JS8 and CW lines at the decoded pitch; the cable pulled and put back; Bluetooth.
3. To look up for SDR++, SDRangel and OpenWebRX (needs the internet): transform length, window, overlap, lines a second, averaging or peak hold, how a bin becomes a pixel, whether a zoom works out a longer transform or stretches, the default dB range, the licence. Nothing here is copied from them.

# Brought level with master, one pull request (29 Dec 2026)

`fall-hd` (82750a219), `remote-link` (a600e0048) and `master` (716206f64) are merged into `fall-hd-app`: 73fe8d9ee, 270af5a6b, 813eb7ee8. Master's own merge had no conflicts. Where both sides had changed the same lines, both were kept:
- `web/app.js`, a click on the picture: this branch's drag and tap stay, and they now say who tuned (`by`), as master's click did.
- `web/oproto.js`, SUBSCRIBE's check: by the list of streams, as in the radio.
- `CHANGELOG.md`, `docs/protocol.md` section 2 items 1 and 2, `firmware/Makefile`'s list of tests: both texts, joined word by word.
- `firmware/oproto/oproto.c`, who sends which message: the I/Q and the development messages.
- `pmr171_oproto_glue.c`, the second capability word, in two places: by link kind, then the development bits and the HELLO check.
- No conflict, but broken by the merge: `test_usbq` didn't build with the new call. Mended (30d17c8ee).

No message number or capability bit is used twice (109 messages, 21 and 10 bits; compared by script in C and JavaScript). `tools/devpeek-secrets.txt` names the I/Q (3a1f1a2ff); only a build shows that the list is complete.

## A device linked through the app at home
- It isn't told of the I/Q (the hub takes bit 9 out of its greeting), its request for stream 7 is refused there and never reaches the radio, and no I/Q frame goes on its line. The code was right already; the test is new (`the_iq_stays_at_home`).
- So its page draws the 512 points and never asks: over a minute of made-up rows, no request (test in `fall.test.js`).
- **Mended (644fe154a)**: its FT8, JS8, CW and text pages would have asked for the radio's sound every 10 s to draw from. Over the line, sound comes only when Play is pressed. The test failed before.
- The connector for Dashboard asks for streams 1 to 5 only, by its code; nothing changed there.

## The two lost frames of 12,854
- They are next to each other, 58.74 s into the recording: one stop, not two. The radio's ring holds 23 frames (107 ms), so nothing left it for about 112 to 121 ms.
- **What stopped it is not known.** Either the radio's main loop was away that long (150.6 ms is its longest since that start, reached before the recording, so the counter can't tell), or the computer read too late. The settings save comes 10 s after a change, so it doesn't fit.
- It isn't the order of sending: replies, then the sound, then the I/Q, then the 512 points, each only as a whole frame. The I/Q waits in the ring while the 4,096-byte buffer has under 3,000 bytes free, and two frames go in a load of 3 ms where 0.64 are made.
- The radio now keeps the longest time the main loop stayed away while the I/Q runs, beside the count of lost frames (30d17c8ee): 107 ms or more with a loss is the main loop, less is the cable or the computer. The ring wasn't made larger (912 bytes a frame) before that is known.

## What the picture does at a lost frame (644fe154a)
Two faults, both found on made-up signals and mended:
1. Beside a carrier 85 dB over the noise, one lost frame lit the whole line: up to 63 dB too bright. Up to 4 lost frames (19 ms) are now bridged from what was heard on both sides (linear prediction): with one or two lost, the carrier is within 0.1 dB and the noise beside it at most 2 dB low on two lines. A longer gap stays a gap, with soft ends.
2. In the first 21 s a gap had no middle: lines were cut short and the trace jumped to half the frequency. A gap also pulled the noise level down, and with it the whole picture's colours.
A stop of 120 ms: the picture waits, then goes up to two lines a frame faster until it is level again. No step back.

## The sound beside the I/Q, and #477's two rewritten tests
- One is enough, and one is asked for: the audio pages ask for the I/Q, and for the sound (24,550 B/s) only if no I/Q comes in 2 s. They let the sound go as soon as the I/Q is there, unless Play has it. Tested before this job.
- `ft8-dash.test.js` and `js8-dash.test.js`: the FT8 one still checks the signal's place, its strength against the noise and that something was drawn. The JS8 one is weaker than it reads: it used to want exactly one row drawn a frame, and now wants any drawing and a level that rises with the frequency. The rows' timing is tested in `fall.test.js`, so nothing is left untested.

## Tests, on 31f40f39e
`web/test`, every file, in groups: 0 failed. Host: `test_oproto`, `test_opiq` (27), `test_streams_glue`, `_rx`, `_noaudio`, `test_helloack_glue`, `_rx`, `test_restart_glue`, `test_usbq` (2,522): 0 failed; the first and the last three of the glue tests ran on the merge, before the counters. Python: `test_oproto.py`, `test_record_iq.py`: 34 passed. ARM syntax: 55 files, 0 errors. The new picture test and the far page's failed on the code before.
**Not run**: the Rust tests, the new one included (a merge check held the machine), and the firmware builds, which are queued.

## Next
1. `cargo test` in `app/`, then the two builds, then one merge check for all three.
2. On the radio, receive only: the coordinator's `side.sh` (40 m FT8, 66 s, the I/Q beside the sound; frames lost and what lost them; each decoded signal's side and frequency in the picture). Its check of the picture passes on made-up signals, and fails, as it should, with I and Q swapped or 30 Hz off. Nothing of it has run on the radio.
