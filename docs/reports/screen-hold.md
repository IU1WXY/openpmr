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

## Next
- The queued firmware build and panelsim build, then the radio steps above.
