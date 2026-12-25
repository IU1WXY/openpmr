# text-better: the text decoders' gaps to fldigi closed

Briefs `cw-psk-fix` and `text-better-2` to `-10`, 24 Dec 2026; the gaps are measured in `decoder-compare-text.md` (branch `dec-cmp-text`). Computer only: nothing here ran on the radio. SNR in 2500 Hz. Older tables are in this file's history (e619a483f, e953fb496, d8dee0d17, c84b29c92, 5f8b90dd0, 553241e6d: rounds 5 to 8 in full, the crash blanker, first letters, flash, PSK63 and 125).
## RTTY and PSK31 against fldigi 4.2.06, on the same files
From `fldigi-compare`: share right (1 less the edits over the characters sent), white noise, both on the right frequency, our own test sender. "Now" is round 7's code (5f8b90dd0); fldigi with the squelch off, then as installed (on, at 30; in brackets, three plays where they differ). Three seeds: steady 600 characters each, fading 15 texts of 160, an over 10 times and then 7 s of noise ("fade": its last second falls 40 dB). Last: characters printed in that noise, in the columns' order.

| | test.13 | now | squelch off | as installed | now less squelch off, low to high seed | printed after |
|---|---|---|---|---|---|---|
| RTTY steady -11 dB | 0.075 | 0.514 | 0.401 | 0.003 | +0.095 to +0.140 | - |
| RTTY steady -9 dB | 0.318 | 0.776 | 0.713 | 0.022 (0.022 to 0.026) | +0.056 to +0.072 | - |
| RTTY steady -7 dB | 0.683 | 0.930 | 0.911 | 0.178 (0.175 to 0.178) | +0.008 to +0.040 | - |
| RTTY fading -4 dB | 0.223 | 0.464 | 0.338 | 0.059 | +0.117 to +0.131 | - |
| RTTY fading +0 dB | 0.416 | 0.625 | 0.455 | 0.218 (0.210 to 0.211) | +0.167 to +0.172 | - |
| RTTY one over, short cut -10 dB | 0.100 | 0.447 | 0.000 | 0.253 | +0.400 to +0.520 | 0.0, 0.2, 21.0, 0.1 |
| RTTY one over, long cut -10 dB | 0.136 | 0.679 | 0.330 | 0.039 (0.039 to 0.042) | +0.334 to +0.370 | 0.0, 0.5, 13.5, 0.0 |
| RTTY one over, short cut +10 dB | 0.773 | 0.940 | 0.000 | 0.267 (0.150 to 0.167) | +0.920 to +0.960 | 0.9, 0.1, 15.9, 4.0 |
| PSK31 steady -15 dB | 0.028 | 0.499 | 0.295 | 0.007 | +0.165 to +0.233 | - |
| PSK31 steady -13 dB | 0.102 | 0.850 | 0.643 | 0.071 | +0.124 to +0.259 | - |
| PSK31 steady -11 dB | 0.283 | 0.946 | 0.884 | 0.713 | +0.023 to +0.088 | - |
| PSK31 fading -4 dB | 0.266 | 0.637 | 0.495 | 0.212 | +0.134 to +0.155 | - |
| PSK31 fading -2 dB | 0.399 | 0.697 | 0.569 | 0.427 | +0.125 to +0.135 | - |
| PSK31 one over, short fade +30 dB | 0.907 | 0.853 | 0.000 | 0.427 | +0.820 to +0.920 | 0.3, 0.1, 29.5, 3.8 |
| PSK31 one over, short fade +10 dB | 0.673 | 0.560 | 0.000 | 0.480 | +0.540 to +0.600 | 0.0, 0.0, 39.1, 2.3 |
| PSK31 one over, short fade +0 dB | 0.533 | 0.413 | 0.000 | 0.420 | +0.400 to +0.420 | 0.0, 0.0, 39.9, 1.7 |
| PSK31 one over, long fade +10 dB | 0.975 | 0.965 | 0.582 | 0.968 | +0.365 to +0.394 | 0.0, 0.0, 38.8, 2.2 |
| PSK31 one over, short cut -10 dB | 0.207 | 0.793 | 0.000 | 0.613 | +0.760 to +0.840 | 0.0, 0.4, 30.2, 2.6 |
| PSK31 one over, long cut -10 dB | 0.375 | 0.956 | 0.567 | 0.965 | +0.378 to +0.398 | 0.1, 0.4, 30.9, 1.2 |

Ahead of fldigi with its squelch off in every row. As installed it leads three rows, all by under .01: PSK31's two long overs and the short fade at 0 dB. The short fade is behind test.13 here: see round 9. NAVTEX, 50 % / 90 % right: before -7.1 / -5.3 dB, now -9.5 / -7.3, fldigi -7.8 / -5.8 (squelch off; other text and noise, so good to about .5 dB).
## Round 10 (brief `text-better-10`): the last two CW losses, and PSK31's fading end
"Before" is 52c47fe23. Scenes and seeds of this round's own, all in `test_textrx`; each check fails without its fix (run with that one line put back).
- A long first letter after a pause (d1af31139): the wait for a new station's speed, all of it, now leaves room for 21 dits in what is kept. First words not read whole, of 6, mean of 8 runs, at 41, 44, 47, 22.5, 20.5, 14.5 WPM (the last three after drifting from 26, 24 and 20): before 4.12, 2.88, 1.00, 3.00, 4.50, 3.00, now 0 in all six.
- A station at another speed after our own transmission (d1af31139): `cwrx_drop` forgets the marks and the speed's hold, as a pause does. Letters lost of 109, 8 overs in turn: 27 and 15 WPM 2.62, now 0; 24 and 14 WPM 1.12, now .25; 31 and 17 WPM 3.37, now 0.
- `reach`: a length under 0 is 0 before it is made unsigned, and so is the new wait. On the computer that skips one try the radio never made.
- The 42 CW rows again, before and now on the same files: mean .8944 and .8947; the worst row .005 down (20 % uneven at 12 WPM, +10 dB, .896 to .891), the best .011 up; noise the same.
- PSK31, a short over whose last second falls 40 dB with no carrier after it (cdd4c4aa5, 094f50466): its size is followed down when its last few turns agree, not only once `q` calls it strong, which a short over never reaches. Whole of 60, test.13, before, now: +30 dB 60, 58, 58; +20 dB 26, 10, **20**; +15 dB 12, 0, **2**. On other files with the test's own sender +20 dB 8, now 19. Fresh seeds; steady -14 to -11 dB, the cuts at -8 and -10 dB and 5 minutes of noise the same to .001; deep fading at -4, 0, +6 dB .691 .821 .922, now .699 .820 .922.
- Still behind test.13 there. A faster fall (.8 at any `q`) and 5 bits after the end gave 38 of 60 at +20 dB, but broke four checks for characters printed after an over (1.5 to 1.6 for 1.0 to 1.5 allowed), so it was not taken. The stray characters after a fade over the closing carrier (2.7 at +20 dB) are as before; that faster fall brought them to .4.
- Tests: `test_textrx` and `test_textglue` 0 failed on 094f50466. The merge with `batch-11` was tested after this was written: see the hand-back.
## Round 9 (brief `text-better-9`): the review's losses against the old decoder
"Before" is 50a8a71b5's threshold decoder, "round 8" 553241e6d, "now" cc0c741cd. Letters lost an over (two speeds: of 4 overs), mean of 16 files (off the pitch 12), +10 dB unless said, the review's scenes and seeds. test.13's CW decoder was run on these too: the same as "before" in every row with a *. Behind "before" in bold.

| | before | round 8 | now |
|---|---|---|---|
| figures, slowing from 22 to 15, 20 to 14, 25 to 16, 18 to 13 WPM * | .3 .2 .3 1.3 | 12.6 22.3 4.3 6.8 | .0 .0 .1 .0 |
| 35 and 12 WPM in turn, 2 s between; 12 and 35 * | 6.9; 6.5 | 30.9; 19.0 | 4.2; 4.4 |
| 30 and 15; 15 and 30; 28 and 14; 25 and 13; 40 and 20 * | 2.8; 3.5; 4.2; .9; 5.2 | 20.7; 14.5; 20.7; 15.7; 24.1 | .4; .4; .7; **1.3**; 1.5 |
| 60 s of noise first: 13, 20, 25 WPM * | 18.2 13.5 4.3 | 13.5 6.7 4.1 | .6 .4 .4 |
| +5 dB, 40 Hz off the pitch: 12, 20 WPM; 60 Hz off * | .8 .3; 13.3 26.2 | 47.4 4.6; 55.2 56.2 | **1.3** .1; **16.0** 16.8 |
| an hour at a steady 20 WPM, of 6,283 characters | 0 | 32 | 0 |
| noise, characters in 10 minutes: white; 500, 200, 60 Hz wide; 50 crashes a second, 500 Hz wide, AGC | 278; 272 260 186; 4,063 | 9; 12 49 137; 2,537 | 9; 4 5 102; 3,026 |
- Slowing: the ticks follow the speed, so a 0 or a 9 is never longer than what is kept. Off the pitch: the filter opens to the whole offset, not half. Another speed: a gap over .9 s and 10 dits forgets the old station's marks; until a character is out, a speed that fits well is taken more readily, but not one found in noise; and the first characters wait 1.2 s (before 16 dits), so that the speed is known.
- What it costs: at a station's start, and after each pause of .9 s, the first letter comes 1.2 s after it plus 4 dits: at 20 WPM 1.4 s for 1.2. One station at -4 dB with pauses, 24 files, of some 120 letters: round 8 lost 5.3 at 28 WPM, 12.8 at 35, 3.6 at 20 and 2.0 at 13, now 6.4, 16.5, 1.8 and 1.5 (before 52, 64, 31, 27).
- Very short overs alone (`K`, `R R TU 73`, 30 a row), share right at 12, 18, 25, 32, 40, 44, 48 WPM: before .772 .846 .921 .894 .871 .678 .583, round 8 .785 .840 1.000 .974 .792 .739 .792, now **.717** .998 1.000 .977 **.819** .699 .756.
- PSK31, a short over whose last second falls 40 dB: a character may end 4 symbols after the last sure one, not 1, and the level follows a fade twice as fast. Fresh seeds, 30 files a row, test.13, round 8, now: +30 dB .913 .900 .973, +10 dB .693 .607 .687, 0 dB .553 .420 .507. The main table on the same seeds: steady -15, -13, -11 dB .432 .843 .958, now .439 .844 .960; fading -4, -2 dB .635 .700, now .634 .699; short and long cut at -10 dB .840 .960, now .880 .968. Cost: wrong characters after an over at -10 dB 2.0 to 2.3 (short), 1.5 to 1.7 (long); in 5 minutes of noise .7 to 1.0.
- Checks added to `test_textrx`: slowing, two speeds in turn, a minute of noise first, 40 Hz off, PSK31's short fade. All nine lines fail on 553241e6d's decoders. "CW short" now asks for over .9 with the cut on and more than with it off (1.00 and .93).
- Tests on cc0c741cd: `test_textrx` 0 failed, `test_textglue` 0 failed. ARM syntax check since 553241e6d: 0 errors.
## Round 8 (brief `text-better-8`): CW, and PSK31 beside a weaker carrier
CW against fldigi 4.2.06 on files not used in tuning (seeds 51 to 53, 17 files each; no change was chosen by them), share right, 20 WPM, SNR against the key-down carrier. The earlier table's files (seeds 21 to 23) had been used in tuning.

| | before | now | fldigi, squelch off | as installed | now less squelch off, low to high seed |
|---|---|---|---|---|---|
| steady -4, 0, +10 dB | .727 1.000 .987 | .985 1.000 1.000 | .826 .963 .969 | .000 .000 .920 | +.106 to +.217; +.033 to +.039; +.027 to +.034 |
| deep fading 0, +6 dB | .202 .379 | .455 .644 | .316 .502 | .000 .000 | +.111 to +.192; +.131 to +.155 |
| one short over 0, +10 dB | .767 .917 | 1.000 1.000 | .083 .067 | .000 .000 | +.900 to +.950; +.900 to +.950 |

Our own 42 rows (seeds 451 to 458, 8 of 80 characters a row), before, round 8 and round 9: this file at 52c47fe23. Their mean: .811, .895, .894.
- How (6f81397cb is PSK31; CW is bbb91bbf3 and 0035c8933): neither width was good alone, so the filter follows the speed (1.5 over a dit's length; wider only for a station off the pitch), and marks are no longer cut at a threshold: of all ways to fill the last seconds with dits, dahs and gaps the best is kept, against the signal's size within 4 dits. The speed is looked for in the last 24 marks and gaps; when it was wrong, the sound kept (2 s or more) is read again.
- What it costs the user: a letter comes 8 dits after it (.5 s at 20 WPM, plus 4 dits of looking ahead), the first ones of a station after 16 or 1.2 s. A transmission prints what waits (`cwrx_flush`), except the last 4 dits heard. With the menu's noise cut off, or a spike cut on, the old threshold decoder prints, as before. Block still sets the width.
- PSK31, a steady carrier 40 Hz away 10 dB weaker, there first: letters lost of 39: 16.1, now 2.0 (`test_textrx`); words right .865, now .990, and at -8 dB with a carrier 5 dB weaker .830, now .977 (the review's scenes). Its lines in the blocks before no longer count, and what came while it was read is gone back to. A carrier 3 dB weaker: .000, now .378; as strong: still .000. A station picked up in a pause: 5.0 of 58 lost, as before. fldigi on these files: see `fldigi-compare.md`.
- Cost: CW's state 10,576 bytes (was 132), its code 7,710 (2,594 before round 8), so about 5.1 kB more in bank 1. A block of 8 samples on the review's sound (speeds from 8 to 50 WPM): round 8 25,566 instructions at the most, not 19,304 (the firmware's small `memcpy` copies a byte at a time); now 22,651, 1,336 on average, under 5,479 in 99 of 100. The most is 57 us of the block's 667 at one a cycle, 400 MHz; the real cycles are not known. Counted in an emulator, not measured on the radio.
## Flash, and the others' cost
- 553241e6d's firmware leaves 55,832 bytes free in bank 1, 9,704 under the 65,536 its layout check asks for; layout 11 (batch 11) mends it. Round 9 adds 380 bytes to CW and -4 to PSK31, compiled alone.
- State: PSK31 13,216 bytes, RTTY 2,096. Longest block: PSK125 7,324 instructions, PSK31 5,257, RTTY 4,886; a flush while the decoder catches up 58,161 at the most. Not measured on the radio.
## Next
1. The firmware build (queued): the bytes free.
2. All four decoders on the radio. RTTY has no AFC: 20 Hz off, .53 right at -8 dB against .89 on frequency.
3. Not done, from the review's "Smaller": one sample that is not a number stops CW until a restart, and `cwrx_wpm` can show over 50.
