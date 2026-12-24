# js8-slow (24 Dec 2026): JS8 Slow is about 1 dB ahead of JS8Call, where it was behind

Branch `js8-slow` from 4d5ba482d. Computer only: no radio, no firmware build. All submodes use the new engine, as none lost anything.
## What changed
- `firmware/js8/js8_modem.c`: the slot is kept as complex baseband (3 kHz, 8 bits each way, a scale per half symbol) in place of a spectrogram. The search scores the Costas tones on a grid of half a symbol by half a tone. Each candidate is mixed down, moved to the time and frequency its Costas tones fit best, and its symbols read there. The LDPC tries soft bits over 1, then 2, then 3 symbols (a steady frame's phase holds over them).
- Frames read are taken out of the slot and it is searched again, twice at most, while a search finds something.
- The next slot has more room while a decode runs: 3.8 s of Slow (2.5 before), three quarters of the others' slots (a twelfth before).
- `pmr171_js8_glue.c`: a message, and an automatic answer, goes on as soon as its frame is read; the later searches would else have held an answer back. No host test covers that path.
- `tools/js8/rx_ours.c gen`: a range of SNRs (`LO:HI`) and frames at random frequencies (a count below 0).
## Frames found of 50, one seed; decode slices every 8 ms of audio (before / now / JS8Call)
| dB in 2500 Hz | -24 | -23 | -22 | -21 | -20 | -19 |
|---|---|---|---|---|---|---|
| **Slow**, steady | 1/9/2 | 4/36/13 | 16/48/29 | 32/50/41 | 44/50/48 | 47/50/50 |
| Normal, steady | | | | 2/8/4 | 12/26/13 | 38/48/40 |

| | | | |
|---|---|---|---|
| Slow, fading 1 Hz | -21: 1/9/5 | -19: 17/34/24 | -17: 36/48/43 |
| Normal, steady and fading 1 Hz | -18: 49/50/50 | fading -17: 28/28/20 | fading -15: 44/47/44 |
| Fast, steady | -18: 10/30/3 | -17: 34/47/17 | -16: 50/50/40 |
| Turbo, steady | -16: 1/9/0 | -15: 14/30/8 | -14: 32/42/20 |
| Fast -15, Turbo -12, fading 1 Hz | Fast: 22/29/9 | Turbo: 22/27/13 | |

Half the frames, interpolated: Slow -21.4 before, -23.4 now, JS8Call -22.2; Normal -19.5, -20.0, -19.6. No false frame from any.
**Crowded band** (frames at random frequencies, evenly from weak to +5 dB; 4 slots): Normal, 25 a slot: 68 / 98 / 86 of 100. Slow, 20 a slot: 66 / 79 / 73 of 80. Fast, 15 a slot (-15 dB up): 39 / 60 / 49 of 60. With a slice every 14 ms Slow finds 69: the decode is cut short.
**Noise, 30 minutes of each submode:** 0 false frames, before and now; candidates 584 -> 335 in Slow, 1216 -> 327 in Normal.
## RAM and time
- Arena, of 262,128 B on the computer: Normal 261,840 -> 221,312, Fast 176,112 -> 166,240, Turbo 107,056 -> 127,352, Slow 260,224 -> 261,680 (448 left). A build that doesn't fit stops, as before. Code: 7,994 -> about 12,500 B (one file, -O2).
- Processor time, **not measured on the radio**: instructions in the inner loops as gcc builds them for the M7, times their turns, at one a cycle and 480 MHz; cache misses not counted, tanhf and atanhf taken as 90 and 110.

| ms | noise | 4 frames | 25 frames and 25 failed tries | time to the next slot's end |
|---|---|---|---|---|
| Slow | 270 | 650 | 2000 | 30,000 (cut at 3,800) |
| Normal | 100 | 260 | 1200 | 15,000 |
- Longest slice by the same count: 3.0 ms (a third of a Slow candidate's channel), beside 2.9 ms for the 8 LDPC passes that a slice already ran. `slice_max` in the radio's JS8 diagnostics settles it.
- Slices a slot (one a main-loop pass), before -> now: Slow 46 -> 120 on noise, 54 -> 235 with one frame, 78 -> 285 with four; Normal 47 -> 45, 36 -> 70, 54 -> 134. So the finished list comes later, though each message comes when it is read.
## Tests
- At 157868f98: test_js8 727 checks (its corpus tests among them), test_js8run 107, test_js8_compose 166,034, test_js8_ui 91, test_send_glue 1,178, test_send_glue_rx 15: 0 failed.
- New cases, and the old engine on them: Slow between the grid's places at -22 dB, 3 of 20 (now 20); a weak frame 3 tones above a strong one, 0 of 8 in Normal, Fast and Turbo, 1 of 5 in Slow (now all).
- One expectation changed, for the coordinator to check: `test_back_to_back` had a decode that ends an eighth into the next slot lose that slot. It is now kept, and the test asks for that; the loss is asked for at 15 % (Slow) and 80 %.
- ARM compiler, syntax only (`armsyn.sh`): 0 errors.
## Left
- Radio: `slice_max`, and Slow on the air beside JS8Call. The 23 Dec recordings are no longer on this computer, so the new engine has only heard made-up signals.
- The reported SNR in Normal is now that of the mix in 2500 Hz (-15 for -15, where it said -18); JS8Call's scale still differs.
- Firmware build: queued (`fw js8-slow`), result not known.
- **Second job (js8-slow-2), running record:** sec-fixes-1 merged (33a9b140f); one reply a decode (5bff89493); frames joined by offset and time (the commit before this one). Next: the review's smaller ones (echo loop, overflow, blank "to", 400 MHz), tests for its three mutations, the gain table again.
