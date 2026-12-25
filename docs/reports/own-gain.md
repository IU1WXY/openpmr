# Report: own-gain, the radio's own digital sends at one level (25 Dec 2026)

Branch `own-gain`, from `window-guard` 2a8d9fd59. Tested on a computer only: no radio, no firmware build yet.

## The rule
What the radio makes itself and sends through the compressor stage gets the TX compressor's default (2) always: a gain of 2.5 and an ALC decay of 10. The user's setting is neither read nor changed for it. Code: `tx_own` in `uhsdr/mchf-eclipse/drivers/audio/tx_processor.c`, ff1198cdd.

| What | The function that feeds it | Now |
|---|---|---|
| FT8, FT4 | `fx_tx_fill` | the rule |
| JS8, five speeds | `Pmr171Js8_TxFill` | the rule |
| SSTV | `Pmr171Sstv_TxFill` | the rule |
| Olivia and its kin, forms too | `Pmr171Olivia_TxFill` | the rule |
| WSPR beacon | `Pmr171WsprTx_Fill` | the rule (it had it) |
| TUNE | `softdds_runIQ` in `TxProcessor_AudioBufferFill` | the decay only: it never had the gain |
| Keyer clips | `Pmr171Keyer_TxAudio` | voice: as it was |
| APRS and packets, RTTY, PSK31, CW | their own | never go through the compressor |

All but TUNE and the clips come in by `Pmr171Ft8_TxAudio`. Our own compressor never ran on them: it is not on the USB source.

## What it gives
Against CW's drive, USB, the first 3 s of a send, before and now. Watts go by the square: 0.24 to 0.29 of them went out with the compressor OFF.

| | OFF, before: peak, mean | At 2, before | Now, any setting |
|---|---|---|---|
| FT8 | 0.508, 0.496 | 1.037, 1.015 | 1.037, 1.015 |
| SSTV | 0.612, 0.543 | 1.037, 1.002 | 1.037, 1.002 |
| Olivia 32/1000 | 0.563, 0.454 | 1.037, 0.889 | 1.037, 0.889 |

1. **Sample for sample.** `test_digsend`, `alike()`: eleven sends on USB and LSB are the same bits as at compressor 2 before, with it OFF, at 0 to 12, custom at both ends, and our own at 1, 5 and 10. SSTV's and Olivia's swings too. OFF is compared over the whole send (up to 40 s), the rest over 3 s.
2. **Never more than before at 2 to 10.** The same test: neither peak nor mean is over what each of those settings gave. SSTV's and Olivia's mean was up to 1.5 % higher at 10.
3. **The drive.** `test_pwrfloor_glue`, `own_gain()`: steps 1 to 30 and 0.1 to 20 W, both ranges, every band, three supplies: one drive whatever the setting, never over what 2 to 10 gave. 44,160 key-ups, 438 of them held at a window's edge.
4. **The window guard.** `win_level()` was the only place that read the compressor to work out a level. `dwin_tones()` takes no gain now. The watts tables never read it: they take SSB's 1.037, which is now true at every setting.
5. **What carries over.** `carry()`: a send after loud voice, and an app's audio after a send, are the same bits as after silence, since each key-up clears the ALC and the look-ahead. A send that starts and ends inside loud audio in one key-up never passes 1.037, the limiter's ceiling.

TUNE in USB and LSB: 1.038 to 1.040 at every setting. It was 1.037 with the compressor OFF and 1.052 at 12. `DWIN_L_TUNE` stays as wide as it was, so the guard's edge for TUNE doesn't move up.

## Changed expectations, for the reviewer
- `test_digsend`: an app's audio at compressor 2 is what our sends are compared with at every setting (it was at the same setting).
- `test_pwrfloor_glue` and `test_drivewin`: FT8 with the compressor OFF is guarded at steps 8 to 10 on 17 m, as at 2, not 15 to 22.
- `wsprsend.h`: `Pmr171Ft8_TxAudio` answers 1 for a beacon too, not 2.

## Pages
Manual (Transmitting) and changelog changed. Known issues said nothing else than now: its number 35, sends with almost no power, is about test.14 and before.

## For the owner: should the compressor act on an app's audio in the digital modes?
Today it does. A program's sound over USB gets the setting's gain in USB, LSB and plain DIGI: at -6 dBFS it goes out at full level at 2, and at about half the drive with the compressor OFF, or our own on. At 12 the gain is 13, so anything over about -23 dBFS goes out at full level, and hum or noise from the computer comes up with it. A tune by the program's level slider works only under that limit. How Bluetooth audio goes was not traced.

Recommended: yes to the fixed default in plain DIGI, where the sound is known to be data, and leave USB and LSB as they are, since the radio can't tell a voice from data there. Then a setting made for voice can't change a digital program's power in DIGI. If nothing is said, it stays as it is.

## Next
Broken copies running; the build queued after them.
