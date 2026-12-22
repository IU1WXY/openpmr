# js8-slots (22 Dec 2026): JS8 decodes every slot; the PSK31 meter over the passband

Branch `decode-fix`, from 5aa0250e. Receive only; nothing installed, the radio not opened.

## JS8: every slot (1255deb8)
- Cause (decode-check-2): `begin_slot` dropped a slot that started while the last one was still READY; Normal's waterfall is READY 40 ms before the slot ends and the decode runs sliced past it, so every second slot was lost (20 of 40 on the air).
- Fix (`firmware/js8/js8_modem.c`): such a slot fills aside, its rows in a ring `pre` of period/12; when the decode ends they move to the waterfall and it fills on. A decode ending past period/12 leaves the first rows zero (at most period/60, no longer than the sub-mode's start delay, so before its frames start); past the late rule (period/10, as before and as FT8's FX_LATE_MS) the slot is dropped and counted in `dropped_slots`. A cut covers it as before.
- Brief and code: the brief said start late as FT8 does (rows before the start lost). The ring keeps those rows for 13.7 KB, so a decode up to period/12 late loses nothing; past it, the late start as the brief says.
- RAM (arena high water, the 256 KiB `pmr171_fx_arena`, before -> after): Normal 246 944 -> 260 632 B (1 512 B left), Fast 165 680 -> 174 904, Turbo 99 920 -> 105 848, Slow 245 448 -> 259 016 (3 128 left), Ultra 70 104 -> 74 032. Two whole waterfalls would need 170 544 B more in Normal: no room.
- Decode window: the next slot keeps everything if the decode ends within period/12 (Normal 1.2 s, Fast 0.8, Turbo 0.5, Slow 2.4) and is decoded until period/10 (1.5, 1.0, 0.6, 3.0 s). How long the decode takes on the radio: not known. The 22 Dec log has slot 1570's JS8_LIST 19.117 s after the run started (06:32:26Z, to the second), so 0.1 to 1.1 s after the slot ended, link delay included; one quiet slot, not a busy band.
- Each slot's decode ends inside the next slot or the slot is dropped, so it always ends before the slot after next starts filling.
- Test (`test_js8.c` test_back_to_back, also `test_js8 --b2b`): slots 10-13 back to back, 4 frames each at -10 dB, each decode run a set time into the next slot (period/20, period/11, period/8), Normal, Fast, Turbo and Slow. Each slot must decode what it decodes alone; past the late rule, slots 11 and 13 dropped and counted. Before the fix: 8 of 48 checks failed (decodes 4/0/4/0); after: 0.
- Finding (not this change): Slow decodes 3 or 2 of 4 frames at -10 dB in some slots, alone as well (2727 ms case: 4/4/3/2 alone and back to back). Not looked into.

## PSK31 meter (3545ec6e, 84781d4e)
- `ui_spectrum.c` used PSK_OFFSET +/- PSK_SNAP_RANGE (400-600 Hz) as the meter's window in PSK. Now the window comes from `meters_rx_window` (`firmware/meters/meters_rxwin.h`, no `<stdbool.h>`: the first build broke on the bool order, 84781d4e moved it out of meters.h): the filter passband in every mode, PSK as USB; SNAP of BPSK carriers keeps 400-600 Hz. PSK on LSB and both-sideband modes as before. No other mode used the SNAP window for the meter.
- Test: `test_meters` test_rx_window (USB, PSK, PSK on LSB, both sidebands). It could not fail before the fix: the helper is new, and ui_spectrum.c is built on the host only by panelsim.
- On flat noise a 2.7 kHz window reads about 22 dB above 200 Hz (19.8 log10 of the bin ratio); whether that is the whole of the 30-50 dB seen: not known until the pair is read.

## Tests on 3545ec6e
- test_js8: 583 checks, 0 failed (on 1255deb8; the meter commit does not touch it). test_meters: ok (0 failures).
- Firmware build: see Build.

## Build

## Radio steps (later, receive only, the fixed image)
1. Install this branch's firmware-pmr171 image (not done in this job).
2. JS8 Normal on 7.078 MHz USB, 10 minutes (`runs/decode` row js8-40m, 600 s): one JS8_LIST frame for every slot, 40 consecutive slot numbers, none missing.
3. 14.070 MHz: read the S-meter (dBm) in USB, then PSK31, same filter, within a minute; the two within a few dB on noise.

## Next
- Call budget reached with the firmware build still running: build-uhsdr.sh firmware-pmr171 on 84781d4e, setsid pid 2278461, log /tmp/claude-1000/-home-user-Work-pmr171-open-source/8d7d82b5-9f75-4cd0-9e47-6a4934651816/scratchpad/js8-slots/build2.log. The first build, on 3545ec6e, failed: ui_spectrum.c, conflicting types for UiSpectrum_InitCwSnapDisplay (stdbool.h through meters.h); 84781d4e is the fix.
- Next: read build2.log (rc and the app sizes line) into Build; if it failed, fix and build once more. The submodule files copied into this worktree (ft8_lib, js8call, monocypher, codec2, from the main checkout at the same commits) and firmware/build can go after.
