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
50 % / 90 % of characters right, dB. fldigi's are the comparison report's, taken with other text and noise, so good to about 0.5 dB beside ours; it was not run again.

| mode | before | now | fldigi, squelch off | fldigi as installed |
|---|---|---|---|---|
| RTTY 45 | -8.1 / -4.6 | -11.1 / -7.7 | -10.5 / -6.8 | -7.0 / -6.1 |
| NAVTEX | -7.1 / -5.3 | -9.5 / -7.3 | -7.8 / -5.8 | -8.0 / -6.6 |
| PSK31 | -9.7 / -6.2 | -16.4 / -13.3 | -15.1 / -12.4 | -12.7 / -11.3 |

Characters on noise, two runs of 10 minutes, before and now: CW 144+131, 144+131; RTTY 0+0, 0+0; PSK31 5+16, 1+0; NAVTEX 0+3, 0+0.

- **RTTY**: each tone summed over exactly one bit; characters placed by the best path through the whole signal, not start bit by start bit; the squelch averages longer and shuts lower, and each character is judged by its own bits too. Fading (0, 4, 8 dB): .796 .892 .934 before, .901 .964 .982 now. Text comes about 0.4 s later.
- **NAVTEX**: one-bit sums, a slow bit clock, both copies' strengths added, one lock for the bit phase and the copies' order. Fading (-2, 2, 6 dB): .511 .786 .981 before, .938 .987 .993 now. A lost station prints three `*`, then nothing.
- **PSK31**: a search (256-point FFT of the squared signal, one stage a call) finds the signal up to 50 Hz off; a slow loop holds it; the best path over the varicode table puts right a bit that makes no character. 45 Hz off (-12, -8 dB): .306 .614 before, .946 .988 now. Fading (-10, -4, 2 dB): .363 .783 .935 before, .777 .919 .949 now. PSK63 and 125 gain as much. Text comes about 1 s later.
- The radio's PSK31 recording (10 minutes): at 14 pitches from 400 to 1700 Hz neither decoder printed enough to be a text (14 characters at most); 117 in all before, 34 now. No RTTY or NAVTEX recording existed, so those are on made signals only.

## Cost (ARM compiler, -Os; time on the radio not measured)
| | RAM | flash | multiply-adds a 12 kHz sample, counted by hand, about |
|---|---|---|---|
| RTTY | 156 to 2032 B | +0.5 KB | 10 (was 13) |
| NAVTEX | 248 to 848 B | +1.1 KB | 16 (was 60) |
| PSK31 | 252 to 3960 B, and 256 B of table | +1.8 KB | 14, half of it adds (was 7); PSK125 about 4 times the path's share |

The batch-9 build's map leaves about 132 KB between the end of `.bss` and the top of the stack.

## Tests
Cases added that fail on the old decoders: strong CW, CW after silence, RTTY at -7 and -9 dB (.73 .24 before, .92 .76 now), NAVTEX at -8 dB in 3 kHz (.39, .92) and on 10 minutes of noise, PSK31 at -11 dB on frequency and 45 Hz off (.26 .02, .87 .82). RTTY and PSK31 after silence are guards. `test_textrx`, `test_navtex`, `test_decrx` and `test_dsc` pass; the ARM syntax check finds 0 errors on both branches. No firmware was built.

## Left
- Try all four on the radio; check the PSK31 bursts (one FFT stage, or 256 codes a symbol) against the audio interrupt's time.
- CW beside a strong neighbour and unevenly sent CW (the comparison's fix 5) are as they were. RTTY has no AFC: 20 Hz off, .53 right at -8 dB against .89 on frequency (.13 and .51 before).
- Benches: `~/Work/decoder-refs/jobs-text-better` (`t.sh TREE NAME`, then `bin/tb-NAME MODE SNRS`; `p.sh abl.py` for the comparison's audio).
