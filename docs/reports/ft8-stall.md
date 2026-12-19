# ft8-stall: the long main-loop passes around FT8

19 Dec 2026, branch `ft8-stall` from master 4ba3bc82. Static trace only: no radio, no build, no code change. Source of the figures: Aram's #151 (`docs/reports/cpu-idle.md` on `feat-cpu-idle`, receive only, dummy load): the longest pass rose from 34 ms to 83 ms when FT8 opened, and to 153 ms between the last FT8 read and the first read after it closed. #151 doesn't say whether FT8 was opened from the MODE key (the FT8 screen too) or by an SWD write (the engine alone).

## Result
The cause isn't settled, so no code changed. The leading candidate for the 83 ms is the FT8 screen's first draw, which isn't split across passes. The engine's own open and close look small. The 153 ms close gap isn't traced to one call. The measurement plan below settles both.

## What runs at FT8 open (one pass)
| Part | Where | Time |
|---|---|---|
| Screen's first draw: `open_screen` then `draw()` then `draw_ft8()` | `pmr171_uimodes_glue.c` 517-536, from `Pmr171UiModes_Poll`, called at `pmr171_uikeys_glue.c:1062` | estimate 58 ms of fills plus text, see below |
| Engine open: `ft8_open` then `fx_open`: arena claim, clears of `struct fx`, 3840 floats (15 KB) and the hash table, a FIR of up to 49 taps (`sinf`/`cosf` each), and `kiss_fftr_alloc` for a 3840-point real FFT (twiddles for 1920 plus 960 points) | `pmr171_ft8_glue.c` 388, `firmware/ft8/fx_engine.c` 127-193 | not timed; no cycle estimate made for the libm calls |
| `fx_ring_init` | glue 397 | not timed |

The fill estimate: linked-off (`docs/reports/linked-off.md`, measured on the radio) timed the uncover's clear at 36 ms total for a 320-wide clear, at most 12 ms a band. If that clear covered all 240 rows, the LCD fills about 0.47 us a pixel (an estimate from that measurement). `draw()` fills the whole 320 x 240 screen (about 36 ms), then the strip 320 x 20 (3.0 ms), the bar 320 x 2 (0.3 ms), the send line 320 x 16 (2.4 ms) and 10 list rows of 216 x 16 (16.2 ms), all estimates; the text glyphs and `bar_draw` add more and aren't estimated. That is about 58 ms plus text, which fits the 83 ms, but the fit isn't proof.

## While FT8 runs (each pass)
`Pmr171Ft8_Tick`: up to `FT8_DRAIN` (2048) samples into `fx_feed` (a FIR per output sample when decimating, and a 3840-point real FFT plus 2 x bins `log10f` for each 960-sample subblock), then one decode slice: a search step of `FX_SEARCH_ROWS` rows, or `FT8_SLICE` (1) candidate's LDPC decode, host-timed at 1.4 ms at most (the glue's own note). Not timed on the radio, but the glue already keeps the longest decode slice in cycles (`slice_max`, sent as `slice_cycles` by `Pmr171Ft8_State`). The screen redraws only parts after that (`pmr171_uimodes_glue.c` 752-760): the strip when the seconds left change (a 320 x 20 fill, estimate 3 ms plus text), the bar when its width changes, and the whole list (`ft_load`, `ft_list`: 10 row fills, estimate 16 ms plus text) at 759-760.

## At FT8 close
`ft8_close` is constant time: silence for the send, `fx_close` (an arena release), flags. The screen close (`close_screen`) uses `Pmr171UiKeys_UncoverClear`, already split one part a pass by linked-off-2 and linked-off-3 (40-row bands, the frame, scale, refresh, frequency and spectrum parts each a pass). From the MODE key, the same press also runs `UiDriver_SetDemodMode` and the mode's frequency and decoder picks (`pmr171_modekey_glue.c` 205-215). Which of these makes the 153 ms is not known: no part of that gap was timed.

## Can the radio be keyed during these passes
- The MODE key is refused while keyed or tuning (`pmr171_modekey_glue.c:151`), so the key path can't open or close FT8 during TX. A PTT press that lands in a long pass is acted on in the next pass (`ui_driver.c` 8240-8244), so the key-up comes up to one pass late, before any RF.
- Other ways to change the mode: the link's `OP_FT8_CTL` (`pmr171_oproto_glue.c:1088`) and the apps setting (`pmr171_uiapps_glue.c:840`). Whether they refuse a change while keyed was not checked.
- Closing FT8 unkeys its own send in the same pass, as read: `ft8_close` sets the send's audio to silence at once, then `send_tick` sees no engine, calls `fx_run_stop(FXR_S_MODE)` (sets `unkey` if it was keying), and `fx_run_tick` returns `FXR_UNKEY`, which calls `RadioManagement_Request_TxOff`. JS8's send is ticked when closed too, for the same reason.
- The protections run in the main loop every 10 ms by `HAL_GetTick` (`ui_driver.c` 8256-8264; its comment says "on SysTick", but the code is in the loop). Not changed here (Aram's #152).

## Measurement plan (receive only, `run.py diag` from #151)
Read before and after each step: the longest pass (#151's cpu lines), and from `pmr171_linkdiag`: `max_pass_ms`, `max_uikeys_ms` (the longest `Pmr171UiKeys_Poll`, which calls the FT8 screen's poll), and the uncover words `uc_max_ms`, `uc_clear_ms`, `uc_frame_ms` (linked-off-3's list). Each step from a fresh restart, so the peaks start low.
1. Engine alone: set `pmr171_ft8_mode` to 1 by SWD, wait one 15 s slot, read. Then 0, read. If the longest pass stays near 34 ms, the engine's open and close aren't the cause.
2. Screen and engine: open FT8 from the MODE key, read. If the longest pass and `max_uikeys_ms` both read about 83 ms, the screen's first draw is the cause: split `draw()`'s full-screen fill and the list rows across passes, as the uncover does.
3. Running: leave FT8 on a band with signals for 5 minutes, read `slice_cycles` and the longest pass.
4. Close from the MODE key, read. If `uc_max_ms` or `max_uikeys_ms` holds the 153 ms, it's the uncover or the mode change inside the key poll; if neither does, the long pass is outside the key poll and needs a counter around `UiDriver_SetDemodMode` and the main loop's other calls.
5. Close by SWD alone (as step 1's second half) after step 2, to separate the engine close from the screen close.

## Kept clear of
#158 (`fix-ft8-midnight-cut`) changes `fx_engine.c` near master's lines 231-241 (the end of `spectro_step` and `subblock_done`) and 288-294 (`fx_cut`), `js8_modem.c` and the two tests; nothing here touches them.

## Checks
None run: no code changed. No radio.

## Radio run (ft8-stall-radio, 19 Dec 2026): stopped before the radio
Not run. Stopped at 19:02 UTC before any radio step: the probe wasn't opened, nothing was written, no key pressed. The plan can't be run as briefed, for the three reasons below; each needs the coordinator's choice.
1. A fresh restart for each step: no row restarts the radio on its own without the owner. `dtcm-reset`, `iwdg-reset` and `fault-ignore` need the owner at the radio (`docs/device-runs.md`, reset rows); `core-state` only halts and resumes. The only other restart is the install's own `reset run` (`flash-boot-test ELF --write`), so a restart per step means writing sectors 1-8 again each time: five installs.
2. MODE opens the Modes list (`firmware/uikeys/uikeys.c:21`); picking FT8 needs moves in that list and a pick, more than MODE alone.
3. FT8 from MODE starts on the band's usual FT8 frequency (`pmr171_modekey_glue.h`). The band now wasn't read; the last radio job left the dial at 3.9 MHz. 14.074 MHz needs a band change (the BAND key), which the brief's key rule doesn't allow.

Found while preparing, for the run:
- Install path: `run.py flash-boot-test ELF --write`, the write rows in `docs/device-runs.md`, as the last radio jobs used it. #151's receive-only image (`fw-i40h7-pmr171-rx.elf` built at d08dddc8, 967563 bytes of text, so sectors 1-8, never 0, 14 or 15) links none of `ft_send`, `Pmr171Ft8_Send` or `fx_run_start` (checked with `arm-none-eabi-nm`): on it FT8 can't send at all, from the panel or the link. That settles "nothing can key" for the run.
- The radio's image now: the last install on record is ft2-rx-radio's full image (66beafc9, 18 Dec 21:56 UTC), not read back today. It has the panel's FT8 send (MENU calls CQ, ENC answers), so the run should use #151's rx image.
- Readings: `diag` with #151's `run.py` prints the cpu lines, the longest main-loop pass among them. The `pmr171_linkdiag` words the plan names, 0-based from `pmr171_keys_glue.h`: `max_uikeys_ms` 23, `max_pass_ms` 25, `uc_clear_ms` 30, `uc_frame_ms` 31, `uc_max_ms` 35, readable with `symbol ELF --sym pmr171_linkdiag`. Whether `diag`'s `dial:` line prints them wasn't checked.

Next: the coordinator chooses (a) restart by a reinstall each step, or the owner turns the radio off and on, and (b) the keys allowed: MODE, the list's moves and pick, and BAND to 20 m. Then one script: install the rx image, step 1 by `ft8-mode --write`, steps 2 to 5 as the plan says, each reading `diag` and the linkdiag words with `date -u`.
