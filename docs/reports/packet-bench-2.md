# packet-bench-2: the high packet tone, and narrow FM from 28 MHz (25 Dec 2026)

Branch `packet-bench-2`, from `fm-voice-width` (merged in up to its 88fd16b27). Code and tests 793eaaf6d. Computer only: no radio, no TX, no firmware build. Asked by @aramder's bench of 25 Dec 03:07 UTC on 66a64919c.
## 1. The high tone: right in the code, nothing changed
The fork's own code, from the tone maker to the modulator's I and Q, demodulated by phase difference:

| | 1200 Hz held | 2200 Hz held | a frame's peak |
|---|---|---|---|
| narrow | 2.50 kHz | 2.50 | 2.53 |
| wide | 3.00 | 3.00 | 3.00 |

After the modulator only one gain is left on I and on Q, with the I/Q trims: nothing there depends on the audio tone. What the codec's analog side, the IF filter and the PA do is not in the code. So no stage of the code halves 2200 Hz.

**The suspect is the estimate.** Packet holds a tone for one to seven bits, so its lines are not a steady tone's. The same made-up frame read as an analyzer would:
- Max hold, the ratio to the carrier's line, 100 to 300 Hz RBW: 1.4 to 1.6 kHz for the low tone and 2.5 to 3.4 for the high one, where both have 2.5 or 3.0. The bench saw the opposite lean, so this alone doesn't explain it.
- A sweep that passes a line a few times in a frame (300 Hz RBW, against the plain carrier's power, the middle 80 % of tries): with 1 pass the 2200 Hz tone reads 0.8 to 2.1 kHz in narrow and 1.1 to 2.5 in wide; with 3, 1.3 to 2.3 and 1.5 to 2.8. So 1.25 and 1.27 can come from few passes, and need not follow the setting. Neither way of reading gives the bench's 2.2 and 2.7 kHz for the low tone (1.9 at most), so how the estimate was made matters.
- The spread: 26 dB down at 6.8 kHz either side in wide (300 Hz RBW), as the bench read (6.7 to 7.0). In narrow the code gives 5.1, or 5.8 at 1 kHz RBW: the bench's 6.7 or more there is not explained.

The bench's RBW, sweep time and number of sweeps are not known, so the cause is not proven. **What settles it:** the radio can't hold a packet tone, but it can send a steady tone as USB sound through the same modulator. 14.200 MHz FM, 3 s each, sine at a quarter of full scale (-12 dBFS), this branch's code (`fm-voice-width` gives the same):

| | 1200 Hz | 2200 Hz |
|---|---|---|
| narrow | 1.50 kHz (first lines 2.0 dB under the carrier) | 2.50 (3.2 dB under) |
| wide | 3.0 | 5.0 |

If 2200 Hz reads half of that too, the loss is after the code, in the codec's analog side, the IF filter or the PA. Or a receiver's discriminator on the packet itself: its output over time shows both tones' deviation at once.
## 2. Narrow FM from 28 MHz: our sound can't get there, so it now takes the other path
- From 28 MHz in narrow FM the BK4819 makes the FM from its own audio input (0x50 0x3B20, 0x30 0xC1FE: its mic ADC on). The codec meanwhile gets our FM as I/Q, a carrier 6 or 12 kHz off zero with a steady envelope, not sound. The stock's V3.7.2 TX audio routine (`0x08039c4c`) has no other branch for it: its FM branch ends in the same I/Q step (`0x08039a50`), whatever the frequency.
- The codec's path register has the DAC on, with its bypass and side tone off (0x15 or 0x14), so the mic can't pass through it either. The stock's hand mic must then reach the chip by another wire: an inference. The candidate is exp 1 bits 8-10, which the mic's PTT sets to 7. No trace or photo shows it (`docs/hardware-unknowns.md` rows 38 and 63).
- The bench agrees: about 30 Hz of deviation from a packet and 15 Hz from USB sound.
- **No chip register mends that:** there is no sound at its input to turn up. Sending plain sound to the codec there would help only if its output is wired to the chip, which is not known.

**Mended:** in narrow FM from 28 MHz, own packets and beacons, USB sound, line in and voice clips key by the IF path, with our own modulator at the narrow setting, as wide FM already does (`txc_fm_hi`, `dsp_sound`). The mic keeps the chip. The path is chosen at the key-up and kept to the unkey, whatever the source is changed to. TUNE is as it was. No setting, no protection and no allowance for 10 m and 6 m changes.

What a user will notice: these sends follow the power steps as other modes do, so step 1 on 10 m can give next to nothing (0.1 mW read in wide), where the chip gave 14 W. The weaker signals far off frequency that the IF path makes on 10 m come with it (`docs/known-issues.md`, 4).

Not mended, for a later job: with the mic in narrow FM from 28 MHz, the tone burst, our mic gain, EQ and compressors don't reach the chip either, by the same reading. The sub-tone does: the chip makes it. That the mic itself is heard there is not checked on our firmware.
## 3. V/UHF FM later
Narrow FM on 2 m and 70 cm uses the same chip and the same rule, so packet, 2 m APRS, USB sound and voice clips go by the IF path there too once TX is allowed, and only mic voice uses the chip. That needs the IF path's power and spurs measured on V/UHF; `docs/known-issues.md` has them for 10 m and 6 m only. If the bench shows that the codec's output does reach the chip, plain sound to the codec would be the better way for both. If the mic isn't heard on the chip, all narrow FM has to take the IF path.
## Tests
- `test_txc_glue`: narrow FM at 28.5 MHz by each of the five sources, with and without a packet or a clip; 14.2 MHz; TUNE; a source changed while keyed, both ways. Seven rules undone once each, all caught (the path rule, the source, the packet, the clip, the path kept, its set at the key-up, TUNE).
- 0 failed on 793eaaf6d: `test_txc_glue`, `spur`, `txcarrier`, `fmdev` (2118 checks), `aprs_glue` (302), `keyer_glue` (502), `txrxswitch` (815), `fault` (22), `txsweep`. ARM syntax check, transmit and receive-only: 169 files, 0 errors. The full host suite and the firmware build were not run; flash and RAM are not known until the build.
## Next, for the bench
1. The steady tones above, 14.200 MHz, step 10, narrow then wide.
2. 28.500 MHz narrow, "10 m and 6 m TX" allowed, a step that gives power in wide there (step 10 or more), a 266-byte packet, then 1 kHz USB sound at a quarter of full scale: 2.5 kHz and 1.39 kHz expected.
3. 28.500 MHz narrow, step 1, keyed by the hand mic's PTT, a whistle or a tone into the mic: whether the chip hears the mic at all.
4. With 1 and 2, the RBW, sweep time and number of sweeps.
