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

## Next
Logs: `~/.local/state/openpmr/batch-12/` (`all.log`, `mut.log`, `late.log`). Then the build, not queued:
`fwrx batch-12 test_ambench test_wattstab test_wattset test_pwrtab test_pwrfloor_glue test_pwrcap_glue test_rmsteps_glue test_banddrive test_txmove test_txpeak test_voicelim test_digsend test_fmdev test_fdvtail test_fdvframe test_cwfilt test_afxbp test_tuner_glue test_chanui_keyed test_vfoctl_glue test_send_glue_fdv test_settings`
