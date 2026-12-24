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

## Next
RTTY, then NAVTEX, then PSK31. Benches: `~/Work/decoder-refs/jobs-text-better` (`t.sh TREE NAME`, then `bin/tb-NAME MODE SNRS`).
