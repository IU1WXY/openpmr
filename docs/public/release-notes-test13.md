# OpenPMR 1.0-beta1-test.13 (draft)

> Draft for the next firmware build, test.13. test.12 (21 Dec 2026) was the Linux app only build and has no firmware, so the last firmware is test.11. A line marked (pending) is in a pull request that isn't merged yet: at release, a pending line stays only if its pull request merged before the build, and the mark comes off. Nothing in the draft has been checked against the build's own image. On 22 Dec 2026 none of the pull requests named here had merged (#222, #115 and #160 had): the plan is three batches (#287, then two more) and then single pull requests, listed under "Coming".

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
- The watt limit is always on, one limit for every band (Settings › Transmit, 1 to 50 W; default 25 W on HF, with VHF and UHF capped at 6 W). There is no off: if you had it off, it is on now. It takes the larger of 14.12 times the radio's own watts and the watts shown, so the Power meter scale can make it act sooner, never later. <!-- TX -->
- Going back to test.11 after this build loses your settings: this build's settings record holds more entries (995) than test.11's (877), so test.11 loads every default. Write your settings down before you update.
- CAT channel read and write (0x40 and 0x41) now put the TX tone before the RX tone, as the stock firmware does. A program written for the stock, and the `pmr171` tool, had them swapped. A channel written with different tones by an older build is stored swapped: write it again. Update the firmware and the `pmr171` tool together.
- (pending, #255) While a tuner relay's position isn't known, every key-up is refused with "TX off: tuner relays unknown" (wire code 63; it retries the bypass at most once a second and lifts by itself once every relay is known). <!-- TX; the wire code may become 64 if #251 merges first -->
- (pending, #238) While keyed, a main loop that stalls for 1 s turns TX off and resets the radio (before, a stalled keyed loop stayed on air for about 32 s). The 1 s threshold waits on a measurement of the longest keyed pass (#151). <!-- TX -->
- (pending, #299) A key-up can be refused for the duty budget: keyed time over a 300 s sliding window first caps the power step, then refuses the next key-up, with its own text (wire code 64). The PA temperature also lowers the highest step allowed as it nears the PA temp limit. The figures are conservative until a heat run sets them. Nothing here unkeys a key-up that is running. <!-- TX; wire code 64: check against #251's and #255's codes at release -->
- (pending, #213 and #306) The front panel PTT key keys while held and unkeys on release, through the same checks as the hand mic's PTT (TX lock, TX range, protections). A key held or stuck at power-on does nothing until it is let go and pressed again, so a digit key held at start-up no longer starts a send. A held `.` no longer sends a carrier; TUNE gives one. <!-- TX -->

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
- (pending, #232) The watt limit and the SWR trip both count the results over since the time was last 0, not in a row, so readings that come and go over the limit, and key-ups too short for 2 results, still trip. The watt limit's keyed time over it is weighted by forward watts over the limit (1 to 8) and fades at half the time passed while under it or unkeyed, instead of clearing at each key-up. The stock's 25 results in a row stays, so a trip never comes later than before. Fixes #103.
- (pending, #238) A stall guard: while the TX switch is keyed, a main loop that has not passed for 1 s turns TX off, writes the fault record and resets the radio. `run.py heartbeat` names the stall.
- (pending, #281) Keyed, a band redraw or any other power-level call that keeps or lowers the level never raises the drive; a raise of one step or more gets the fresh drive for the new level and band. A hot PA holds step 1 from the key-up, in the key-up's own call.
- (pending, #163) The forward and reflected power average restarts at key-up and at unkey, so the first TX result holds TX reads only. A failed ADC read is dropped, not averaged in as 0; a sensor that mostly fails gives no result and trips, in a sweep or a tune too. A battery or temperature sensor with half or more of its last 8 reads failed goes unknown.
- (pending, #166, on #163) The SWR sweep reads each point only once the radio is on that point's frequency ("Retune failed" ends it if that takes over 32 ticks), and waits for a count of fresh meter results, not a time ("No meter reading" after 40 dwell ticks).
- (pending, #251) Channels get a TX off setting, off by default for every channel. On a channel set to TX off, every key-up (PTT, CAT, the link's PTT, TUNE) is refused with "TX off: set off for channel"; leaving the channel lifts it at once. TX lock, the TX range and every protection are unchanged. The channel programmer has a "TX" row; the app's channel table has a "TX off" column. An older image keeps the bit and transmits as before.
- (pending, #260) Channel mode applies no channel's settings while keyed or while a key-up is asked: channel keys and knob steps are dropped ("Channel keys do nothing in TX" shows at RX), and CAT 0x42 and the list close wait for RX. Before, a channel step in TX changed the mode, filter, tones, TX VFO and power step mid-transmission.
- (pending, #277, on #260) Power-off while keyed applies nothing (the saves still store the VFO's own settings). A keyed move off an applied channel sets the VFO's own tones at once, and its power at once only if that is no higher than the power in effect; a raise and the split wait for RX.
- (pending, #299) Temperature derating and a duty budget (see "Read this before you update"). Every figure sits in a table keyed by model and board variant. Not tried on a radio.
- (pending, #169, on #163) A start-up battery or temperature read that fails is read again, up to 7 times, before the row says "not read" and starts the fan. A sensor that keeps failing still ends failed, with TX refused and the fan on.
- (#222) The steady power figure in a CW key-up's record no longer counts the break-in time after the last element, when the carrier is off: it read a quarter to a third of the real watts. The watt limit, the SWR trip, the tune floor and the watts shown read each result and are unchanged.

Tuner:

- The stock firmware's short tuner search is the default (each inductor alone, then capacitors from the largest down, stopping within the VSWR-TUNER setting plus the stock's 5 % margin). A Tuner search setting keeps the longer search as a choice. A tune never keeps or recalls a match worse than 95 % of the SWR trip, waits for a fresh reading after each relay move, and keys only after the relays have moved. A tune that runs out of time ends at its own time limit and keeps its best set (or bypasses); the time the relays take to move now counts in that time and in the keyed time, so a tune can only end sooner.
- The tuner's bypass and sides now use the stock's wanted relay positions. Before, the first tick after start-up would have moved all 20 relays the wrong way.
- The firmware image now drives the tuner's relays, which test.11 held off. Holding TUNE starts a tune at a power step measured for each band (step 8 on 160 m, 9 on 80 m, 14 on 40 and 20 m, 13 on 17 m; the lowest step where the band has no row), and the relays move only while the radio is unkeyed. The radio's own tuner is off by default. No relay has moved on a radio yet.
- The tuner refuses a tune in FM at 2.5 kHz deviation from 28 MHz at once, before any relay moves. A tune that ends with the tuner bypassed says "Bypassed" and why, on screen and in the tuner's status.
- (pending, #255) A NACKed last write of a tuner relay sequence could leave a relay coil driven until reboot while the shadow said rest. The expander now retries that write 3 times, and writes rest again from the tuner tick and the key-up check until it takes. No other pulse goes out while a row is marked. While a relay's position isn't known every key-up is refused (see "Read this before you update").
- (pending, #135) Auto tune at SWR (setting 567) stays off by default and starts only from a reading with at least 0.25 W forward, so an SSB pause read as infinite SWR can't start a tune. The range is unchanged (1.5 to 8.0 or off), and tunes must be allowed first.
- (pending, #175, on #104) A tune stops when a split change, a VFO swap or a dial move puts the TX frequency on another band before or during the key-up, so a match is never saved to the band the tune started on.
- (pending, #168, on #135) Auto tune at SWR starts only after 4 results in a row (200 ms), each with at least 0.25 W forward and an SWR over the setting. A low or failed result, a band change or a new key-up starts the count again. The SWR trip and the other protections are unchanged.

Modes and keys:

- The sideband is your choice in every mode, USB by default <!-- #239 pending: changes this default -->. RTTY and PSK keep their mode on either sideband. FT8, FT4, JS8, WSPR, Olivia, NAVTEX, DSC on HF, Hellschreiber and WeFax decode on LSB too. SSTV isn't mirrored; it starts on LSB at 3845, 3735 and 7171 kHz and on USB elsewhere, and your pick is kept. CW is its own mode with no sideband choice.
- (pending, #239) Each mode starts on the recommended sideband for its band, from one table: SSB voice and SSTV on LSB below 10 MHz and USB from 10 MHz up, USB on 60 m, and USB on every band for FT8, FT4, JS8, WSPR, Olivia, PSK, FreeDV and the other data modes. RTTY stays on USB. Your own pick still wins on every band; a start on the table's side isn't saved as a pick, and a band change in FT8, SSTV and the like keeps the mode's side. Not tried on a radio.
- The sideband you pick for a digital mode is kept over a power-off. Plain DIGI and FreeDV keep a side of their own, apart from RTTY's and PSK's: LSB or USB from the MODE key's list moves it to that side and stays in the mode. DIGI set by CAT with no side named starts on its own side. FT8, FT4 and JS8 receive keeps decoding after UTC midnight when a transmission came before it.
- The KEYER app is in the launcher: four clip slots, received audio recorded as listen-only clips, a clip played to the speaker, and a send or a loop with a 5 s minimum gap. SEND and LOOP refuse for now: every clip is received audio, and mic recording and uploads don't exist yet.
- The spectrum/waterfall Reference level (CAT 0x23) now moves the scope's AGC floor, so the picture can be raised or lowered.
- Holding A/B no longer stops the main loop for 3 s, and refuses the copy while keyed or tuning. The PA error text at the TX switch no longer holds the main loop for 3 s.
- The first AFSK receive groundwork (tone detectors and a sensitivity benchmark) is in, with no decoder using it yet.

The apps:

- The web app can back up a radio on the stock firmware before the first install: over USB-C it reads the model, region, settings and all 1000 channels into a checked file, and opens a saved file to show what it holds. It sends reads only.
- Radio › SWR sweep: the curve of SWR or return loss, the lowest point, the 2:1 and 1.5:1 bandwidths, saved sweeps to compare antennas, and CSV in and out. It shows stand-in data until the radio's sweep message is built.
- The app's serial link and the `pmr171` tool now hold RTS low and never raise it. A radio on the stock firmware with PTT by RTS on would have keyed for as long as the tool ran.
- (#115) Tuner memory over the link: the web app lists the tuner's saved matches in the radio's settings and clears one or all, each with a confirm. Refused while keyed or tuning, with the reason. Uses CAT 0xA7 and 0xAF.
- (pending, #290) Update panel: "Go back to the stock firmware". You pick the maker's update file, a copy of sectors 1 to 9 or a whole flash read; the page checks it against a list of the maker's releases by size and SHA-256, and the radio's own writer puts it into sectors 1 to 9. The list of releases ships empty, so today every file is refused. Not tried on a radio.
- (pending, #291, on #290) Stock backup page: "Put a backup back" writes a stock backup's channels and region back onto a radio on the stock firmware of the same model, over the stock CAT, only where the radio differs, reading every write back and stopping at the first difference. It saves the radio's state as a "before" file first. Not tried on a radio.

USB and app control (all pending):

- (#261) The 0x0B status reply carries the tuner setting in d21 bit 6 (1 on; 0 off or no tuner in the image), so a CAT client such as the Hamlib driver can read the state before pressing TUNE. The stock sets only bits 0 to 5 and its app reads only those.
- (#219) The CAT parser drops a partial frame idle 500 ms and a header with a LEN above 0x69 at once, so a bad header can't hold a link until its LEN of bytes arrives. Bluetooth had no idle drop before.
- (#264) The first stock CAT or FT-817 frame sent right after a link session's BYE is no longer lost: the packets queued behind the BYE go to the CAT in order.
- (#220) The desktop app can serve Hamlib's rigctld protocol on 127.0.0.1 (port 4532, off until ticked in Settings, This app), so WSJT-X, JS8Call, fldigi and loggers use the radio through the app with Hamlib's NET rigctl model (2). It maps frequency, mode and passband, VFO read, PTT, split read and the TX frequency, RFPOWER (step 1 to 25), STRENGTH, SWR, power watts and the tuner function; turning split on or off, changing VFO and every other level or function answer "not available". Set-up notes: [docs/rigctld.md](../rigctld.md).
- (#250, on #220) The app's Rust side owns the radio's link in a hub; the page and the rigctld server are its clients. One holder has control at a time; PTT is sent off when the keyed client goes or its repeats stop for 1 s. It adds no TX path.
- (#284) The JS8 page shows the radio's real Auto replies state after a reconnect: the radio reports the automatic reply bits and pushes them when they change.
- (#215 and #288) `tools/usbctl/usbctl.py` runs the USB and Hamlib test plan (`docs/test-plan-usb.md`) one row per call over Hamlib and the stock CAT frames, with a CSV per row. A reply with no value now fails the protection check before any key-up or press.
- (#216) A CAT key-up that came over USB ends when the PC program lets DTR fall after the bytes that asked for it, as a closed port does. A key-up asked for after the fall stays, and CW mode is left as it was. Hamlib on Linux leaves DTR high when it closes, so this doesn't end its key-ups; the TX timer stays the backstop. What Windows sends on close isn't known. Not tried on a radio.

Receive and CAT (all pending):

- (#254) CAT 0x2E reads back the reference level 0x23 and the spectrum speed 0x24 as the stock does (it stores 21 minus and 31 minus the byte). 0x24 value 31 stays our "off".
- (#266) CAT 0x24 above 31 takes the stock's clamp to 1 to 30 (32 and up read back 30); only 31 turns the spectrum off. Before, 32 and up turned it off.
- (#78) AF volume, RF gain and squelch in the app's Receive view: two settings rows (Volume, RF gain) and the existing FM squelch row. An open panel on the radio redraws them when they change from elsewhere.
- (#126, #127, #128) Notes only, no firmware change: the stock analog channel record's RX and TX frequency and tone fields, CAT 0x45 as an inferred RX-LO band selector, and CAT 0x66 as word 0 of the chip's unique ID, read from the stock V3.7.6 image and not checked on a radio. Our 0x66 keeps its tick.
- (#302) JS8 decodes every slot: a slot that starts while the last one is still decoding is filled aside and decoded, where before every second slot could be lost on the air. The PSK31 S-meter reads the filter passband as in USB; SNAP keeps its 400 to 600 Hz window. Not tried on a radio.

The app's dashboard (all pending; page tests on Linux; not known to have been used with a radio):

- (#273) Wider than 40rem, a bar runs across the top (Radio, FT8, JS8, Text, CW, Pictures, Menu, the link line, UTC, Hold to transmit); the page doesn't scroll; touch targets are 44 px or larger. The phone shell is unchanged.
- (#274) The status strip becomes the radio's screen with the scope: mode, VFO, filter and power open their sheets, the frequency tunes by digit, and the S-meter shows Forward and SWR while keyed.
- (#285, with #81 and #99) The front panel's keys are drawn around the screen from a table by model and board variant, with a knob turned by drag, wheel and keys. An unknown model shows no keys and says so. Brightness rows are typed and stepped as shown. The panel's press and hold logic follows the main button only and lets go when the page is hidden or control is lost.
- (#275) Menu (or F9 or Enter) opens 12 tiles; Power, Filter and Mode (F1, F3, F6) are popups; Esc goes back.
- (#276 and #292) The bar's transmit button is the one stop: while PTT, FT8 or FT4, JS8, CW, Olivia, RTTY or PSK, NBEMS or SSTV sends it fills red, names the source and stops it on a click or Esc. The tune and a radio keyed elsewhere show there too; the protocol has no stop for them, so it says so. #292 fixes Olivia and RTTY or PSK showing as off while the radio still sends their text; that was read from the code and not timed on a radio.
- (#278, #279, #280, #282) Dashboard pages for FT8 and FT4 (after WSJT-X's main window), JS8, the text modes (RTTY, PSK, Olivia, Contestia, NBEMS, NavTex, DSC, Hell, APRS) and CW and pictures, each with a radio line and an audio waterfall from 0 to 3000 Hz. Macros and CW presets fill the send line and never send.
- (#272) The web app's Mode list says why it is shut (connect or try the demo, then ask for control), and a refused pick shows the radio's mode again.
- (#286) The app asks GitHub for our newest release at most once a day when it connects, and shows one line when it is newer than the radio's, with a link and a button that hides it for that release. A setting in Radio › Update turns it off (on by default).
- (#297, in batch 3) Fixes for the dashboard's checks: a digit typed on a phone goes into the screen's dial, and the screen's frequency field stays hidden until you type. Web app and tools only.

Build, tools and project:

- `tools/swd/run.py tx-row N ELF` runs one TX test row per call with guards and writes each row's reads to a file; `run.py` takes `--probe-type jlink`, which ran on a radio on 15 Dec 2026 ([docs/device-runs.md](../device-runs.md)); `run.py diag` shows the detectors' counts in the last key-up's record. Only the J-Link path has been on a radio.
- (pending, #94) `tools/swd/link.py` prints every PTT reply with its time and reason, and a PTT off ends the hold at once; `steptable.py` keeps one record per key-up.
- (pending, #196 and #197) `tx-row hf`: test rows on every HF ham band with CW and FM ladders, `--hz` inside the band's edges.
- (pending, #129) The firmware's test binaries rebuild when a header they include changes.
- (pending, #194) `tools/pr-merge.sh` says what to do when GitHub leaves a test merge stale.
- (pending, #82) A GitHub Actions job builds the desktop app's Windows installers (NSIS and MSI) as workflow artifacts. No release comes from it; nothing says the Windows app has run yet.
- (pending, #117) The tuner plan gets radio row 9: SWD reads for the band change, a match's trim and the trim gate.
- (pending, #116) `run.py tune-compare`: for the stock's tuner search and then ours, on one band and load, it waits for a long TUNE press (it never keys) and records readings, time, end SWR and the match's relay bits. It needs an image with the relays on.
- (pending, #73, draft) A receive-only test image that shows each forced TX refusal in turn (PA 71 degC, PA at its limit, 5.50 V, 18.01 V, model unset). It can't key.
- (pending, #304, draft) Host tests that pin each region's ham band edges under the three TX range choices, and show every other protection still refusing in all three. No firmware change. They found that the hardware bound isn't yet keyed by model and variant.
- (pending, #112) The web demo's KEY_LIST test waits for the answer instead of a fixed 20 ms.
- (pending, #298, draft) `release-version.sh` lists only the pull requests merged and folds "Not released yet" into the new entry; `daily-release.sh` reads the merge record as `merge-check.sh` writes it now.
- (pending, #296, draft, not to merge as is) 13 more cold files (screens, satellite tracking, channel store, T9, main view, mode key) build at -Os, giving 11,252 B back in flash bank 1. It changed the machine code of one TX-path function (`txc_refused`); the PR's report lists the next step.
- (pending, #6, draft) The channel store's run script and checks, and the HELLO_ACK store bit, carried into this repository from two older branches. What a user sees isn't stated in the PR.
- (pending, #300, draft, on #6) The firmware image may use flash sectors 1 to 11 (256 KB more in bank 2), with the update writer, protocol window and stick tool following. It merges only after the release that carries #6's store move, so it isn't expected in this build.
- (pending, #301) The manual's chapter 8 is rewritten for the dashboard, the hub and the rigctld server, with the new-firmware notice and going back to stock. It says plainly where a section describes a pull request not yet merged.
- The PMR-171's screens, menus and link code build at -Os, which gives about 46 KB more room in flash bank 1.
- The firmware source is now in this repository under `uhsdr/`, not only in picocryptfan/pmr171-uhsdr. Changes come in by pull request ([CONTRIBUTING.md](../../CONTRIBUTING.md)).

## Coming <!-- to confirm at release: each pending line stays only if merged before the release is built -->

The merges go in batches. Batch 1 is #287: #255, #238, #281, #135, #175, #261, #219, #254, #294, #295. Batch 2: #163, #166, #169, #168, #117, #215, #288, #232, #266, #94, #129, #194, #82, #126, #127, #128, #112, #264, #251, #73, #116. Batch 3, the app dashboard and its neighbours: #273, #274, #275, #276, #278, #279, #280, #282, #285, #292, #272, #286, #250, #284, #290, #291, #78, with #81, #99, #297 and #220 inside. Then single pull requests: #302, #299, #213, #306, #216, #239, #304, #296, #298, #300, #6 and #301. test.13 is built from master once these merge; every line above marked (pending) belongs to one of them, and a line stays only if its pull request merged before the build. #260 and #277 are in the draft but in none of these lists: their state at release isn't known. #196 and #197 (`tx-row hf`) likewise. Delete this section when the build is made.

## Tried on the radio

Since test.11, on earlier builds, FM only, into my antenna through the tuner:

- 16 Dec 2026: power at every step on 160, 80, 40, 20 and 17 m, with the outside meter's watts beside the radio's reading ([report](../reports/power-steps-16dec.md)). 10 m, 12 m, 60 m, 30 m and 15 m weren't measured: the antenna wouldn't tune or wasn't matched.
- 16 Dec 2026: two protection trips seen on the radio, a false "no SWR reading" 25 ms into a 17 m key-up (fixed here, not tried since) and the SWR trip stopping a 12 m tune.
- The web app's stock backup page ran against a second PMR-171 on its stock firmware from Windows, which showed the RTS line staying high; the fix is in this build.
- Receive only, on a radio, with the USB control runner: on 006756a2 (#261, pending) the tuner bit rows R10 6/6, R11 4/4 (the bit follows each press and ends as found), R12 94/94 and R13 16/16. The same runner found the 0x23 and 0x24 read-back failures (R6) fixed by #254 and #266, and the lost first CAT frame after a BYE (rows R1, R2, R6) fixed by #264, all pending.

Since test.11, on a second test radio (a board marked V4.2, installed over stock V3.7.2) that has run OpenPMR test.11 and master, into a dummy load or, from 19 Dec, through a 40 dB attenuator to a spectrum analyzer on a supply held at 12.0 V unless said. The runs on 20 Dec used master a972d84a or later; no run used the exact image of this build. Where a run used a pull request that isn't merged, the line says so ([#15](https://github.com/picocryptfan/openpmr/issues/15), [#130](https://github.com/picocryptfan/openpmr/pull/130), [#199](https://github.com/picocryptfan/openpmr/pull/199)):

- Transmit on nine HF bands, 160 to 10 m, and power range 1: at step 25, 11.5 to 19.1 W with a USB tone and 14.4 to 16.2 W in FM on four bands; range 1 reaches full drive. Steps 1 to 5 gave under 0.4 W on every band, and step 20 to 25 added 4 to 22 %. Harmonics at step 25: the second at -45.0 to -50.6 dBc, the rest lower.
- The watt limit, at its 21 W of that build: it tripped on 40 m and 12 m at step 25 and 13.8 V after about 1.3 s, and not at 12.0 V. The limit's reading was between 2 % low and 12 % high of the outside meter from 10 to 21 W.
- 10 m FM at 28.500 MHz: 14.7 W at step 1, 14.5 W at step 5 and 16.9 W at step 25. This used master with #198 and #200.
- CW at step 25 gave 9.4 W on 80 m, 4.0 W on 40 m and 9.2 W on 20 m before #130; with #130 (merged) the same radio gave 16.7, 18.7 and 15.1 W at 12.0 V, 18.8 W on 40 m at 400, 750 and 1500 Hz. Not measured: step 5, Tune in CW, the offset modes and keyed CW with its clicks.
- With #198, 14.8 V, USB tone, step 25: 14.6 to 25.0 W on nine bands (20.5 to 25.0 W from 80 m to 10 m), with the second harmonic at -43.9 to -44.8 dBc on 30, 80 and 40 m.
- The supply was cut during a 13 W key-up on 17 m: the radio started again in receive with its frequency, mode, step and audio source unchanged.

## Not yet tried

Everything else under "What it brings in" is built and tested on a computer only. The exact image of this build hasn't run on a radio yet. <!-- to confirm at release: the must-pass rows' results go here --> Not tried at all: the duty budget and derating (#299), the front panel PTT key and the keys held at power-on (#213, #306), the USB DTR unkey (#216), the recommended sidebands (#239), the stock firmware restore and put-back (#290, #291), the stall guard (#238), the TX off channel setting (#251), keyed channel moves (#260, #277), the weighted watt limit (#232), the tuner's relay retries and refusals (#255), the rigctld server and hub (#220, #250), the dashboard with a radio, the tuner's relays, VHF and UHF TX, voice in SSB (a USB tone was measured on an analyzer, not heard on a receiver), any load but 50 ohm, and CW's step 5, Tune in CW and offset modes.

## Known issues

- The radio's own power meter reads far below the real output; this build shows watts from a curve measured on one PMR-171 (see "Why this build"), not yet checked on a second radio. The watt limit takes the larger of 14.12 times the radio's own watts and the watts shown. How near it acts to the limit you set on yours isn't known until you compare with an outside meter: key 3 s at steps 5, 10, 15 and 25 into an outside wattmeter, divide outside by radio at each step, and if the four agree within 10 % set Settings › Transmit › Power meter scale to their mean times 100, to the nearest 10. If they don't agree, leave it at 100 and send me the pairs. <!-- TX -->
- Steps 1 to 6 give no power on 40, 20 and 17 m, and power flattens above step 20. On a second test radio the same held on nine bands (step 5 gave under 0.4 W; step 20 to 25 added 4 to 22 %). On 10 m FM from 28 MHz one report had step 1 give 21 W, and on that radio step 1 gave 14.7 W, the same as step 5, so the new step cap doesn't lower it (see "Read this before you update"). <!-- TX -->
- The radio showed no SWR where the tuner's meter read 1.9. On test.11, CW gave about 10 W where FM gave 23 to 25 W at the same step on 40 m. #130 fixed the cause, an analog cut near DC: with it a second test radio gave 16.7, 18.7 and 15.1 W in CW at step 25 on 80, 40 and 20 m, where FM gave 16.1, 16.7 and 14.8 W on the same image. A USB tone at step 25 gave 11.5 to 19.1 W on nine bands; SSB with voice hasn't been checked on a receiver. <!-- TX -->
- At full drive on a battery or a 13.8 V supply the 25 W watt limit may trip in normal use: on a second test radio 12 m gave 25.0 W at step 25 and 14.8 V, and the limit's own reading there was about 25.3 W (with #198). <!-- TX -->
- The SWR the radio shows reads high into a good load: 1.3 to 2.6 into a 50 ohm attenuator, on a second test radio ([#150](https://github.com/picocryptfan/openpmr/issues/150)). <!-- TX -->
- SSB is distorted at low power steps. With two tones on a second test radio the third-order products were 6 to 13 dB below each tone at step 10, and the strongest products 18 to 20 dB below at step 25. The stock firmware uses the same bias; its distortion wasn't measured. <!-- TX -->
- 17 m at step 21 read 33 W on the outside meter, falling to 20 W, a spike the radio's meter could not see. <!-- TX -->
- The radio's own tuner is off by default and no relay has moved on a radio. On HF, use an external tuner or a band your antenna already matches until it has. <!-- TX -->
- Whether test.10's PA9 change fixed the current with no power out on a tester's radio is not known yet. <!-- TX -->
- The first start after installing over the stock firmware can fail to set up OpenPMR's settings store: TX then says "TX off: no calibration loaded" and settings aren't kept. Turn the radio off and on again.
- A knob turn from the app failed in one case in radio-check-11, and control can end during a key press sent from the app.
- The S-meter isn't checked against a known signal. Noise reduction hasn't been listened to. JS8 has never decoded a real signal on the radio, and its word list is capped at 10,800 words. Some frequencies show birdies.
- The power, SWR and S-meter trims from your radio's calibration are shown read only. <!-- TX -->
- (pending, #238) The stall guard's 1 s threshold isn't measured against the longest keyed main-loop pass yet (#151).
- (pending, #215) In the USB runner's catsim rows, R2 fails: the case expects the radio's mode map and catsim keeps the mode as sent. It fails the same on master.
- (pending, #292) The one stop's hold for Olivia and RTTY or PSK was read from the code and not timed on a radio.
- (pending, #299) The derating and duty budget figures are conservative placeholders until the PA heat run sets them: they may cut power or refuse a key-up sooner than needed.
- (pending, #213) Switching to CW still moves the dial to 7.030 MHz: the FT8 tile puts the dial from before it back on a mode change. Not changed in this pull request.
- (pending, #290) "Go back to the stock firmware" refuses every file for now, because the list of the maker's releases is empty.
- (pending, #302) The JS8 slot fix was tested on a computer: 8 of 48 runs failed back to back before it, none after. It hasn't decoded a real signal on the radio.
- The app and the web app are Linux-first. [docs/manual/10-what-it-doesnt-do-yet.md](../manual/10-what-it-doesnt-do-yet.md) lists what the firmware and the apps don't do yet.

## What to test

You need an outside wattmeter into your antenna, and a supply current meter if you have one. Keep each key-up to 3 seconds, and don't go above what your antenna and your meter are rated for.

1. Install this build, turn TX Lock off (hold PA, or Settings › Transmit › TX lock), and pick a band your antenna is matched on.
2. At power steps 5, 10, 15, 20 and 25 in FM, note the outside watts and the radio's own reading, and send me the pairs with the band.
3. If a protection trips or a key-up is refused, send the text the radio showed and the band, step and mode.
4. In CW at step 25, key for 3 s and note the outside watts.
5. Receive only: RTTY and PSK on LSB and USB, FT8 on LSB, A/B hold, the Settings › Transmit rows, and the web app's SWR sweep and stock backup pages.
6. Receive only, over USB: with Hamlib (`rigctl -m 40001`) or the app, read the mode after setting each one, set the reference level (0x23) and spectrum speed (0x24) and read them back (32 should read 30), and read the status before pressing TUNE (the tuner bit follows the key).
7. A stock CAT or FT-817 frame sent right after the app or the `pmr171` tool says BYE should be answered, not lost.
8. Channels: set a channel's TX row to off and key up on it (PTT, CAT, TUNE): each should be refused with "TX off: set off for channel", and keying should work again on any other channel or the VFO. While keyed, channel keys and the knob should change nothing.
9. If you use WSJT-X, JS8Call or fldigi, tick the rigctld server in the app's Settings and use Hamlib's NET rigctl model (2) on port 4532: frequency, mode and the PTT should follow.
10. The app's dashboard, at a window wider than 40rem: the bar, the menu (F9), the front panel's keys, the FT8, JS8, text, CW and pictures pages, and the one stop. Tell me what doesn't fit or doesn't respond.
11. Receive only: JS8 on a real signal over several slots, and the PSK31 S-meter (#302); the starting sideband for each mode on 80, 40, 20 and 10 m (#239).
12. Keys, receive only: a digit key held while you switch the radio on should do nothing; a short Power press should step the meter (#306, #213). Press and hold the front panel PTT only with TX lock off, on a ham band, into your antenna: it should key while held and unkey on release (#213).
13. Over USB with a program that lets DTR fall when it closes (not Hamlib on Linux): a CAT key-up should end when it does. Keep it to 3 s on a ham band (#216).
14. Repeated key-ups of 3 s at a high step until the PA is warm: the step should be capped, and a key-up refused after the duty budget with its own text (#299). Send me the band, step and the text.
15. The app: the "Go back to the stock firmware" and "Put a backup back" pages (#290, #291) need a stock radio and a stock backup of your own; the first should refuse every file for now. Don't try them on your only radio.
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
