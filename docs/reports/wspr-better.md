# WSPR receive: level with wsprd down to -30 dB, and drift that turns back

24 Dec 2026. Branch `wspr-better`, code at `423d76e55`, on `batch-10-next` (`ff72af83b`, 363 commits merged in, no conflicts). "Before" is the decoder at `a5b8b8077`, "first" this branch at `68ff81eea`, which the review read. Measured on a computer with the radio's own code, on made-up signals and on sound this radio recorded; nothing here has been timed or run on a radio. `wsprd` is WSJT-X 2.7.0's; the approach follows its published method, the code is our own.

## What changed against "before"
1. **Weak lines:** three symbols read together, added to the one-by-one reading; up to 12 tries a candidate at other lags (`tries` in `wspr_rx.c`), the first three in every search, all in the last.
2. **The place of a signal:** the lag searched again once frequency and drift are known, both then set by all symbols; a read signal placed to a sample before it's taken out, so a weak one 4 Hz away shows.
3. **Work:** the coarse search on 16-sample blocks, and a cap of 1,100 calls a slot.

## The review's findings, fixed
| Finding | Fix | Commit | Failed before the fix |
|---|---|---|---|
| 1. A drift that turns back read worse | The decoder now looks for one: four turning shapes in the coarse search and six finer steps after it, in the last search, and in every search for a station above -15 dB, which hides others unless it goes out whole. The old one-by-one reading, tried long, is back as a 12th try. | 211431f60, 423d76e55 | `test_wspr`: 6 of 16 turning ones; 0 of 8 weak ones 4 Hz from a strong turning one |
| 2. The lag correction had no bound | One block, +-16 samples | 211431f60 | No test of its own. No line's time in any cell below is over 0.2 s off |
| 4. The Fano setting's check passed by one signal | It checks the work: 811 cycles a call at most with the setting at 1 | 211431f60 | The setting ignored in all, the short or the long tries, or held at 100 or more: each fails it |
| 6. The glue's time limit had no test, and ran from the decode's start | It runs from the window's end by UTC; `test_wspr_glue` is new | c44f5312a | The old glue fails it: sending until 0.8 s into a slot cost that slot |

Finding 3 (bank 1 under 65,536 B free) is accepted for this round.

## Before, after and wsprd
Weak ones read; SNR in 2500 Hz; the same audio to all. "Turning" goes and comes back by that much over the message.

| Of 96, at | -27 | -28 | -29 | -30 | -31 dB |
|---|---|---|---|---|---|
| Steady: before | 96 | 94 | 69 | 13 | 3 |
| first / **now** / wsprd | 96 / **96** / 96 | 96 / **96** / 96 | 96 / **96** / 96 | 88 / **88** / 88 | 58 / **58** / 73 |
| One way, 2 Hz: before | 96 | 95 | 72 | 12 | 0 |
| first / **now** / wsprd | 96 / **96** / 95 | 96 / **96** / 94 | 95 / **95** / 92 | 86 / **86** / 30 | 51 / **51** / 1 |
| Turning, 1.5 Hz: before | 75 | 37 | 4 | 0 | 0 |
| first / **now** / wsprd | 61 / **96** / 95 | 16 / **95** / 71 | 1 / **93** / 19 | 0 / **73** / 1 | 0 / **32** / 0 |

| Other cells | before | first | now | wsprd |
|---|---|---|---|---|
| Turning 1, 1.5, 2 Hz, -27 dB, of 96 (the review's) | 96, 78, 17 | 95, 62, 7 | 96, 96, 96 | 96, 96, 56 |
| Turning 3 Hz, -27 dB; 0.5 Hz, -30 dB, of 96 | 0, 14 | 0, 74 | 95, 82 | 0, 69 (1 false) |
| Warming up, 2 Hz, fast then slower, -29 dB, of 96 | 45 | 82 | 92 | 68 |
| Wandering, two turns a message, -27 dB 1 and 1.5 Hz, -26 dB 2 Hz, of 96 | 92, 55, 19 | 90, 28, 6 | 95, **50**, 18 | not run, 85, 3 |
| 4 Hz from a turning one 12 dB stronger, -25 dB, of 72 | 0 | 0 | 72 | not run |
| 4 Hz, 25 dB; 6 Hz, 30 dB from a steady one, -27 dB, of 72 | 36, 26 | 72, 42 | 72, 42 | not run, 62 |
| Alone, -30 and -31 dB, of 160 | 29, 3 | 153, 88 | 153, 87 | 154, 115 |
| Crowded, 25 a slot, two seeds, of 300 | 226, 232 | 264, 264 | 258, 260 | 275, 276 |
| Fading 0.2 Hz, -25 dB, of 96 | 94 | 95 | 95 | not run |
| 20 m live, 12 slots from 14:26 UTC | 66 | 89 | 90 | 92 (`-d` 95) |
| 30 m live, 11 slots from 14:52 UTC | 6 | 7 | 7 | 7 |
| Recorded 01:03 and 09:30 UTC; the 25 cuts | not rerun | 19, 3, 26 | 19, 3, 26 | 18, 2, 25 |

- **Not better than before:** a fast wander of 1.5 Hz, 50 for 55 (13 read only before, 8 only now), and 2 Hz, 18 for 19. That is few enough to be chance; a bigger cap doesn't change it. wsprd reads 85 at 1.5 Hz: a gap of ours.
- **The price of finding 1:** 4 to 6 of 300 on a crowded band, where the cap ends the slot. With the search for turning drift in every pass it was 8.
- **Live, 20 m:** every line read before is read now, and 24 more, 16 of them from calls heard in another slot too. 7 of ours aren't in wsprd's list and 9 of its aren't in ours; which of those are real is not known. The radio sent no decodes of its own in either recording's messages.
- **False lines:** none in 2 h of noise, 2 h of carriers, 1 h each of off-slot signals and noise crashes, or any cell here.

## Which drift is commoner on the air
Known: of the 99 lines wsprd read in the two live recordings, 87 had no drift and 12 drifted 1 Hz or more over the message (-4 Hz: 2, -3 Hz: 3, -1 Hz: 3, +1 Hz: 3, +3 Hz: 1). That is two bands in one hour. Whether a rig warming up drifts one way there was not looked at. wsprd gives whole Hz and has no figure for a drift that turns back, so how common that is isn't known; a day of recordings from many bands read by this decoder, printing the bend it found, would settle it. No choice between the two was needed: both fit in the time.

## The worst slot
Most seen: 1,093 M instructions (crowded band 1,034 M, live 20 m 1,041 M; before, 2,667 M on the same live band). At 4.1 to 4.9 ms a million, both for the 400 MHz clock and from one radio reading (`ft8-better.md`), that is **4.5 to 5.4 s**; before, 10.9 to 13.1 s. The next even minute comes 6 s after the window closes. The longest hold of the main loop is 2.5 M, 10 to 12 ms.

**When a slot runs over,** the decode stops half a second into the next slot, with the lines read so far listed. The receiver takes a slot whose audio starts up to 1.5 s late and fills the gap with silence, and stations start at 1 s, so the next slot is whole. That now holds after sending over the window's end too. A message read but not yet taken out in the last five calls before the stop is dropped (finding 6, as before).

## Size and tests
- **Flash:** `wspr_rx.c` at `-Os`, compiled alone: 7,954 B before (the review's figure), 7,133 first, 7,568 now. **RAM:** 8 B more than first for the turning drift, 4 for the limit. The arena is unchanged: 235,668 B.
- On `423d76e55`: `test_wspr` 122 passed, 0 failed, `test_wspr_glue` 11 passed, 0 failed. ARM syntax check: 163 files, 0 errors. The full host suite was not run; the firmware build is queued (`fw wspr-better`), its result not known.
- The second lag search on its own has no test that fails without it.

## Midnight, and a clock put back (24 Dec 2026)
- **The 00:00 UTC slot:** the RTC's offset kept yesterday's day for up to 64 s, then dropped it in mid-window. The review's one line (take the drop at once) reads the slot, but the drop then falls inside every JS8 message over midnight: ours stopped after 1 frame of 3 and waited for its watchdog, a heard one came in two parts. GPS time did that already.
- **Fix instead:** `clock_src` in `pmr171_ft8_glue.c` adds the days back, whichever clock it is, so the slots count on. `test/midnight.h` runs WSPR, FT8, FT4 and JS8 over midnight by RTC and by GPS. Without the fix, by RTC: WSPR's slot, one FT8 and one FT4 slot are lost and a CQ in either stops.
- **A clock put back** 20 to 500 ms in mid-window: the window goes on (`WSPR_BACK_MS`). Lost audio of less than that in the same window is then not filled in.
- **The 16 sample limit** has its test: 0.077 s off with it, a failure without.
- On `84b1ba1fa`: `test_send_glue` 3954 checks, 0 failed, `test_send_glue_rx` 1010 checks, 0 failed, `test_send_glue_fdv` 3971 checks, 0 failed, `test_wspr` 128 passed, 0 failed, `test_wspr_glue` 11 passed, 0 failed. The firmware build is queued.

## Left
- Radio: `pmr171_wspr_time` over a busy hour. `worst_ms` over 6,000 or `slice_worst_us` over 12,000 means this count is wrong; a smaller `WSPR_SLICES` or smaller slices settle it.
- Behind wsprd: -31 dB, a fast wander, 6 Hz from one 30 dB stronger, and a crowded band.
- `docs/reports/wspr-speed.md` is out of date: its slice counts, times and speed settings.
