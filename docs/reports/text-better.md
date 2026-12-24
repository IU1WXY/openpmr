# text-better: the text decoders' gaps to fldigi closed, worst first

Brief `cw-psk-fix`, 24 Dec 2026; the gaps are measured in `decoder-compare-text.md` (branch `dec-cmp-text`). Computer only: nothing here ran on the radio. SNR in 2500 Hz.

## 1. CW: a strong signal was blanked (done; also alone on `cw-blank`, from `small-fixes-3`)
- Cause: the crash blanker's mean level stood still while it blanked, so a signal over about 20 dB that came up after a quiet spell, or any sound after digital silence, kept it shut.
- Now, after 8 ms in a row, it looks at what it holds back: a quarter of the energy within about 100 Hz of the pitch is a station, and it lets go; anything else stays blanked, 104 ms at most.
- Share right on the report's own audio at 5, 10, 15, 20, 25, 30, 40 dB: before .980 .983 1.000 .974 .159 .146 .215; now .980 .983 1.000 .990 1.000 1.000 1.000. fldigi (squelch off) .987 at 30 dB.
- Host cases that failed before: strong CW at 25, 30 and 40 dB at 12, 24 and 36 WPM; CW after silence and near silence. The crash cases (3 ms, and a new 40 ms one) read as before: 1.00 and .61.
- 10 minutes of noise: 144 characters before, 144 now.
- The radio's recording (10 minutes at 7.030 MHz, USB): the blanker does not trip on signals there (2 times, 3 ms at the longest), before or now, so the radio's AGC hid the fault for that band and evening. Started on a silent first sample, the old decoder stayed blanked for the whole 10 minutes; the new one for 104 ms. Whether the radio's own audio starts silent is not known.
- Cost: 20 bytes of RAM, nothing a sample unless blanking (then 6 multiply-adds).

## The other three: before, now, fldigi
50 % / 90 % of characters right, dB. fldigi's are the comparison report's, taken with other text and noise, so good to about 0.5 dB beside ours. They may also be too low: see "Against fldigi on the same files".

| mode | before | now | fldigi, squelch off | fldigi as installed |
|---|---|---|---|---|
| RTTY 45 | -8.1 / -4.6 | -11.1 / -7.7 | -10.5 / -6.8 | -7.0 / -6.1 |
| NAVTEX | -7.1 / -5.3 | -9.5 / -7.3 | -7.8 / -5.8 | -8.0 / -6.6 |
| PSK31 | -9.7 / -6.2 | -16.4 / -13.3 | -15.1 / -12.4 | -12.7 / -11.3 |

Characters on noise, two runs of 10 minutes, before and now: CW 144+131, 144+131; RTTY 0+0, 0+0; PSK31 5+16, 1+0; NAVTEX 0+3, 0+0.

- **RTTY**: each tone summed over exactly one bit; characters placed by the best path through the whole signal, not start bit by start bit; the squelch averages longer and shuts lower, and each character is judged by its own bits too. Fading (0, 4, 8 dB): .796 .892 .934 before, .901 .964 .982 now. Text comes about 0.4 s later.
- **NAVTEX**: one-bit sums, a slow bit clock, both copies' strengths added, one lock for the bit phase and the copies' order. Fading (-2, 2, 6 dB): .511 .786 .981 before, .938 .987 .993 now. A lost station prints about 6 characters, `*` and some letters, then nothing.
- **PSK31**: a search (256-point FFT of the squared signal, one stage a call) finds the signal up to 50 Hz off; a slow loop holds it; the best path over the varicode table puts right a bit that makes no character. 45 Hz off (-12, -8 dB): .306 .614 before, .946 .988 now. Fading (-10, -4, 2 dB): .363 .783 .935 before, .777 .919 .949 now. PSK63 and 125 gain as much. Text comes about 1 s later.
- The radio's PSK31 recording (10 minutes): at 14 pitches from 400 to 1700 Hz neither decoder printed enough to be a text (14 characters at most); 117 in all before, 34 now. No RTTY or NAVTEX recording existed, so those are on made signals only.

## Cost (ARM compiler, -Os; time on the radio not measured)
| | RAM | flash | multiply-adds a 12 kHz sample, counted by hand, about |
|---|---|---|---|
| RTTY | 156 to 2040 B | +0.5 KB | 10 (was 13) |
| NAVTEX | 248 to 848 B | +1.1 KB | 16 (was 60) |
| PSK31 | 252 to 6816 B, and 1.3 KB of tables | +1.8 KB | 14, half of it adds (was 7); PSK125 about 4 times the path's share |

The batch-9 build's map leaves about 132 KB between the end of `.bss` and the top of the stack.

## After the review (brief `text-better-2`)
Commits 943c439d1 to the last on this branch that touches `firmware/`. "Old" is the merge base 4d5ba482d, "before" 43cb164c6.

Characters printed after the text of an over (long overs, 16 to 20 a cell, 7 s of noise after each), at +30, +10, 0 dB:

| ending | RTTY old | before | now | PSK31 old | before | now |
|---|---|---|---|---|---|---|
| stops at once | 1.1 .7 .5 | about 15 10 7 | 0 0 0 | 1.1 1.1 1.0 | 6.4 6.2 6.2 | 0 0 0 |
| idle mark or carrier first | 0 0 0 | about 12 9 7 | 0 0 .1 | .9 .8 .8 | 4.8 4.7 4.5 | .4 .3 .2 |
| fades out, 40 dB in 1 s | .5 0 0 | about 14 9 7 | 0 0 0 | .8 .1 0 | 6.2 5.0 4.1 | .2 .7 .2 |

("Before" for RTTY counts every made-up character, a few tenths of them before the text.)
- Short overs (5 characters): RTTY 0 to .2. PSK31 .1 to .2 when it stops or idles (old .2 to 1.2). **Over the old**: PSK31's short over that fades out, 1.1 to 1.8 (old 0 to .4); the long one that fades from +10 dB, .7 (old .1); and at -8 to -12 dB, where the old ones lost most of the text, up to about 1.
- The last characters come out whole when the over stops or idles, +30 to 0 dB. Fading from +30 dB, .2 of a character is lost in RTTY (old .3) and .2 in PSK31 (old .1).
- How: a running sum notices within about a character that the signal has gone, while the noise's characters still wait in the decoder. An RTTY character also has to gain more on an idle mark than noise does.
- Cost, steady noise: RTTY none seen (.705 to .708 right at -10 dB), PSK31 none seen (.575 to .577 at -14 dB). In deep fading both lost much more: next section.
- On an hour of noise (three runs of 20 minutes) PSK31 printed 26 characters now and 30 before; RTTY 0 now and 0 before.

Longest audio block, instructions, counted as the review did; times are for the radio's 400 MHz, from two instructions a cycle (the core's most) to the review's plain model:

| | old | before | now | time now |
|---|---|---|---|---|
| PSK125 | 1,684 | 42,782 | 2,418 | 3.0 to 8.2 us |
| RTTY | 479 | 1,777 | 2,183 | 2.7 to 8.0 us |
| NAVTEX | 2,076 | 1,469 | 1,600 | 2.0 to 6.3 us |

- PSK31's bit is worked in six parts, one a call at 8 calls a bit, and chooses as before: 400,000 random symbols, 0 choices differ. The review's 43 codes a call would still have been about 6,000 instructions, so the sums the codes share are made first. The search's FFT fills one block while it works on the other (2 KB more).
- Main loop: NAVTEX already runs there, from a ring the interrupt fills (`pmr171_dec_glue.c`), and RTTY and PSK31 could use the same way. Whether nothing would be lost is not known: it needs the main loop's longest pause measured on the radio against the ring's length.
- NaN, infinity or a sample of 1e7 or more counts as silence in all three. A second of noise at 1e9 and then 5 s of normal noise: RTTY misses the first 2 characters, then reads.
- Before a transmission the waiting characters are printed at once, as master's decoders had printed them by then. When the mode is left instead they still wait, as the review found: not changed.
- Tests, each seen failing first: 24 cells of ends for each mode, 5 bad samples for each decoder (3 of NAVTEX's 5 failed), the print before TX, and one for each of the review's four mutations, all caught now.

## Deep fading (brief `text-better-3`)
"e246ea5be" is the decoder of the section above, "now" 4fee569c0. Computer only. Fading as before: the size goes from 1 to .06 and back 0.3 to 0.7 times a second; SNR against the unfaded signal.

Why the text went missing, counted over 40 overs of 160 characters, PSK31 at -4 dB: .562 of the characters sent were printed, .119 were read right and then dropped after a fade taken for the over's end, .003 were dropped at the start, .315 were never read right (the same in 43cb164c6). Of the dropped .119, .041 were sent with the signal under .3 of its full size, .044 up to .55 and .034 over that, when it was back: the squelch started again from under noise's level and by its averaging needs at least 0.9 s of clean signal to open. At -2 dB: .092 dropped, .001 at the start, .261 never read right.

Why longer overs lose more: with 80 characters .092 were dropped, with 160 .119. By quarters of the long over the loss against 43cb164c6 was .02 .08 .15 .15: 43cb164c6 reads better as the over goes on (.61 to .70) and e246ea5be does not (.59 to .55). The cause is the second fault below. The test for the end weighs each symbol's size, and until that measure settled it took fewer fades for an end. Share dropped at 40, 80, 160 and 240 characters an over: .074 .092 .119 .131 as it was, .184 .164 .160 .156 with the measure right from the start. So e246ea5be on a radio that has listened for a while drops about .16 whatever the length.

- **Now**: what is read while the signal is in doubt waits. When the signal comes back it is printed; after 3 s without one it is dropped. RTTY the same.
- **A second fault, in 43cb164c6 too**: the PSK31 decoder's measure of a symbol's size began at almost nothing and took up to about 16 s to settle, at the start and after digital silence, so each bit counted as fully sure until then. Fixed; it gives most of the gain over 43cb164c6. A decoder that has listened to noise for a while never had it, so on the radio that part shows only in the first seconds.
- Characters from noise just before an over are mostly left out as well (.3 an over on a strong signal, 3 before). On a weak one (-8 dB) a stray space or two still comes before the text.

Share right, common / with extra characters as errors (40 to 60 overs a cell):

| | dB | master | 43cb164c6 | e246ea5be | now |
|---|---|---|---|---|---|
| PSK31, 80 characters | -4 | .239 / .239 | .632 / .555 | .585 / .546 | .696 / .628 |
| | -2 | .378 / .377 | .714 / .624 | .668 / .628 | .755 / .691 |
| PSK31, 160 characters | -4 | .282 / .281 | .672 / .610 | .573 / .552 | .702 / .637 |
| | -2 | .381 / .379 | .735 / .674 | .655 / .626 | .755 / .691 |
| the report's own overs, 80 | -4 | .272 / .271 | .659 / .571 | .604 / .569 | .696 / .627 |
| | -2 | .396 / .393 | .721 / .631 | .676 / .637 | .760 / .696 |
| the same, 160 | -4 | .274 / .273 | .681 / .622 | .567 / .545 | .703 / .646 |
| | -2 | .389 / .387 | .742 / .675 | .651 / .626 | .761 / .709 |
| RTTY, 80 characters | -4 | .220 / .219 | .494 / .426 | .365 / .358 | .496 / .454 |
| | 0 | .434 / .433 | .667 / .577 | .551 / .543 | .661 / .626 |
| RTTY, 160 characters | -4 | .225 / .224 | .496 / .444 | .367 / .361 | .493 / .454 |
| | 0 | .438 / .437 | .669 / .615 | .551 / .545 | .662 / .631 |

(e246ea5be on "the report's own overs" is from the run before, 36 to 40 overs, partly other seeds.) RTTY stays within .8 of a point of 43cb164c6, PSK31 is over it everywhere. Steady noise, PSK31 at -11, -13, -14, -15, -16 dB: .911 .721 .575 .411 .214 in 43cb164c6, .954 .801 .642 .423 .174 now: 4 points down at -16.

Characters after the text of an over, as counted before, at +30, +10, 0, -8, -12 dB (60 to 100 overs each):

| PSK31 | master | now | now, by time |
|---|---|---|---|
| short, stops | .75 .75 .69 .23 0 | .03 .05 .03 .13 .33 | .03 .05 .03 .02 .07 |
| short, idles | .86 .84 .84 .11 .05 | .02 .02 .02 .02 .57 | .02 .02 .02 .02 .03 |
| short, fades out | .55 .07 .03 .01 0 | .13 .15 0 .10 .25 | .03 .02 .02 .02 .17 |
| long, stops | .77 .70 .66 .10 .08 | .02 0 .03 .10 .10 | .02 0 .03 .03 .07 |
| long, idles | .81 .82 .75 .09 .05 | 0 0 0 0 .42 | 0 0 0 0 .05 |
| long, fades out | .51 .06 0 0 0 | 0 .15 0 .03 0 | 0 0 .02 .02 .02 |

- "By time" counts only characters whose last bit lies after the signal's end; master's own are .10 to .86 there. By it now is better than master in every case but the short over fading out at -12 dB (.17 against .11). By the old count it is over master at -8 and -12 dB and when fading from +10 dB: that count also takes in the over's last letters read wrong, and at -8 to -12 dB master printed little of the text at all.
- RTTY after an over is as in e246ea5be within .07 (0 to .08 from +30 to 0 dB).
- An hour of noise: PSK31 8 characters (26 before), RTTY 0. PSK125, 20 minutes: 16.
- Worse than before: a 5-letter PSK31 over that fades out from +30 dB loses .9 of a letter (.2 in e246ea5be, .1 in master); a long one .3, as before.
- Longest audio block, instructions: PSK125 2,524 (limit 2,526, 1.5 times the old 1,684; 2,418 before), RTTY 2,200, the same with a signal that fades, returns and ends. No room is left there. RAM: PSK31 +152 bytes, RTTY +32.

- What the reader sees: in a fade the text stops and then comes in a burst. A PSK31 character comes 1.1 s after its last bit on average, as before; 1 to 3 in a hundred take over 1.5 s, the longest 2.3 s. At PSK63 and PSK125 the wait is counted in symbols, so 1.5 and 0.8 s: a longer fade there still loses text.
- Two overs less than 3 s apart: the noise between them may be printed when the second starts.

## Against fldigi on the same files (brief `text-cmp-fldigi`): not finished
- No figure of fldigi's yet. The driver (`fld.py`) stopped listening before fldigi's window had printed everything: on a busy computer the same RTTY file gave 238 characters once and 317 the next eight times, the 238 being the start of the 317. The comparison report's figures came through the same driver; whether they lost text is not known.
- The driver now waits for the window. The run first plays one file twelve times and stops if the lengths differ by more than 2.
- That run compares e246ea5be, the decoders before the change under "Deep fading".

Next: `~/.cache/tmp/text-cmp-fldigi/all.sh` runs by itself between merge checks (`all.log`; it gives up after 6 hours a step). When `all.log` ends in "figures in result.txt", put `result.txt` here: the two SNRs a mode in place of the fldigi columns above, fldigi's column in this table, and the text after an over. If it ends in "exit 5", fldigi still prints the same file differently: no figures.

## Tests
`test_textrx` now sends 12 overs of about 160 characters through the deep fading: PSK31 at -2 dB .776 (limit .72, e246ea5be .673), RTTY at 0 dB .683 (limit .63, e246ea5be .572); its 48 cells of text after an over are as they were. About 14 s in all on a busy computer. On 4fee569c0 `test_textrx` and `test_decrx` pass; ARM syntax check 0 errors in 6 files.

Cases added that fail on the old decoders: strong CW, CW after silence, RTTY at -7 and -9 dB (.73 .24 before, .92 .76 now), NAVTEX at -8 dB in 3 kHz (.39, .92) and on 10 minutes of noise, PSK31 at -11 dB on frequency and 45 Hz off (.26 .02, .87 .82). RTTY and PSK31 after silence are guards. `test_textrx`, `test_navtex`, `test_decrx` and `test_dsc` pass; the ARM syntax check finds 0 errors on both branches. No firmware was built.

## Left
- Try all four on the radio.
- CW beside a strong neighbour and unevenly sent CW (the comparison's fix 5) are as they were. RTTY has no AFC: 20 Hz off, .53 right at -8 dB against .89 on frequency (.13 and .51 before).
- Benches: `~/Work/decoder-refs/jobs-text-better` (`t.sh TREE NAME`, then `bin/tb-NAME MODE SNRS`; `p.sh abl.py` for the comparison's audio).
