# WSPR receive: level with wsprd down to -30 dB, for half the work

24 Dec 2026. Branch `wspr-better` from `decoders` at `a5b8b8077`; code at `feea6098c`. Measured on a computer with the radio's own code, on made-up signals and on sound this radio recorded. Nothing here has been on a radio. `wsprd` is WSJT-X 2.7.0's; the approach follows its published method, the code is our own.

## What was wrong, and what changed
1. **Weak lines.** The old receiver judged each symbol alone and ran Fano once. Now three symbols are read together as one steady stretch, added to the one-by-one reading, and a candidate gets up to 11 tries at lags 16 to 64 samples either side of the best (`tries` in `wspr_rx.c`). Three tries in every search of the band, all of them in the last. Eight stop after 300 Fano cycles a bit, three after 3,000. The three-symbol reading gave more than the retry alone: at -30 dB 9 of 96 before, 56 with one try, 85 with a list of tries.
2. **The place of a signal.** The lag is searched again once the frequency and drift are known; both are then set by all symbols, not the sync alone. Without the second lag search 1 of 96 was lost at -28 dB and 2 at -29.
3. **A weak one 4 Hz from a strong one.** What the subtraction left came from the lag: 4 to 8 samples off, so each symbol's edges stayed behind. The sent symbols are known by then, so three lags now place it to a sample: at 25 dB stronger 26 of 72 before that step, 64 after. The amplitude is averaged over 3 symbols, was 7: with fading, 18 of 72 before, 69 after. A frequency correction added nothing clear (71 and 69 of 72) and was left out.
4. **Work.** The coarse search now uses the same 16-sample blocks as the fine one: about 3 M instructions a candidate, was 37 M. A slot ends after 1,100 calls, and on the radio half a second into the next slot, with what it has read by then.

## Against wsprd
Weak ones read; SNR in 2500 Hz; the same audio to all three. No program gave a false line in any made-up cell.

| Alone, of 96 | -20 to -27 | -28 | -29 | -30 | -31 |
|---|---|---|---|---|---|
| `master` | 96 each | 92 | 65 | 9 | 1 |
| now | 96 each | 96 | 96 | 92 | 49 |
| wsprd | 96 each | 96 | 96 | 92 | 58 |
| wsprd `-d` | 96 each | 96 | 96 | 92 | 59 |

Six a slot, of 144, at -30 and -31 dB: `master` 22 and 1, now 140 and 90, wsprd 143 and 100, `-d` 143 and 99.

| Pairs of dec-rec-2, -28 dB, of 24 (Hz apart, dB stronger) | alone | 4, 8 | 8, 8 | 12, 8 | 4, 15 | 8, 15 | 12, 15 |
|---|---|---|---|---|---|---|---|
| `master` | 21 | 19 | 24 | 24 | 14 | 24 | 24 |
| now, wsprd and `-d` | 24 | 24 | 24 | 24 | 24 | 24 | 24 |

`master`'s 19 was 18 in dec-rec-2: why is not known.

| More pairs, -27 dB, of 72 | 4, 8 | 4, 15 | 4, 25 | 2, 15 | 6, 15 | 4, 20, up to 2 Hz drift | 4, 20, fading 0.1 Hz, -25 dB |
|---|---|---|---|---|---|---|---|
| `master` | 67 | 55 | 28 | 36 | 58 | 38 | 7 |
| now | 72 | 72 | 72 | 71 | 72 | 72 | 70 |
| wsprd / `-d` | 72 / 72 | 72 / 72 | 70 / 70 | 72 / 72 | 72 / 72 | 72 / 72 | 70 / 71 |

The strong ones were all read by all.

| Of 96 | Drift 0, 1, 2, 3, 4 Hz over the slot, -29 dB | Fading 0.1 Hz -27 dB, 0.3 Hz -26 dB, 0.8 Hz -24 dB |
|---|---|---|
| `master` | 69, 62, 68, 73, 69 | 61, 86, 96 |
| now | 96, 96, 96, 96, 96 | 93, 96, 96 |
| wsprd | 96, 83, 79, 86, 89 | 95, 96, 96 |
| wsprd `-d` | 96, 85, 81, 87, 90 | 95, 96, 96 |

Drift needed no change of its own: `master` already looked for it and lost to noise, not to drift.

- **The 25 cuts** of the recorded -25 dB line: `master` 3, now 24, wsprd 25. (dec-rec-2 had 10 for `master`; its cuts were gone, and mine were made again from the recording. Why they differ is not known.)
- **Recordings.** 09:30 UTC, 19 slots: `master` 0 lines, now 3, wsprd 2, both of them among our 3. 01:03 UTC: `master` 16, now 19, wsprd 18. On an earlier version of this branch 17 of those were the same.
- **A crowded band**, 25 a slot from -28 to 0 dB, of 300: `master` 223, now 261, wsprd 267, `-d` 281. Ours is cut by the cap there: with a quarter more work an earlier version went from 263 to 274.
- **False lines:** 0 in 30 minutes of noise; 0 in 20 slots of carriers, wandering carriers, CW, RTTY and FT8- and FT4-like keying, up to 25 dB over the noise. With every threshold taken off, so that all peaks get all tries: 0 in both.
- One line in 2 of the 25 cuts is ours alone (-31 dB, the same station at the right time in both). Real or false is not known; the third line at 09:30 likewise.

## The price on the radio
Instructions on a computer (without vector code within 12 %), at the 4.1 to 4.9 ms a million taken from one radio reading in `ft8-better.md`. **Not timed on the radio for WSPR.**

| A slot | `master` | now |
|---|---|---|
| Empty band | 40 M, 0.2 s | 79 M, 0.3 to 0.4 s |
| 4 stations at -29 dB | 518 M, 2.1 to 2.5 s | 289 M, 1.2 to 1.4 s |
| 25 stations, the worst slot | 2,283 M, 9.4 to 11.2 s | 1,024 M, 4.2 to 5.0 s |
| Longest hold of the main loop | 9.5 M, 39 to 47 ms | 2.5 M, 10 to 12 ms |

The next even minute comes 6 s after the window closes, and a slot whose audio starts over 1.5 s late is skipped. So by this count `master` misses the slot after a crowded one; now it should not. What the user would notice: the list up to 5 s after the slot's last sound, and keys and the screen that wait 10 to 12 ms at most while it decodes, where it was about 40.

- **RAM:** 8 B more static. The mode arena, which WSPR has to itself: 222,492 -> 235,668 B of 262,144.
- **Flash:** `wspr_rx.c` 9,260 -> 8,260 B by the ARM compiler at `-O2`, not linked: 1,000 B less. The glue's time limit is not counted.

## Tests
On `feea6098c`: `test_wspr` 120 passed, 0 failed (112 before); ARM syntax check of the 4 files that changed, 0 errors. The old receiver fails the new checks at -30 and -31 dB, beside a strong one, and the cap. Each of these taken out alone fails a check: all but the first try, the long tries, the three-symbol reading, the lag placed to a sample, 3 symbols averaged in place of 7, the cap. Not covered by a host test: the glue's time limit, and the second lag search on its own.
- **One old check was changed:** "1 Fano cycle a bit reads fewer" now uses signals 4 dB weaker. The new receiver reads all four of the old ones without looking back once, so the check could no longer tell. Its condition is the same.
- `passes` is 3 by default, was 2, and the defaults check follows.
- Not run: the full host suite. A firmware build is queued (`fw wspr-better`), its result not known.

## Left
- 9 of 96 behind wsprd at -31 dB, and 6 to 20 of 300 on a crowded band, where more work would pay if the radio proves faster than counted.
- Radio: `pmr171_wspr_time` over a busy hour. `worst_ms` over 6,000 or `slice_worst_us` over 12,000 means this count is wrong; a smaller `WSPR_SLICES` or smaller slices settle it.
- `docs/reports/wspr-speed.md` is out of date: its slice counts, times and speed settings.
