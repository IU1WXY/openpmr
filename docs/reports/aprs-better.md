# aprs-better: 1200 baud packet against Dire Wolf (24 Dec 2026)

Branch `aprs-better` from master 4d5ba482d. Code: 414687eeb (filters, 9 slicers) and c32de7dfa (new slicer, tuned filters). Computer only: nothing here was tried on the radio.

## What changed
- `packet/afsk.c`: at 1200 baud and 12 kHz a band-pass (81 taps, 8 bits, both tones and 0.155 x baud past each) runs before the mixers, and a root-raised-cosine filter (25 taps, 2.4 bits, roll-off 0.5) replaces the low pass on each tone's I and Q. Nine slicers weigh the lower tone -6 to +6 dB in 1.5 dB steps.
- Past the trial: behind the filters a slicer compares the two tones directly (no divide by their sum, no tracked levels), and reads the bit at mid-bit, between two samples.
- `afsk_demod_packet` sets it up in the caller's fixed RAM. 300 baud and 48 kHz keep three slicers and the old low pass, and DSC is unchanged. `hdlc_multi` runs nine deframers and gives a frame once. The file has no CMSIS calls, so none were added. No Dire Wolf code was copied. The band-pass's length and width are Dire Wolf's.

## Before, after and Dire Wolf 1.7
Two Dire Wolf columns, both run with its test tool `atest`. "Dire Wolf, `A+`" is the program as people run it: with no profile set, Dire Wolf 1.7 starts a 1200 baud channel in `A+` (the review ran it and read its start-up line). "`atest`, one slicer" is the test tool with no profile given; the program itself does not start that way.

Frames right of 100 at each level, the same 48 kHz audio for all four, through `decrx`. SNR in 2500 Hz; FM rows give the carrier over the noise in 10 kHz, through a model of the radio's FM demodulator ("none": sent flat, so the radio's de-emphasis leaves the high tone weak). `half` in dB, lower is better.

| Condition (levels, dB) | before | after | `atest`, one slicer | Dire Wolf, `A+` | half point: before / after / one slicer / `A+` |
|---|---|---|---|---|---|
| level tones (4, 5, 6, 7, 8) | 0 / 0 / 3 / 39 / 80 | 2 / 12 / 51 / 91 / 99 | 0 / 3 / 15 / 58 / 89 | 0 / 1 / 21 / 77 / 96 | 7.3 / 6.0 / 6.8 / 6.5 |
| high tone 6 dB down (7, 8, 9, 10, 11, 12) | 0 / 3 / 23 / 52 / 85 / 90 | 4 / 40 / 77 / 94 / 100 / 99 | 0 / 9 / 38 / 63 / 93 / 97 | 2 / 18 / 61 / 86 / 100 / 100 | 9.9 / 8.3 / 9.5 / 8.7 |
| high tone 6 dB up (7, 8, 9, 10, 11, 12) | 2 / 11 / 40 / 67 / 93 / 97 | 31 / 67 / 91 / 98 / 100 / 100 | 9 / 33 / 68 / 89 / 97 / 98 | 17 / 55 / 87 / 99 / 100 / 100 | 9.4 / 7.5 / 8.5 / 7.9 |
| level, clock 100 ppm (5, 6, 7, 8) | 0 / 3 / 34 / 68 | 16 / 58 / 88 / 99 | 0 / 21 / 60 / 86 | 1 / 25 / 70 / 95 | 7.5 / 5.8 / 6.7 / 6.6 |
| FM, pre-emphasis (CNR) (7, 8, 9, 10) | 2 / 11 / 62 / 95 | 4 / 19 / 72 / 99 | 3 / 5 / 58 / 96 | 3 / 14 / 68 / 98 | 8.8 / 8.6 / 8.8 / 8.7 |
| FM, none (CNR) (8, 9, 10, 11) | 7 / 36 / 87 / 100 | 56 / 92 / 99 / 100 | 39 / 72 / 93 / 100 | 50 / 92 / 100 / 100 | 9.3 / none / 8.3 / none |
| level, clock 50 ppm (5, 6, 7, 8) | 0 / 5 / 33 / 74 | 14 / 60 / 93 / 99 | 2 / 20 / 60 / 76 | 5 / 31 / 76 / 91 | 7.4 / 5.8 / 6.8 / 6.4 |
| level, tuned 20 Hz off (5, 6, 7, 8) | 0 / 4 / 29 / 77 | 9 / 57 / 86 / 100 | 1 / 22 / 48 / 80 | 2 / 28 / 63 / 91 | 7.4 / 5.9 / 7.1 / 6.6 |

- Level with or ahead of Dire Wolf as people run it, except one frame of 100 behind in three cells where both hear 98 or more (high tone down at 12 dB, up at 10 dB, FM flat at 10 dB). Never behind master or the one-slicer run at any level. "none" for FM flat: already past half at 8 dB, the lowest level run.
- No wrong frame and no frame given twice, by any of the four. Over FM with pre-emphasis the gain is 0.2 dB; why it is smaller there was not traced.
- 100 frames a cell, so about 5 frames either way is chance (one sigma, near half). The four share each cell's sound, which makes their differences surer than that.

### FM and fading: the review's run
Frames right of 200, from the review of f5515fa1d with its own FM receiver model at 48 kHz, through `decrx`. Dire Wolf wasn't in this run. The level is the carrier over the noise in 12.5 kHz, with hiss between frames, so it doesn't compare with the FM rows above. The fading rows are sent flat and de-emphasised.

| Condition (levels, dB) | before | after |
|---|---|---|
| de-emphasised, sent flat (6, 7, 8) | 0 / 5 / 60 | 9 / 93 / 170 |
| no de-emphasis, sent flat (6, 7, 8) | 0 / 5 / 61 | 15 / 116 / 186 |
| pre-emphasis 6 dB, de-emphasised (6, 7, 8) | 0 / 8 / 66 | 0 / 27 / 119 |
| fading at 2 Hz (12, 18, 24) | 57 / 123 / 163 | 74 / 146 / 173 |
| fading at 10 Hz (12, 18, 24) | 2 / 35 / 99 | 6 / 61 / 137 |

At 5 dB neither heard any in the first three rows. No wrong frame and none twice.

## The parts, on `bench_afsk` (100 frames a level, half point: level / high -6 dB / high +6 dB, SNR in 3 kHz)
The trial's filters (roll-off 0.2, 2.8 bits) with the new slicer: 5.62 / 9.26 / 9.03. Roll-off 0.5: 5.31 / 9.27 / 9.06. Roll-off 0.5 and 2.4 bits, kept: 5.18 / 8.97 / 8.84. A band-pass edge of 0.13 or 0.18 x baud, or 7 bits, was worse than that in every column.
At 150 frames a level the trial as it was gave 5.74 / 9.52 / 9.20, and with the new slicer 5.64 / 9.22 / 9.16. A clock gain of 0.12 in place of 0.25 gained up to 0.2 dB on uneven tones and was left out: it wasn't checked with a clock 1 % off.

## False frames
- 30 minutes of white noise at 48 kHz through `decrx`: 0 frames, on master and here.
- 30 minutes of FM hiss through `decrx`, with the review's FM model: de-emphasised, 1 checksum tried on master and 280 here (the review's run); flat, 191 on master (the review's run) and 332 here (run for this report on the same decoder code, same seed). None passed.
- `bench_afsk noise` (30 minutes at 12 kHz, before the address check): 178 checksums tried on master, 289 with nine slicers, 0 passed on both. At 1 in 65,536 that is one false frame in about 113 hours of noise against 184, and `decrx` then drops those without a good address field.
- A weak frame heard wrong gives up to nine different tries. The tuning runs gave three wrong frames in several tens of thousands sent, none on the version kept.

## RAM, flash and time
- RAM: the packet decoder goes from 1,244 to 4,932 bytes (demodulator 352, filters 1,452, nine deframers 3,128), and `struct decrx` from 4,456 to 8,144. It is `.bss` in AXI SRAM (`ram`, 0x24000000), where check-405's map leaves about 132 KB above `.bss` for the stack and all else.
- Flash: `afsk.o` text 2,664 to 4,368 bytes (-O2, Cortex-M7).
- 181 multiply-adds a sample in the filters (81 + 4 x 25), 2.2 million a second.
- Time, counted from the compiled code at one instruction a cycle and 14 a divide or square root: about 1,300 cycles a sample (filters 780, slicers 420, deframers 90), 16 million a second, 3.9 % of the 400 MHz the core runs at (`docs/hardware-reference.md`, Clocks). The same count for master's three slicers is about 370, 1.1 %. A main loop pass (1,024 samples at 48 kHz) takes about 0.8 ms, against a ring of 170 ms. It isn't measured on the radio, and waits on memory are not in the count. By this count it fits beside the receive chain, so fix 2 wasn't needed.

## FX.25 (#182) through the slicers: how it would fit
- #182 feeds one `pk_rx` from one slicer. With nine, each slicer needs its own tag search and block: `fx25_rx` is 296 bytes, so 2.7 KB more beside the deframers. `il2p_rx` (740 bytes) stays out while IL2P is off.
- One duplicate check must sit after all of them. `hdlc_multi` compares checksum and length within 32 bit times. An FX.25 copy ends after its block's parity, so its window must be a whole block (2,040 bits); between plain copies it stays 32, so a real repeat still counts.
- Reed-Solomon would run in nine slicers at nearly the same sample. A block whose frame was already given can skip it.
- A cheaper first step: FX.25 on the slicers at 0 and +-3 dB only.

## Tests and what is left
On 0e758e96b: `test_packet` and `test_decrx`, 0 failed. Both now have weak frames with a fixed noise source, 100 a row, SNR in 3 kHz:

| Row | as it is | no filters in `decrx.c` | six outer slicers at 0 dB | limit |
|---|---|---|---|---|
| `test_decrx`, level tones, 6 dB | 88 | 25 | 79 | 60 |
| `test_decrx`, high tone 6 dB down, 9 dB | 64 | 5 | 51 | 35 |
| `test_decrx`, high tone 12 dB down, 16 dB | 85 | 31 | 45 | 65 |
| `test_packet`, high tone 12 dB down, 16 dB | 66 | 66 | 30 | 52 |
| `test_packet`, low tone 12 dB down, 16 dB | 77 | 77 | 20 | 52 |

`test_packet` calls the demodulator itself, so a fault in `decrx.c` can't show there. Without the filters `test_decrx` fails; with the six slicers at 0 dB both fail.

On c32de7dfa: `test_packet` 0 failed. Its new weak-signal cases give 98, 81 and 85 of 100; without the change they give 65, 8 and 16 and fail (they want 80, 50 and 60). `test_decrx` ok, `test_dsc` passed, `test_fx25` 255 and `test_il2p` 1,248 checks, 0 failed. `armsyn.sh` (ARM compiler, syntax only): 12 files, 0 errors. The firmware build is queued, not run here. Left: a receive test on the radio with its CPU load read.
