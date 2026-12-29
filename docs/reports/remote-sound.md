# The radio's sound over the line to a paired device (remote-sound)

28 Dec 2026. Branch `remote-sound`, from `remote-link` (904ea4cc8; 63d842010 and then 2307d4420 merged in, 5 files in conflict in all). No radio, no firmware build. Nobody has listened to it: every figure is from programs.

## Least sure of
1. **A bad line with a long way there and back.** At 300 ms each way with 1 % of packets lost the sound was all but gone (98 to 100 % silent) in two runs on 21205ccd7. Why isn't settled: in those runs the delay sat in the sender's own computer, which holds TCP back more than a real road does. The test now has a router for it, and the longest buffer went from 600 to 800 ms; **neither has run yet** (Next, 1).
2. **It is TCP.** A lost packet holds up everything behind it, so losses come as delay. At 10 % lost, FT8 from the far sound went from 40 of 66 messages to 2 between two runs, the second with the base of the delay held for the whole sound (21205ccd7) and a merge check beside it.
3. **A made-up frame dips on a pure tone** (to about a sixth for 20 ms, a unit test's figure): Opus's voice kind is made for speech.

## What it does
- **Home** (`app/src/sound.rs` `Talker`, `remote.rs`): each device that asks for stream 5 gets its own Opus encoder, in its own connection's thread. The hub only puts a frame in that device's box. Nobody asks: nothing is encoded, and the radio is told to stop. Half a second waits at most, the oldest goes first; words (a stop, the state) go before sound, sound before the waterfall.
- **Wire**: Opus at 24 kbit/s, 12 kHz, 20 ms a frame, three frames a message. On a line too slow for it for 1 s: 16, then 12 kbit/s, and up again after 30 calm seconds each. A WebSocket ping every half second shows when the line is behind; then sound waits at home, where the old of it can be dropped.
- **Far end** (`Buffer`, `Player`): starts 100 ms behind the quickest frame, grows to what the last minute needed (60 to 800 ms), shrinks by joining two frames into one. A missing frame is made up by Opus, five at most and fading, then silence. It then hands the hub there plain stream 5 frames, so the page and the connector can't tell the line from the cable.
- **Toward the radio: nothing.** AUDIO is on no list a device may send (ERROR 15), and a device that sends the line's own sound message has its line closed.
- A device that only listens may start the sound with nobody at the computer listening (before, only the holder of control could).

## The library
| | Licence | Kept up | Build |
|---|---|---|---|
| **opus 0.4.0** (on opusic-sys 0.7.9, libopus 1.6.1): chosen | MIT or Apache-2.0; BSD-3-Clause | Aug and Nov 2026, 3.6 million downloads in 90 days | its own C code: needs cmake and a C compiler |
| ropus 0.14.0 | BSD-3-Clause | Dec 2026, 8 releases, 45 thousand | a port to Rust; needs Rust 1.88 |
| unsafe-libopus 0.1.3 | BSD-3-Clause | last in Nov 2024 | machine-translated Rust |

The reference code won over the ports. All three may go in a GPLv3 program. `Cargo.lock` gained `opus`, `opusic-sys` and `cmake`. `tools/app-portable.Containerfile` gained `cmake`, so the next package build makes its image anew. **Not run**: that image, a package, a Windows build (`windows-app.yml` will show it), `cargo audit`.

## Digital signals (`app/connector/tests/ears.py`)
62 recordings from ft8_lib, 979 messages read in them; RTTY made with noise, read by the radio's own decoder, 5 sends each.

| Opus | FT8 kept | RTTY right at 10, -4, -6 dB (before: 100, 99.8, 98.5 %) |
|---|---|---|
| 24 kbit/s, as the app | 836 (85.4 %) | 100, 98.8, 97.3 % |
| 16 kbit/s | 695 (71.0 %) | 100, 98.7, 94.6 % |
| 12 kbit/s | 518 (52.9 %) | 100, 95.3, 86.6 % |
| 48 kbit/s, Opus's low-delay kind, 4 kHz | 963 (98.4 %) | 100, 99.8, 98.3 % |

Clean RTTY survives every rate. FT8 already loses 1 message in 7 at 24 kbit/s. The low-delay kind kept 83 % at 24 kbit/s, the audio kind 75 %.

FT8 loses its weakest stations first. The radio's own FT8 decodes come over as text and lose nothing.

## On a line (`run.py --only lossy --net --ears`)
Real TCP through a router (network namespaces, netem). From the simulated radio's cable to the connector's output; the page's own buffer adds 80 ms.

| Each way, lost | Median delay | Silent | FT8, of 66 (the codec alone: 54) |
|---|---|---|---|
| 0 ms, 0 % | 198 ms | 0.5 % | 50 |
| 20 ms, 0 % | 111 ms | 0.0 % | 50 |
| 20 ms, 1 % | 546 ms | 2.5 % | 48 |
| 20 ms, 5 % | 178 ms | 0.7 % | 47 |
| 20 ms, 10 % | 399 ms | 4.7 % | 2 |
| 300 ms, 0 % | 860 ms | 1.8 % | 35 |
| 300 ms, 1 % | none | 100 % | 0 |

These are 21205ccd7's, 20 s each, with the delay in the sender (see 1 above), and a firmware build and then a merge check ran beside them, so take them as rough. The longest delay isn't given: that run could take one beep for the next, which the test now tells apart by pitch. On the wire, both ways: 335 kB a minute, 20 MB an hour (11 of it Opus). CPU: about 190 s an hour at home and 210 at the far end in that run, 71 to 205 in others.

CPU is a debug build's (Opus itself optimized), beside other jobs.

## Tests
- `cargo test --offline` on bb457504c (with `remote-link` 2307d4420): 198 passed, 0 failed, 3 ignored. The buffer's 800 ms came after it.
- `run.py --only sound` on 571551d0e's code: 24 right, 0 failed. Two devices at once; one stops, one is killed; a key at home (a stop with the sound on took 0.26 s with 0.12 s each way); the line cut in the middle (silent at once, back by itself); stalled (silent after 0.19 s, 0.62 s behind when it came back, nothing played in a rush); the cable (1 ms).
- Broken copies on 21205ccd7: 14 rules undone one at a time, 13 caught, one of them ("the buffer does not grow") by tests that have nothing to do with it as far as was seen, so it runs again. Missed: a made-up sound that doesn't fade; its test is stricter now. Four more have not run.
- Page: rxaudio, remote-ui, home-ui and nav tests, 45 passed, 0 failed, on bb457504c.

## For Dashboard
Its design already has a place: `sound` with n, at, rate, flat, data. The connector now says `sound` in `can` and sends 20 ms a message at 12,000 Hz, `flat` false; flat sound is refused. Off until a `want` names it. `at` counts the buffer's delay but not the line's own, which can't be known from one end. Asked during a backup or an update it asks again every 5 s. `check.py`: not run yet with sound

## #247 (`remote-audio`), what holds
- Holds: Opus at 24 kbit/s in 20 ms frames, a buffer at the far end, sound never on the control's path, every listener served.
- No longer: capture from the radio's USB sound card (cpal). The radio now sends its receive sound on the link itself (stream 5, 12 kHz), so the app opens no sound card. AUDIO format 2, which it wanted for Opus, is the radio's 12 kHz sound: Opus rides in a message of the line's own and takes no protocol number.
- Not touched: everything about sound toward the radio, with the owner's yes to its question 1. It waits for their word on sending from afar.

## Choices to look at
1. **24 kbit/s or more.** One constant (`STEPS`): at 48 the far sound keeps 98 % of FT8 in place of 85 %, for about 11 MB an hour more. Kept at 24, as agreed.
2. Three frames a message save 13 MB an hour (33 down to 20) for 40 ms more delay.
3. After a line that broke, the page's Play has to be pressed again, as on the cable. The connector starts the sound by itself.

## Next
1. The runs that waited for a merge check: `~/.cache/tmp/remote-sound/all.sh`, log `all1.log` beside it (the lines through the router, all of `run.py` with `check.py`, the broken copies left). Then the table above and point 1 are written anew. If the long lossy line is still silent, `Buffer::late` and `Buffer::pull` in `sound.rs` are the place.
1. A review with the rest of `remote-link`; the merge check; the Windows build and a package.
2. Somebody's ears: SSB, CW and a broadcast, over Wi-Fi and a phone's network.
3. A line that loses packets with a long way there and back would need UDP with spare data: another job, if the owner's use calls for it.
