# sideband-free: every mode on USB or LSB (firmware)

## Design
- Picking LSB keeps the mode. On USB the passband sits above the dial, on LSB below it. LSB's audio is the RF turned over, so the codecs (FT8, FT4, JS8, WSPR, Olivia) get it mirrored back: audio f becomes 3000 - f. LSB at dial D then decodes as USB at D - 3000 Hz: the same text, USB's offsets at that dial. The rule lives in one place, `firmware/sbflip/sbflip.h` (`sbflip_hz` for tone frequencies, `sbflip_run` for sampled audio: 3 kHz low-pass, mix with 3 kHz, low-pass; 12 or 24 kHz, 121 or 241 taps, delay 10 ms).
- The mode heard (`uk_mode_of`, the Mode row) keeps FT8, FT4, JS8, WSPR and Olivia on LSB as on USB. Sideband per mode in RAM (`uk_sb_*`): USB the first time a mode is picked, then the user's last pick. My pick for the MODE key and the Mode row: LSB or USB picked in one of those modes on the other sideband flips it and keeps the mode; picked on the sideband it already has, it leaves for plain SSB. STATE_SET and CAT set the demod and leave id 523, so they keep the mode.
- The old tests at `test_uikeys.c` 616 and 647 held the old rule (LSB with id 523 heard as plain LSB): changed to the new one.

## Done
- e0bf4004: `sbflip`, `fx_tx_sideband` (FT8 encoder's tones turned over on LSB, not yet wired to a send), `uk_sb_*`, `uk_mode_of`; this report was in that commit too (should have been its own). Host tests on e0bf4004: test_sbflip 55/0 (tones to 3000 - f at level; FT8 heard on LSB decodes through it, not without; encoder tones on LSB at 3000 - f in order), test_uikeys and _rxonly 10702/0 (`test_sideband`: each way in, the Mode row and sideband), test_settings 6411187/0, test_uimodes 511/0.
- Fork cc0344eb9, 5b3b84a7b: MODE key and Mode row flip (`Pmr171ModeKey_Set`), any flip noted per mode (`_Now`), USB first then the last pick, a table dial up 3 kHz on LSB; the RX tap and `tap_on` on LSB; the feed of FT8, FT4, JS8, WSPR and Olivia mirrored on LSB (`feed_flip`, main loop). No new call the panel reaches.
- Build: the first failed (sbflip.h before UHSDR's types; feed_prep's arguments), fixed in 5b3b84a7b. The rebuild of 5b3b84a7b had not run when I stopped: the guard was waiting on CPU (pid 875295, log /tmp/sideband-free/build3.log).

## Next
1. Read build3.log: rc 0, warnings at most 36, layout ok, bank 1 free. If it failed, fix that first.
2. TX on LSB: sends are still refused on LSB (USB-only checks in `Pmr171Ft8_Send`, `send_tick`, JS8 `usb_dig`, Olivia). Wire `fx_tx_sideband` where fx_run prepares the send, add the same for JS8 and Olivia, then let those checks take LSB.
3. Not done: the "fails with its key line taken out" runs; STATE and SETTING pushes checked by an oproto test; the sideband per mode kept over power off (RAM only now); RTTY, PSK and the dec_glue decoders not covered; the mirror's CPU cost on the radio not measured.

## Radio rows (receive only, for the coordinator)
1. FT8 on 14.074 USB decodes as before. MODE key, pick LSB: the Mode row stays FT8, demod LSB, dial stays 14.074. Tune to 14.077: the usual FT8 signals decode, same text, offsets as USB at 14.074.
2. MODE key, pick USB: back to USB, the Mode row still FT8; tune back to 14.074, decodes again.

## Part 2
- Builds: part 1's 5b3b84a7b (build3.log) rc 0, warnings 36, layout ok, bank 1 73872 B free. Final, fork a721a3fca with master a89fd9d1 (build4.log): rc 0, warnings 36, layout ok, bank 1 73576 B free.
- TX on LSB (fork a721a3fca, master a89fd9d1): FT8, FT4, JS8 and Olivia sends taken on USB or LSB. On LSB the encoders turn the tones over (`fx_tx_sideband`, `js8_tx_sideband`, `ol_tx_sideband` through `sbflip_bin`, all from `sbflip.h`'s rule), so the RF is USB's tone order. A send keeps the sideband it started on; a flip stops it as a mode change does. WSPR has no sender. No test covers the FT8 glue's `fx_tx_sideband` call (its TX buffer is static to that unit); the encoder itself is tested.
- Found: part 1's `feed_flip` left `test_send_glue` unable to link (`sbflip.c` not in `SENDG_LIB`); fixed in a89fd9d1.
- Tests on a89fd9d1 + a721a3fca: test_sbflip 62/0 (JS8 tones on LSB at 3000 - f in order; Olivia's at 3000 - f in 236 of 236 clear windows), test_send_glue 72/0, _rx 7/0, test_olivia_glue 220/0, test_olivia 57/0, test_js8 533/0, test_uikeys 10702/0.
- Each fails with its key line taken out: the spacing flip in `fx_tx_sideband` and `js8_tx_sideband`, `sbflip_bin` in `send_symbol`, `sbflip_run`'s mix (test_sbflip); `uk_mode_of`'s LSB term, `uk_sb_note`, `uk_sb_flip` (test_uikeys); FT8's and JS8's LSB term, their flip stop, JS8's `js8_tx_sideband` call (test_send_glue); Olivia's `ol_tx_sideband` call, flip stop and LSB term (test_olivia_glue).
- Not done: the oproto host test that STATE and the pushed SETTING carry the sideband after each way in (out of budget). Not in this part: the per-mode sideband over power off (waits on the store's v3, `store-v3-fix-3`); RTTY, PSK and CW (`decoders-own`, batch 30: a part 3 merges master first).
- Next: the oproto STATE and SETTING test; the radio rows above, receive only, no key-up.
