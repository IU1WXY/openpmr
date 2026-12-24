# aprs-better: 1200 baud packet against Dire Wolf (24 Dec 2026)

Branch `aprs-better` from master 4d5ba482d. Code: 414687eeb (filters, 9 slicers) and c32de7dfa (new slicer, tuned filters). Computer only: nothing here was tried on the radio.

## What changed
- `packet/afsk.c`: at 1200 baud and 12 kHz a band-pass (81 taps, 8 bits, both tones and 0.155 x baud past each) runs before the mixers, and a root-raised-cosine filter (25 taps, 2.4 bits, roll-off 0.5) replaces the low pass on each tone's I and Q. Nine slicers weigh the lower tone -6 to +6 dB in 1.5 dB steps.
- Past the trial: behind the filters a slicer compares the two tones directly (no divide by their sum, no tracked levels), and reads the bit at mid-bit, between two samples.
- `afsk_demod_packet` sets it up in the caller's fixed RAM. 300 baud and 48 kHz keep three slicers and the old low pass, and DSC is unchanged. `hdlc_multi` runs nine deframers and gives a frame once. The file has no CMSIS calls, so none were added.
- No Dire Wolf code was copied. The band-pass's length and width are Dire Wolf's.

## Before, after and Dire Wolf 1.7
Frames right of 100 at each level, the same 48 kHz audio for all four, through `decrx`. SNR in 2500 Hz; FM rows give the carrier over the noise in 10 kHz, through a model of the radio's FM demodulator ("none": sent flat, so the radio's de-emphasis leaves the high tone weak). `half` in dB, lower is better.

| Condition (levels, dB) | before | after | Dire Wolf | `-P A+` | half point: before / after / Dire Wolf / `-P A+` |
|---|---|---|---|---|---|
| level tones (4, 5, 6, 7, 8) | 0 / 0 / 3 / 39 / 80 | 2 / 12 / 51 / 91 / 99 | 0 / 3 / 15 / 58 / 89 | 0 / 1 / 21 / 77 / 96 | 7.3 / 6.0 / 6.8 / 6.5 |
| high tone 6 dB down (7, 8, 9, 10, 11, 12) | 0 / 3 / 23 / 52 / 85 / 90 | 4 / 40 / 77 / 94 / 100 / 99 | 0 / 9 / 38 / 63 / 93 / 97 | 2 / 18 / 61 / 86 / 100 / 100 | 9.9 / 8.3 / 9.5 / 8.7 |
| high tone 6 dB up (7, 8, 9, 10, 11, 12) | 2 / 11 / 40 / 67 / 93 / 97 | 31 / 67 / 91 / 98 / 100 / 100 | 9 / 33 / 68 / 89 / 97 / 98 | 17 / 55 / 87 / 99 / 100 / 100 | 9.4 / 7.5 / 8.5 / 7.9 |
| level, clock 100 ppm (5, 6, 7, 8) | 0 / 3 / 34 / 68 | 16 / 58 / 88 / 99 | 0 / 21 / 60 / 86 | 1 / 25 / 70 / 95 | 7.5 / 5.8 / 6.7 / 6.6 |
| FM, pre-emphasis (CNR) (7, 8, 9, 10) | 2 / 11 / 62 / 95 | 4 / 19 / 72 / 99 | 3 / 5 / 58 / 96 | 3 / 14 / 68 / 98 | 8.8 / 8.6 / 8.8 / 8.7 |
| FM, none (CNR) (8, 9, 10, 11) | 7 / 36 / 87 / 100 | 56 / 92 / 99 / 100 | 39 / 72 / 93 / 100 | 50 / 92 / 100 / 100 | 9.3 / none / 8.3 / none |
| level, clock 50 ppm (5, 6, 7, 8) | 0 / 5 / 33 / 74 | 14 / 60 / 93 / 99 | 2 / 20 / 60 / 76 | 5 / 31 / 76 / 91 | 7.4 / 5.8 / 6.8 / 6.4 |
| level, tuned 20 Hz off (5, 6, 7, 8) | 0 / 4 / 29 / 77 | 9 / 57 / 86 / 100 | 1 / 22 / 48 / 80 | 2 / 28 / 63 / 91 | 7.4 / 5.9 / 7.1 / 6.6 |

- Ahead of master at every level where any frame is heard, and of Dire Wolf as it ships too. Behind `-P A+` by one frame of 100 in three cells, all where both hear 98 or more (high tone down at 12 dB, up at 10 dB, FM flat at 10 dB).
- Over FM the gain is small: near the threshold the discriminator's clicks decide, not the audio noise.
- No wrong frame and no frame given twice, by any of the four, in these runs.
- 100 frames and one noise seed a cell: a half point is good to about 0.1 dB. No fading rows. The `-P A+` lead over Dire Wolf's default is 0.1 to 1.0 dB here.

## The parts, on `bench_afsk` (100 frames a level, half point: level / high -6 dB / high +6 dB, SNR in 3 kHz)
| | half |
|---|---|
| the trial's filters (roll-off 0.2, 2.8 bits) with the new slicer | 5.62 / 9.26 / 9.03 |
| roll-off 0.5, 2.8 bits | 5.31 / 9.27 / 9.06 |
| roll-off 0.5, 2.4 bits (kept) | 5.18 / 8.97 / 8.84 |
| kept, but band-pass edge 0.13 x baud; 0.18 x baud | 5.24 / 9.27 / 9.15; 5.32 / 9.00 / 8.88 |
| kept, but band-pass 7 bits | 5.31 / 9.12 / 9.05 |

At 150 frames a level the trial as it was gave 5.74 / 9.52 / 9.20, and with the new slicer 5.64 / 9.22 / 9.16. A clock gain of 0.12 in place of 0.25 gained up to 0.2 dB on uneven tones and was left out: it wasn't checked with a clock 1 % off.

## False frames
- 30 minutes of white noise at 48 kHz through `decrx`: 0 frames, on master and here.
- `bench_afsk noise` (30 minutes at 12 kHz, before the address check): 178 checksums tried on master, 289 with nine slicers, 0 passed on both. At 1 in 65,536 that is one false frame in about 113 hours of noise against 184, and `decrx` then drops those without a good address field.
- 30 minutes of FM hiss: not run, too slow on a busy computer.
- A weak frame heard wrong gives up to nine different tries. The tuning runs gave three wrong frames in several tens of thousands sent, none on the version kept.

## RAM, flash and time
- RAM: the packet decoder goes from 1,244 to 4,932 bytes (demodulator 352, filters 1,452, nine deframers 3,128), and `struct decrx` from 4,456 to 8,144. It is `.bss` in AXI SRAM (`ram`, 0x24000000), where check-405's map leaves about 132 KB above `.bss` for the stack and all else.
- Flash: `afsk.o` text 2,664 to 4,368 bytes (-O2, Cortex-M7).
- 181 multiply-adds a sample in the filters (81 + 4 x 25), 2.2 million a second.
- Time, counted from the compiled code at one instruction a cycle and 14 a divide or square root: about 1,300 cycles a sample (filters 780, slicers 420, deframers 90), 16 million a second, 3.2 % of 480 MHz. The same count for master's three slicers is about 370, 0.9 %. A main loop pass (1,024 samples at 48 kHz) takes about 0.7 ms, against a ring of 170 ms. It isn't measured on the radio, and waits on memory are not in the count. By this count it fits beside the receive chain, so fix 2 wasn't needed.

## FX.25 (#182) through the slicers: how it would fit
- #182 feeds one `pk_rx` from one slicer. With nine, each slicer needs its own tag search and block: `fx25_rx` is 296 bytes, so 2.7 KB more beside the deframers. `il2p_rx` (740 bytes) stays out while IL2P is off.
- One duplicate check must sit after all of them. `hdlc_multi` compares checksum and length within 32 bit times. An FX.25 copy ends after its block's parity, so its window must be a whole block (2,040 bits); between plain copies it stays 32, so a real repeat still counts.
- Reed-Solomon would run in nine slicers at nearly the same sample. A block whose frame was already given can skip it.
- A cheaper first step: FX.25 on the slicers at 0 and +-3 dB only.

## Tests, on c32de7dfa
`test_packet` 0 failed. Its new weak-signal cases give 98, 81 and 85 of 100; without the change they give 65, 8 and 16 and fail (they want 80, 50 and 60). `test_decrx` ok, `test_dsc` passed, `test_fx25` 255 and `test_il2p` 1,248 checks, 0 failed. `armsyn.sh` (ARM compiler, syntax only): 12 files, 0 errors. The firmware build is queued, not run here.

## Left
A receive test on the radio with its CPU load read, and fading, which wasn't run here.
