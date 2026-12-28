# squelch-top: FM squelch 19 and 20 open, and the busy check before a send (24 Dec 2026)

Branch `squelch-top`, from `batch-11` at 5969f5e85. Computer only: nothing here was tried on the radio.

## The faults
- The squelch opened at its setting plus 3, on a scale that ends at 22. Setting 19 needed a signal with no noise at all and 20 could never open, so FM was silent there. The squelch code on `master` at 2d7dbe1df is the same, line for line.
- `env_busy`, the check before an APRS beacon or a KISS frame, asked only the squelch. At 19 and 20, or with the squelch off, it never saw a signal. At any setting it missed a packet too weak to open the squelch.

## What changed
- `audio_driver.c`: 19 and 20 open at 21 on the scale, where 18 does. They still close at 16 and 17, so a higher setting is still the tighter one. 1 to 18 open and close as they did.
- `ads.fm_conf.carrier`: a second state from the same noise reading, always at the default setting's levels (opens at 15, closes at 9), whatever the user's squelch is.
- `Pmr171Dec_PacketHeard` (`pmr171_dec_glue.c`): the packet decoder's bit clock is locked onto a signal, held 50 ms after it drops. Only while APRS receive is on.
- `env_busy` is the old check, or either of these. So it is never clear where it was busy before.

## Measured in the model
The reading (22: no noise, down to -2), 3.6 kHz filter / 6 kHz filter, median. Levels are the carrier over the noise in 10 kHz.

| Signal | 3 dB | 6 dB | 8 dB | 10 dB | 12 dB | 30 dB | 60 dB |
|---|---|---|---|---|---|---|---|
| bare carrier | 18.2 / 4.4 | 20.3 / 13.0 | 20.7 / 16.8 | 20.9 / 18.9 | 21.1 / 20.0 | 21.7 / 21.6 | 21.9 / 21.9 |
| 1 kHz tone, 3 kHz deviation | 9.7 / -1.8 | 15.2 / 7.5 | 17.4 / 12.2 | 18.4 / 15.2 | 18.9 / 17.0 | 19.2 / 19.3 | 19.2 / 19.3 |
| 1.7 kHz tone, 5 kHz deviation | -2.0 / -2.0 | -2.0 / -2.0 | -2.0 / 1.7 | -2.0 / 5.8 | 1.1 / 8.5 | 7.6 / 13.4 | 7.5 / 13.5 |

- Noise alone, 2 minutes: 3.0 at the most with the 3.6 kHz filter, -2.0 with the 6 kHz one.
- 21 was taken for the top because a 30 dB carrier reads 21.6 with the 6 kHz filter. The radio's own reading on a full-quieting signal is not known.
- The decoder's lock on packets at 6 to 30 dB: on for 99.0 % of a packet or more, first after 41 to 52 ms, with gaps of 37 ms at the most. On noise: 2.0 % of the time, 53 ms at the longest in 200 s.
- With the hold, a clear channel counts as busy 11.8 % of the time in noise, 151 ms at the longest in 4 minutes. A beacon waits that out (it gives up its turn after 10 s) and a KISS frame tries again a slot later.

## Tests
`test_fmdec`, new rows:
- Settings 0 to 20 on noise, a 30 dB carrier, noise, with both filters. Each opens and closes by its rule, and `env_busy` sees the carrier at each and is clear in the noise.
- `env_busy` is on for all of every packet from 150 ms after its start, also under a closed squelch.
- 100 DSC all-ships calls at squelch 12: 84 at 8 dB, 100 at 10 dB, none wrong.

On e93b13d2e: `test_fmdec` 530 checks, 0 failed. With the old `audio_driver.c` and `pmr171_aprs_glue.c` it fails 26. Seven broken copies each fail it: the top at 20 or at 22, `env_busy` without each of its three parts, the hold at 1 ms and at 500 ms. `test_decrx`, `test_dec_glue`, `test_aprs_glue`, `test_aprs_glue_rx` and `test_modekey_glue`, run just before the commit on the same firmware code: 0 failed. The full host suite was not run.

Two old assertions changed, because the brief changes what they pinned: `env_busy` was to equal the squelch, and to be the same with a decoder on or off. Now it is never off while the squelch is open, and with the packet decoder on it is never on for less.

## Not changed, or not known
- With APRS receive off, only the noise reading and the squelch are asked. A signal with 5 kHz deviation in the 3.6 kHz filter reads 7.8 at the most, under the default's 15, so neither sees it while its tone lasts.
- 18 to 20 open on a carrier, not in the middle of a loud tone (19.3 at the most). 18 did that before.
- A frame an app in control sends (`Pmr171Aprs_SendFrame`) has no busy check, as before. The only auto-reply is JS8's, which is not on FM.
- A spur strong enough to open the default squelch now holds beacons back at every squelch setting. Whether the radio has one on 144.390 MHz is not known: a receive run there with the squelch off and `ads.fm_conf.carrier` read would settle it.

## Next
A firmware build and a receive run on the radio: FM on a strong signal at squelch 18, 19 and 20.
