# HF watts at 12.0 V, 31 December 2026

Measured by @aramder on one radio. **Supply 12.0 V, regulated, for every figure here.** More volts give more watts: nobody has read these bands at 13.8 V on this bench yet.

- **Radio:** PMR-171, board variant 2, power range 1 (the stock's 5 W choice). A radio on another power range gives other watts at the same step.
- **Firmware:** the build of 23 December (32e2a7d9). The setting was the drive step, not watts. Step 25 is the stock's top step, and in FM the radio goes no higher.
- **Method:** a carrier of 3 seconds into 50 ohm (a 40 dB attenuator), watts by a spectrum analyzer, the median. "Out" and "back" are the radio's own detectors, counts over their rest just before. The SWR is the one the radio recorded; the load is close to 1.0.

| MHz, mode | Supply | Step | Watts | Supply current | Out | Back | SWR recorded |
|---|---|---|---|---|---|---|---|
| 3.600 FM | 12.0 V | 10 | 0.23 W | 1.41 A | 97 | 0 | 1.00 |
| 3.600 FM | 12.0 V | 12 | 0.53 W | 1.54 A | 192 | -6 | 2.62 |
| 3.600 FM | 12.0 V | 13 | 0.73 W | 1.63 A | 249 | -7 | 2.30 |
| 3.600 FM | 12.0 V | 15 | 1.37 W | 1.88 A | 419 | -2 | 1.94 |
| 3.600 FM | 12.0 V | 16 | 1.94 W | 2.05 A | 520 | -1 | 1.99 |
| 3.600 FM | 12.0 V | 18 | 3.44 W | 2.39 A | 724 | -8 | 1.42 |
| 3.600 FM | 12.0 V | 20 | 4.89 W | 2.66 A | 886 | -4 | 1.57 |
| 3.600 FM | 12.0 V | 23 | 7.45 W | 2.97 A | 1106 | -6 | 1.51 |
| 3.600 FM | 12.0 V | 25 | 9.22 W | 3.09 A | 1258 | -5 | 1.45 |
| 7.100 FM | 12.0 V | 10 | 0.44 W | 1.35 A | 152 | -2 | 1.00 |
| 7.100 FM | 12.0 V | 11 | 0.77 W | 1.54 A | 247 | 2 | 2.38 |
| 7.100 FM | 12.0 V | 13 | 1.80 W | 1.97 A | 475 | -9 | 2.17 |
| 7.100 FM | 12.0 V | 16 | 5.18 W | 2.67 A | 912 | -2 | 1.58 |
| 7.100 FM | 12.0 V | 18 | 8.15 W | 3.10 A | 1180 | 6 | 1.48 |
| 14.200 FM | 12.0 V | 10 | 0.81 W | 1.73 A | 259 | -2 | 2.41 |
| 14.200 FM | 12.0 V | 11 | 1.67 W | 1.96 A | 438 | -4 | 1.85 |
| 14.200 FM | 12.0 V | 13 | 4.88 W | 2.45 A | 857 | -4 | 1.55 |
| 14.200 FM | 12.0 V | 15 | 8.59 W | 3.10 A | 1200 | 2 | 1.48 |
| 10.125 FM | 12.0 V | 10 | 1.42 W | 1.97 A | 402 | -5 | 2.50 |
| 10.125 FM | 12.0 V | 13 | 5.06 W | 2.75 A | 883 | -2 | 1.57 |
| 10.125 FM | 12.0 V | 16 | 10.47 W | 3.28 A | 1334 | -2 | 1.44 |
| 10.125 FM | 12.0 V | 18 | 12.88 W | 3.57 A | 1518 | 7 | 1.47 |
| 10.125 FM | 12.0 V | 21 | 14.72 W | 3.77 A | 1630 | 1 | 1.55 |
| 10.125 FM | 12.0 V | 23 | 15.39 W | 3.82 A | 1666 | -3 | 1.54 |
| 10.125 FM | 12.0 V | 25 | 15.90 W | 3.83 A | 1696 | -6 | 1.57 |
| 21.200 FM | 12.0 V | 10 | 0.45 W | 1.57 A | 181 | -1 | 1.00 |
| 21.200 FM | 12.0 V | 13 | 3.23 W | 2.06 A | 684 | -4 | 1.43 |
| 21.200 FM | 12.0 V | 15 | 6.75 W | 2.62 A | 1052 | -2 | 1.54 |
| 21.200 FM | 12.0 V | 16 | 8.51 W | 2.90 A | 1199 | -2 | 1.48 |
| 21.200 FM | 12.0 V | 18 | 11.91 W | 3.41 A | 1447 | 5 | 1.49 |
| 21.200 FM | 12.0 V | 21 | 14.78 W | 3.88 A | 1624 | 2 | 1.37 |
| 21.200 FM | 12.0 V | 23 | 15.66 W | 4.05 A | 1672 | 11 | 1.54 |
| 21.200 FM | 12.0 V | 25 | 16.28 W | 4.17 A | 1715 | 5 | 1.42 |
| 24.940 FM | 12.0 V | 10 | 0.61 W | 1.77 A | 257 | -3 | 2.33 |
| 24.940 FM | 12.0 V | 13 | 3.92 W | 2.42 A | 755 | -1 | 1.54 |
| 24.940 FM | 12.0 V | 16 | 9.86 W | 3.26 A | 1294 | 4 | 1.55 |
| 24.940 FM | 12.0 V | 18 | 12.18 W | 3.69 A | 1463 | 8 | 1.41 |
| 24.940 FM | 12.0 V | 21 | 14.52 W | 4.07 A | 1615 | 10 | 1.45 |
| 24.940 FM | 12.0 V | 23 | 15.75 W | 4.27 A | 1691 | 13 | 1.55 |
| 24.940 FM | 12.0 V | 25 | 16.81 W | 4.42 A | 1743 | 16 | 1.42 |
| 7.100 CW | 12.0 V | 10 | 0.93 W | 1.63 A | 289 | 4 | 2.17 |
| 7.100 CW | 12.0 V | 12 | 2.27 W | 2.11 A | 553 | 0 | 1.90 |
| 7.100 CW | 12.0 V | 13 | 3.33 W | 2.38 A | 696 | -9 | 1.44 |
| 7.100 CW | 12.0 V | 15 | 6.75 W | 2.91 A | 1056 | -6 | 1.54 |
| 7.100 CW | 12.0 V | 16 | 8.48 W | 3.14 A | 1205 | -2 | 1.48 |
| 7.100 CW | 12.0 V | 18 | 11.89 W | 3.47 A | 1456 | -2 | 1.40 |
| 7.100 CW | 12.0 V | 21 | 15.35 W | 3.81 A | 1671 | -5 | 1.56 |

## What it says

- **At step 25 and 12.0 V in FM:** 9.2 W on 3.6 MHz, 15.9 W on 10.125, 16.3 W on 21.2 and 16.8 W on 24.94 MHz. 40 m was read up to step 18 (8.2 W in FM) and step 21 (15.4 W in CW), 20 m up to step 15 (8.6 W): neither is a full power figure.
- **The radio's own watts** are within 4 % of the analyzer from 1.4 W up on every band but 3.6 MHz, where they are up to 11 % high. Under about 0.7 W they can read up to about 30 % high. The curve was fitted on this radio, so it says nothing about a second one.
- **The SWR recorded is too high,** 1.4 to 2.6 from 0.5 W up, into a load close to 1. A new curve is planned.

## Still to read

The same steps at 13.8 V, step 25 on 40 and 20 m, and any of it on a second radio.
