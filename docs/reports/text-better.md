# text-better: the text decoders' gaps to fldigi closed

Briefs `cw-psk-fix` and `text-better-2` to `-6`, 24 Dec 2026; the gaps are measured in `decoder-compare-text.md` (branch `dec-cmp-text`). Computer only: nothing here ran on the radio. SNR in 2500 Hz. Older tables are in this file's history (e619a483f, e953fb496, d8dee0d17).

## CW: a strong signal was blanked
- Cause: the crash blanker's mean level stood still while it blanked. Now, after 8 ms in a row, it looks at what it holds back: a quarter of the energy within about 100 Hz of the pitch is a station, and it lets go; anything else stays blanked, 104 ms at most.
- Share right at 5, 10, 15, 20, 25, 30, 40 dB: before .980 .983 1.000 .974 .159 .146 .215; now .980 .983 1.000 .990 1.000 1.000 1.000. Noise as before.

## The other three: before, now, fldigi
50 % / 90 % of characters right, dB. fldigi's are the comparison report's, taken with other text and noise, so good to about 0.5 dB beside ours. They may also be too low: see Next.

| mode | before | now | fldigi, squelch off | fldigi as installed |
|---|---|---|---|---|
| RTTY 45 (before the rounds below) | -8.1 / -4.6 | -11.1 / -7.7 | -10.5 / -6.8 | -7.0 / -6.1 |
| NAVTEX | -7.1 / -5.3 | -9.5 / -7.3 | -7.8 / -5.8 | -8.0 / -6.6 |
| PSK31 (before the rounds below) | -9.7 / -6.2 | -16.4 / -13.3 | -15.1 / -12.4 | -12.7 / -11.3 |

## Round 6 (brief `text-better-6`): the last review's findings
The review's own scenes, other seeds than the tables below; "round 5" is d8dee0d17. Fixes in 15813b4db, tests in 351e79f6c: the eight checks on a neighbour and on a station outside the 50 Hz failed before the fixes, none after.

| | round 5 | now |
|---|---|---|
| a station 10 dB stronger 40, 60, 80, 100 Hz away: words right of the one being read | .44 .85 .44 .46 | 1.00 .99 1.00 1.00 |
| a carrier 10 dB stronger 50 Hz away | .57 | .95 |
| one alone at +20 dB, 200, 220, 280, 300 Hz off: letters printed of 149 | 104 85 80 94 | 1.5 .3 1.1 4.2 |
| RTTY 45, deep fading -4, 0, +4 dB (back level 2.2) | .474 .651 .764 | .493 .651 .764 |
| RTTY +20 then -5 dB, 1 s apart: nobody's characters (letters lost) | 1.1 (.30) | 1.5 (.17) |

- The rest of a tenth of the cells is the same or better: PSK31 fading .701 .759 (.696 .753), steady .712 .956 (.711 .959), PSK63 -1 dB .615 (.594), PSK125 -8 dB .696 (.685); the dial, the gaps, random operations (883 of 1,975 words, 885) within their spread; 9 characters in 20 minutes of noise (15).
- New tests for changes nothing caught: `held` after a big step (2.49 letters lost for 1.90), an over that ended (13 for 5 of 60 could be read again), a dial step of 100 Hz. Each fails with its change made. Still not caught: a held station near by read again in place of tuned to. That line ran 3 times in 1,307 words of random operations and never in six other scenes; left as it is.
## Flash
- 1.6 kB less of the 6 kB asked for, 17,938 to 16,318 bytes for all four decoders and their glue (built and linked alone with the ARM compiler, the C library not counted), master's 8,658. Every figure `test_textrx` and `test_textglue` print is the same as before it, the time a sample aside.
- What did it: the states' small fields first, their arrays last (664); the Morse table packed (about 540); one copy of the slow oscillators' step and of the search's window; NAVTEX's receiver at `-Os`, which the main loop runs in receive only, as the DSC decoder's. Tables are only 872 bytes now, so building more of them at start gives little: PSK's varicode, 512, is the largest, and the transmitter reads it too. `batch-10`'s 70,688 free is likely to fall under the floor of 65,536: the queued build says by how much.
- The way to 1.8 kB more: `-Os` for `cwrx.c`, `rttyrx.c`, `pskrx.c` and the glue, 14,548 bytes. The audio interrupt runs them, so the Makefile's rule and the brief forbid it, and it isn't done. Counted by emulation it is no slower: the longest block 7,282 instructions for 7,324, a flush 56,893 for 58,161.
## Round 5: the dial and the gaps
Figures on 203622a41, two seeds a cell; "master" is 996497c34, "round 4" b839831ce. Words read twice: 0 in 14,960 overs. How each was fixed: this file at d8dee0d17.

| letters lost a run of 24 words (extra ones) | master | round 4 | now |
|---|---|---|---|
| PSK31 +10 dB, 20 steps of 1 Hz, .3 s apart | 0 (.8) | 25 (2.4) | 0 (.3) |
| 3 steps of 10 Hz, .7 s apart | 10.3 (1.3) | 7.8 (1.2) | 8.4 (.6) |
| RIT, 20 Hz at once (the glue doesn't see it) | 4.1 (1.9) | 1.9 (1.3) | 1.8 (.6) |
| RTTY, 10 steps of 1 Hz, .5 s apart, +10 dB; 0 dB | 0 (.2); .5 (.5) | .8 (1.9); 1.0 (2.6) | 0 (.4); 0 (.9) |

Characters that are nobody's (letters lost), two overs of 40 letters, 1.0, 1.5, 2.2, 2.7 s apart:

| first, second | master | now |
|---|---|---|
| PSK31 +30, +30 dB | 1.0 1.1 1.0 1.1 | .2 .1 .1 .2 |
| PSK31 +20, 0 dB | 1.1 .9 .9 1.1 (.35 .03 0 0) | .7 .7 .7 .6 (.04 .01 0 0) |
| PSK31 +20, -5 dB | .9 .9 .9 .8 (5.6 4.5 5.3 5.1) | 1.0 .9 1.1 .9 (.3 .03 0 0) |
| RTTY +30, +30 dB | 0 0 0 0 | .4 .4 .7 .6 |
| RTTY 0, 0 dB | 1.1 1.0 1.0 1.1 (.4 .3 .4 .4) | 1.1 1.2 1.1 1.1 (.1 .1 .1 .1) |
| RTTY +20, 0 dB | .6 .4 .5 .6 (.3 .2 .3 .3) | .8 .8 .8 .8 (0 .1 0 0) |

RTTY on strong signals still prints about half a character a gap more than master.
## First letters
- Lost an over with 16, 32 and 64 idle bits, the worst of 0, 8 and 15 Hz off. PSK31 at +10 dB .01 0 0 (master .53 0 0), at 0 dB .01 0 0 (.65 .03 0), at -8 dB .32 .15 .04 (15.7 15.1 13.9).
## Share of 160 letters right
| | master | round 3 | now |
|---|---|---|---|
| PSK31 deep fading -4, -2 dB | .261 .380 | .696 .755 | .696 .756 |
| PSK31 steady -16, -14, -11 dB | .013 .049 .266 | .263 .739 .958 | .210 .713 .964 |
| RTTY 45 fading -4, 0 dB | .230 .422 | .489 .649 | .476 .649 |
| RTTY 45 steady -10, -8 dB | .151 .542 | .698 .904 | .698 .904 |
| PSK63 fading -1, +1; steady -13, -11 dB | .260 .404; .009 .042 | not run | .612 .722; .195 .680 |
| PSK125 fading +2, +4; steady -10, -8 dB | .285 .413; .016 .054 | not run | .550 .623; .201 .691 |
| RTTY 50 fading -3, +1; 75 -2, +2; 100 0, +4 dB | .271 .456; .327 .498; .418 .566 | not run | .539 .675; .578 .704; .647 .770 |

- An hour of noise: PSK31, 63, 125 28, 63, 105 characters (master 72, 125, 307); RTTY 45, 75, 100 none (master none).
## Tests, on 620a3731b
- `test_textrx`, `test_textglue`, `test_decrx`, `test_navtex`, `test_romtab`: 0 failures. ARM syntax check: 170 files, 0 errors. No firmware build yet: queued.
## Cost
- State: PSK31 13,216 bytes, RTTY 2,096. Longest block, counted on the last review's files: PSK125 7,324 instructions (round 5: 7,135), PSK31 5,257, RTTY 4,886: 9 to 26 us of the block's 667. A flush while the decoder catches up, at a transmission or a far dial step: 58,161 at the most (60,443), 73 to 208 us. Not measured on the radio.
## Next
1. The firmware build (queued): the bytes free. Under the floor, the coordinator decides on `-Os` above, or room elsewhere.
2. Then try all four decoders on the radio.
3. fldigi on the same files (brief `text-cmp-fldigi`): `~/.cache/tmp/text-cmp-fldigi/all.sh` still runs, on e246ea5be; `ours.sh 203622a41` there gives this code's side.
4. RTTY has no AFC: 20 Hz off, .53 right at -8 dB against .89 on frequency.
5. The review's finding 4, not in this brief: a change of PSK speed drops the last second of text.
