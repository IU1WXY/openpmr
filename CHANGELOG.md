# Changelog

## Not released yet

Changes since test.11. "Tried on the radio" names the check that ran it; everything else is built and tested on a computer only.

### Keys and knob

- Holding A/B (copy VFO) no longer stops the main loop for 3 s, and the copy is refused while keyed or tuning. Not tried on the radio.

### Transmit and protection

- The power meter reads forward watts from a curve measured on one PMR-171: within -5 to +6 % of an outside meter from 1 W up, on nine bands. Not yet checked on a second radio. Power meter scale is now a trim on that curve, default 100 %. A scale set in test.11 isn't kept, so it can't multiply the curve and stop TX early. The CAT status power bar follows the new watts. Built and tested on a computer, not yet tried on the radio. <!-- TX -->
- Power range 1 now runs to step 25, the stock's full drive, as range 0 does. Before, a radio on range 1 stopped rising at step 12. Read this before you update: a range 1 radio left at step 13 to 25, a channel stored with such a step, or a tune set to "as TX power" gets the higher power at the first key-up. The drive at step 25 is about twice what it was, and the watts rise much more than that. On 16 Dec 2026, FM into a tuned antenna on a test radio without the hold, the watt meter read 1.8 W at step 12 and 23 W at step 25 on 40 m, and 2 W and 22 W on 20 m (`docs/reports/power-steps-16dec.md`). Before your first key-up after this update, set the power step low, and use a load and a supply good for full power. On 10 m FM the power loop's ceiling follows the step too: 48 % of the band's level at step 12, up to 100 % at step 25, where range 1 kept it at 48 %. The watt protection and the SWR trip work as before. Tried on a second test radio on 20 Dec 2026 (master a972d84a or later, 12.0 V): range 1 reached full drive on nine HF bands, and step 25 gave 11.5 to 19.1 W with a USB tone and 14.4 to 16.2 W in FM on four bands.
- CW has no sidetone for now: the speaker is off while CW transmits, and the radio has no codec sidetone. CW needs "Freq. translation" on: picking CW with it off turns it on at -12 kHz, the row can't be set off in CW, and a CW key-up with it off is refused.
- CW now goes out at the translate frequency (FM's 12 kHz baseband) at any pitch, so its power no longer follows the pitch, and the carrier stays on the dial in every CW offset mode. On a second test radio at 12.0 V and step 25, CW gave 16.7, 18.7 and 15.1 W on 80, 40 and 20 m, where it gave 9.4, 4.0 and 9.2 W before; 40 m gave 18.8 W at 400, 750 and 1500 Hz. Not measured: step 5, Tune in CW, the offset modes and keyed CW with its clicks. <!-- TX -->
- 10 m FM: power step 1 is not low power in FM on 10 m (28 MHz and up). On a second test radio, 28.500 MHz FM gave 14.7 W at step 1, 14.5 W at step 5 and 16.9 W at step 25 (12.0 V; master with #198 and #200): the power loop sat at its lowest level, so a lower step can't cut the power, and a first 10 m FM key-up can be about 15 W. Use a load, an antenna and a supply good for that, and check the SWR first in USB, where the steps work. <!-- TX -->
- The watt protection is always on now, with one limit for every band (Settings › Transmit, 1 to 50 W, default 20 W; VHF and UHF stop at 6 W at most). There is no off: if you had the watt limit off, it is on after this update. The limit takes the larger of 14.12 times the stock's own watts and the watts shown, so the Power meter scale can make it act sooner, never later. If it trips at a high power step, lower the step or raise the limit. Tried on a second test radio on 20 Dec 2026, with the limit at 21 W: it tripped on 40 m and 12 m at step 25 and 13.8 V after about 1.3 s, and not at 12.0 V. <!-- TX -->
- Over the watt limit for 25 readings in a row ends the key-up, as the SWR trip does. On 2 m and 70 cm the radio has no watt factor, so the reading is not known and counts as over the limit. It passes only at the lowest power step, for 5 s from the key-up, with the SWR trip on and reading and the TX timer on, with a note on screen. Every other protection stays on. 2 m and 70 cm TX is still refused. The 25-readings trip was seen on HF on a second test radio (see the line above); the 2 m and 70 cm pass wasn't tried on the radio. <!-- TX -->
- Power meter scale (Settings › Transmit) now works after the stock's own floors (no carrier under 0.05 W, no SWR under 0.08 W). It sets the watts on the main screen and the meter, and what the app is sent. The SWR comes from the ratio of the two readings, so the scale doesn't move it, and the 10 m FM power loop takes the stock's watts, not the scale's. Not tried on the radio. <!-- TX -->
- While you transmit, the main screen shows the output power and SWR as text ("16.2 W SWR 1.3") where the step and the S units are in receive. It shows "SWR --" when there is too little power for an SWR. The watts are the radio's own meter's, so they are only as right as Power meter scale makes them. Built and tested on a computer, not yet checked on a radio. <!-- TX -->
- With no forward power and reflected power of 0.08 W or more, the SWR reads the highest value (14) and counts toward the SWR trip. Before, it read 1.0. Not tried on the radio. <!-- TX -->
- PA temp limit (Settings › Transmit), 40 to 70 C, default 70. At the limit the PA turns off and the key-up ends; a key-up is refused from the limit until 6 C under it; 5 C under it the power drops to step 1 for the rest of the key-up. An unknown or out-of-range PA temperature refuses a key-up. Not tried on the radio. <!-- TX -->
- The SWR trip also counts time over its threshold, weighted by how far over it is, and that time fades across key-ups instead of clearing at each one. The stock's 25 results in a row still trips as before. Not tried on the radio. <!-- TX -->
- A false "no SWR reading" trip 25 ms into a 17 m key-up (step 17, seen on the radio on 16 Dec 2026) is fixed: the watchdog counted time from before the key-up. Not tried on the radio since. <!-- TX -->
- Every trip while keyed ends the run in A-CALL with its reason, and is pushed to the app at once with its own code (SWR, TX timer, PA too hot, PA temperature unknown, audio clock stopped, no SWR reading, watt). A CAT key-up, by USB or Bluetooth, ends when its link drops. Not tried on the radio. <!-- TX -->
- Tune key-ups are known as tunes, so FM from 28 MHz refuses them as it refuses other FM there. FM from 28 MHz sets its power from a copy of the stock's power loop, held at each step's share of the band's level. Tried on a second test radio on 20 Dec 2026 (master with #198 and #200): the loop stayed at its lowest level at steps 1 and 5, so the step cap doesn't lower the power there (see the 10 m FM line above). <!-- TX -->
- A per-radio power table (watts to drive step, per band) with its own Transmit rows. It stores what you enter; nothing keys from it yet. Not tried on the radio.
- The PA error text at the TX switch no longer holds the main loop for 3 s: the message line shows it instead. Not tried on the radio.

### Tuner

- A short TUNE press now turns the radio's own tuner on and arms auto tune, as the stock firmware does: Auto tune at SWR (Settings › Radio) is 2.0 by default, so with the tuner on, a transmission that reads over SWR 2.0 four times in a row starts a tune after you unkey. Set it to another SWR, or off, if you want; another short TUNE press turns the tuner off, and the tuner itself stays off by default. A reading under 0.25 W forward, such as a pause in speech on SSB, never counts as a high SWR. A transmission keyed by CAT, the app, a digital mode, the computer's audio, a text sender or the beacon never starts an auto tune. A radio that already has a value saved for Auto tune at SWR keeps it. Built and tested on a computer, not yet tried on the radio. <!-- TX -->
- The stock firmware's short tuner search is the default: bypass is read first and kept unless a set reads lower, then each inductor alone, then capacitors from the largest down, stopping within the VSWR-TUNER setting plus the stock's 5 % margin. A Tuner search setting (Settings › Transmit) keeps the longer search as a choice. Not tried on the radio. <!-- TX -->
- A tune never keeps or recalls a match worse than 95 % of the SWR trip, waits for a fresh SWR reading after each relay move (no reading ends the tune), and keys only after the relays have moved. A tune that runs out of time ends at its own time limit and keeps its best set (or bypasses): the time the relays take to move now counts in the tune's time and its keyed time, so it can only end sooner. Not tried on the radio. <!-- TX -->
- The tuner's bypass and sides use the stock's wanted relay positions. Before, the first tick after start-up would have moved all 20 relays the wrong way. Not tried on the radio. <!-- TX -->
- The firmware image now drives the tuner's relays, which test.11 held off. Holding TUNE starts a tune, and the relays move only while the radio is unkeyed: each new set drops the key, moves, settles, keys again and reads. The radio's own tuner is off by default. No relay has moved on a radio yet. <!-- TX -->
- The radio's own tuner refuses a tune in FM at 2.5 kHz deviation from 28 MHz at once (FM at 5 kHz deviation isn't refused by this check), before any relay moves, with its own reason (20 on the link). A tune that ends with the tuner bypassed now says "Bypassed" and why, on screen and in the tuner's status.
- The radio's own tuner tunes at a power step measured for each band, not at your Tune power setting: step 8 on 160 m, 9 on 80 m, 14 on 40 and 20 m, 13 on 17 m. On 16 Dec 2026 those steps gave 4.3 to 6.3 W on my meter (`docs/reports/power-steps-16dec.md`). When the radio uses UHSDR's power levels instead of the power steps, the tuner tunes at the lowest level. Where the band table has no row, the tuner tunes at the lowest power step, step 1, with your TX range, TX lock and every protection as for any key-up. If the forward reading there is under 0.25 W, the tune ends after its first reading with "Low power", the relays at bypass. During a tune the SWR trip acts above 10, or above your SWR trip setting when that is higher, after 25 readings in a row over it. A reading under 0.25 W of forward power, as the radio reads it before Power meter scale, neither adds to that count nor starts it again. For the watt protection such a reading doesn't start the count again, and still counts when it is over your limit. The limit of 10 is not measured against an outside meter. The watt protection and the TX timer count across the tune's key-ups. Tune power now sets only the carrier you send by holding `.`. Not tried on the radio. <!-- TX -->

### Receive and screen

- CAT 0x24 (spectrum speed) with a value of 32 to 255 now sets the same speed as 30, as the stock firmware does; before, it turned the spectrum off. 31 still turns it off, and the 0x2E read now reports off as 31, so an app that reads the setting and writes it back keeps the spectrum off. Built and tested on a computer, not yet tried on the radio.
- The spectrum/waterfall Reference level (CAT 0x23) now does something: it moves the scope's AGC floor, so the picture can be raised or lowered. The default keeps it as it is until you set REF. Not tried on the radio: the scale, and which way it moves.

### Voice keyer

- The KEYER app is in the launcher: four clip slots, received audio recorded as listen-only clips, a clip played to the speaker, and a send or a loop with a 5 s minimum gap. Leaving it by any key, the link's keys too, stops a send or a loop. Every clip is received audio for now, so SEND and LOOP refuse until mic recording or an upload exists. Built and tested on a computer.

### Digital modes

- The sideband is your choice in every mode, USB by default. RTTY and PSK keep their mode on either sideband, and only your pick sets their side. FT8, FT4, JS8, WSPR, Olivia, NAVTEX, DSC on HF, Hellschreiber and WeFax decode on LSB too. SSTV isn't mirrored: it starts on LSB at 3845, 3735 and 7171 kHz and on USB elsewhere, and your pick is kept. CW is its own mode, with no sideband choice. Not tried on the radio.
- The sideband you pick for a digital mode is kept over a power-off: RTTY, PSK, plain DIGI, FreeDV, FT8, FT4, JS8, WSPR, Olivia, NavTex, DSC, Feld Hell, SSTV and WeFax come back on the side you last used, USB until you pick one. Plain DIGI and FreeDV now keep a side of their own, apart from RTTY's and PSK's: in either, LSB or USB from the MODE key's list moves it to that side and stays in the mode, and the side it is already on leaves for plain SSB, as in RTTY and PSK. DIGI set by CAT with no side named, and a band change that keeps DIGI, start on DIGI's own side. Built and tested on a computer, not yet tried on the radio.
- FT8, FT4 and JS8 receive keeps decoding after UTC midnight when a transmission came before it. Before, it could stop for most of a day or until the mode was reopened (it needed an RTC, a link's time or GPS). The same two lines in the FT2 file aren't fixed here. Built and tested on a computer.
- The first AFSK receive groundwork (tone detectors, three slicers and a sensitivity benchmark) is in, with no decoder using it yet. Not tried on the radio.

### The app

- The web app can back up a radio on the stock firmware before the first install: over USB-C it reads the model, region, settings and all 1000 channels into a checked file, and opens a saved file to show what it holds. It sends reads only, for a radio still on the stock firmware, with TX-EN off. Tried against a stock radio on Windows by a tester on 19 Dec 2026, which showed the RTS fault below.
- The app's serial link and the `pmr171` tool now hold RTS low and never raise it, setting the lines twice after the port opens. A radio on the stock firmware with PTT by RTS on would have keyed for as long as the tool ran. Not tried on the radio since the fix.
- Radio › SWR sweep (web app): the curve of SWR or return loss, the lowest point, the 2:1 and 1.5:1 bandwidths, saved sweeps to compare antennas, and CSV in and out. It shows made-up stand-in data, marked as such, until the radio's sweep message is built.
- CAT channel read and write (0x40 and 0x41) put the TX tone before the RX tone, as the stock firmware does, and the `pmr171` tool follows. A program written for the stock, and the old `pmr171` tool, had them swapped; a channel written with different tones by an older build is stored swapped: write it again. Update the firmware and the `pmr171` tool together. Not tried on the radio.

### Tools and build

- `tools/swd/run.py tx-row N ELF` runs one TX test row per call with guards (the power step, the dial and mode read back before a key-up, the phone check) and writes each row's reads to a file; `--owner-watts` adds the ratio to an outside meter. Not tried on the radio. `run.py` also takes `--probe-type jlink` for a SEGGER J-Link. Tried on a radio on 15 Dec 2026 (probe, flash backup twice, then the verify rows: `docs/device-runs.md`).
- The last key-up's record (`run.py diag`) keeps the forward and reflected detectors' counts at rest, first, steady and now (record id TXL3, 20 words); words 0 to 14 are where they were. Not tried on the radio.
- The PMR-171's screens, menus and link code build at -Os, which gives about 46 KB more room in flash bank 1.
- The firmware source is now in this repository under `uhsdr/`, and the daily release and source archive come from one repository.

## 1.0-beta1-test.11 - 2026-12-15

The eleventh build for testers, not a release. TX Lock is on in this build when your radio has no TX Lock setting saved yet. The news since test.10 is about the power meter more than the power: on 15 Dec 2026, on an earlier build of the same day, FM on 40 m at power step 25 put 23 to 25 W into my antenna by the tuner's meter, while the radio's own meter read about 1 W. The radio's meter reads far below the real output, and this build adds a setting to scale it. "Tried on the radio" names the check that ran it; everything else is built and tested on a computer only. Changes since test.10:

### Receive and screen

- The receive filters follow the frequency on every way the dial moves (knob, keys, band list, memories, scan, the app, CAT), and a check in every pass puts the band path back if it was left behind. Not tried on the radio.
- Fixes from a screen comparison: one supply voltage on the main screen where there were two, VFO B's frequency, and a filter mode with no remembered width gets its own default. Tried on the radio on 15 Dec (one supply readout, VFO B right, 3.2 kHz LSB filter).
- Above 100 MHz the big frequency shows every digit (the last one was cut) and the step's underline sits under the right digit. On 2 m and 70 cm a band memory with nothing saved starts in FM. Not tried on the radio.
- The dial and each band's frequency are kept through a restart. Tried on the radio (radio-check-13 row 2).
- Each mode remembers its last frequency (the 16 most recent), so going back to a mode puts you where you were. Not tried on the radio.
- Clock seconds (on by default) and Daylight time (off by default, adds one hour) in Settings. Not tried on the radio.
- The linked view (Settings) is off by default, so the screen stays as it is when the app connects. When on, it draws in bands, so a knob turn isn't lost while it closes. Tried on the radio (radio-check-14 row 2, the default).
- After a key-up the radio puts back the band lines it uses in receive. This is meant to end the dots seen on the waterfall near 7.149 MHz after a key-up. Not tried on the radio. <!-- TX -->

### Keys and knob

- R/X works: a short press steps off, RIT, XIT, off, and the strip shows "RIT +120" or "XIT -200". A long press opens the RIT and XIT panel, plus or minus 1200 Hz in 20 Hz steps. XIT moves the transmit frequency only, and every TX rule checks the moved frequency. The panel's Repeater offset rows drove nothing and are gone. Tried on the radio (radio-check-2 row 3, the short press). <!-- TX -->
- SPLIT works: a short press turns split on or off (refused while sending). A long press opens the CTCSS panel: TX tone, RX tone and Tone burst. Tried on the radio (radio-check-2 rows 2 and 4, the press and the panels opening and closing).
- The PA key's panel has six rows: Power step, Watt limit, HF watt limit, VHF/UHF watt limit, TX range and Tune power. Holding PA turns TX lock on or off, and while TX is off the main screen keeps "TX off: hold PA to turn TX on". Not tried on the radio. <!-- TX -->
- Volume 0 mutes, with "Muted: hold AF to unmute" on the main screen. Holding AF brings back the last volume. Not tried on the radio.
- The tuning step starts at 100 Hz (it started at 500 Hz, which the step panel can't show), and there is a 50 Hz step. A short knob press is no longer missed. Not tried on the radio.
- The BW key steps through every width the mode allows, narrow to wide, then Custom (SSB and CW), then back to the narrowest. Before, it stopped at a few. Not tried on the radio.
- A pick in the band list recalls that band's memory, and a frequency jump keeps the mode. Tried on the radio (radio-check-10 rows 2 and 4).

### Transmit and protection

- Power meter scale (Settings › Transmit), 50 to 5000 %, in steps of 10, default 100. It scales forward and reflected power before the watt limit and the SWR trip see them, so you can set the radio's meter against an outside one. Not tried on the radio. <!-- TX -->
- CW transmits: CW key-ups are no longer refused, and the carrier sits where the stock firmware puts it. Tried on the radio on 15 Dec: about 10 W on 40 m at step 25, where FM gave 23 to 25 W (cause not found). <!-- TX -->
- FM on 17 m, 15 m, 12 m and 10 m below 28 MHz goes the HF way, with OpenPMR's own sub-tone, and is no longer refused. On 10 m from 28 MHz, FM sends its sub-tone (the 55 tones from 67.0 to 254.1 Hz) and sets its power by the stock firmware's rule from your radio's calibration; it is refused when that value isn't set. Not tried on the radio. <!-- TX -->
- DIGI transmits under SSB's rules, and RTTY and PSK go out on the sideband you picked. Not tried on the radio. <!-- TX -->
- The speaker amplifier turns off for a key-up (not in CW or DIGI) and back on at the unkey, as the stock firmware does. Receive with it on: tried on the radio (radio-check-7 row 4); the key-up side is not. <!-- TX -->
- A key-up is refused when the band path doesn't match the TX frequency. A frequency set by CAT while keyed no longer moves the transmit frequency. Not tried on the radio. <!-- TX -->
- 2 m and 70 cm TX is still refused. <!-- TX -->

### Digital modes

- FT8 and FT4 send free text, directed CQs (CQ DX, CQ POTA, CQ 123) and compound calls (PJ4/K1ABC, /P, /R) right. Before, "TNX BOB 73 GL" went out as "<...> <...> 73". Not tried on the radio.
- FT8, FT4, JS8, WSPR and Olivia receive and send on LSB as well as USB. USB stays the default, and LSB decodes the same text. RTTY, PSK and CW come next. Not tried on the radio.
- The CW, RTTY and PSK31, 63 and 125 decoders are OpenPMR's own code. Not tried on the radio.

### The app

- The web app and the desktop app start again (in test.10 a script error at load left every button doing nothing).
- The dial, the plus and minus buttons, Mode, Sideband, Filter, Power, the meters and Hold to transmit sit in one strip, at the top on a laptop and at the bottom on a phone. One mode list, and a sideband choice on every row that has one, USB first.
- Channels: CAT 0x42 switches the radio into channel mode, the link reads all 1000 channels at once, and the stock firmware's channels import. Tried on the radio (radio-check-5 rows 2 to 4). All 1000 channels can now keep a power step, level and DCS (before, 55 could). Not tried on the radio.
- A knob turn from the app tunes by every step it carries (before, a fast turn moved one step). Tried on the radio (radio-check-11 row 2): one case failed.

### Tools

- `tools/swd/run.py settings-read` reads the settings store over SWD, read only. Tried on the radio (radio-check-12 row 3).
- `store-check` reads the channel store's layout 3, `tools/app-sizes.py` lists each part's flash and RAM, and `run.py diag` prints the last key-up's record (step, peak forward and reflected power, peak SWR).

## 1.0-beta1-test.10 - 2026-12-10

The tenth build for testers, not a release. Its main purpose: a tester's radio on test.9 drew current on HF with no power out, and this build carries a change that may fix it. Whether it does is not known yet, since nothing has keyed on a radio with it. Changes since test.9:

- On HF, a key-up by the mic's PTT or by the paddle no longer raises PA9, the line for the V/UHF transmit side. The newer stock firmware (V3.7.7) doesn't raise it there; V3.7.2 did, and test.9 copied that. A test.9 radio keyed in SSB drew 0.3 to 2.9 A with 0 W on the tester's outside meter. V/UHF key-ups still raise PA9, and the unkey lowers it. Built, and tested on a computer (8 new checks fail with the old value). Not keyed on a radio: whether the current with no power out is fixed is not known. <!-- TX -->
- The PA key's panel has one row, "Power step", 1 to 25, and it sets the real step, as the app and CAT 0x28 do. Before, the radio's own keys couldn't change the step. Over the link the step set, read back and was put back on the radio (5, 8, 5). Not tried from the radio's keys by a person. The panel's Range and Drive rows and the PA key's hold are gone (see the last item). <!-- TX -->
- USB control: from the USB cable a client gets control at once, with no question on the radio. "USB control" is a new setting (Links group) with "Allow" by default, on USB only: Bluetooth and the other links keep the on-radio prompt, and every TX rule still applies. It survives a restart: the app and `tools/rx-trial.py` open the link again and ask for control by themselves. On the radio, control came back 4.8 s after a reset with no prompt. The status strip shows "USB CTL" or "BT CTL" while a client holds control. To go back to the prompt, set "USB control" to "Ask on the radio".
- Every decoder can be chosen from a client: a "Mode" settings row (Modes group) does what the Mode key does, so each decoder comes on with its mode. The web app has a "Decoder mode" list beside Mode. Over the link on the radio (receive only), the RTTY and FT8 rows ran clean; PSK31, APRS and NAVTEX showed no decode (no signal heard or none decoded: not known which).
- Modes by CAT and the link: AM was dropped by both and now applies. The link dropped NFM without "FM on Mode", and USB or LSB against the LSB/USB auto side, which CAT applied; both routes now follow one rule. The link read DIGI-L back as DIGI-U, and a change between them did nothing: fixed. On the radio, every mode set and read back by CAT and by the link, at 14.200 and 3.503 MHz, receive only: 0 failures. WFM, PKT and DMR (CAT 5, 8, 9) have no radio mode and are ignored, as before.
- A refused key-up keeps its first reason: after UHSDR's frequency check or TX disable refused, a later check could replace the reason on the screen and the links. Nothing keyed either way. Built and tested on a computer.
- Handset volume (Settings) now sets the front handset's volume. Its default is 64 (was 73); a store that holds the old default loads 64 once. Built and tested on a computer; I haven't listened to it.
- CW practice (Settings): with it on, in CW and in receive, the paddles key a keyer of our own and sound at the sidetone pitch, with no transmit. While it is on, every key-up is refused ("TX off: CW practice", code 60). Built and tested on a computer.
- Signal in dBm (Settings): the S label shows dBm, or dBm per Hz. Built and tested on a computer.
- Apps shown (Settings): "used ones first" orders the Apps screen by how often each app was opened, and the order survives a restart. Built and tested on a computer.
- PTT on RTS (Settings), off by default: with it on, the USB serial RTS line keys through the same TX rules and protections as CAT (TX lock, watt limit, SWR trip), and the radio unkeys when RTS drops, the port closes or a link starts (HELLO). Built and tested on a computer; no key-up tried. <!-- TX -->
- Rows removed because they drove nothing, listed in `development/hidden-settings.md`: Frequency font (OpenPMR draws the frequency in one 28 px font, and the stock firmware has no such setting); and the PA panel's Range and Drive (OpenPMR has no power range, since CAT 0x2C only scales the next CAT 0x28; the drive follows the stock's rule at the step).

## 1.0-beta1-test.9 - 2026-12-09

The ninth build for testers, not a release. TX Lock is on in this build when your radio has no TX Lock setting saved yet. Changes since test.8:

- Three new apps. A-CALL sends a stored text in CW, RTTY or PSK31 (8 slots, a count and a delay in its Settings group; any key, PTT or a refusal stops it). RADIO is the broadcast FM receiver: the knob steps 100 kHz, up and down seek, left and right set the volume, keys 1 to 9 and 0 call presets 1 to 10 and a long press stores one; it has no RDS. MUSIC plays Bluetooth music: a press turns it on and off, the knob sets the volume, and it ends by itself when you key up
- A-CALL's texts are typed on the keypad (multi-tap, digits and predictive entry with the radio's own word list), and the web app's CW presets are the same eight slots
- Power on the PMR-171 is a step from 1 to 25, as the stock firmware sets it, in place of UHSDR's five watt levels. A new setting starts at step 5. The step shows on the main screen ("PA L 7"); Settings › Transmit has it as Tune power. Steps are not watts: the one reading so far is full power on 40 m (last item). <!-- TX -->
- A watt limit, on by default: if the forward power stays over 21 W on HF (below 100 MHz) or 6 W on VHF and UHF for 25 readings in a row, transmit stops, as it does for the SWR trip. Both limits are settings, 1 to 50 W, next to the SWR trip. <!-- TX -->
- The link carries the power step (protocol 1.6) and a TX state message at 5 Hz while keyed. <!-- TX -->
- A refused key-up says why: every TX policy, protection and other refusal has its own text and code, and the main screen shows a TX mark. <!-- TX -->
- The wired mic PTT is read, the TX path switches by band as the stock firmware does, and a key-up is refused while a band's values are not known. A move to another band while keyed unkeys. On key-up the radio sets the transmit frequency as the stock does. HF drive values are filled in; VHF and UHF still refuse. RF has since been seen on 40 m only (last item). <!-- TX -->
- GPS app: a compass. The radio probes the three sensor modules the stock firmware knows and shows heading, with pitch and roll under it; with no module it shows the GPS course when moving. Whether this radio has the module fitted isn't known
- ABOUT: the knob picks a line, and a picked line too long for the screen scrolls
- Settings: GPS, APRS beacon and KISS TNC (group 7) and Crypt and hopping (group 10) are in the Settings app, and UHSDR's old menu is out of the build on the PMR-171. Settings can have more than 255 rows, and the web app shows every group the radio lists, A-CALL and Broadcast FM included
- Black boxes over the scope while the app's control question or a link panel was up are fixed; GPS, HFSS, APRS and MUSIC screens no longer redraw over the key line
- The PA temperature is read by OpenPMR's own code, and start-up shows a "PA temperature" row (ok, or failed in red). UHSDR's old LO temperature probe no longer runs on the Bluetooth module's lines
- The battery voltage is coloured by level, from the stock firmware's levels and a 4-cell pack's
- JS8: CQ and HB lines are built and shown as JS8Call's heartbeat frames
- For owners of other models: `development/hw-dump/hw_dump.py` reads a radio's flash, RAM and registers over SWD, read only, so you can send us a hardware dump (see `development/README.md`)
- More of UHSDR's old code is out of the build, and bank 1 has more room for what comes next
- Channels store a power step from 1 to 25. Recalling a channel applies its step; a channel with no step keeps the main screen's. A channel an older build saved with a power level reads as a step (minimum and 1 W as 1, low as 2, medium as 6, full as 25); an older build reads this build's step as a level not above it. The web app's channel view, bulk edit and CSV carry the step. A new channel made over the link starts with no extras from an old one. Built and tested on a computer
- The start-up checks come from our own table for each model, with a "clock synth" row and a "TX calibration" row on the PMR-171. UHSDR's PA bias code and its text printing are out of the build, and messages are drawn in our font. Built and tested on a computer
- Setting the mode by CAT: USB and LSB take effect at any frequency (below 10 MHz USB was dropped silently), NFM takes effect, and a mode change is ignored while keyed. Built and tested on a computer
- The TX IF comes from the radio's own calibration store, read at start-up and checked. A fixed 45 MHz gave no RF. <!-- TX -->
- Key-ups are decided by our own rules above 32 MHz. Refused with their own reasons: 2 m and 70 cm (57, "TX off: V/UHF drive not known"), FM from 17 MHz (58, "TX off: FM >17 MHz not known"), and from 60 MHz up unless the radio read that band's meter factor from its store (59, "TX off: meter cal not known"). Built and tested on a computer. <!-- TX -->
- First RF, on 9 Dec 2026, on 40 m only (FM and USB, the antenna through the tuner, no dummy load): at full power about 1.2 to 1.3 W forward by the radio's own meter, SWR about 1.5, against about 21 W from the stock firmware on my meter. A known bug, cause not found. The radio's own power and SWR readings aren't checked against an outside meter yet. Other HF bands and 6 m USB below 60 MHz are not yet tried; VHF and UHF are the next build's work. <!-- TX -->
- DMR: groundwork only, tested on a computer (the packet layer and call logic for the DMR module); nothing to use yet
- The start that first reads your radio's calibration now keeps it. Before, that one start ran on default calibration values (the S-meter read about 25 dB high) and saved them over it, until the start after.

## 1.0-beta1-test.8 - 2026-12-08

The eighth build for testers, not a release. TX Lock is on in this build when your radio has no TX Lock setting saved yet. Changes since test.7:

- The radio's own tuner: a short TUNE press turns it on and off, and a T on the main screen shows its state (grey off, white on, green matched, grey after a failed tune). The tuner settings follow the stock firmware's (SWR accepted 1.5 to 8.0, auto, time, steps). The tune itself stays held off until its relays are tested with the owner: a long TUNE says so and keys nothing
- At start-up the tuner relays are set the way the stock firmware sets them
- The SWR trip's lowest setting is 2, and there is no off
- On a radio whose saved model isn't a PMR-171, start-up asks whether it is one; if not, a second question offers TX at your own risk, so testers on other models can try it. A PMR-171 is never asked
- Picking a mode in Modes turns its decoder on and tunes to that mode's usual frequency, each one checked against JS8Call, WSJT-X or the IARU band plans; FT8 on 70 cm at 432.174 MHz
- New apps: FT8, TEXT, a frequency hopping screen, and APRS (receive only: stations heard, detail, messages)
- The scope and waterfall are drawn by OpenPMR's own code, about half the panel commands per frame; UHSDR's old drawing and layouts are out of the build
- Settings: the Links and Radio groups (USB/SDR, RS-232 CAT, PTT by RTS, fan, tuner, low voltage) are in the Settings app; their old menu entries are gone
- JS8: free text is no longer sent as a directed message to its first word
- The BK4819 chip now gets every setting even while the screen is drawing; before, some could be skipped

## 1.0-beta1-test.7 - 2026-12-07

The seventh build for testers, not a release. TX Lock is on in this build when your radio has no TX Lock setting saved yet. Changes since test.6:

- TX keying added in this build: PTT, CAT and the app key up through the TX rules and the protections (SWR trip, PA temperature, supply, TX timer). Correction, 9 Dec 2026: this line first said TX works. It doesn't yet: no build so far has sent RF on the test radio, and the fix is still being found. The radio's own tuner stays off until its relays are tested: holding TUNE says so.
- The radio reads its calibration on radios whose calibration chip has no type byte, as on the developer's radio, and checks every value against a safe range first. With no calibration, or one value out of range, it refuses to transmit and says "No calibration found: TX off".
- Holding `.` sends a carrier for tuning. Any key, PTT or 30 seconds ends it, whatever the TX timer is set to, and it refuses while a tune or an SWR sweep runs.
- The FT8 screen calls CQ and answers by itself: at most 5 calls, any key stops it, and the screen says why it stopped.
- The old UHSDR S-meter is no longer drawn over other screens. The S-meter uses your radio's own calibration: it read 15-20 dB high in test.6. While you transmit, the same bar shows power in red, 0-25 W.
- The battery voltage shows beside the clock, and the clock shows seconds.
- The power key's short press works. MENU and the knob press are separate keys now: hold MENU for the Apps grid.
- Noise reduction turns on from the DSP panel and the NR key; the noise blanker's default is stronger.
- Two new apps: ABOUT (version, build, board, serial number, calibration source, licence) and GPS (grid square, position, speed, heading, height, satellites, sunrise and sunset, compass). Whether this radio has a GPS module fitted isn't confirmed yet: without one it says "No GPS data".
- The app lists GitHub releases without a token.
- More of UHSDR's old code is out of the build (the old meters, touch screen, encoders and key handling), with a build check that stops any of it coming back.

## 1.0-beta1-test.6 - 2026-12-06

- An update over the cable works on a 12 V supply: the radio says no only under 11.0 V (it was 14.4 V, which refused every 12 V supply).
- The app's update carries on by itself after the radio hands over to its updater, and connects again when the radio restarts (it waited for a press before).
- The app finds the firmware built into it (as its own program on Linux it said none came with it), connects on Linux, and offers a GitHub release's firmware without the radio refusing it as another model's.

## 1.0-beta1-test.5 - 2026-12-06

The fifth build for testers, not a release. TX Lock is on in this build. Changes since test.4:

- The Settings app on the radio: hold the knob or MENU for the Apps grid, then open Settings. One full-screen app with the groups Display, Sound, Transmit, Receive, Modes, Scan, Position and time and System, each setting with a help text under it.
- Display and Sound settings (brightness, sleep, layout, key labels, beep, volume limit, bass, treble, equalizer and the rest) are now set there.
- Transmit: TX lock, TX range, region, TX timer, SWR trip, tune power, mic and line gain, VOX and the TX equalizer are there too. The ones that change what goes out show in amber, and the radio refuses to change them while it is transmitting. VOX can still be turned off or down then; only turning it on waits.
- Receive: tuning step, AGC, noise blanker, noise reduction, notch and more.
- Modes: the CW keyer, the CW decoder and FM settings.
- Scan, and Position and time, in the same app.
- In the app on your computer, the Settings page is built from the radio's own list over the cable, so it shows the same groups, names and help texts and applies the same checks as the radio does.
- A settings backup from test.4 or older still restores.
- Settings not yet moved are still in UHSDR's menu, under the last groups in the Settings app.

## 1.0-beta1-test.4 - 2026-12-06

The fourth build for testers, not a release. TX Lock is on in this build. Changes since test.3:

- The backup before a cable update reads every sector that holds firmware. With test.3 the radio said none did, so the backup the app and the command line took first would have been empty.
- `pmr171 fw status` no longer asks you to press ▶ on the radio: it only reads.

## 1.0-beta1-test.3 - 2026-12-06

The third build for testers, not a release. TX Lock is on in this build. Changes since test.2:

- Updating over the USB-C cable without the updater mode: from the app, or `pmr171 fw update` on the command line. The radio is backed up over the cable first, shows a 5 s notice (any key on the radio stops it), then writes, checks and restarts. If the cable comes out partway, the same update carries on where it stopped. The battery must be at 14.4 V or more.
- The `pmr171` command line: `fw backup`, `fw update` and `fw status`; it waits for your answer on the radio and says what to press.
- The radio's "allow control?" question: ▶ allows and ◀ refuses from any screen (menus, Apps, a mode's screen), and the question lights a dark screen.
- The USB link no longer drops at random during long transfers such as a backup.
- The app as a program of its own for Linux (.deb and AppImage), and a list of testing and stable firmware from the project's private repository, behind a read-only token in the app's settings (nothing is published there yet).

## 1.0-beta1-test.2 - 2026-12-05

The second build for testers, not a release. TX Lock is on in this build. Changes since test.1:

- USB-C: the radio no longer freezes when a computer connects, and replies longer than 64 bytes no longer stop the port.
- The app keeps its link open (it pings the radio), and a screen error in the app no longer drops the link.
- The radio's scope and waterfall no longer flash while the app is connected.
- The fan stays off at start-up until the PA temperature is read; it still runs in TX and runs full if the sensor fails.
- Updating by cable: one guided flow in the app, the firmware built in, the backup made and kept by itself.
- The radio's "update firmware?" question is a page of its own, in plain words, and stays on top until answered.
- FreeDV's text no longer draws over the mode list or stays on screen in other modes; the boot screen stays 2 s.
- A watchdog restarts the radio by itself if its main loop ever stalls.
- Channel sets: CB, marine VHF, MURS, FRS/GMRS and 2 m and 70 cm calling channels by region, loaded at first start.

## 1.0-beta1-test.1 - 2026-12-04

The first build for testers, not a release. The tester guide that comes with it says what it holds, how to install it, how to go back to the stock firmware, and the known issues. TX Lock is on in this build.
