# screen-hold: the probe holds the panel to read the whole screen (22 Dec 2026)

Brief: `screen-hold` (coordinator's state folder). Branch `screen-hold`. No radio in this job.

## Done
- efdceb448, firmware: `firmware/scrhold` (`pmr171_scrhold`, 8 words). The probe writes a new nonzero request to word 0; the main loop's tick (top of `UiDriver_TaskHandler_MainTasks`, once a pass, no panel transfer open) waits out the pixel run in flight (`UiLcdHy28_Pmr171_SpiIdle`, SPE 0), then drops every panel transfer (CS, bytes, pixels, reads return at once) and echoes the request in word 1. Request 0 ends it; the firmware ends it itself 2 s after it last saw a new request. Words 5-7 count holds, expiries and dropped calls.
- Where: DTCM at 0x2001F000 (new `.scrhold` section in `arm-gcc-link_h7_pmr171.ld`, the margin above the keyer's clips). Not AXI SRAM: that is D-cached, so the probe's write and the firmware's echo would not be seen. DTCM isn't cleared at start, so the hold is ignored until the first tick zeroes it.
- c00efa869, tools: `screen.py` `hold_on`/`hold_off`; `session(..., hold=, seq=)`; `run.py screen` resolves the symbol from the ELF argument and refreshes the request each band, ends it after the last; no ELF or no symbol: the halts as before. `--no-hold` for the old way. The summary says how many bands were held.

## Brief vs code
- Panel drawing is synchronous in the main loop, so "start no new transfer, nothing else waits" means dropping draws, not pausing them. The panel keeps the picture drawn before the hold (what the probe reads); anything drawn while held stays stale until that part is drawn again. There is no whole-screen redraw to call on release (`UiDriver_CreateDesktop` is the start-up desktop only). A redraw on release is left for a later job.
- The boot-time panel id read (`UiLcdHy28_St7789_Read`) is not gated: it runs before the main loop, when no hold can be on.

## Tests (on c00efa869)
- `firmware: make build/test_scrhold`: all passed (set, finish before idle, drops, refresh, probe release, 2 s release, tick wrap).
- `tools/swd/test_screen.py`: 36 passed (4 new). `test_run.py -k screen`: 1 passed (new; the found-symbol case stands in for nm).
- Firmware build: queued (`fw screen-hold test_scrhold`), not run by this job. Panelsim: not built here (a merge check was running); `ui_driver.c` and `ui_lcd_hy28.c` changes are under `PMR171_CAT`, which panelsim's main build doesn't set for them, so no stub should be needed: not checked by a build.

## Radio steps (follow-up job, receive only)
1. Install the queued build's image (the usual install row), main screen showing.
2. `tools/swd/run.py screen --write <that ELF>` three times; each summary should say "hold: pmr171_scrhold at 0x2001f000" and "N of N bands held".
3. Open an app (any receive-only one), then `run.py screen --write <ELF>` once.
4. Compare each PNG with panelsim's picture of the same screen (`tools/swd/screen_compare.py`).
5. After each read, the screen draws again within 2 s (watch the clock or S-meter move).

## Fix after review-342 (22 Dec 2026)
- High 1, af3d779a0: a draw dropped while held is drawn again. `scrhold_tick` takes a `redraw` callback that runs once as a hold ends (the probe's 0 or the 2 s); HoldTick passes one that starts `Pmr171UiKeys_Uncover()`, the staged whole-main-view redraw the apps, modes and channel screens start when they close (frame, scale, `Pmr171MainView_Refresh` with the strip's TX mark, the frequency forced, the spectrum). Only when the main view shows with no panel, apps or modes screen over it; UHSDR's menu holds the uncover until it closes. test_scrhold: the release by 0 and by the 2 s each redraw once, never when not held (would not build before: new argument).
- Medium 2, b50e2b300: the probe refreshes the hold each band, so the screen stays frozen for the whole read: 30 bands, measured at 30 halts of 2.3-2.5 s without the hold (screen-read.md), so about 70-75 s plus waits. Not read in pieces: one hold over the whole read is what gives one coherent picture. Capped instead: `screen.read_bands` ends the hold once the read is `HOLD_TOTAL_S` (90 s) old, so the screen draws again, and reads the rest with the halts alone (`info["capped"]`). TX protections, audio, CAT and keys run while held (review, checked and fine); `--no-hold` keeps the old way. test_screen: cap, hold per band, no hold.
- Medium 3, b50e2b300: `run.hold_image_differs` reads the first and last 16 words of the ELF's image from flash (reads only) and asks the hold only when they match; else it prints why and uses the halts, writing no RAM. test_run: match, a differing end, an unreadable ELF.
- Low 6, b50e2b300: `read_bands` ends the hold in `finally` and a failing `hold_off` no longer hides the error before it (test_screen).
- Low 7, af3d779a0: `_Static_assert` on `hold` at 0, `idle` at 4 and 32 bytes (scrhold.h); linker ASSERTs that the keyer's clips end at or below the hold and the hold below the fault words at 0x2001FF00. Checked by the firmware build only (queued).
- Left: Low 4, the 2 s release runs only when the main loop reaches `MainTasks`, so a pass that blocks keeps the hold longer (the review found no blocking draw loop in drivers/pmr171 and did not search ui_driver.c; not searched here either). Low 5, the expiry race: a probe write between the tick's read of `hold` and its write of 0 is lost, and that band falls back to the halts after 50 polls; no test case. No host test of the five guard sites (panelsim doesn't set `PMR171_CAT`). Not redrawn: an apps, modes or question screen drawn during the hold stays stale until it next draws or closes (its close redraws the main view).
- Tests on 7ac750820 (the last code commit): test_scrhold all passed; test_screen.py 40 passed; test_run.py -k screen 2 passed. Firmware build: the queued `fw screen-hold test_scrhold` line. Panelsim: not run (a merge check was running): `"$OPENPMR_VENV"/bin/python -I tools/panelsim/check.py`.

## Next
- The queued firmware build and panelsim build, then the radio steps above; step 5 now also checks the main view (strip, frequency) is drawn again after each read.
