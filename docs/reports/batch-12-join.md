# batch-12-join: AM's mend, FreeDV's tail and the Morse filter with power in watts (25 Dec 2026)

Branch `batch-12` from `origin/watts` (8db45c8d1). Firmware at 600c3f76c; tests and lists at d932b99b4. No radio, no key-up, no firmware build, no pull request.

## The merges
`freedv-tail` 489aa3b8b, no conflict. `cw-live` 99a45fead: the Makefile's test list. `am-bench` 7005dcd0c: five files, both sides kept; the manual's AM lines written anew. `batch-11` 52a5545ad: none. The mends: b2a11f75f.

## 1. AM and the watts
- **The brief and the code differ.** On the built-in table the figure was already AM's peak. The quarter was only on a band whose power table the user filled in.
- Built-in table: AM's level was 0.976 of CW's drive, the old modulator's. The new envelope peaks at the drive itself, so it is 1.0. With 0.976 left, the peak had 2.5 % more drive than asked for.
- Filled table: read at the figure, not a quarter, at 0.875 of FM's drive, as CW. **That is more drive than before in AM there**: the changelog and the manual say so.
- The tuner's lowest step in watts on a filled table is no longer four times the figure in AM.
- **A tune in AM** is a plain carrier at TUNE's 1.037, but took AM's level. It takes TUNE's now.
- The limiter's 1.037 never touches AM: with it and without it the output is the same to the bit (`test_voicelim`, which now runs AM through its own map).
- The 20 W hold, the watt limit and a protection's step hold the peak (`test_wattset`, `test_pwrtab`). While keyed, watt protection still sees the average: AM's carrier, about a quarter.
- The map's supply is now the one the watts are worked out with, as read in receive.
- By the model (CW readings of the second test radio, power range 1), 20 m. Peak and carrier in W, no reading in AM:

| Asked | 12.0 V: peak, carrier | 13.8 V: peak, carrier |
|---|---|---|
| 1 W | 0.94, 0.26 | 0.85, 0.23 (under step 13 the readings are 12.0 V's) |
| 5 W | 5.00, 1.34 | 4.66, 1.20 |
| 10 W | 9.45, 2.69 | 9.68, 2.35 |
| 20 W | 15.01, 4.10 (the band's most) | 18.21, 4.70 (the band's most) |

- The same on every band with readings: the peak within -13 and +6 % of the figure at 12.0 V (-20 at 13.8 V), the carrier within 1 dB of a quarter. A full tone gives 90 to 96 % on 20 m.

## 2. What a key-up clears
- Three filters were cleared twice: the voice filter, the Hilbert pair and the EQ. `voice-limiter`'s clears stay, `am-bench`'s three and their two functions went; its own start (the block held, the gain, the 5 ms rise) stays. None is lost: `test_voicelim` and `test_ambench` key up after a loud over.
- Counted in the ARM code: 108 instructions of our own, and about 4.5 KB cleared. The C library linked here (nano) takes 4 instructions a byte: about 18,000 in all, plus the ALC's delay (1,280 bytes, not counted). The double clears were about 9,000 more. A block has 266,667 cycles. Not timed.
- FreeDV's tail: the same clear ends the tail and empties both buffers, so a key-up inside it starts clean (`test_fdvtail`).

## 3. The map AM uses
- The factor is written in two functions, both in `radio_management.c`, and the map is made after each: at the end of `RadioManagement_SetPowerLevel`, and at a move while keyed. A figure, a channel, the app, a step, a key-up and a protection's cap all go through the first. `test_ambench` stops building if a write is added.
- **The old map does meet a new factor for a moment**: while the new map is made (time not measured) and for the 2 ms the limiter holds. Its peak is never over the new drive. Going from step 25 down to 5 W the carrier is 0.06 W in that time instead of 1.34, by the model. Only a change while keyed does it. Not changed.

## 4. Unkey paths
The other branches add none. Unmarked, so TX ends at once, as before: CW's generator and typed CW, RTTY, PSK, packet, FT8, JS8, Olivia, the decoders' sends, the voice keyer, a USB keyboard, the app's stop and lost link, and two in `ui_driver.c` (8015, 8667).

## After the review (code at e9c801577)
The review is `review-watts-join.md`. No radio, no key-up, no firmware build, no pull request.
1. **USB I/Q in FM** (d1921c339): `tx_kind` counts it as FM's tune, 1.037, so 5 W set takes 0.844 of the drive it took. Other sources and modes as before. A source changed while keyed counts from the next time the power is worked out.
2. **Our own sends' ceiling is 1.037** (e62f81f08), was 1.25. `test_digsend` still compares both paths under the one figure (1,324 checks) and `test_voicelim` holds the sends to 1.037.
   - One made-up message in each mode, in noise, the limiter at 1.25 and then 1.037, compressor 2 and 12: the same number decoded in every row, for FT8, FT4 and all five JS8 speeds, clean and in noise. FT8 at compressor OFF too: the limiter does nothing there.
   - In noise that is 6 tries at each of two levels (20 for FT8 at compressor OFF and 2). For JS8 the levels were too low to tell much: 0 to 2 of 6 decoded, so there the clean decode is the evidence.
   - Average level lost, compressor 2 and 12: FT8, FT4 and JS8 0.03 and 0.13 dB (Ultra 0.14); Olivia 32/1000 0.05 and 0.32; NBEMS 8/500 0.05 and 0.30; SSTV 0.06 and 0.23. No decode of SSTV or Olivia was tried.
3. **AM: nothing more to do.** The new map (`amlin.c`) stops the envelope at the drive itself, 1.0, and the watts count AM at 1.0. The 1.037 limiter and the last cut come after it and never touch it.
4. **Hamlib server** (3d7373fb3): only code 3 means "no such row". Busy (7) and the rest are errors, for `RFPOWER`, `power2mW` and `mW2power`.
5. **SPECTRUM's centre** (ba56bbf13): sent as the points' true middle, half an FFT bin over the receive point: 47 Hz at 48 kHz wide and 512 bins, twice that with 256 bins (a scope 256 columns wide or less). Thinning keeps the span's ends, so the middle is the same at any number of points; a station still reads only to within half a point.
   - The test puts the carrier where the code was read to put it (bin n / 2 - 1); the fork's own `UiSpectrum_Pmr171Bins` is not run in it.
   - `RX_HALF_BIN=no` in the runner goes with every image from ba56bbf13 on.
   - **The radio's own scope is off the same way, not changed**: its trace has the receive point 0.31 of a column left of the centre line and of the edge labels' middle (47 Hz at 48 kHz over 320 columns; the same 0.31 zoomed in). By the code, not looked at on the radio. CAT 0x39 sends the same bins, also unchanged; which bin the stock centres on is not known.
6. **4 m** (merge 833c08e4c, two conflicts: the changelog and the Makefile's test list; split e9c801577). From 60 MHz up, slot 10 is a band of its own for watts (`pwrtab_watts_slot`): top 0, no built-in row, no user's points, so steps. It keeps 6 m's drive row; `TXP_4M_TX` is 0. AM's map takes no 6 m row there either.
   - 6 m has no top yet, so nothing differs today. The tests hold the helper, `wset_in` and `wattset`; the helper's other calls in the glue (`pwr_set_at`, `tx_factor`, `StepDw`, the note, "not measured", AM's map) have no test that would fail without them.
7. **The two 60 m readings at 13.8 V are not in `readings.txt`.** #421's comment of 02:29 UTC doesn't have them, and a search of the issues, pull requests, reviews and discussions found neither, so the frequency and mode are not known. The brief's figures against the table, if they are CW in the 60 m slot: step 13 reads 10.83 W, the table says 11.70 (0.34 dB less than asked, the safe side); step 25 reads 21.52 W, the table 20.87 (0.13 dB more, inside the 0.2 dB the report allows). The table was not made again.

## The last joins (code at 03a0477d2, tests at 62f8a8c78)
No radio, no key-up, no firmware build, no pull request. The older test lists are in this file at 7fcf1cf32.
- **Merged**: `master` 3c8966423 (no conflict), `freedv-tail` 567c635bf (changelog), `packet-bench-2` 7384f547b (changelog, one comment). `tx_processor.c` is the same file as on `batch-12a`; the packet and clip test rows are from there (67f7e3cbc).
- **10 m FM goes by the path** (03a0477d2): `Pmr171TxCarrier_FmByChip` reads what the key-up reads, and keeps the answer while keyed. The IF path (packets, tones, clips, USB, line in, wide FM) reads FM's row of the table, 0.875, or 1.037 for TUNE and USB I/Q. No row is the BK4819's (the microphone, narrow FM, from 28 MHz): under 15 W it is refused at the key-up, whatever path the figure was set for, and a step shows "~15W". TUNE there stays refused.
- Found on the way: 5 W set, then FM on 10 m, showed "5W" though the key-up was refused. Now "5W, no TX", as the manual said. A channel's editor goes by its own width and the TX source set now.
- **FM is counted once and cleared once**: in every run of `test_fmdev` (voice, tones, packets, changes in mid-over) the level on the air stays the carrier's to 0.2 %, so the limiter and the low-pass move only the deviation. `test_voicelim` counts each filter's clears at a key-up: one each.
- **60 m at 13.8 V** (@aramder, #406): set E in `readings.txt`. 0.34 dB under and 0.13 over, inside the 0.2 dB `watts-table.md` allows, so the table was not made again; made from the new file it comes out the same.
- **4 m apart from 6 m**: all eight calls have a check now (seven proved by undoing them, `wset_in` not yet), with 6 m given 20 m's table in the test (`test_pwrfloor_glue`, `test_ambench`).
- `test_pwrfloor_glue`'s old rows took 10 m FM as the microphone's and wanted the table's watts for a step; they now want 15 W there, and run FM by the IF path beside it.
- Tests: 37 programs passed at d7247acef; `voicelim`, `digsend`, `wattstab` and `fmdev` at 62f8a8c78. make check exit 0; armsyn exit 0: armsyn: 173 files, 0 with errors, d7247acef; armsyn rx exit 0: armsyn: 173 files, 0 with errors, d7247acef.
- Rules undone once each: 20 caught; the four programs that did not build are mended below.

## Finished and joined (code at 2c1526a2c; no radio, no key-up, no firmware build)
- **The four programs build and pass**: two by 25223e657 (here 9063dc68a), the rest in 53ba85755. `tx_offs` was a fault of the join in the test alone: each side had brought its own stand-in for the same counter.
- **"about 5W"** (53ba85755): `Pmr171EepromCal_WattsRead` asked about the band with the VFO's own watts, 0 in steps, and so took range 0 for measured. It asks with a figure of its own now. All ten bands' edges, both ranges, VFO in watts and in steps.
- **Rules that had no check**, each undone once and caught: the knob's stops and a channel's by path, the BK4819's most (never told under 15 W, four places), `wset_in` for 4 m, the "about" mend (`test_pwrfloor_glue`), FM's constant level (`test_fmdev`, 2 % on every other sample).
- **Merged**: `tx-guards` 09a0156d9 (6dd276644; one Makefile line), `region-plans` 3bde57ecb (a6de6a227; 4 m is in Region 1's plan and `TXP_4M_TX` stays 0), `stock-back-12` a5fd24055 (2c1526a2c; the Makefile, the simulator's scene lists, the web's vector counts, two stand-ins). `web/test/pages.test.js` wanted the Region help's old first words: now the new ones.
- **`PAST_9` not set**: it needs more than the constant. The floor does go back to 65,536 B with it, but 9 checks of 38 in `tools/layout-negtest/bank2-negtest.sh` then fail (tried on a copy): they test the closed layout and the line about `BANK2_PAST_9`. `release-files.sh` and `make-update.py` go on refusing over 1,179,648 B without `--past-9`, in words that say no release goes there yet. Whether this image leaves 64 KB in bank 1 is not known without a build.
- Tests on 2c1526a2c: every program whose recipe reads a file changed since bd09f6a57: 134 pass, 4 bad, 2c1526a2c. The four don't build: `test_rxlo` (mended by 468e477e1, here ab1c89ef9, and passes there), `test_unknown_board`, `test_usbq`, `test_usbrx_glue` (Next). Web 889 of 889, `pmr171` update and protocol 93 of 93, `make check` exit 0, `armsyn.sh` plain, dev and receive-only 194 files, 0 with errors. cargo not run: `app/` is unchanged since ba56bbf13. Not run: panelsim.

## Next
1. Not ready for a build. Three test programs after `stock-back-12`: `test_usbq` and `test_usbrx_glue` need a stand-in for `void Pmr171Update_LinkGone(int port)`. `test_unknown_board` doesn't link: `rfp_board_saved_match` is both in `rfp_board.c` and in the test's `unkboard_forced.c`; cause not looked at, nor whether the unknown-board image is hit too.
2. Merge `origin/batch-12a` e62376209 (the simulator's stand-ins for FreeDV's tail, the docs commit 3bf462862, AM's rise c2f10fe21). It came as this job ended. A trial merge of the commit before it had 11 conflicts: the changelog, README, known issues, manual 05 and 09, the Makefile, `test_ambench`, `test_streams_glue`, `test_txc_glue`, `txcarrier.h`, `wattstab.c`. Its words about AM and watts must fit a build that has the new watts.
3. `PAST_9=1` with the checks and words above, then the build line in the hand-back.
