# 2 m and 70 cm: a finished build on a bench (31 December 2026)

Read by @aramder on test.18, the released file (rows 2163 to 2169), not a bench image. 12.0 V, FM 2.5 kHz, nothing at the microphone, 3 s each, V/UHF port into a 40 dB attenuator and a spectrum analyzer. "V/UHF transmit" at "experimental", which sends the same settings as test.19's step 2 on 2 m and at 446 MHz, and step 1 at 430 and 435 MHz.

| MHz | Analyzer | Our firmware's own estimate | Supply | The bench image's reading near there |
|---|---|---|---|---|
| 146.520 | 3.66 W | 3.65 W | 2.65 A | 3.28 W |
| 446.000 | 3.75 W | 3.79 W | 3.74 A | 3.86 W |
| 435.100 | 4.52 W | 4.67 W | 3.97 A | 4.76 W at 435 |
| 430.010 | 5.29 W | 5.36 W | 4.16 A | 5.45 W at 430 |

- Our estimate was within 3.5 % of the analyzer on all four, on this radio, at 12.0 V, from 3.7 to 5.3 W. It is the radio the estimate was made from, so it says nothing about another one, nor about higher watts or volts.
- The PA stayed at 20 °C.
- **Strays at 430.010 MHz** (1 MHz RBW, read as the stock's were): the strongest other line is the second harmonic, -14.3 dBm, 51.5 dB under the carrier. The stock firmware's: -14.1 dBm, 52.3 dB under. Nothing over the analyzer's floor, about 61 dB under the carrier, at the four places where our own mixing could leave a line.
- Still to come: "full power" at 12.0 and 13.8 V, and one long key-up.
- APRS: one beacon decoded, `vu-aprs.md` section 8.
