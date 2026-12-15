# sideband-free: every mode on USB or LSB (firmware)

Branch `sideband-free` here and in the fork. Running record; final at the end of the job.

## Design
- Picking LSB keeps the mode. On USB the passband sits above the dial, on LSB below it. LSB's audio is the RF turned over, so the codecs (FT8, FT4, JS8, WSPR, Olivia) get it mirrored back: audio f becomes 3000 - f. LSB at dial D then decodes as USB at D - 3000 Hz: the same text, USB's offsets at that dial. The rule lives in one place, `firmware/sbflip/sbflip.h` (`sbflip_hz` for tone frequencies, `sbflip_run` for sampled audio: 3 kHz low-pass, mix with 3 kHz, low-pass; 12 or 24 kHz, 121 or 241 taps, delay 10 ms).
- The mode heard (`uk_mode_of`, the Mode row) keeps FT8, FT4, JS8, WSPR and Olivia on LSB as on USB. Sideband per mode in RAM (`uk_sb_*`): USB the first time a mode is picked, then the user's last pick. My pick for the MODE key and the Mode row: LSB or USB picked in one of those modes on the other sideband flips it and keeps the mode; picked on the sideband it already has, it leaves for plain SSB. STATE_SET and CAT set the demod and leave id 523, so they keep the mode.
- The old tests at `test_uikeys.c` 616 and 647 held the old rule (LSB with id 523 heard as plain LSB): changed to the new one.

## Done
- `sbflip` and `fx_tx_sideband` (FT8 encoder's tones turned over on LSB), `test_sbflip` 55 checks: tones to 3000 - f at level, FT8 heard on LSB decodes through it and not without, encoder tones on LSB at 3000 - f in order.
- `uk_sb_*` and `uk_mode_of`, `test_uikeys` `test_sideband`.

## Next
- Fork glue: `Pmr171ModeKey_Set` and `_Now` (pick, note, flip), the RX tap and `tap_on` on LSB with `sbflip_run` on the feed.
