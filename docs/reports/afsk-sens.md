# afsk-sens: AFSK 1200 receive sensitivity

Branch `afsk-sens`, code commit `1886b4db`. Status: not done. The new demodulator hears weaker packets, but it loses frames in clean audio with 6 dB of twist, so `test_packet` fails 4 checks. It needs one more change before it can merge (Next, below).

## What changed (1886b4db)
- `firmware/test/bench_afsk.c` and `make afsk-bench`, outside the suite: 1200 Bd APRS frames at 12 kHz (the radio's packet rate: FM audio at 48 kHz decimated by 4, `DECRX_FS_SSB` in `decrx.h`) through white noise (SNR in 3 kHz) at 20 to 2 dB, flat and with the high tone 6 dB down (de-emphasis) or up (pre-emphasis). The noise is seeded, so two builds compare frame for frame. 400 frames a cell take about 25 s on this PC.
- `firmware/packet/afsk.c`: the FM discriminator is replaced by two tone detectors: each mixes its tone to 0 Hz, low-passes it (2nd order Butterworth at 0.4 x baud) and takes `|I + jQ|`. The slicer gets (high - low) / (high + low). This is the mark and space amplitude detection described in WB2OSZ's "A Better APRS Packet Demodulator, Part 1, 1200 baud" (Dire Wolf's `doc/` folder). No code was copied. The slicer, bit clock and DCD are unchanged. `bit_level` is still 1 on the higher tone, which `dsc.c` relies on.

## Benchmark, 400 frames a cell, 12 kHz (decoded frames)
| | 16 dB | 14 dB | 12 dB | 10 dB | 9 dB | 8 dB | 7 dB | 6 dB | 5 dB |
|---|---|---|---|---|---|---|---|---|---|
| flat, master | 400 | 400 | 400 | 396 | 380 | 276 | 115 | 9 | 1 |
| flat, 1886b4db | 400 | 400 | 399 | 389 | 376 | 328 | 226 | 69 | 6 |
| high -6 dB, master | 390 | 249 | 16 | 0 | 0 | 0 | 0 | 0 | 0 |
| high -6 dB, 1886b4db | 396 | 376 | 224 | 8 | 0 | 0 | 0 | 0 | 0 |
| high +6 dB, master | 389 | 285 | 28 | 0 | 0 | 0 | 0 | 0 | 0 |
| high +6 dB, 1886b4db | 400 | 398 | 320 | 48 | 3 | 0 | 0 | 0 | 0 |

At 20 dB, every cell decodes 400 of 400. Below 5 dB, every cell decodes none. Neither build gave a duplicate or a false frame.
- Flat audio: about 1 dB gained at the 50 % point. Master falls to 50 % between 8 and 7 dB; the new build gets there at about 7 dB.
- Twisted audio: about 2 dB gained.
- Loss: a few frames at 10 to 12 dB flat (396 to 389 at 10 dB).

## Variants tried and left out (120 frames a cell, totals over 13 levels: flat / -6 dB / +6 dB; master 822 / 314 / 344)
- Tone low pass, 4th order: 0.35, 0.4, 0.45, 0.5, 0.6 x baud gave 720, 808, 843, 864, 774 flat. At 0.8 x baud the other tone leaks through and decoding collapses (32 to 212 flat).
- 2nd order at 0.4 x baud (the one kept): 887 / 426 / 470. At 0.6 and 0.8 x baud it scored worse.
- Per-tone AGC (peak and valley tracked per tone, as in the note's earlier design): worse at every setting tried, 372 to 655 flat.
- A post-detection low pass (0.75 or 1.0 x baud): no gain.
- Not tried, for lack of budget: a band-pass prefilter, and several slicers with space gains side by side (the note's "+" decoders). The slicers would need an HDLC decoder per slicer and duplicate removal in `decrx.c`.

## Tests on 1886b4db
- `test_dsc` passed, `test_decrx` ok, `test_aprs_glue` 88/0 failed, `test_aprs_glue_rx` 4/0 failed.
- `test_packet` failed 4 checks: "twist -6 dB clean" decodes 49/50 (1200 Bd, 12 and 48 kHz) and 47/50 and 48/50 (300 Bd). That condition is the low tone 6 dB down. Its units passed, and so did the clean flat, offset and baud-error cells. The 10 minutes of noise, the 1 minute of silence and the random AFSK gave no false frames (no FAIL line).
- A likely cause, not tested: with twist, the moment the ratio crosses 0 moves within the bit, so lone bits of the weaker tone come out short.
- The firmware images were not built (`tools/build-uhsdr.sh`): the call budget ran out after the failing test.

## Cost on the M7 (arm-none-eabi-gcc -Os, cortex-m7, fpv5-d16)
- `afsk.o` text: 1930 bytes on master, 1788 bytes now.
- One `struct afsk_demod`: 160 bytes on master, 116 bytes now.
- `afsk_demod_feed`: 91 f32 instructions on master, 67 now. These are counts of the code, not instructions executed per sample.
- Work per sample, counted from the source: 2 oscillator updates, 4 biquad sections, 2 `sqrtf` and 1 divide. Master did 1 oscillator update, 4 biquad sections, 1 divide, and its post-detection biquad.
- On the host, `test_packet` measures 84.5 TSC cycles a sample at 12 kHz. The same figure for master was not measured.
- The share of the main loop is not measured: #151 (`run.py diag` CPU blocks) is still open.

## Next
1. Fix the clean-twist loss. Either normalise each tone by a slowly tracked peak before the ratio, or centre the threshold on the tracked levels at the crossing, not only when sampling. Then rerun `build/test_packet` (every clean cell must be 50/50) and `make afsk-bench`.
2. Build both images with `tools/build-uhsdr.sh firmware-pmr171` and `tools/build-uhsdr.sh firmware-pmr171-rx`.
3. Then ask Aram to rerun his Dire Wolf comparison on this branch.
