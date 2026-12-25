# fm-voice-width: FM voice inside the deviation the setting names (25 Dec 2026)

Branch `fm-voice-width`: `voice-limiter` (604bcb26a) with `packet-bench` (66a64919c) merged in at 07eecfcdf (2 files in conflict; the packet branch's pre-emphasis clear now uses `voice-limiter`'s names). Code 4f0cba872 and b3742c7ad, tests to 00398c8b2, changelog and manual 18e9572f7. Computer only: no radio, no TX, no deviation measured on the air.
## The usual order, and the stock
- Usual: pre-emphasis, limiter, low-pass, modulator. 47 CFR 80.213 (c, e) puts the low-pass between limiter and modulator, down 60 log(f/3) dB from 3 kHz for 156-162 MHz coast stations. GNU Radio's `nbfm_tx.py` has pre-emphasis then the modulator, no limiter.
- The stock (V3.7.2, FM routine `0x080398a8`, read in the code) is UHSDR's: compressor, pre-emphasis, tones added, modulator, and no limit after the pre-emphasis. So it has the same fault.
## The mend (`TxProcessor_FM`, `TxProcessor_FmLimiter`)
- Pre-emphasis, a low-pass (6th order, 0.1 dB ripple to 2.8 kHz, -4 dB at 3 kHz, 55 dB from 4 kHz), then `voice-limiter`'s look-ahead gain. The filter is before the limiter because it overshoots; the limiter's gain is itself smoothed over 2 ms, so what it makes stays beside the voice.
- The voice gets what the sub-tone or burst leaves of the setting. Tones wait with the voice, outside the gain. TUNE and DTMF by mic or clip pass through it too. Packets don't: they keep `packet-bench`'s own level.

Peak deviation, Hz, narrow / wide, mic gain 25. The old wide figures over about 12,000 are what the modulator was asked for.

| Sound, level | Compressor | Before | After |
|---|---|---|---|
| 300 Hz, 0 to -20 dB | 2 (default) | 693 / 1385 | 693 / 1385, within 0.1 dB |
| 1 kHz, 0 to -20 dB | 2 | 2306 / 4611 | 2303 / 4607 |
| 1 kHz, -30 dB | 2 | 2091 / 4183 | 2089 / 4178 |
| 2.2 kHz, 0 to -20 dB | 2 | 5049 / 10099 | 2500 / 5000 |
| 2.7 kHz, 0 to -20 dB | 2 | 6179 / 12358 | 2500 / 5000 |
| 2.2 kHz, -30 dB | 0 | 1688 / 3377 | 1688 / 3375 |
| 1 kHz, 0 dB | ours 1 | 2668 / 5336 | 2011 / 4023 |
| Low made-up voice, 0 dB | 2 | 5171 / 10342 | 2500 / 5000 |
| Low made-up voice, 0 dB | ours 1 | 23002 / 46004 | 2500 / 5000 |

- On the air, that low voice, power past 8.25 kHz (narrow) and 12.5 kHz (wide): -49.5 and -45.6 dB before, -56.9 and -58.3 after; with ours 1, -22.1 and -18.9, now -55.1 and -57.3. Carson's edges (5.5 and 8 kHz): -43 and -40 dB at the default.
- Loudness (average deviation) at the default, full scale: low voice 2.0 dB less, high voice 1.7, noise speech 0.1. Under the limit a voice's level is within 0.15 dB.
- **Two cases miss "1 kHz within 0.5 dB", because the cap wins:** a full tone with a sub-tone in wide has 4309 Hz of room, 0.6 dB less than before; ours 1 at gain 25 clips the tone, and its harmonics take 2.5 dB (0.1 dB at -20 dB).
- Key-up, a hop's mute and a release in mid-sound: inside the setting from the first sample. Voice comes 2 ms later, so the last 2 ms more are lost at the release.
- Not covered: USB I/Q, which the computer modulates. The carrier's own switch-on is as it was.
## The BK4819 (narrow FM from 28 MHz)
- Our limiter acts only on the I and Q to the codec. The chip is keyed with 0x30 = 0xC1FE: its own mic input and TX audio on (bit names from the open UV-K5 firmware). Its mic AGC (0x19 = 0x8000) and compressor (0x29 = 0x0310) are off, its deviation word is the stock's 0x34D0. No write of ours sets a limiter there; whether it has a fixed one, and what feeds its mic input, is not known.
- What settles it, with `packet-bench`'s four key-ups: 28.500 MHz, narrow, step 1, attenuator and analyzer, a loud 2.2 kHz mic tone for 3 s at mic gain 1, then 25, then in wide as the control. The same width at both gains: the mic goes straight to the chip, past our limiter. Over 2.5 kHz: that chip needs a lower 0x40, or our modulator there.
## Cost
Limiter about 110 ARM instructions a sample at most, low-pass about 25: some 4,300 a block, of 266,667 cycles (counted in the compiler's output, not timed). Flash about 980 bytes, RAM 120, by `tx_processor.o`; the limiter's memory is SSB's, idle in FM.
## Tests
- `test_fmdev`: 2118 checks; 738 fail on 07eecfcdf's code, 0 now. `test_voicelim` 1183, 0 failed (new: FM's key-up, release and mute through the whole audio routine). Both, and `digsend` 1324, `txpeak` 540, `aprs_glue` 302, `cwkeep` 162208, `cwstop` 78, `pttover` 1936, `usbkbd` 470, `ft817mode`, `vox_glue`, at 00398c8b2: 0 failed (`pttover` on a second run: my own 100 s limit cut the first off, the machine being loaded). ARM syntax check there: 13 files, 0 errors. The full host suite was not run.
- Two old expectations changed, both of the old behaviour: speech peaks in `test_fmdev` are now capped at the setting, and `test_voicelim`'s "FM doesn't use the limiter" is now "FM uses its own".
- 15 rules undone once each: 15 caught (built, ran, exit 1). One needed a better test first (a packet after a voice).
## Next
The build line, not queued: `fw fm-voice-width test_fmdev test_voicelim test_digsend test_txpeak test_aprs_glue`. Then a TX review, then the key-ups above and voice on 20 m on the analyzer.
