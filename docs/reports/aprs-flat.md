# aprs-flat: packets decoded from the FM sound before de-emphasis (24 Dec 2026)

Branch `aprs-flat`, from `batch-11` at 5ddfbb574. Code and test d8c5be78e, changelog 7bc46d409. Computer only: nothing here was tried on the radio.

## What changed
- `audio_driver.c`: the packet decoder gets the demodulator's sound as it comes, before the de-emphasis and with no high-pass. DSC channel 70 keeps the sound it had. The speaker's sound, the squelch and the tone detector are the same to the bit with a decoder on or off (`test_fmdec`).
- `Pmr171Dec_FmOn` says which sound the decoder takes. The busy check's hold (`DEC_LOCK_HOLD_MS`) goes from 50 to 43 ms, because the new sound locks the decoder's clock on noise a little more often.

## Before and after, on fresh seeds
Packets right of 200, 3 kHz deviation unless noted, through the radio's own FM filter and demodulator cut from the source, 300 ms preamble. Levels are the carrier over the noise in 10 kHz. Each cell is one sound for both; at 12 and 14 dB without fading both read 199 or 200.

| Filter, sender | 6 dB | 7 dB | 8 dB | 9 dB | 10 dB |
|---|---|---|---|---|---|
| 3.6 kHz, flat | 0 / 3 | 6 / 40 | 41 / 123 | 100 / 182 | 171 / 198 |
| 3.6 kHz, pre-emphasis | 0 / 0 | 4 / 32 | 48 / 96 | 112 / 157 | 167 / 189 |
| 3.6 kHz, 2.5 kHz deviation, flat | 2 / 11 | 30 / 74 | 125 / 161 | 178 / 193 | 198 / 200 |
| 3.6 kHz, 2.5 kHz deviation, pre-emphasis | 3 / 3 | 27 / 33 | 99 / 107 | 173 / 182 | 195 / 197 |
| 6 kHz, flat | 1 / 3 | 30 / 50 | 141 / 156 | 191 / 192 | 199 / 199 |
| 6 kHz, pre-emphasis | 0 / 0 | 4 / 8 | 73 / 80 | 158 / 169 | 193 / 197 |
| 6 kHz, 5 kHz deviation, flat | 23 / 33 | 113 / 141 | 180 / 192 | 196 / 197 | 200 / 200 |
| 6 kHz, 5 kHz deviation, pre-emphasis | 1 / 2 | 68 / 67 | 174 / 177 | 198 / 197 | 199 / 199 |

- Fading, 3.6 kHz filter, flat / pre-emphasis sender: at 2 Hz and 14 dB 60 to 72 / 50 to 61, at 10 Hz and 20 dB 56 to 69 / 55 to 64. With the 6 kHz filter it is level, 6 more or 3 fewer at the most.
- A 100 or 250.3 Hz tone sent with the packet: better in the same way, 1 fewer at the worst.
- **Worse in one case:** a flat sender 1 kHz off frequency, 3.6 kHz filter. 31 / 23, 101 / 89, 173 / 169 at 8, 9, 10 dB above, and 23 / 19, 106 / 101, 184 / 175 below. With pre-emphasis, or the 6 kHz filter, 1 kHz off gains or is level.
- Both sounds, each with a decoder of its own and the duplicate dropped, gives 0 to 11 more than the new sound alone, 18 at the most in the case above. It would cost a second decoder (3.9 % of the core by `aprs-better.md`'s count), so it was left out. A high-pass on the new sound changed nothing past chance (7 at the most, both ways).
- DSC gains nothing: 130 / 128, 182 / 183, 199 / 199 of 200 at 7, 8, 9 dB with pre-emphasis; 123 / 124, 175 / 174, 198 / 198 flat.
- No wrong frame and none twice in any run.

## Noise and voice, an hour each per filter
Voice: 112 s recorded, looped at varied speeds, at 30, 12 and 9 dB a minute each. Before / after, 3.6 kHz filter; then 6 kHz.
- False frames: 0 / 0 everywhere. Checksums tried in noise 580 / 610; 528 / 639. In voice 314 / 277; 311 / 280. Each has a 1 in 65,536 chance.
- Busy in noise: 12.20 / 11.42 %; 12.29 / 11.48 % of the time (with the hold left at 50 ms it was 13.02 and 13.08). Longest 226 / 192 ms; 215 / 171 ms.
- The hold covers every gap in the lock seen in 300 packets a cell from 6 to 30 dB (37 ms at the most), but for pre-emphasised ones at 6 dB in the 6 kHz filter (64 ms, before 48), where neither reads any of 200.

## Cost
From the firmware compiler's own output for these files, not measured on the radio. The added copy is 3 instructions a sample where the high-pass was 8 (`aprs-squelch.md`); with the longer `Pmr171Dec_FmOn`, called twice a block, about 130 fewer in a block of 32. `squelch-top.md` has no figure for the interrupt. Flash: 60 bytes more (36 and 24, the two objects). RAM: none.

## Beside Dire Wolf 1.7 (`atest -P A+`, a copy built earlier on this computer), the same sound, 200 each
Each cell: the radio before / now / Dire Wolf on the de-emphasised sound / Dire Wolf on the sound before it.

| Filter, sender | 7 dB | 8 dB | 9 dB | 10 dB | 14 dB, fading at 2 Hz |
|---|---|---|---|---|---|
| 3.6 kHz, flat | 4 / 40 / 8 / 28 | 51 / 135 / 88 / 125 | 112 / 190 / 182 / 189 | 163 / 196 / 195 / 197 | 54 / 70 / 64 / 70 |
| 3.6 kHz, pre-emphasis | 7 / 21 / 3 / 2 | 33 / 83 / 29 / 33 | 117 / 160 / 121 / 135 | 174 / 189 / 176 / 179 | 56 / 61 / 56 / 58 |
| 6 kHz, flat | 38 / 57 / 30 / 27 | 145 / 157 / 142 / 141 | 187 / 194 / 192 / 191 | 198 / 200 / 199 / 199 | 64 / 75 / 68 / 69 |
| 6 kHz, pre-emphasis | 6 / 14 / 5 / 10 | 86 / 101 / 73 / 85 | 173 / 181 / 172 / 171 | 195 / 195 / 194 / 195 | 45 / 47 / 48 / 46 |

The radio is now level with Dire Wolf or ahead of it, one packet behind at the worst.

## Tests
On 7bc46d409: `test_fmdec` 738 checks, 0 failed; `test_decrx`, `test_dsc`, `test_dec_glue`, `test_aprs_glue`, `test_aprs_glue_rx`, `test_modekey_glue` 0 failed. On `batch-11`'s fork the new `test_fmdec` fails 2: 23 of 100 flat at 8 dB (now 76, at least 60 asked) and 55 with pre-emphasis at 9 dB (now 80, at least 70 asked). Seven broken copies each fail it. The noise row's busy limit is now 1/8 of the time, was 1/4; each run starts 50 ms after the last, so a held lock can't carry over. The full host suite was not run.
