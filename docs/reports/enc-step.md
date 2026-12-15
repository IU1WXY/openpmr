# enc-step report

Branch `enc-step`: main 45f9b78e (from ff385bf9), fork d566cd8dd (from 69d256ed).

1. **500 Hz at start**: UHSDR's config default for the step is index 3 of `tune_steps`, 500 Hz (`ui_configuration.c:157`, table `ui_driver.c:214`), applied after the load (`:1540`); our panel's list has no 500 Hz, so `apply()` never synced its index (`pmr171_uikeys_glue.c:804`) and the panel's own start was 1 kHz (`uikeys.c:357`). Band and mode changes never write the step (every writer found by search). How it then showed 100 Hz is not known: SET's step row shows 100 Hz for any step outside the list (`pmr171_uiapps_glue.c:371`) and writes it if changed, or knob presses from 1 kHz reach 100 Hz on the sixth; the owner's steps would settle it. Fix: default 100 Hz on PMR171 (`UK_STEP_DEF`), and a stored step the list lacks becomes 100 Hz at load (`uk_step_kept`); a pick is kept as today (one step for all bands and modes, in the config store). Test `test_step_default` (start, band pick, mode pick, the user's pick kept), fails on the old start by its first check (reasoned from the code, not run); `test_step_bar_sleep` moved to the 100 Hz start.
2. **Missed press**: `Keypad_Scan` runs once a main-loop pass (`ui_driver.c:3129`; passes up to 95 ms seen, dial-own) and `keys_step` needs the same level in two scans 20 ms apart (`keys.c:50-58`): a tap between two scans, or seen by one, gives nothing. Fix: PG9 debounced in the 1 kHz SysTick poll (`keys_tap_poll`), the scan fed that level and held down until it has the press (`keys_tap_level`, `keys_tap_took`). Test `test_knob_tap`: 20 taps of 60 ms with a 95 ms scan lose some without it and give 20 with it (fails with the hold taken out: run). Counters `pmr171_knobdiag`; `run.py diag` prints `knob:` and `knob dropped:` lines (test `test_diag_knob`).
3. **Underline at 100 MHz up** (every step): `mv_fmt_freq` shows the first 10 of 11 or 12 characters there, and the mark was placed for a right-aligned 10 (`9 - k`), one place left: under the dot for 100 Hz. Fix: `mv_step_col` gives the digit's column per width, the glue measures the shown text up to it, and a width change redraws the mark. Test table in `test_mainview`: all 8 steps at 3.5, 14, 145 MHz and 1.296 GHz, each checked against the digit shown.
4. **50 Hz step**: in the cycle between 10 Hz and 100 Hz, in SET's step row, and in `tune_steps` as the last index (PMR171 only) so stored indices keep their meaning; underline under the tens digit. The display has digits to 1 Hz below 100 MHz, to 10 Hz from 100 MHz, to 100 Hz from 1 GHz: there 10 Hz and 50 Hz have no underline, the label still says the step. Also found, not changed: from 100 MHz the 1 Hz digit is not shown at all.

## Checks
- Host: test_keys, test_uikeys, test_uikeys_rxonly, test_uiapps, test_settings, test_mainview 0 failed (main 45f9b78e); run.py diag tests 23 passed (main 4ffcc90f).
- `tools/build-uhsdr.sh firmware-pmr171`: rc 0, warnings 36, errors 0, bank 1 74168 B free, layout ok, bool order 0 failing (fork d566cd8dd, main 16e818ed).
- Not run: the panel sim (stub added), the full host set, the RX image.

## Row 3 (the coordinator, with the owner)
1. Install; at 3.503 MHz LSB the step shows 100 Hz, underline under the hundreds digit.
2. `run.py diag`; note the `knob:` and `knob dropped:` counts (from boot).
3. The owner presses the knob 20 times, about one a second, on the main screen.
4. `run.py diag`: differences pins +20, events +20, acted on +20, every drop and "no reason" +0.
5. Steps shown after presses 1-20: 1 kHz, 10 kHz, 100 kHz, 1 MHz, 1 Hz, 10 Hz, 50 Hz, 100 Hz, then the same again, ending at 1 MHz.
6. At 145.500 MHz, each step from the cycle: the underline under its digit (1 Hz none); at 1 GHz up if shown, 10 and 50 Hz none.
