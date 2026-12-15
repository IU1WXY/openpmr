# radio-check-16: scope reads on merge 28 (receive only)

Image: `merge28-08566dd3.elf`. Raw output: `$CLAUDE_JOB_DIR/tmp/rc16/` (job 8d7d82b5), not in the repository. Run 15 Dec 2026 01:15-01:25 UTC. No key, PTT, TUNE or TX command sent; no radio use I didn't cause seen.

## Result
The scope was not blank at any of the three frequencies: the averaging is finite and moving, the window tables are right, `codec_gain_calc` is not 0. So this image did not show the blank-scope cause (the NaN latch, erased tables or a zero gain). The screen ID read was refused twice by its guard.

## Rows
1. Install: `flash-boot-test --write`, sectors 1-7 and 8-9 read back ok, core running. Mute run rc 0 (speaker volume byte 0 after each set). 3.503 MHz LSB set: rx_hz 3503000, mode 0, band path calls 2. Waited 30 s.
2. 3.503 LSB, against what each should be:
   - `von_Hann_1024` 0x08105b4c: 00000000 371e38d9 381e3871 38b1fed0 (want the same); `von_Hann_512` 0x08106b4c: 00000000 381e87ca 391e8657 39b25426 (want the same). Tables right, not erased. (`run.py symbol` refuses flash, so read by `openocd mdw` through `run.OPENOCD_CFG`.)
   - `sd.FFT_AVGData[0..7]`: 212, 391, 470, 441, 527, 420, 473, 708 (want finite, >= 1); 5 s later 262, 337, 561, 534, 451, 505, 595, 579: finite and moving.
   - `sd.display_offset` -18.01, `agc_rate` 1, `db_scale` 9.88 (want finite, no huge negative); `FFT_Samples[0..7]` 12.5 to 27.7 (want finite, < 63).
   - `ads.codec_gain_calc` 0x407ec9e1 = 3.981 (want non-zero, finite). `sd.state` 5, `RedrawType` 0, `ts.menu_mode` 0 (want 0), `spectrum_filter` 4, `spectrum_agc_rate` 25 (want 1-50), `spectrum_db_scale` 5 (want not 0).
   - `diag`: problems none; dim_ticks 1503 in 1 s; panel DMA runs 208,930, fallbacks 0, timed out 0; reset cause SFTRSTF (the install's reset). No "scope: N FFT frames dropped" line (this image prints none, as with older images).
3. 14.074 MHz USB (mode 1) and 146.520 MHz in mode 6 (digital LSB, not FM as first written: `docs/protocol.md:132`), each after 30 s: same reads. AVG finite and moving (USB 196-524; FM 271-814, +5 s 367-814); display_offset -16.04 (USB), -18.93 (FM); `codec_gain_calc` 3.981 both; `sd.state` 5, `menu_mode` 0, filter 4, agc_rate 25, db_scale 5 both. `diag` problems none at each; panel DMA fallbacks 0, timed out 0. Band path calls 4 then 6, `last_apply` 0.
4. Screen ID (`screen --write` from the screen-read worktree, 31b17264): refused both times, "the panel is selected (PD7 low): the firmware holds the bus mid-transfer (5 tries)". No "85 85 52" read, so no region read. The panel DMA draws all the time on this image, so PD7 was low at each of the 5 halts. Not known: whether the guard ever passes on this image; what would settle it is the read at a moment the panel is idle (the screen-read report's row 2 says what it expects) or a try count the guard allows.
5. End: merge 28 on the radio, 3.503 MHz LSB (rx_hz 3503000, mode 0), mute run rc 0, volume byte 0. Last `diag`: problems none, dim_ticks 1503 in 1 s.

## Not settled
The cause of the scope going blank on merge 28 is not found: it did not show here (about 15 minutes of receive, three bands). Not read: the draw side (`pmr171_data_only`, the linked-off uncover). Whether the blank needs a trigger this run didn't make (a power cycle, a cold start from the saved store, a band change by the keys) is not known.

## Device
Nothing ringing and nothing set by the job; no process of mine left running.
