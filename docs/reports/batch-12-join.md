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

## 5. The changelog
Every line of the five branches is there once, credits kept. Changed: AM's (watts and steps), and the key-up burst, which two lines told; it stays in the one that names @aramder.

## Tests changed, and why
- `test_pwrtab`, `test_pwrfloor_glue`, `test_wattstab`: AM at the figure and at level 1.0, where they wanted a quarter and 0.976.
- `test_chanui_keyed` and `test_vfoctl_glue` didn't build: they lacked `freedv-tail`'s names. Stand-ins added.
- `make check` failed on `watts` too: the dropped Low power row's store id (996) was on no list. Listed, and named in `hidden-settings.md`.

## Tests
- 34 of the 60 tests the branches name passed on 600c3f76c; `test_chanui_keyed` and `test_vfoctl_glue` did not build there and pass at d932b99b4. **Not finished when this was written**: `test_send_glue_fdv`, `test_cwkeep`, `test_vox`, `test_vox_glue`, `test_vox_glue_rx`, `test_pttrefuse`, `test_tuneoff`, `test_pttover`, `test_pttkey`, `test_catptt_glue`, `test_usbrx_glue`, `test_usbq`, `test_linkburst_glue`, `test_linktxoff_glue`, `test_opports`, `test_btmod`, `test_btcat`, `test_cwstop`, `test_stopkeys`, `test_spur`, `test_pttwait`, `test_settings`, `test_fmapp`, `test_uiapps` (`all.log`).
- `make check`: exit 2 at 600c3f76c, the settings row above; its row check has 0 failing since, the whole of it not run again when this was written (`late.log`).
- ARM syntax at 600c3f76c: 752 files, one error, the missing `js8_tables.c`; that file not checked when this was written (`late.log`).
- Each of 11 rules undone alone in a copy: 0 of 11 run, 0 caught, when this was written; the rest are in `mut.log`.
- Not run: the firmware build, panelsim, cargo, the Python tests. The web tests: `web/` is as on `watts`, no merge changed it.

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

### Tests
- `cargo test`: 120 passed, 0 failed, at ba56bbf13 (`app/` unchanged since). The new target folder was 2.4G, deleted.
- At e9c801577, 0 failed: `test_voicelim`, `test_digsend`, `test_streams_glue`, `test_wattstab`, and `test_pwrtab`, `test_wattset`, `test_pwrfloor_glue` (667,299), `test_pwrcap_glue` (1,000,165), `test_ambench` (689), `test_band4m`, `test_chanui`, `test_rmsteps_glue`. ARM syntax since 60af4972f: 185 files, 0 errors.
- At the 4 m merge: `test_band4m_on`, `test_txpolicy`, `test_uikeys`, `test_uimodes`, `test_swrsweep`, `test_txc_glue`, `test_spur`, `test_eepromcal`.
- Nine rules undone once each, all nine caught.

## Next
Not started, the call budget was used up. For a fresh job, in this order:
1. Merge `origin/freedv-tail` 567c635bf (final).
2. Merge `origin/packet-bench-2` 7384f547b, then `review-fm.md`'s Medium 2: one helper that asks the path, not the mode, for 10 m FM (the refusal and the watts shown). Medium 1's test row comes from `batch-12a`.
3. Answer the brief's points 2 and 7 for FM: does anything count or clear twice, and which row of the table a BK4819 key-up and an IF-path key-up each use.
4. The two 60 m readings, once their source is named.
Then the build, not queued:
`fwrx batch-12 test_ambench test_wattstab test_wattset test_pwrtab test_pwrfloor_glue test_pwrcap_glue test_rmsteps_glue test_banddrive test_txmove test_txpeak test_voicelim test_digsend test_streams_glue test_fmdev test_fdvtail test_fdvframe test_cwfilt test_afxbp test_tuner_glue test_chanui_keyed test_vfoctl_glue test_send_glue_fdv test_settings test_band4m test_band4m_on test_txpolicy test_uikeys test_uimodes test_swrsweep test_txc_glue`
