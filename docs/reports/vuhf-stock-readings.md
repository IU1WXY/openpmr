# Stock V/UHF transmit readings

@aramder's bench run of 19 Dec 2026 on the stock V3.7.2 firmware. These are the figures as reported, with nothing added. They are the starting point for our V/UHF power and meter work.

## Setup

- Mode NFM, supply 12.0 V.
- V/UHF port into a 40 dB attenuator, then a spectrum analyzer that reads power.
- Keyed over the stock CAT command 0x07.

## Readings

| Band | Frequency | Power setting | Output | DOR1 / DOR2 | ts+0x44 | Supply current |
|---|---|---|---|---|---|---|
| 2 m | 146.520 MHz | every setting | 11.31 to 11.34 W | 0x640 / 0x8C0 | 0.0005 to 0.0100 | 3.9 A |
| 70 cm | 446.000 MHz | low, 1 | 5.60 W | 0x180 / 0x640 | 0.040 | 4.4 A |
| 70 cm | 446.000 MHz | high, 1 | 5.90 W | 0x1C0 / 0x640 | 0.020 | 4.4 A |
| 70 cm | 446.000 MHz | high, 20 | 6.72 W | 0x1C0 / 0x640 | 0.400 | 4.4 A |

- On 2 m FM the power setting does nothing: the output is the same at every setting.
- The second figure in the 70 cm power setting column is as given in the source. What it counts is not known.
- The 70 cm current is the one figure given for that band, not one per row.
- Second harmonic: -47.0 dBc on 2 m, -52.0 dBc on 70 cm.
- Cutting the supply while the radio was keyed made the stock firmware forget its frequency and settings.

## Not read

- BK4819 register 0x36.
- The two exp bits.
- ADC3 inputs 1 and 2.

ADC3 is what the V/UHF power meter still needs, so that work stays blocked until those two inputs are read. The DAC fill for V/UHF can start from the DOR values above, once our computed values are compared with them.
