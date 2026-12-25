# aprs-squelch: packet and DSC channel 70 receive with the squelch closed (24 Dec 2026)

Branch `aprs-squelch`. Code and test: dda7b4c52, merged with master 3e9062da6 in e0dc56582. Computer only: nothing here was tried on the radio.

## The fault
On the radio, 600 s of APRS on 144.390 MHz gave no packets. The decoder took the FM sound after the squelch had muted it. A packet too weak to open the squelch was never heard, and a stronger one lost its start. The squelch averages the noise over about 200 blocks (133 ms) and looks at it every 200 blocks. In the model below it opened 333 to 565 ms after the carrier came up, by level and filter. A 100 ms preamble was over long before that.

## What changed
- `audio_driver.c`: while a packet or DSC channel 70 decoder is on, `AudioDriver_DemodFM` also makes the sound from before the squelch and the tone squelch, through a high-pass of its own, and the decoder takes that.
- `Pmr171Dec_FmOn` (`pmr171_dec_glue.c`) says when. With no FM decoder on, the only addition is that call and two tests of a pointer.
- The speaker, the headphones and the link's receive audio stay muted as before. The speaker's sound before the volume, the squelch, the tone detector and `env_busy` were the same to the bit on the old and new source, and with a decoder off and on: 12 cases of level, squelch and tone squelch.
- `env_busy`, the APRS send's channel check, still reads the squelch and was not touched. So a send can still start over a packet too weak to open the squelch, though the decoder now hears it.

## Cost in the audio interrupt
The added loop is 8 instructions a sample, about 10 cycles, as each step waits for the one before. With the scale and the calls that is about 450 cycles a block of 32 samples, 0.17 % of the 266,667 a block has at 400 MHz. Counted from the compiled code, not measured on the radio. RAM: 136 bytes.

## Noise all the time
- An hour of made-up noise with the squelch closed, seeds fixed (`test_fmdec --hour`): 0 packets, 0 DSC calls, no ring overrun.
- Processor time, in instructions a 48 kHz sample counted on this computer: packet 296 on silence, 302 on noise, 302 on a strong packet; DSC 189, 191 and 190. The decoder already ran on the muted silence, so the work grows about 2 %. That is about 1,210 a 12 kHz sample, against the 1,300 cycles (3.9 % of the core) in `aprs-better.md`.
- By the clock on this computer, noise took 29 % longer than silence for packet (86.5 against 66.9 ns a sample) and 17 % for DSC. The cause was not traced. The time on the radio is not known; its CPU load with APRS on, squelch closed, would settle it.

## Packets right of 100, against Dire Wolf 1.7
Frames made by Dire Wolf's `gen_packets`, each on its own carrier (3 kHz deviation) after a second of noise. Levels are the carrier over the noise in 10 kHz. The sound goes through the radio's own FM filter, demodulator and squelch, cut from the source. The radio's squelch is at its default, 12. Dire Wolf's `atest` got the same sound with the squelch open.

| Sound | Run | 7 dB | 8 dB | 9 dB | 10 dB | 12 dB | 20 dB |
|---|---|---|---|---|---|---|---|
| pre-emphasis, 100 ms preamble | before | 0 | 0 | 0 | 0 | 0 | 0 |
| | after | 4 | 25 | 64 | 86 | 100 | 100 |
| | `atest` as installed | 2 | 10 | 43 | 74 | 99 | 99 |
| | `atest -P A+` | 2 | 28 | 68 | 90 | 100 | 100 |
| pre-emphasis, 300 ms preamble | before | 1 | 2 | 13 | 32 | 42 | 52 |
| | after | 5 | 25 | 59 | 88 | 99 | 100 |
| | `atest` as installed | 2 | 13 | 37 | 81 | 99 | 100 |
| | `atest -P A+` | 4 | 23 | 59 | 90 | 99 | 100 |
| sent flat, 300 ms preamble | before | 0 | 0 | 7 | 11 | 21 | 29 |
| | after | 3 | 20 | 54 | 85 | 100 | 100 |
| | `atest` as installed | 1 | 9 | 39 | 80 | 99 | 100 |
| | `atest -P A+` | 9 | 40 | 80 | 97 | 100 | 100 |
| pre-emphasis, 300 ms, 6 kHz filter | before | 0 | 0 | 0 | 0 | 2 | 39 |
| | after | 6 | 35 | 78 | 92 | 100 | 100 |
| | `atest` as installed | 1 | 15 | 62 | 90 | 100 | 100 |
| | `atest -P A+` | 3 | 28 | 82 | 94 | 100 | 100 |

- The first three rows use the default 3.6 kHz FM filter. `A+` is how Dire Wolf itself starts a 1200 baud channel (`aprs-better.md`).
- After the change the squelch costs nothing: each cell gave the same count as the radio with its squelch open.
- With pre-emphasis the radio is within 7 frames of `A+` either way. Sent flat it is behind `A+`, by 20 to 26 frames at 8 and 9 dB. `aprs-better.md` had the two level on flat FM, through a wider filter and without gaps between carriers. Why they differ here was not traced.
- No wrong frame and none twice, in any run.

## Tests
On e0dc56582: `test_fmdec` (new) 273 checks, 0 failed; `test_decrx`, `test_dsc`, `test_dec_glue`, `test_aprs_glue` and `test_aprs_glue_rx`, 0 failed. On the source before the change `test_fmdec` fails 5 checks: 0 of 20 packets in both rows under the squelch, 0 of 20 with a 100 ms preamble, 0 of 20 with the tone squelch closed, 18 of 20 with its tone sent.

## Left
A receive run on 144.390 MHz with the squelch closed, and the CPU load read beside it.
