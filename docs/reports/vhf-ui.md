# vhf-ui: FM by default on VHF and UHF, every digit of the big frequency from 100 MHz

Default mode of a band memory with nothing saved (`uk_bmode_rows`, firmware/uikeys/uikeys.c, read by `UiReadSettingsBandMode` through `Pmr171UiKeys_BandMode`); the PMR-171 row covers 100 kHz to 2000 MHz (rfp_tune.c:18). Bands with a memory are bandInfo's (radio_management.c:124-151); 1.25 m and the service bands have none today (their channels are in chansets with modes of their own), so those rows only matter to a later band memory there.
| Band | Before (source) | Now |
|---|---|---|
| 2200 m, 630 m, 160 m, 80 m, 40 m | LSB (below 10 MHz row) | LSB, kept |
| 60 m (5.25-5.45 MHz) | LSB (below 10 MHz row) | USB: wrong before, 60 m is USB by convention |
| 30 m to 4 m, 23 cm, Gen above 10 MHz | USB (10 MHz up row) | USB, kept |
| Air 118-137 MHz | AM | AM, kept |
| 2 m 144-148, 70 cm 420-450 MHz | FM (already) | FM, kept |
| 148-174 MHz (MURS, marine, weather), 1.25 m 219-225, 450-470 MHz (FRS/GMRS) | USB (10 MHz up row) | FM, new rows |
2 m and 70 cm were already FM; the digital mode the owner saw was the link's mode 6 kept by the 2 m band memory, as designed. Commit be452c89.

Digit cause: firmware/mainview/mainview.c:160-161 (`mv_fmt_freq`) cut the text to 10 characters, so "146.520.001" showed "146.520.00"; `mv_step_col` (:175-176) then gave -1 for the 1 Hz step. Fix: the whole text (11 or 12 characters), and in the fork's `big_freq` (pmr171_mainview_glue.c) the dots of a longer text are 6 px (3 px from 1 GHz) so 9 or 10 digits fit before the S-meter; the step underline is placed by the same walk. The VFO line and the linked screen keep their first 10 characters as before (they'd run into the step text and past 320 px). Commits be452c89 here, a5cf32bdc and dcf1f4dd9 in the fork.

Tests at be452c89: test_mainview 0 failed (9 failed with mainview.c taken back to a3582c3a), test_uikeys and test_uikeys_rxonly 11208 checks, 0 failed. Assertions changed: the old `mv_step_col(145512345, 1) == -1` and `"145.500.12" || strlen == 10` encoded the cut digit; replaced by checks that it shows. Build `tools/build-uhsdr.sh firmware-pmr171` at fd4073c6 with fork dcf1f4dd9: rc 0, warnings 36, errors 0, layout ok, bank 1 66220 B free. No panelsim scene added: the narrow dots' look (3x3 px ink, rows baseline-3 to baseline-1) is not checked on a screen.

Radio rows (receive only): 1. Restore the frequency and mode defaults, select 2 m: the mode shows FM. 2. Tune 146.520.001 MHz, step 1 Hz: the big frequency shows all nine digits, the underline under the last 1, nothing over the S. 3. 446.000.005 MHz, same. 4. Back to 14.074.000: no leftover pixels right of the text.
