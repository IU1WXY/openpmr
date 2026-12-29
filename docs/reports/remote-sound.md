# The radio's sound over the line to a paired device (remote-sound)

28 and 29 Dec 2026. Branch `remote-sound`, from `remote-link` (2307d4420 merged in). No radio, no firmware build. Nobody has listened to it: every figure is from programs.

## Least sure of
1. **Nobody's ears.** How it sounds when two frames become one, when one is made up, and at 16 or 12 kbit/s is not known.
2. **It is TCP.** A lost packet holds up everything behind it for one trip there and back and about 0.2 s, so losses come as delay. The buffer takes 0.8 s of that; a longer road with losses has holes (first table). UDP with spare data would do better, and is another job.

## What it does
- **Home** (`app/src/sound.rs` `Talker`, `remote.rs`): each device that asks for stream 5 gets its own Opus encoder, in its own connection's thread. The hub only puts a frame in that device's box. Nobody asks: nothing is encoded, and the radio is told to stop. Half a second waits at most, the oldest goes first; words (a stop, the state) go before sound, sound before the waterfall. A device that only listens may start the sound with nobody at the computer listening (before, only the holder of control could). **Wire**: Opus at 24 kbit/s, 12 kHz, 20 ms a frame, three frames a message. A WebSocket ping every half second shows when the line is behind; then sound waits at home, where the old of it can be dropped.
- **A slow line** gets 16, then 12 kbit/s: after a second behind, or when the pings come back late one after the other. A line that only loses packets has quick pings in between, and keeps its 24. Up again after 30 calm seconds; when that does not last, the next try waits twice as long (8 minutes at most).
- **Far end** (`Buffer`, `Player`): starts 100 ms behind the quickest frame, grows to what the last minute needed (60 to 800 ms), shrinks by joining two frames into one. A missing frame is made up by Opus, five at most and fading, then silence (on a pure tone a made-up frame dips to about a sixth for 20 ms). It then hands the hub there plain stream 5 frames, so the page and the connector can't tell the line from the cable. **Toward the radio: nothing.** AUDIO is on no list a device may send (ERROR 15), and a device that sends the line's own sound message has its line closed.
- **Sound: Normal or Better**, in "Listen in the app" on the far device only: Better is 48 kbit/s in Opus's low-delay kind, for about 11 MB an hour more. Asked for in SUBSCRIBE's points (1); an older app at home sends Normal. The connector for Dashboard has no such choice yet.

## Why the far end went silent (300 ms each way, 1 % lost: 96 to 100 % silent)
Since 21205ccd7 the delay is counted from the quickest frame of the whole sound. The buffer threw out a frame that was more than its longest (0.6, later 0.8 s) behind that. Two ordinary things put every frame there at the very moment it was due. The rule that starts the sound anew looks at when frames come, not at when they play, so it stayed silent for good:
- a loss makes the buffer grow to its longest, and the playing thread wakes a little after each frame's time;
- the first frames wait for a lost packet, or for TCP to get going, and then quicker ones come: the buffer is then longer than its longest.

Now the buffer is held to its longest when a quicker frame comes, and a frame is late only 20 ms past its time. With either mend alone the tests still fail. No buffer became longer.

## What a person hears, by the model (`sound_tests.rs`, `table`: a made-up clock, TCP's repeats, 6 runs of 2 minutes each)
Silent in % / middle delay in ms from the radio at home. The page adds 80 ms.

| Each way | 0 % lost | 1 % | 3 % | 10 % | 3 %, four in a row | 30 kbit/s | 15 kbit/s |
|---|---|---|---|---|---|---|---|
| 0 ms | 0 / 100 | 0 / 284 | 0 / 397 | 0.1 / 604 | 0.2 / 800 | 0 / 431 | 33 / 2704 |
| 50 ms | 0 / 150 | 0 / 453 | 0.2 / 710 | 1.0 / 830 | 13 / 850 | 0 / 481 | 33 / 2824 |
| 150 ms | 0 / 250 | 0.1 / 753 | 1.5 / 910 | 13 / 950 | 29 / 950 | 0 / 595 | 40 / 2920 |
| 300 ms | 0 / 400 | 0.2 / 1100 | 4.2 / 1100 | 34 / 1100 | 40 / 1100 | 0 / 746 | 46 / 3193 |
| 600 ms | 0 / 920 | 12 / 1400 | 34 / 1400 | 71 / 1401 | 61 / 1400 | 0 / 1208 | 50 / 3807 |

The longer delay stays for about a minute after a loss. 40 ms of jitter adds no hole. A road that gets 600 ms longer each way for good: about 13 s of silence in the minute after, then whole; one that gets shorter: no hole, and the delay follows after a minute. Two clocks 100 parts in a million apart for an hour: no hole, one frame joined at most. A line under about 25 kbit/s is too slow for any sound here.

## On real TCP (`run.py --only lossy --net`, netem in a router)
| Each way, lost | Before (bb457504c) | Now (5b9cf0501's code) | Computer |
|---|---|---|---|
| 300 ms, 0 % | 14 % silent, 399 ms, 3262 at most | 0.8 % silent, 820 ms, 873 at most | busy |
| 300 ms, 1 % | 96.3 % silent | 0.7 % silent, 1097 ms, 1116 at most | busy |

## The library
- **opus 0.4.0**, chosen (opusic-sys 0.7.9, libopus 1.6.1): MIT or Apache-2.0, libopus BSD-3-Clause; needs cmake and a C compiler. ropus 0.14.0 (a port to Rust) and unsafe-libopus 0.1.3 (machine-translated) lost to the reference code. All may go in a GPLv3 program. `Cargo.lock` gained `opus`, `opusic-sys` and `cmake`; `tools/app-portable.Containerfile` gained `cmake`. **Not run**: that image, a package, a Windows build (`windows-app.yml` will show it), `cargo audit`.

## Digital signals (`app/connector/tests/ears.py`; 979 FT8 messages in 62 recordings; RTTY read by the radio's own decoder)
| Opus | FT8 kept | RTTY right at 10, -4, -6 dB (before: 100, 99.8, 98.5 %) |
|---|---|---|
| Better: 48 kbit/s, low delay | 91.2 % | 100 % at 10 dB; not run at -4 and -6 |
| Normal: 24 kbit/s | 85.4 % | 100, 98.8, 97.3 % |
| 16 and 12 kbit/s | 71.0 and 52.9 % | 100, 98.7, 94.6 and 100, 95.3, 86.6 % |

With nothing over 4 kHz the 48 kbit/s keep 98.4 % of FT8, but a broadcast loses its top. The radio's own FT8 decodes come over as text and lose nothing.

## The review of 29 Dec, and its mends
- 5b9cf0501: the silence above; a line a little too slow was never noticed (1.5 s behind, now 0.5); a road that got longer kept the sound held back; a radio counter that starts over could have meant minutes of silence.
- bcbb0e59d: when the page at home opened or was loaded anew, a device's sound ended without a word; it goes on now. Turning the sound on and off counts as much as a read (10 a second).
- 34bc67fee: Normal or Better on the page.
- Held, by reading and by tests: message lengths, counters and damaged Opus; what waits is bounded (home 25 frames a device, far end 150 of 255 bytes); words before sound; nothing toward the radio; `ears.c` is in no build of the app.
- Tests: the app's own (`cargo test --bin openpmr`), on bcbb0e59d's `app/src` in a copy before it was committed: 209 passed, 0 failed, 4 ignored. The 29 page test files that read the page, on be06d222c: 371 passed, 0 failed. Broken copies of `sound.rs`: 13 of 13 caught.

## Next
1. Started, and waiting for a quiet computer (`quiet.sh` in the job's log folder, its log `quiet.log`): every line of the real TCP table with FT8 (`q-a.log`, `q-b.log`, `q-c.log`, three at a time), all of `run.py` with `check.py` and the new rows for a device ended at home (`q-run.log`), four broken copies of the hub's and the line's mends, `cargo test` on the head (`q-test.log`). None of it has a result here yet. `quiet.log` says at each step whether the computer was quiet. Then the real TCP table is written anew; both rows in it now are from a busy one.
2. Not started: `failed_pairings_back_off_per_address_and_a_paired_device_never_waits` (`remote_tests.rs`) failed on an unbroken copy of `remote-link`. Whether that is the computer's speed is not known: time one pairing there under load, then a wait that doesn't hang on it, with the back-off and the doubling each taken out to see the test catch it.
3. `tools/layout-check.js` with the Normal or Better choice showing. The merge check with `remote-link`; the Windows build and a package; somebody's ears: SSB, CW and a broadcast, over Wi-Fi and a phone's network.
