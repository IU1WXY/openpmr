# text-better: the text decoders' gaps to fldigi closed

Briefs `cw-psk-fix` and `text-better-2` to `-8`, 24 Dec 2026; the gaps are measured in `decoder-compare-text.md` (branch `dec-cmp-text`). Computer only: nothing here ran on the radio. SNR in 2500 Hz. Older tables are in this file's history (e619a483f, e953fb496, d8dee0d17, c84b29c92, 5f8b90dd0: rounds 5 to 7 in full, first letters, flash).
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
## Round 8 (brief `text-better-8`): CW, and PSK31 beside a weaker carrier
CW on the files fldigi 4.2.06 had (its squelch off; as installed it prints nothing under +10 dB), share right, 20 WPM, SNR against the key-down carrier; three seeds:

| | before | now | fldigi |
|---|---|---|---|
| steady -4, 0, +10 dB | .613 .989 1.000 | .991 .998 1.000 | .833 .960 .971 |
| deep fading 0, +6 dB | .248 .384 | .450 .640 | .320 .520 |
| one short over 0, +10 dB | .900 .650 | .983 .967 | .050 .117 |

Our own files, seeds not used while it was tuned, 8 of 80 characters a row; fldigi not run on them:

| | before | now |
|---|---|---|
| 12 WPM -6, -2, 0, +10 dB | .006 .991 .977 .953 | .539 .997 .981 1.000 |
| 20 WPM -6, -4, -2, 0, +10 dB | .271 .698 .988 .998 .991 | .647 .994 1.000 .998 .997 |
| 28 and 35 WPM: -2, 0, +10 dB | .985 .989 .994; .971 .981 .971 | .996 .997 1.000; .992 .997 1.000 |
| 20 % uneven, 0 and +10 dB: 12, 20, 35 WPM | .821 .824; .848 .824; .819 .828 | .856 .889; .908 .888; .895 .896 |
| 30 % uneven +10 dB; speed swinging 15 to 25 WPM, 0, +10 dB | .532; .992 .997 | .611; .991 .997 |
| marks .3 dit long, 0, +10 dB; .3 dit short | .983 .978; .980 .994 | .995 1.000; .991 **.953** |
| deep fading 0, +6, +12 dB; two-path fading +6, +12 dB | .251 .352 .503; .793 .852 | .409 .606 .858; .897 .954 |
| a station 200 Hz off, as strong, +10 dB; 100 Hz, as strong; 150 Hz, +6 dB | .997 .989; .991; .985 | 1.000 .997; .999; 1.000 |
| noise: characters a minute | 20 | .4 |
- How (6f81397cb is PSK31; CW is bbb91bbf3 and 0035c8933): neither width was good alone, so the filter follows the speed (1.5 over a dit's length; wider only for a station off the pitch), and marks are no longer cut at a threshold: of all ways to fill the last seconds with dits, dahs and gaps the best is kept, against the signal's size within 4 dits. The speed is looked for in the last 24 marks and gaps; when it was wrong, the sound kept (2 s or more) is read again.
- The one row behind, short marks at +10 dB: one file of 8 lost its first 12 letters to a wrong speed. On 16 more files .998 (before .991); all 24 together .983 for .992.
- What it costs the user: a letter comes 8 dits after it (.5 s at 20 WPM, plus 4 dits of looking ahead), the first ones of a station after 16. A transmission prints what waits (`cwrx_flush`), except the last 4 dits heard.
- The menu's noise cut off, or a spike cut on: the old threshold decoder prints, as before. Block still sets the width.
- PSK31, a steady carrier 40 Hz away 10 dB weaker, there first: letters lost of 39: 16.1, now 2.0 (`test_textrx`); words right .865, now .990, and at -8 dB with a carrier 5 dB weaker .830, now .977 (the review's scenes). Its lines in the blocks before no longer count, and what came while it was read is gone back to. A carrier 3 dB weaker: .000, now .378; as strong: still .000. A station picked up in a pause: 5.0 of 58 lost, as before. fldigi on these files: see `fldigi-compare.md`.
- Round 7's code on the review's scenes, against c84b29c92 on the same seeds: 37 lines the same; the blocker's six from .00-.06 of the words to .70-.92; RTTY's fading .497 to .769 for .499 to .772; 26 characters in half an hour of noise for 47.
- Round 8's code on all of them, same seeds: 49 lines the same as round 7's, the two with a steady carrier there first better (.865 and .856 of the words, now .990 and .996), none worse.
- Cost: CW's state 10,576 bytes (was 132), its code 7,290 (2,594), so about 4.7 kB more in bank 1. A block of 8 samples: 1,700 instructions on average, under 6,700 in 99 of 100, 19,304 at the most (a change of speed): 48 us of the block's 667 at one a cycle, 400 MHz; .6 % of the core on average. Counted in an emulator, not measured on the radio.
- **A test fails and is left for the coordinator**: `test_textrx.c`, "CW short", wants under .6 right with the short cut off when 20 ms pulses sit in the gaps. The new decoder reads .93 with it off (1.00 on). The check that the cut works (over .9 with it on) passes; the first half has nothing to measure now. Proposed: only `rs2[1] > 0.9`, or a longer pulse.
## Round 7 (brief `text-better-7`): the last review's blocker
Tests in 98ee6d939, each failing before its fix; fixes in 93777fac1 (PSK31) and f87a5d1e7 (the glue).

| PSK31 at +10 dB, 24 runs, `test_textrx` | before | now |
|---|---|---|
| a second over, 4 s after the first; a station 45 Hz away, 10 dB weaker, picked up in the pause: letters lost of both; the over gone | 13.3; 20 runs | 5.0; 0 |
| a steady carrier 40 Hz away, 10 dB weaker, there first: letters lost of 39; the over gone | 39.0; 24 runs | 16.1; 0 |
- The decoder stays with what reads well only if that isn't a steady carrier and the stronger line is farther from the dial. Round 6's own checks as before: at most .06 of 39 letters lost beside a station 10 dB stronger 40 to 100 Hz away.
- A change of speed, or of RTTY's shift or sideband: the last letters come out first (`ps ove`, `VER`; nothing before). After 5 s in another mode nothing old comes.
- PSK63 beside a stronger station 80 Hz off (stray letters 28 to 67): not fixed. One line tried, a line passed over when the one half a speed farther out is stronger, passes both tests but prints 4.0 letters for 1.5 of a station 200 Hz off, the test's limit. What it does for PSK63: not known, its scenes had not run. Also open, not in the brief: a station of the same strength 45 Hz away, picked up in a pause, isn't left (the last review's finding 2).
## Flash
- After round 7 the four decoders and their glue were 16,318 bytes, master's 8,658; round 8 adds about 4.7 kB. `-Os` for the decoders the audio interrupt runs saved 1.8 kB then and counted no slower; the Makefile's rule forbids it, and it isn't done.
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
## Tests, on 0035c8933
- `test_textrx` 1 failed (above), `test_textglue` 0. The new CW checks fail on the old decoder at -4 dB (.870 for .93), in both fadings (.642 for .70, .549 for .57) and on uneven sending (.941 for .96). ARM syntax check: 0 errors.
## Cost of the others
- State: PSK31 13,216 bytes, RTTY 2,096. Longest block: PSK125 7,324 instructions, PSK31 5,257, RTTY 4,886; a flush while the decoder catches up 58,161 at the most. Not measured on the radio.
## Next
1. The firmware build (queued): the bytes free.
2. All four decoders on the radio.
3. fldigi on the RTTY and PSK31 files: its run was not finished when this was written; the table goes in place of "The other three" from `fldigi-compare.md` when that says "Complete.". So far: RTTY -11, -9, -7 dB .514 .776 .930 for .401 .713 .911; PSK31 -15, -13 dB .499 .850 for .295 .643.
4. RTTY has no AFC: 20 Hz off, .53 right at -8 dB against .89 on frequency.
