# OpenPMR 1.0-beta1-test.13 (draft)

> Draft for the next firmware build, test.13. test.12 (21 Dec 2026) was the Linux app only build and has no firmware, so the last firmware is test.11. Everything up to the last part is merged on `master` (23 Dec 2026). The part "Not merged yet" near the end lists what still waits: each of its lines is taken out if it doesn't make the build. Nothing in the draft has been checked against the build's own image.

Open firmware for the Guohetec PMR-171, with a companion app that controls and updates the radio over its USB-C cable (Linux today). This is a test build, not a release. TX Lock is on when your radio has no TX Lock setting saved yet (Settings › Transmit). <!-- to confirm at release: the build's PMR171_TX_LOCK_DEFAULT -->

[CHANGELOG.md](../../CHANGELOG.md) has each build's own list. Everything in [test.11's notes](release-notes-test11.md) still applies unless this text says otherwise. The manual for this build is in [docs/manual/](../manual/README.md): what the firmware and the apps do, what they don't do, and what is still to come.

## Why this build

test.11 found that the radio's own power meter reads far below the real output. Since then, on 16 Dec 2026, I measured the power at each step on 160, 80, 40, 20 and 17 m, FM into my antenna through the tuner, against an outside meter. On the builds then, the radio's forward reading was about 1/15 to 1/20 of the outside meter from step 10 up, and no single Power meter scale fixed it at every step. Steps 1 to 6 gave no power at all on 40, 20 and 17 m. Power flattens above step 20. The table is in [the report](../reports/power-steps-16dec.md). This build shows forward watts from a curve measured on one PMR-171 instead: within -5 to +6 % of an outside meter from 1 W up, on nine bands. It isn't yet checked on a second radio.

So this build is mostly protections and tuner groundwork: one watt limit that is always on, an SWR trip that counts time over its threshold, a PA temperature setting, and a tuner that follows the stock firmware's search. On top of that come fixes found by running the USB and Hamlib control tests on a radio, a per-channel TX off setting, a stall guard, and the app's dashboard. All of it is built and tested on a computer. Some of it has since been tried on a second test radio on earlier builds (see "Tried on the radio"); the exact image of this build hasn't run on a radio.

## Where it runs

The PMR-171 only. The model tables for the TBR-119 and Q900 haven't shipped yet; on either, test receive only.

## Read this before you update

- Power range 1 now runs to step 25, as range 0 does. Before, a radio on range 1 stopped rising at step 12. A radio left at step 13 to 25 on range 1, a channel stored with such a step, or a tune set to "as TX power" gets the higher power at the first key-up. On 16 Dec 2026, FM into a tuned antenna, my outside meter read 1.8 W at step 12 and 23 W at step 25 on 40 m, and 2 W and 22 W on 20 m. Before your first key-up, set the power step low (except on 10 m FM: see the next point), and use an antenna and a supply good for full power. <!-- TX -->
- 10 m FM: power step 1 is not low power in FM on 10 m (28 MHz and up). On a second test radio, 28.500 MHz FM (2.5 kHz deviation, 12.0 V) gave 14.7 W at step 1, 14.5 W at step 5 and 16.9 W at step 25. The power loop sat at its lowest level, so a lower step can't cut the power: a first 10 m FM key-up can be about 15 W. Use an antenna and a supply good for that, and check the SWR first in USB, where the steps work (2.3 W at step 10 there). <!-- TX -->
- The watt limit is always on, one limit for every band (Settings › Transmit, 1 to 50 W; default 20 W, with VHF and UHF capped at 6 W). There is no off: if you had it off, it is on now. It takes the larger of 14.12 times the radio's own watts and the watts shown, so the Power meter scale can make it act sooner, never later. <!-- TX -->
- Going back to test.11 after this build loses your settings: this build's settings record holds more entries than test.11's, so test.11 loads every default. Write your settings down before you update.
- CAT channel read and write (0x40 and 0x41) now put the TX tone before the RX tone, as the stock firmware does. A program written for the stock, and the `pmr171` tool, had them swapped. A channel written with different tones by an older build is stored swapped: write it again. Update the firmware and the `pmr171` tool together.
- While a tuner relay's position isn't known, every key-up is refused with "TX off: tuner relays unknown". The radio retries at most once a second, and the refusal lifts by itself once every relay is known. <!-- TX -->
- While transmitting, if the radio's main program stops for 1 s, TX turns off and the radio restarts. Before, it could stay on the air for about 32 s. <!-- TX -->
- A short TUNE press that turns the radio's own tuner on now also arms auto tune at SWR 2.0, as the stock firmware does. The tuner itself stays off by default, and a value you already saved for Auto tune at SWR is kept. <!-- TX -->
- A key-up can be refused for the duty budget: transmit time over the last 5 minutes first caps the power step, then refuses the next key-up, with its own text. A warm PA also lowers the highest step allowed. The figures are cautious until a heat run sets them. Nothing here ends a key-up that is running. <!-- TX -->

## What it brings in

Transmit and protections (all <!-- TX -->):

- One watt protection on every band, always on. Over the limit for 25 readings in a row stops transmit, as the SWR trip does.
- The power meter reads forward watts from a curve measured on one PMR-171: within -5 to +6 % of an outside meter from 1 W up, on nine bands. It isn't yet checked on a second radio. The CAT status power bar follows the new watts.
- While you transmit, the main screen shows the output power and SWR as text ("16.2 W SWR 1.3") where the step and the S units are in receive. It shows "SWR --" when there is too little power for an SWR.
- CW goes out at the translate frequency (FM's 12 kHz baseband) at any pitch, so its power no longer follows the pitch and the carrier stays on the dial. CW has no sidetone for now: the speaker is off while CW transmits. CW needs "Freq. translation" on: picking CW with it off turns it on at -12 kHz, and a CW key-up with it off is refused.
- PA temp limit (Settings › Transmit), 40 to 70 C, default 70. At the limit the PA turns off and the key-up ends; a key-up is refused from the limit until 6 C under it; 5 C under it the power drops to step 1 for the rest of the key-up. An unknown or out-of-range PA temperature refuses a key-up.
- Power meter scale now works after the stock's own floors (no carrier under 0.05 W, no SWR under 0.08 W). It sets the watts on the main screen and the meter, and what the app is sent. On this build it is a trim on the power curve, 100 % by default; a scale set in test.11 isn't kept. The SWR comes from the ratio of the two readings, so the scale doesn't move it, and the 10 m FM power loop takes the stock's watts, not the scale's.
- The SWR trip also counts time over its threshold, weighted by how far over it is, and that time fades across key-ups instead of clearing at each one. The stock's 25 results in a row still trips as before.
- High reflected power with no forward power is a fault and counts toward the SWR trip. A watt reading that isn't known on 2 m and 70 cm counts as over the limit. It passes only at the lowest power step, for 5 s from the key-up, with the SWR trip on and reading and the TX timer on, and the screen says so. 2 m and 70 cm TX is still refused.
- Every trip while keyed ends the run in A-CALL with its reason, and is pushed to the app at once with its own code. A CAT key-up ends when its USB or Bluetooth link drops.
- Tune key-ups are known as tunes, so FM from 28 MHz refuses them as it refuses other FM there. FM from 28 MHz sets its power from a copy of the stock's power loop, now held at each step's share of the band's level.
- A per-radio power table (watts to drive step, per band) with its own Transmit rows. It stores what you enter; nothing keys from it yet.
- A false "no SWR reading" trip 25 ms into a 17 m key-up (seen 16 Dec) is fixed. Not tried on the radio.
- Power steps go to 30, red above 25, on radios with board variant A 2, in every mode but FM. FM and the other variants stop at step 25. Steps 26 to 30 haven't been tried on a radio and wait on a harmonics check. <!-- TX -->
- Power in watts: you can set power in watts in place of a step. It uses each band's power table, and a band with no table uses the step. The default stays steps. Not tried on a radio. <!-- TX -->
- A refused key-up now ends the CW text, keyer macro or RTTY or PSK send that asked. Before, the rest could key by itself once the cause cleared. <!-- TX -->
- The FT-817 mode command is refused while transmitting and changes nothing. <!-- TX -->
- TUNE no longer stops at once with "NO TX: AUDIO CLOCK". With an external tuner, plain TUNE at power step 1 now gives the tuner 2 s on each press before your SWR trip setting applies; an SWR over 10 still trips in that time. Not tried on a radio since. <!-- TX -->
- While transmitting in channel mode, UP, DOWN and the knob no longer change the frequency or mode: the channel you turn to is applied when you're back in receive. <!-- TX -->
- The watt limit and the SWR trip also catch readings that come and go over the limit, and key-ups too short for two readings. Time over the watt limit counts for more the further over it is, and fades while you're under it. Neither trip comes later than before.
- While transmitting, a screen redraw or another power update never raises the drive; only raising the power step does. A hot PA holds step 1 from the start of the key-up.
- The first SWR and power result of a key-up holds transmit readings only. A failed sensor read is dropped, not counted as 0, and a sensor that mostly fails gives no result and trips.
- The SWR sweep reads each point only once the radio is on that point's frequency, and ends with a message if it can't.
- Each channel can be set to TX off (off by default for every channel). On such a channel every key-up is refused with "TX off: set off for channel"; leaving the channel lifts it. The channel programmer has a "TX" row and the app's channel table a "TX off" column. An older build keeps the mark and transmits as before.
- While transmitting, channel keys and knob steps change nothing ("Channel keys do nothing in TX" shows afterwards), and a channel change asked for by CAT waits for receive. Before, a channel step could change the mode, filter, tones and power step mid-transmission.
- Turning the radio off while transmitting applies no channel change. A move off a channel while keyed sets your own tones at once, and your power only if it is no higher.
- A battery or temperature reading that fails at start-up is tried again before the row says "not read" and the fan starts. A sensor that keeps failing still refuses TX with the fan on.
- The steady power figure in a CW key-up's record no longer counts the break-in time after the last element, when the carrier is off: it read a quarter to a third of the real watts. The watt limit, the SWR trip, the tune floor and the watts shown read each result and are unchanged.

Tuner:

- The stock firmware's short tuner search is the default (each inductor alone, then capacitors from the largest down, stopping within the VSWR-TUNER setting plus the stock's 5 % margin). A Tuner search setting keeps the longer search as a choice. A tune never keeps or recalls a match worse than 95 % of the SWR trip, waits for a fresh reading after each relay move, and keys only after the relays have moved. A tune that runs out of time ends at its own time limit and keeps its best set (or bypasses); the time the relays take to move now counts in that time and in the keyed time, so a tune can only end sooner.
- The tuner's bypass and sides now use the stock's wanted relay positions. Before, the first tick after start-up would have moved all 20 relays the wrong way.
- The firmware image now drives the tuner's relays, which test.11 held off. Holding TUNE starts a tune at a power step measured for each band (step 8 on 160 m, 9 on 80 m, 14 on 40 and 20 m, 13 on 17 m; the lowest step where the band has no row), and the relays move only while the radio is unkeyed. The tune carrier is CW, and your mode comes back after it. The radio's own tuner is off by default. No relay has moved on a radio yet.
- The tuner refuses a tune in FM at 2.5 kHz deviation from 28 MHz at once, before any relay moves. A tune that ends with the tuner bypassed says "Bypassed" and why, on screen and in the tuner's status.
- A tuner relay write that fails is tried again until it takes, so a relay coil can't stay powered until a restart.
- Auto tune at SWR starts only after 4 readings in a row (0.2 s), each with at least 0.25 W forward and an SWR over your setting, so a pause in SSB speech can't start a tune. It never starts from a transmission keyed by CAT, the app, a digital mode, the computer's audio, a text sender or the beacon.
- A tune stops when a split change, VFO swap or dial move puts the TX frequency on another band, so a match is never saved to the wrong band.

Modes and keys:

- The sideband is your choice in every mode, USB by default. RTTY and PSK keep their mode on either sideband. FT8, FT4, JS8, WSPR, Olivia, NAVTEX, DSC on HF, Hellschreiber and WeFax decode on LSB too. SSTV isn't mirrored; it starts on LSB at 3845, 3735 and 7171 kHz and on USB elsewhere, and your pick is kept. CW is its own mode with no sideband choice, from the keys, channels, CAT and the app alike.
- The sideband you pick for a digital mode is kept over a power-off. Plain DIGI and FreeDV keep a side of their own, apart from RTTY's and PSK's: LSB or USB from the MODE key's list moves it to that side and stays in the mode. DIGI set by CAT with no side named starts on its own side. FT8, FT4 and JS8 receive keeps decoding after UTC midnight when a transmission came before it.
- The KEYER app is in the launcher: four clip slots, received audio recorded as listen-only clips, a clip played to the speaker, and a send or a loop with a 5 s minimum gap. SEND and LOOP refuse for now: every clip is received audio, and mic recording and uploads don't exist yet.
- The spectrum/waterfall Reference level (CAT 0x23) now moves the scope's AGC floor, so the picture can be raised or lowered.
- Holding A/B no longer stops the main loop for 3 s, and refuses the copy while keyed or tuning. The PA error text at the TX switch no longer holds the main loop for 3 s.
- The first AFSK receive groundwork (tone detectors and a sensitivity benchmark) is in, with no decoder using it yet.
- A recalled channel comes up in its saved mode and sideband. A receive-only check of this passed on a radio on 22 Dec 2026.
- The SWR sweep is keyed in CW, as the stock firmware does, and the T on screen changes colour while a tune or sweep carrier is on. <!-- TX -->
- The channel programmer shows the power step in effect, for example "step 25 (28)".
- The Freq. calibration row is hidden: nothing applied it.

The apps:

- The web app can back up a radio on the stock firmware before the first install: over USB-C it reads the model, region, settings and all 1000 channels into a checked file, and opens a saved file to show what it holds. It sends reads only.
- Radio › SWR sweep: the curve of SWR or return loss, the lowest point, the 2:1 and 1.5:1 bandwidths, saved sweeps to compare antennas, and CSV in and out. It shows stand-in data until the radio's sweep message is built.
- The app's serial link and the `pmr171` tool now hold RTS low and never raise it. A radio on the stock firmware with PTT by RTS on would have keyed for as long as the tool ran.
- (#115) Tuner memory over the link: the web app lists the tuner's saved matches in the radio's settings and clears one or all, each with a confirm. Refused while keyed or tuning, with the reason. Uses CAT 0xA7 and 0xAF.
- Update panel: "Go back to the stock firmware". You pick the maker's update file or your own copy of the flash, the page checks it against a list of the maker's releases, and the radio writes it. The list is empty so far, so every file is refused. Not tried on a radio.
- Stock backup page: "Put a backup back" writes a stock backup's channels and region back onto a radio on the stock firmware of the same model, only where they differ, and checks every write. It saves the radio's state first. Not tried on a radio.
- The web app has an Antenna tuner section: the T, on and off, the relays, band, last SWR and how the last tune ended. It has no TUNE button.
- The desktop app reconnects by itself when the radio is plugged back in.
- The web app explains every refused key-up in words, not a check number.
- The web app's demo shows every group and row of the radio's settings.

USB and app control:

- A CAT program can now read whether the tuner is on before it presses TUNE (status reply, 0x0B).
- A broken CAT command no longer holds up the link: a partial one is dropped after 0.5 s.
- The first CAT command sent right after the app or the `pmr171` tool disconnects is no longer lost.
- The desktop app can serve Hamlib's rigctld protocol on 127.0.0.1 (port 4532, off until ticked in Settings, This app), so WSJT-X, JS8Call, fldigi and loggers use the radio through the app with Hamlib's NET rigctl model (2). It maps frequency, mode and passband, VFO read, PTT, split read and the TX frequency, RFPOWER (step 1 to 25), STRENGTH, SWR, power watts and the tuner function; turning split on or off, changing VFO and every other level or function answer "not available". Set-up notes: [docs/rigctld.md](../rigctld.md).
- The app and programs on that server share the radio: one has control at a time, and TX is released if the one that keyed goes away or stops answering for 1 s.
- The JS8 page shows the radio's real Auto replies state after a reconnect.
- A CAT key-up that came over USB ends when the PC program lets DTR fall after the bytes that asked for it, as a closed port does. A key-up asked for after the fall stays, and CW mode is left as it was. Hamlib on Linux leaves DTR high when it closes, so this doesn't end its key-ups; the TX timer stays the backstop. What Windows sends on close isn't known. Not tried on a radio.

Receive and CAT:

- A CAT program now reads back the reference level and spectrum speed it set, as with the stock firmware.
- Spectrum speed over CAT above 31 now sets 30, as the stock does; only 31 turns the spectrum off. Before, 32 and up turned it off.
- AF volume, RF gain and squelch in the app's Receive view: two settings rows (Volume, RF gain) and the existing FM squelch row. An open panel on the radio redraws them when they change from elsewhere.
- Three stock CAT and channel fields are now documented from a reading of the stock V3.7.6 image, not checked on a radio. No firmware change.

The app's dashboard (page tests on Linux; not known to have been used with a radio):

- Wider than 40rem, a bar runs across the top (Radio, FT8, JS8, Text, CW, Pictures, Menu, the link line, UTC, Hold to transmit); the page doesn't scroll; touch targets are 44 px or larger. The phone shell is unchanged.
- The status strip becomes the radio's screen with the scope: mode, VFO, filter and power open their sheets, the frequency tunes by digit, and the S-meter shows Forward and SWR while keyed.
- The front panel's keys are drawn around the screen from a table by model and board variant, with a knob turned by drag, wheel and keys. An unknown model shows no keys and says so. Brightness rows are typed and stepped as shown. The panel's press and hold logic follows the main button only and lets go when the page is hidden or control is lost.
- Menu (or F9 or Enter) opens 12 tiles; Power, Filter and Mode (F1, F3, F6) are popups; Esc goes back.
- The bar's transmit button is the one stop: while PTT, FT8 or FT4, JS8, CW, Olivia, RTTY or PSK, NBEMS or SSTV sends it fills red, names the source and stops it on a click or Esc. The tune and a radio keyed elsewhere show there too; the protocol has no stop for them, so it says so. Olivia and RTTY or PSK no longer show as off while the radio still sends their text; that fix was read from the code and not timed on a radio.
- Dashboard pages for FT8 and FT4 (after WSJT-X's main window), JS8, the text modes (RTTY, PSK, Olivia, Contestia, NBEMS, NavTex, DSC, Hell, APRS) and CW and pictures, each with a radio line and an audio waterfall from 0 to 3000 Hz. Macros and CW presets fill the send line and never send.
- The web app's Mode list says why it is shut (connect or try the demo, then ask for control), and a refused pick shows the radio's mode again.
- The app asks GitHub for our newest release at most once a day when it connects, and shows one line when it is newer than the radio's, with a link and a button that hides it for that release. A setting in Radio › Update turns it off (on by default).

Build, tools and project:

- Scripts for radio tests over the debug port and over USB and Hamlib, with the last key-up's record now showing the supply voltage.
- The app's Windows installers are built in the project's checks; nothing says the Windows app has run yet.
- IL2P packet framing and FX.25 receive are in the code, tested on a computer only. Nothing on the radio uses them yet.
- More room in the radio's program memory: screens and menus are built for size.
- The firmware source is now in this repository under `uhsdr/`, not only in picocryptfan/pmr171-uhsdr. Changes come in by pull request ([CONTRIBUTING.md](../../CONTRIBUTING.md)).

## Not merged yet: taken out if it doesn't make it

None of this is on `master` on 23 Dec 2026. Unless a line says otherwise it has been tested on a computer only.

Waiting on their checks:

- JS8 decodes every slot; before, every second slot could be lost. The PSK31 S-meter reads the filter passband, as in USB. (#302, #305)
- The settings autosave no longer stops working when the settings memory is nearly full, as long as what changed still fits. (#340)
- After a trip or a refused key-up, the Bluetooth mic has to be let go before it keys again. (#348) <!-- TX -->
- The SWR watchdog no longer counts the moment before VOX turns the transmitter on. (#102) <!-- TX -->

Next after those:

- The CW, RTTY, PSK, FT8, FT4, JS8 and FreeDV screens show the supply volts, the tuner sign T and a red TX while transmitting, and a note when a hot PA holds the lowest power step. (#211) <!-- TX -->
- The radio's About screen shows the model and board variant, so you can see whether yours goes to step 30. (#335)
- The Linux app's AppImage and .deb build script targets Ubuntu 22.04, so they start on older distributions. (#249)

In the combined test image. Transmit, tuner and keys:

- In CW, what you key while the radio goes to transmit goes out late instead of being lost, with your spacing. A single dit from a straight key now goes out. (#373) <!-- TX -->
- PTT stops whatever the radio is sending by itself (FT8, FT4, JS8, Olivia, APRS, SSTV, CW or keyed text, the beacon, A-CALL, a KEYER clip), and that press doesn't transmit: let go and press again. (#368) <!-- TX -->
- Fixes around stopping TUNE, a tune and the sweep, and in RTTY and PSK: TX ends as soon as nothing holds it. (#368) <!-- TX -->
- VOX works with the computer's audio; in earlier test builds it did not. It waits for 3 s of quiet first, and locks itself after a restart that cut a transmission short or a refused key-up. With VOX on, any computer sound over the level transmits, notification sounds too. Restoring a settings backup turns VOX on only if you tick "Set the TX settings too". (#353) <!-- TX -->
- The lowest power step becomes the lowest the radio's own tuner can work with (step 8 on 160 m, 9 on 80 m, 14 on 40 and 20 m, 13 on 17 m), measured on board variant A 2, range 0. Turn on the new Low power setting to go down to step 1. A tune that needs more than your watt limit doesn't start, and says so. (#364) <!-- TX -->
- A message that comes while a panel is open shows on the bottom line for 5 s. (#364)
- The APRS beacon and JS8's automatic replies turn themselves off after their own transmission trips or is refused, or when you stop a reply with PTT. (#349, #371) <!-- TX -->
- The front panel PTT key transmits while held, and a short press of the power key shows the next meter. Holding `.` no longer sends a carrier: use TUNE. A key held while the radio starts does nothing until you press it again. (#213, #306) <!-- TX -->
- A CAT key-up over USB ends 120 s after the program's last command, if the program sent anything 10 s or more into the key-up. (#328) <!-- TX -->

Settings, menus, channels and modes:

- A settings save that fails is tried again and says "Settings are not being saved". A radio always turned off by cutting its supply keeps its settings, and a cut in the middle of tidying the settings memory no longer resets them. (#362, #366)
- A program writing the radio's memory by FT-817 commands can change only settings that have a row on the radio, and not while transmitting. (#347) <!-- TX -->
- AM and FM are always on the MODE key, and AM and FM channels come back in AM and FM. The AM on Mode, FM on Mode and SAM on Mode switches are gone. Every channel comes back in its own saved mode. (#339)
- MENU opens the Apps grid with a press, and holding it on the main screen lists what every key does. In a panel the knob moves between rows and a press enters one. The Power panel also has SWR trip, TX timer, PA temp limit and the tuner's settings. (#359)
- Channel mode shows what its keys do, A/B goes back to the VFO, and clearing or overwriting a channel asks first. (#359)
- Picking a mode after FT8 moved the frequency keeps the frequency you're on, and the screen says so.
- JS8 Fast and Turbo no longer lose about 4 slots in 10, and a full band shows weak stations that strong ones hid. In a computer model, not on the radio.
- JS8 messages can be written and sent from the radio itself, with T9 on the number keys and ready answers on MENU. (#363) <!-- TX -->
- JS8 messages show fewer "?": the radio holds more of JS8Call's words and every grid square. Accented text goes out and comes back right, and a character JS8 can't send is refused at once. (#356) <!-- TX -->
- FreeDV 1600 receives properly: half of its carriers came out garbled before. (#385)

Computer and apps:

- If the firmware crashes three times in a row soon after starting, the radio opens its updater by itself with TX off, so you can write a working file over USB. Its first steps passed a receive-only check on a radio; the rest is untried. (#361)
- "Save a report for the developers" in the app writes a small text file about the radio's last restart, crash and transmission, with no calibration, callsign, position or keys. `pmr171 restart` restarts the radio over USB or Bluetooth. (#358)
- The app shows every JS8 word, including those the radio shows as "?". (#355)
- A frequency, band or mode set from the computer stops a running scan. (#374)
- Data sent quickly to the radio over USB is no longer dropped, so a command or a PTT off can't be lost that way. (#376) <!-- TX -->

Scripts, tests and documents for the project, with nothing you'd see on the radio, also wait with these.

## Tried on the radio

Since test.11, on earlier builds, FM only, into my antenna through the tuner:

- 16 Dec 2026: power at every step on 160, 80, 40, 20 and 17 m, with the outside meter's watts beside the radio's reading ([report](../reports/power-steps-16dec.md)). 10 m, 12 m, 60 m, 30 m and 15 m weren't measured: the antenna wouldn't tune or wasn't matched.
- 16 Dec 2026: two protection trips seen on the radio, a false "no SWR reading" 25 ms into a 17 m key-up (fixed here, not tried since) and the SWR trip stopping a 12 m tune.
- The web app's stock backup page ran against a second PMR-171 on its stock firmware from Windows, which showed the RTS line staying high; the fix is in this build.
- Receive only, on a radio, with the USB control runner: on 006756a2 the tuner bit rows R10 6/6, R11 4/4 (the bit follows each press and ends as found), R12 94/94 and R13 16/16. The same runner found the 0x23 and 0x24 read-back failures (R6) since fixed, and the lost first CAT command after a disconnect (rows R1, R2, R6), fixed too.
- 22 Dec 2026, receive only: a check of the channel recall fix passed ([known issues](../known-issues.md), 15).

Since test.11, on a second test radio (a board marked V4.2, installed over stock V3.7.2) that has run OpenPMR test.11 and master, into a dummy load or, from 19 Dec, through a 40 dB attenuator to a spectrum analyzer on a supply held at 12.0 V unless said. The runs on 20 Dec used master a972d84a or later; no run used the exact image of this build. Details: ([#15](https://github.com/picocryptfan/openpmr/issues/15), [#130](https://github.com/picocryptfan/openpmr/pull/130), [#199](https://github.com/picocryptfan/openpmr/pull/199)):

- Transmit on nine HF bands, 160 to 10 m, and power range 1: at step 25, 11.5 to 19.1 W with a USB tone and 14.4 to 16.2 W in FM on four bands; range 1 reaches full drive. Steps 1 to 5 gave under 0.4 W on every band, and step 20 to 25 added 4 to 22 %. Harmonics at step 25: the second at -45.0 to -50.6 dBc, the rest lower.
- The watt limit, at its 21 W of that build: it tripped on 40 m and 12 m at step 25 and 13.8 V after about 1.3 s, and not at 12.0 V. The limit's reading was between 2 % low and 12 % high of the outside meter from 10 to 21 W.
- 10 m FM at 28.500 MHz: 14.7 W at step 1, 14.5 W at step 5 and 16.9 W at step 25. This used master with #198 and #200.
- CW at step 25 gave 9.4 W on 80 m, 4.0 W on 40 m and 9.2 W on 20 m before #130; with #130 (merged) the same radio gave 16.7, 18.7 and 15.1 W at 12.0 V, 18.8 W on 40 m at 400, 750 and 1500 Hz. Not measured: step 5, Tune in CW, the offset modes and keyed CW with its clicks.
- With #198, 14.8 V, USB tone, step 25: 14.6 to 25.0 W on nine bands (20.5 to 25.0 W from 80 m to 10 m), with the second harmonic at -43.9 to -44.8 dBc on 30, 80 and 40 m.
- The supply was cut during a 13 W key-up on 17 m: the radio started again in receive with its frequency, mode, step and audio source unchanged.

## Not yet tried

Everything else under "What it brings in" and under "Not merged yet" is built and tested on a computer only, unless a line says otherwise. The exact image of this build hasn't run on a radio yet. <!-- to confirm at release: the must-pass rows' results go here --> Not tried at all, among others: the duty budget and derating, power steps 26 to 30, Power in watts, the stock firmware restore and put-back, the stall guard, the TX off channel setting, channel changes while transmitting, the weighted watt limit, the tuner relay retries and refusals, the app's Hamlib server, the dashboard with a radio, the tuner's relays, VHF and UHF TX, voice in SSB (a USB tone was measured on an analyzer, not heard on a receiver), any load but 50 ohm, and CW's step 5, Tune in CW and offset modes.

## Known issues

- The radio's own power meter reads far below the real output; this build shows watts from a curve measured on one PMR-171 (see "Why this build"), not yet checked on a second radio. The watt limit takes the larger of 14.12 times the radio's own watts and the watts shown. How near it acts to the limit you set on yours isn't known until you compare with an outside meter: key 3 s at steps 5, 10, 15 and 25 into an outside wattmeter, divide outside by radio at each step, and if the four agree within 10 % set Settings › Transmit › Power meter scale to their mean times 100, to the nearest 10. If they don't agree, leave it at 100 and send me the pairs. <!-- TX -->
- Steps 1 to 6 give no power on 40, 20 and 17 m, and power flattens above step 20. On a second test radio the same held on nine bands (step 5 gave under 0.4 W; step 20 to 25 added 4 to 22 %). On 10 m FM from 28 MHz one report had step 1 give 21 W, and on that radio step 1 gave 14.7 W, the same as step 5, so the new step cap doesn't lower it (see "Read this before you update"). <!-- TX -->
- The radio showed no SWR where the tuner's meter read 1.9. On test.11, CW gave about 10 W where FM gave 23 to 25 W at the same step on 40 m. #130 fixed the cause, an analog cut near DC: with it a second test radio gave 16.7, 18.7 and 15.1 W in CW at step 25 on 80, 40 and 20 m, where FM gave 16.1, 16.7 and 14.8 W on the same image. A USB tone at step 25 gave 11.5 to 19.1 W on nine bands; SSB with voice hasn't been checked on a receiver. <!-- TX -->
- At full drive on a 13.8 V or higher supply the 20 W watt limit can trip in normal use: on a second test radio 12 m gave 25.0 W at step 25 and 14.8 V. Lower the step or raise the limit. <!-- TX -->
- The SWR the radio shows reads high into a good load: 1.3 to 2.6 into a 50 ohm attenuator, on a second test radio ([#150](https://github.com/picocryptfan/openpmr/issues/150)). <!-- TX -->
- SSB is distorted at low power steps. With two tones on a second test radio the third-order products were 6 to 13 dB below each tone at step 10, and the strongest products 18 to 20 dB below at step 25. The stock firmware uses the same bias; its distortion wasn't measured. <!-- TX -->
- 17 m at step 21 read 33 W on the outside meter, falling to 20 W, a spike the radio's meter could not see. <!-- TX -->
- The radio's own tuner is off by default and no relay has moved on a radio. On HF, use an external tuner or a band your antenna already matches until it has. <!-- TX -->
- Whether test.10's PA9 change fixed the current with no power out on a tester's radio is not known yet. <!-- TX -->
- The first start after installing over the stock firmware can fail to set up OpenPMR's settings store: TX then says "TX off: no calibration loaded" and settings aren't kept. Turn the radio off and on again.
- A knob turn from the app failed in one case in radio-check-11, and control can end during a key press sent from the app.
- The S-meter isn't checked against a known signal. Noise reduction hasn't been listened to. JS8 decoded 7 messages on 40 m on 10 Dec 2026, receive only; sending JS8 on the radio hasn't been tried. Its word list on the radio holds 10,800 words. Some frequencies show birdies.
- The power, SWR and S-meter trims from your radio's calibration are shown read only. <!-- TX -->
- The stall guard's 1 s limit isn't measured against the radio's longest busy stretch while transmitting yet (#151).
- The one stop's hold for Olivia and RTTY or PSK was read from the code and not timed on a radio.
- Short TUNE presses repeated into an SWR between 3 and 10 don't add up to an SWR trip: each press gets its own 2 s. Don't repeat TUNE into a bad load. <!-- TX -->
- The derating and duty budget figures are placeholders until the PA heat run: they may cut power or refuse a key-up sooner than needed.
- Switching to CW can move the dial to 7.030 MHz: closing the FT8 tile puts the dial back where it was before.
- "Go back to the stock firmware" in the app refuses every file for now, because the list of the maker's releases is empty.
- The app and the web app are Linux-first. [docs/manual/10-what-it-doesnt-do-yet.md](../manual/10-what-it-doesnt-do-yet.md) lists what the firmware and the apps don't do yet.

## What to test

You need an outside wattmeter into your antenna, and a supply current meter if you have one. Keep each key-up to 3 seconds, and don't go above what your antenna and your meter are rated for.

1. Install this build, turn TX Lock off (hold PA, or Settings › Transmit › TX lock), and pick a band your antenna is matched on.
2. At power steps 5, 10, 15, 20 and 25 in FM, note the outside watts and the radio's own reading, and send me the pairs with the band.
3. If a protection trips or a key-up is refused, send the text the radio showed and the band, step and mode.
4. In CW at step 25, key for 3 s and note the outside watts.
5. Receive only: RTTY and PSK on LSB and USB, FT8 on LSB, A/B hold, the Settings › Transmit rows, and the web app's SWR sweep and stock backup pages, and recalling your channels.
6. Receive only, over USB: with Hamlib (`rigctl -m 40001`) or the app, read the mode after setting each one, set the reference level (0x23) and spectrum speed (0x24) and read them back (32 should read 30), and read the status before pressing TUNE (the tuner bit follows the key).
7. A stock CAT or FT-817 frame sent right after the app or the `pmr171` tool says BYE should be answered, not lost.
8. Channels: set a channel's TX row to off and key up on it (PTT, CAT, TUNE): each should be refused with "TX off: set off for channel", and keying should work again on any other channel or the VFO. While keyed, channel keys and the knob should change nothing.
9. If you use WSJT-X, JS8Call or fldigi, tick the rigctld server in the app's Settings and use Hamlib's NET rigctl model (2) on port 4532: frequency, mode and the PTT should follow.
10. The app's dashboard, at a window wider than 40rem: the bar, the menu (F9), the front panel's keys, the FT8, JS8, text, CW and pictures pages, and the one stop. Tell me what doesn't fit or doesn't respond.
11. Receive only, if your build has them: JS8 on a real signal over several slots and the PSK31 S-meter.
12. Keys, receive only, if your build has the key fixes: a digit key held while you switch the radio on should do nothing, and a short Power press should step the meter. Press and hold the front panel PTT only with TX lock off, on a ham band, into your antenna: it should key while held and unkey on release.
13. Over USB with a program that lets DTR fall when it closes (not Hamlib on Linux): a CAT key-up should end when it does. Keep it to 3 s on a ham band.
14. Repeated key-ups of 3 s at a high step until the PA is warm: the step should be capped, and a key-up refused after the duty budget with its own text. Send me the band, step and the text.
15. The app: the "Go back to the stock firmware" and "Put a backup back" pages need a stock radio and a stock backup of your own; the first should refuse every file for now. Don't try them on your only radio.
16. Report the band, frequency, mode, step, watts and SWR on both meters, the supply current, and the firmware name from the radio's About page.

## Install

Before you start, keep a copy of the stock `FW-NEW.bin` for the version your radio runs now: that file is your way back. It belongs to Guohetec and isn't in these repositories. Read [docs/tester-guide.md](../tester-guide.md) first. Install over stock V3.6.0 or later, with the radio on its battery or a 12 V supply (an update needs 11.0 V or more).

Check the files first, in the folder you downloaded them to: `sha256sum -c SHA256SUMS`. <!-- to confirm at release: the SHA256SUMS lines go here, from the candidate's out/ folder -->

1. By USB stick, through the stock bootloader: the first install. [docs/install.md](../install.md) has the steps.
2. From the app, over the USB-C cable, once the radio runs OpenPMR (Linux for now): "Update the radio" backs up, writes, checks and restarts.
3. From the command line: `pmr171 fw update FW-NEW.bin`.

After the first install over the stock firmware, turn the radio off and on once before you use it.

## Going back to stock

OpenPMR never writes the part of the radio's memory where the stock firmware keeps your channels and settings, or the chip that holds your calibration, and never touches the bootloader. To go back, put your stock `FW-NEW.bin` on the stick and install it the same way ([docs/install.md](../install.md)). I did this on my own radio on 7 Dec 2026, checked byte for byte against the radio's original backup; it hasn't been repeated on this build. If the radio won't start at all, the debug port route is in the [README](../../README.md#recovery-and-development-swd).

## Report a problem

Send a photo of the screen, what you did and what happened, the firmware name from the radio's About page, and the radio model and hardware version. Use a GitHub issue, the Facebook group, or the SimpleX group.

- GitHub: https://github.com/picocryptfan/openpmr
- SimpleX: https://smp9.simplex.im/c#Ixki4hzee9br677QHpBZWGd1RBneFeV3H1YMBsyfN50
- Facebook group: https://www.facebook.com/share/g/1AQC6XLp1Q/

## Thanks

Thank you to Aram (aramder) for the public [PMR-171 teardown](https://aramd.net/PMR-171-Teardown/), for the bench findings and the pull request reviews, and for finding the RTS fault on Windows.

GPLv3 or later ([LICENSE](../../LICENSE)). The firmware code is in this repository under `uhsdr/`.
