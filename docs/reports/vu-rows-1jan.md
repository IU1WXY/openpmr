# 2 m and 70 cm: test.19 on a bench (1 January 2027)

Read by @aramder on the released test.19 file (master 726a20203), 12.0 V, 3 s key-ups, V/UHF port into a 40 dB attenuator and a spectrum analyzer. One radio, the one our watt estimate was made from. No protection ended any key-up.

## CW, key held down

| MHz | Step | Analyzer | Our firmware's own estimate | Supply |
|---|---|---|---|---|
| 144.300 | 5 | 2.14 W | 2.17 W | 2.5 A |
| 144.300 | 9 | 4.89 W | 5.03 W | 2.9 A |
| 146.520 | 5 | 2.06 W | 2.04 W | 2.5 A |
| 146.520 | 9 | 4.84 W | 4.84 W | 2.9 A |
| 430.010 | 5 | 1.97 W | 2.17 W | 3.2 A |
| 430.010 | 9 | 3.83 W | 4.10 W | 3.8 A |
| 446.000 | 5 | 1.95 W | 2.03 W | 3.2 A |
| 446.000 | 9 | 3.85 W | 4.05 W | 3.8 A |

## Stray signals in CW at step 9 (1 MHz RBW)

- **70 cm, 99.9 MHz below the dial:** +12.1 dBm (16 mW) at 330.110 with the dial at 430.010, and +11.8 dBm (15 mW) at 346.100 with the dial at 446.000. So it is as strong at the bottom of the band as at 446.
- 70 cm, 99.9 MHz above the dial: +6.3 dBm with 430.010, +7.7 dBm with 446.000.
- 2 m: the strongest is the dial plus about 50 MHz, -0.1 dBm at 193.9 MHz (dial 144.300) and -2.1 dBm at 196.9 MHz (dial 146.520).

## FM, watts on the analyzer

| MHz | Step 1 | Step 2 | Step 3 | Step 4 |
|---|---|---|---|---|
| 146.520 | next to nothing | 3.49 | 8.59 | 10.48 |
| 446.000 | 2.12 | 3.87 | 5.65 | 6.76 |
| 449.900 | 1.46 | 2.98 | 5.04 | 6.52 |

Step 2 also at 144.100 (3.41 W) and 147.900 (3.51 W); step 1 at 430.010 (5.39 W), 432.500 (5.07 W), 435.100 (4.65 W) and 440.100 (3.46 W). All within 8 % of the watts we tell people.

## CW dots: the watt stops act too late

- The forward reading is high only at the start of a key-up: 9.02 and 8.82 W for 4.9 W in two of six (144.300, step 9, key held). The analyzer saw the true power within 4 % from the start, so it is the meter.
- Later dots read low: 0.71 to 0.75 of a held key's for "HHHHHH" at 20 and 30 words a minute, 0.90 for "OOO" at 20, on both bands. Part of it is that readings from the gaps are taken in.
- Our firmware takes the most it reads high, 1.5 times, off every dot. So in later dots the 25 W stop acts at very roughly 50 W and the 14 W one at 30 W, and a limit the user sets at about twice its watts. Worked out from these shares, not read at that power. At 12 V the radio sends 11 W at most on 2 m and 7 W on 70 cm.
- To mend: take the 1.5 off only at the start of a key-up, and leave the gaps' readings out.

## Still to read

CW steps 12 and 15, FM steps 2 to 4 from 430 to 446 MHz, 13.8 V, one long key-up.
