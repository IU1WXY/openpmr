# voice-limiter: voice peaks held to the power asked for, without splatter (25 Dec 2026)

Branch `voice-limiter` from `origin/batch-11` (4a008bef8), no pull request. The limiter and its tests: 46bb1b206 (then e5e0cf35f, 93643a985 and 443e0c44e, small mends); the changelog line: 93643a985, by mistake with a test mend. The radio's own code run on a computer and compiled for ARM: no radio, no key-up, no watts measured. After the review (which found nothing over the ceiling): the key-up part below, e04c1ce5a (its test finished in 0b764e030).

## What it does
- `TxProcessor_Limiter` in `tx_processor.c`, on the finished I and Q, after the filters whose overshoot makes the peaks. The gain comes down over 2 ms before a peak and goes back to exactly 1 within 2 ms after it, so it can't pump. Under the ceiling the samples are unchanged, 2 ms later.
- For SSB voice, USB sound in SSB, FreeDV and AM. Not CW, TUNE, FM, packets, RTTY, PSK or USB I/Q: those clear it. The last hard cut (1.6; USB I/Q 1.0) stays behind it, unchanged.
- **The ceiling is one variable**: `tx_voice_ceiling` (`tx_processor.h`), 1 = the step's drive, set any time from the main loop. It starts at 1.037 (`TX_CEILING_VOICE`). Outside 0.1 to 1.6, or NaN, it counts as 1.037. A new figure takes 2 ms to act: with the drive going up, ceiling, over 2 ms, drive; coming down, the drive first (now in the header).
- Our own FT8, FT4, JS8, SSTV and Olivia sends have their own ceiling, 1.25, whatever the variable says (`Pmr171Ft8_TxAudio` now returns whether it filled the block). Where the key-up's mute lifts mid-tone they reached 1.29; now 1.25.
- FT8 from a computer over USB is held at 1.037 like any USB sound: 0.13 dB less at compressor 12 (Olivia 0.32), 0.06 dB or less at 2.

## Before and after, SSB, 1 = the step's drive (before: 4a008bef8's `tx_processor.c`)
Two made-up voices; "loudness" is the average at the same peak; "past 3.5 kHz" is stray power against the whole; "inside" is distortion from 300 to 2700 Hz.

| Sound, compressor | Peak | Average, dB | Loudness, dB | Past 3.5 kHz, dB | 99.9 % of the power within, Hz | Inside, dB |
|---|---|---|---|---|---|---|
| Low voice, OFF | 1.203 to 1.037 | -13.9 to -14.0 | -15.5 to -14.3 | -80.8 to -79.8 | 2906, 2906 | -30.8 |
| Low voice, 2 | 1.364 to 1.037 | -11.0 to -11.5 | -13.7 to -11.8 | -80.0 to -74.9 | 2918, 2906 | -23.9 |
| Low voice, 12 | 1.600 to 1.037 | -7.7 to -9.0 | -11.8 to -9.3 | -59.2 to -65.5 | 3035, 3059 | -18.6 |
| High voice, OFF | 1.172 to 1.037 | -11.4 to -11.5 | -12.8 to -11.8 | -79.4 to -78.6 | 2918, 2906 | -32.2 |
| High voice, 2 | 1.388 to 1.037 | -9.1 to -9.5 | -12.0 to -9.8 | -78.4 to -75.4 | 2918, 2918 | -25.1 |
| High voice, 12 | 1.550 to 1.037 | -6.5 to -7.3 | -10.3 to -7.6 | -69.9 to -66.8 | 3035, 3047 | -21.8 |
| Two tones, 2 | 1.064 to 1.037 | -2.5 to -2.7 | -3.0 to -3.0 | -109.4 to -107.7 | 1922, 1922 | -63.4 |
| Two tones, 12 | 1.122 to 1.037 | -2.1 to -2.7 | -3.1 to -3.1 | -94.5 to -92.8 | 1922, 1922 | -46.5 |

- A hard cut at 1.037 instead gives -30 to -37 dB past 3.5 kHz on the two voices. Pauses in speech: 0.000 dB of change from 20 ms after the last sound.
- Steps 5, 10, 20 and 25: the same signal, scaled (checked at 20 m's four drives), so one table serves them all up to the DAC.
- AM peaked at 1.05 to 1.25; now 1.037, its average 0.1 dB lower at most.
- FreeDV 700D, the codec's test frames: peak 1.53 to 1.037, average 0.6 dB lower, stray power the same. At the same step it needs a somewhat better signal: with noise added, 5.2 % of raw bits wrong became 8.2 %, 9.8 became 11.3, 13.2 became 18.5 (about 36 frames each, so rough). With the peak brought down by a lower drive instead: 12.0, 20.5, 25.8 %.
- How the 2 ms was picked: 1 ms leaves -54 to -64 dB past 3.5 kHz on the two voices, 2 ms -61 to -75, 3 ms -61 to -79. Longer costs loudness and delay.

## Steps: I recommend 1.037 there too (the code's default; the coordinator picks)
- For: at the same peak, voice is 1.0 to 2.7 dB louder; the 80 m cap and the watt figures, sized for 1.037, hold for voice; compressor 12 no longer meets the hard cut.
- Against: at the same step the average is 0.1 to 1.2 dB lower at the DAC, and more on the air at low steps. A sum with #411's CW watts as the PA (no memory, crude, not a measurement), compressor 2: step 10 on 20 m peaks at 2.8 W, was 9.4 to 9.7, and its average falls by a third to over a half; step 20 peaks at 14.5 W, was 15.0, average 10 to 14 % less; step 25 6 to 9 % less. A user can go up a step, except at the top.
- **It doesn't clean up the PA.** In that sum the PA's own stray power is -14 to -23 dB past 3.5 kHz from step 10 up, within 2.5 dB the same before and after. How wide voice really is on the air is not known: a spectrum of voice at steps 10 and 20 would tell.
- Today's behaviour for steps is `tx_voice_ceiling = TX_PEAK_MAX` (1.6), made softly where it was a cut.

## Cost
- Delay 96 samples, 2 ms, on top of about 8 ms from the ALC and the filter. At the release the last 10 ms are lost where it was 8; a sound that starts 15 ms before the release still goes out, and one at the key-up is heard within 12 ms. The key-up, a mute and TUNE each clear it, so nothing of the over before is in it. A frequency-hop mute drops 2 ms more.
- At most 144 ARM instructions a sample, square root and division included, so about 4,600 a block of 32, which has 266,667 cycles (counted in the compiler's output, not timed). Flash 912 bytes, RAM 2,216, by `tx_processor.o`.

## The key-up: nothing of the over before
- The radio doesn't reset its filters at a key-up, so a release in mid-sound left sound behind for the next one. With the code as it was, silence after a loud over began with up to 1.037 of the drive in SSB and FreeDV, 1.116 in RTTY, 0.985 in PSK and 1.0 with USB I/Q.
- `TxProcessor_PrepareRun` now clears all that holds sound: the voice filter, both Hilbert filters, the EQ, our compressor's gain (back to 1), FM's pre-emphasis, FreeDV's filters and frames, and what the last over left in the USB buffer (up to 16 ms of it, where the key-up's mute is 10). FreeDV's buffers are shared with receive, so received signal could have gone out there too.
- Read, nothing to clear: Olivia's resampler starts new with each send; the ALC and its delay were cleared already; AM keeps nothing of its own.
- No click of its own: a tone already there as the mute lifts now starts at -111 dB past 3.5 kHz, where it was -35. A mic with DC on it would give a short low thump: 1 % of full scale gives 0.017 of the drive at compressor 2, 0.086 at 12, as the first over after a mode change always did. Whether the radio's mic has any DC is not known.
- Test: `test_voicelim` keys up after a loud over and after a silent one, with no filter set-up between, in eight modes, three sources and four compressor and EQ settings, with the real EQ and compressor: the same to the bit, and silent. Each of the 13 clears and resets undone alone in a copy, the old ALC delay among them: 13 of 13 caught (built, ran, exit 1).
- Seen, not changed: as the key opens, FreeDV drops what it has coded and not yet sent, two frames: the last 320 ms in 700D, 80 ms in 1600, and the part of a frame not coded yet. The same before and after the mend below. Counted in `test_fdvframe`'s copy of the audio side (it prints it); a search of `radio_management.c` found no wait for them at the release, but the whole release path was not read.

## FreeDV's first frame (860e87984, 1ba7f8cf6)
- Shown: the main loop counted a whole frame, emptied the buffer, then read it: all 1280 samples of 700D's first frame (320 of 1600's) were whatever the stack held. Now it empties at the over's first pass, before it counts. The first frame is the speech from the key-up on (from its 6th or 7th sample). On the air 0.7 ms later than before: 320.7 ms in 700D, 80.7 in 1600. Every whole frame said is coded, the last too.
- An over shorter than a frame used to leave what was said waiting for the speaker; now it is dropped.
- Receive, back in FreeDV from another mode: the main loop was not called outside FreeDV, so what waited stayed. The first frame decoded could hold samples written there by the noise reduction, which shares that memory (up to 1077 of 1280 in the test), and old speech was played (up to 1264 samples, 158 ms, in the test). It is now called in every mode and empties them once. 700D already emptied them when its codebooks opened; the test has them always open.
- Receive, 1600 just opened (a change from 700D): a signal caught on a frame's second half was decoded with a first half from memory nothing had filled. Those bits now start at zero. 700D has nothing like it: the same sound whatever its memory held.
- `test_fdvframe`, new: 30 of its 226 checks fail on the code before (8de0eba79's three files). At 1ba7f8cf6: `test_fdvframe` 226, `test_fdv700` 419, `test_voicelim` 862, `test_send_glue_fdv` 4020, `test_fdv` ok, 0 failed; ARM syntax check since a2ffcc252: 168 files, 0 with errors. Each of the 7 rules undone once: 7 of 7 caught (built, ran, exit 1). No firmware build, no radio.

## Tests
- At the merge with batch-11, a2ffcc252: `test_voicelim` 862 checks, `test_digsend` 1324, `test_fmdev` 540, `test_txpeak` 540, `test_aprs_glue` 295, `test_send_glue` 4003, `test_send_glue_fdv` 4020, `test_vox_glue` ok, 0 failed; ARM syntax check since bdd085001: 61 files, 0 with errors. Before it, at bdd085001:
- New `test_voicelim`, 182 checks, 0 failed; it also has NaN, infinity, too-big numbers and silence. `test_digsend` 1324, `test_fmdev` 540 (new: a packet armed under TUNE waits, whole), `test_aprs_glue` 295 (new: none of the mic left in a packet's blocks), all 0 failed at 93643a985.
- `test_aprs_glue_rx`, `test_txpeak`, `test_cwkeep`, `test_cwstop`, `test_ft817mode`, `test_pttover`, `test_vox_glue`, `test_send_glue`, `test_send_glue_fdv`, `test_fdv700`: 0 failed at 443e0c44e (the first at 93643a985; between the two only `test_txpeak.c` changed).
- Rules undone one at a time in copies: 24 of 25 caught (built, ran, exit 1), the two missing tests' among them. The one not caught, running while muted, was a second check of what the branch already does; I removed it.
- `test_digsend` compares our sends with the computer's audio under one ceiling (1.25) now, and its last-cut part runs with the limiter at 1.6, since 1.037 would hide the cut.

Queue line, not queued: `fw voice-limiter test_voicelim test_digsend test_fmdev test_aprs_glue test_txpeak test_send_glue`

## Next
The coordinator's build, the choice for steps, a TX review of bdd085001..head, then `tx_voice_ceiling` from the watts job.
