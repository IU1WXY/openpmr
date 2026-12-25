# RTTY: a sender with two stop bits is read (25 Dec 2026)

Branch `rtty-two-stops`, from `batch-11` at 57f44ec8d (#421). Found by @IU1WXY on #421. Everything here ran on a computer, nothing on a radio. The code is at 779a29335 (b32525028, then 483aed879 and 779a29335; 483aed879 and the changelog commit after it don't build: a scripted edit cut lines it shouldn't have, put back in 779a29335).

## The cause, and the mend (`firmware/decrx/rttyrx.c`)
1. Once a bit the decoder followed the best path that ended at that moment. In the middle of a character the right path can't end, so a path of wrong starts that did end there could win, and its letters were printed. Now the character under way counts too: every path that ends on a tick of the last character is weighed with what came since (`best_end`).
2. A path that left out the first character of an over scored the same as the right one: what a character costs (2 bits) was just what its start bit read as mark loses. It costs 1.5 now (`COST_CHAR`).

Printing doesn't wait longer: 2.5 characters as before (about 0.4 s at 45 and 50 baud). A rule that waited up to 5 characters (0.8 s) while the start was in doubt was built, measured and taken out: on 112 random texts a cell it read 96 % whole at two stop bits, 97 % without it.

## Letters wrong, left out or too many, for one sent (`test_textrx`, 16 overs a cell, both speeds, after idle and at once)
| Stop bits | clean, before / now | +10 dB | +5 dB | 0 dB | -5 dB |
|---|---|---|---|---|---|
| 1 | 0.022 / 0.009 | 0.047 / 0.009 | 0.070 / 0.000 | 0.098 / 0.016 | 0.133 / 0.051 |
| 1.42 | 0.009 / 0.009 | 0.009 / 0.009 | 0.000 / 0.000 | 0.007 / 0.005 | 0.035 / 0.025 |
| 1.5 | 0.009 / 0.009 | 0.009 / 0.009 | 0.000 / 0.000 | 0.005 / 0.005 | 0.016 / 0.021 |
| 1.75 | 0.009 / 0.009 | 0.014 / 0.009 | 0.004 / 0.000 | 0.026 / 0.005 | 0.051 / 0.021 |
| 2, and our own send at 1.5 and at 2 | 0.091 / 0.009 | 0.088 / 0.009 | 0.077 / 0.000 | 0.086 / 0.005 | 0.091 / 0.030 |

Our own send set to 1 reads as 1 does. Its bits come from `Rtty_BaudotAdd`, cut out of `rtty.c`. Random texts after idle, clean, read whole at two stop bits: 52 % of 80 before, 97 % of 112 now, so a few texts in a hundred still have a wrong letter there.

## The figures the tests printed before (those not listed are the same)
| | Before | Now |
|---|---|---|
| Characters after a short over that stops, +30, +10, 0, -4 dB | 0.4, 0.4, 0.2, 0.2 | 0.0, 0.1, 0.1, 0.1 |
| After a short over that idles, -4 dB | 0.2 | 0.4 (worse) |
| After a long over that idles, -4 dB | 0.2 | 0.1 |
| After a short over that fades, +30, 0, -4 dB | 0.2, 0.0, 0.6 | 0.1, 0.1 (worse), 0.2 |
| Last three letters of a long over that fades, +30 dB | 0.62 | 0.50 (worse: one over of 8) |
| Letters that are nobody's, two overs 2.5 s and 1 s apart, 20 dB weaker | 0.65, 0.30, 0.60 | 0.70, 0.35 (worse), 0.55 |
| Dips with flushes, dips of 18 dB: letters lost | 15.43, 3.18 | 15.45, 3.10 |
| Deep fading, 0 dB: share read | 0.683 | 0.675 (worse) |
| `test_textglue`: extra letters over 10 steps of the dial | 0.58 | 0.25 |
| `test_textglue`: a letter out of the noise before an over | none in these two | one in two of them ("BTHE", "PTHE") |

Noise alone: no characters in 200 s, before and after (a scratch run). Where an over stops or idles, its last three letters come out in every run, as before.

## Tests and cost
- At 779a29335: `test_textrx` 0 failed, `test_textglue` 0 failed. The new checks on the old decoder: 25 fail. Each rule undone once: the best path asked only now, 25 fail; the cost back at 2, 8 fail; printing at 4 characters, 8 fail (the wait check).
- #422 (865273b7b) merged with 779a29335 in a scratch copy, no conflict: `test_rttytx` 96 checks, 0 failed; with the old decoder in the same copy, 84 failed.
- The ARM compiler, syntax only: 0 errors. Line for the build queue, not queued (the brief says no build): `fw rtty-two-stops test_textrx test_textglue`.
- Memory: the state stays 2,104 bytes, 428 bytes more code (compiled alone, -O2). Time on the computer, under load: 91 ns a sample for 73, and once a bit a block of 8 samples takes 3.8 us for 0.9. On the radio: not known; a receive run's `diag` (longest audio block) would tell.
