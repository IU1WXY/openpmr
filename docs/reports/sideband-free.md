# sideband-free: every mode on USB or LSB (firmware)

Branch `sideband-free` here and in the fork. Running record; final at the end of the job.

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
1. FT8 on 20 m (14.074 USB): decodes as before.
2. MODE key, pick LSB: the Mode row stays FT8, demod LSB, dial stays 14.074. Tune to 14.077: the usual FT8 signals decode, same text, offsets as USB at 14.074.
3. MODE key, pick USB: back to USB, the Mode row still FT8; tune back to 14.074, decodes again.
