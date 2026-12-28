# FT8, FT4, WSPR and JS8 against WSJT-X and JS8Call (running record, 23 Dec 2026)

Branch `dec-cmp-weak` from 466a91fa9. Tools and how to run a table: `tools/decoder-compare/README.weak.md`. No radio, no firmware change.
References: Debian 13's wsjtx 2.7.0+repack-1 (`jt9 -8`, `jt9 -5`, `wsprd`) and js8call 2.2.0+ds-5+b1. SNR in 2500 Hz of white noise, 12 kHz 16-bit audio, the same files to both; no receive filter on either side.

## Measured so far
Only a quick FT8 try, 4 slots a cell, so not a result yet:

| FT8, 4 slots | ours | ours, 8.5 ms a slice | WSJT-X depth 3 (a priori on) | WSJT-X depth 1 |
|---|---|---|---|---|
| 10 steady signals at -20 dB, of 40 | 1 | 1 | 35 | 27 |
| 40 signals, -24 to +10 dB, of 160 | 79 | 79 | 142 | 125 |

No false decode in either. At -20 dB WSJT-X reads our generator's signals at -20 (mean error 0.0 dB), so the two agree on the SNR scale.

## Read in the code, not yet measured
- WSJT-X ships at depth 3 ("Deep") with FT8's a priori decoding off (`mainwindow.cpp`: `NDepth` 3, `FT8AP` false). `jt9` on the command line has it on, and defaults to depth 1.
- FT8 there: up to 3 passes, each decoded signal subtracted; a fine time and frequency search a candidate; soft bits from 1, 2 and 3 symbols together; belief propagation, then ordered statistics.
- Ours: one pass over a half-symbol, half-bin spectrogram; soft bits from differences in dB of one symbol; belief propagation only (ft8_lib).
- While a decode waits, our FT8 and FT4 engine drops the next slot's audio (`subblock_done`). JS8 had the same fault and got a ring for it (js8-slots). The longest FT8 slice read on the radio is 8.5 ms (ft8-stall); a full 140-candidate slot takes 170 slices. The time of a whole decode on the radio: not known.
- `wsprd` takes an ordered-statistics decode only for a call and grid it has decoded before, so WSPR gets a column with the calls known and one without.

## Beside the merge check, by mistake
My first FT8 table, a quick WSPR try, a build of `jt9` and a short what-if run overlapped check-405's first minutes, before I saw it. If that check fails on a time limit, this may be why.

## Next
1. No full table has run: merge check check-405 has run since 21:43 UTC and was still running at 23:50 UTC, with one more queued. `~/.cache/tmp/dec-cmp-weak/dev/chain.sh` waits for no check to run (12 hours at most), builds the switched `jt9`, then runs every table, two cells at a time; the cells land in `~/.cache/tmp/dec-cmp-weak/w/results.jsonl` (`weak.py --work ~/.cache/tmp/dec-cmp-weak/w --show`). It can be started again: done cells are kept.
2. Then the what-if decoder (`dev/exp.py` there): what amplitude soft bits, half places, a one-symbol demodulator, 2 and 3 symbols, ordered statistics and subtraction each give ours.
3. Then JS8 with `tools/js8/rx_truth.py --synth`: Normal again, Turbo, and Slow and Fast with fading.
