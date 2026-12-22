# OpenPMR next firmware build (draft)

> Draft. The number test.12 went to the Linux app only build published on 21 Dec 2026, which has no firmware. The number of this firmware build isn't set; the file keeps its old name until it is.

Open firmware for the Guohetec PMR-171, with a companion app that controls and updates the radio over its USB-C cable (Linux today). This is a test build, not a release. TX Lock is on when your radio has no TX Lock setting saved yet (Settings › Transmit). <!-- to confirm at release: the build's PMR171_TX_LOCK_DEFAULT -->

[CHANGELOG.md](../../CHANGELOG.md) has each build's own list. Everything in [test.11's notes](release-notes-test11.md) still applies unless this text says otherwise. The manual for this build is in [docs/manual/](../manual/README.md): what the firmware and the apps do, what they don't do, and what is still to come.

## Why this build

test.11 found that the radio's own power meter reads far below the real output. Since then, on 16 Dec 2026, I measured the power at each step on 160, 80, 40, 20 and 17 m, FM into my antenna through the tuner, against an outside meter. On the builds then, the radio's forward reading was about 1/15 to 1/20 of the outside meter from step 10 up, and no single Power meter scale fixed it at every step. Steps 1 to 6 gave no power at all on 40, 20 and 17 m. Power flattens above step 20. The table is in [the report](../reports/power-steps-16dec.md). This build shows forward watts from a curve measured on one PMR-171 instead: within -5 to +6 % of an outside meter from 1 W up, on nine bands. It isn't yet checked on a second radio.

So this build is mostly protections and tuner groundwork: one watt limit that is always on, an SWR trip that counts time over its threshold, a PA temperature setting, and a tuner that follows the stock firmware's search. All of it is built and tested on a computer. Some of it has since been tried on a second test radio on earlier builds (see "Tried on the radio"); the exact image of this build hasn't run on a radio.

## Where it runs

The PMR-171 only. The model tables for the TBR-119 and Q900 haven't shipped yet; on either, test receive only.

## Read this before you update

- Power range 1 now runs to step 25, as range 0 does. Before, a radio on range 1 stopped rising at step 12. A radio left at step 13 to 25 on range 1, a channel stored with such a step, or a tune set to "as TX power" gets the higher power at the first key-up. On 16 Dec 2026, FM into a tuned antenna, my outside meter read 1.8 W at step 12 and 23 W at step 25 on 40 m, and 2 W and 22 W on 20 m. Before your first key-up, set the power step low (except on 10 m FM: see the next point), and use an antenna and a supply good for full power. <!-- TX -->
- 10 m FM: power step 1 is not low power in FM on 10 m (28 MHz and up). On a second test radio, 28.500 MHz FM (2.5 kHz deviation, 12.0 V) gave 14.7 W at step 1, 14.5 W at step 5 and 16.9 W at step 25. The power loop sat at its lowest level, so a lower step can't cut the power: a first 10 m FM key-up can be about 15 W. Use an antenna and a supply good for that, and check the SWR first in USB, where the steps work (2.3 W at step 10 there). <!-- TX -->
- The watt limit is always on, one limit for every band (Settings › Transmit, 1 to 50 W; default 25 W on HF, with VHF and UHF capped at 6 W). There is no off: if you had it off, it is on now. It takes the larger of 14.12 times the radio's own watts and the watts shown, so the Power meter scale can make it act sooner, never later. <!-- TX -->
- Going back to test.11 after this build loses your settings: this build's settings record holds more entries (995) than test.11's (877), so test.11 loads every default. Write your settings down before you update.
- CAT channel read and write (0x40 and 0x41) now put the TX tone before the RX tone, as the stock firmware does. A program written for the stock, and the `pmr171` tool, had them swapped. A channel written with different tones by an older build is stored swapped: write it again. Update the firmware and the `pmr171` tool together.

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

Tuner:

- The stock firmware's short tuner search is the default (each inductor alone, then capacitors from the largest down, stopping within the VSWR-TUNER setting plus the stock's 5 % margin). A Tuner search setting keeps the longer search as a choice. A tune never keeps or recalls a match worse than 95 % of the SWR trip, waits for a fresh reading after each relay move, and keys only after the relays have moved. A tune that runs out of time ends at its own time limit and keeps its best set (or bypasses); the time the relays take to move now counts in that time and in the keyed time, so a tune can only end sooner.
- The tuner's bypass and sides now use the stock's wanted relay positions. Before, the first tick after start-up would have moved all 20 relays the wrong way.
- The firmware image now drives the tuner's relays, which test.11 held off. Holding TUNE starts a tune at a power step measured for each band (step 8 on 160 m, 9 on 80 m, 14 on 40 and 20 m, 13 on 17 m; the lowest step where the band has no row), and the relays move only while the radio is unkeyed. The radio's own tuner is off by default. No relay has moved on a radio yet.
- The tuner refuses a tune in FM at 2.5 kHz deviation from 28 MHz at once, before any relay moves. A tune that ends with the tuner bypassed says "Bypassed" and why, on screen and in the tuner's status.

Modes and keys:

- The sideband is your choice in every mode, USB by default. RTTY and PSK keep their mode on either sideband. FT8, FT4, JS8, WSPR, Olivia, NAVTEX, DSC on HF, Hellschreiber and WeFax decode on LSB too. SSTV isn't mirrored; it starts on LSB at 3845, 3735 and 7171 kHz and on USB elsewhere, and your pick is kept. CW is its own mode with no sideband choice.
- The sideband you pick for a digital mode is kept over a power-off. Plain DIGI and FreeDV keep a side of their own, apart from RTTY's and PSK's: LSB or USB from the MODE key's list moves it to that side and stays in the mode. DIGI set by CAT with no side named starts on its own side. FT8, FT4 and JS8 receive keeps decoding after UTC midnight when a transmission came before it.
- The KEYER app is in the launcher: four clip slots, received audio recorded as listen-only clips, a clip played to the speaker, and a send or a loop with a 5 s minimum gap. SEND and LOOP refuse for now: every clip is received audio, and mic recording and uploads don't exist yet.
- The spectrum/waterfall Reference level (CAT 0x23) now moves the scope's AGC floor, so the picture can be raised or lowered.
- Holding A/B no longer stops the main loop for 3 s, and refuses the copy while keyed or tuning. The PA error text at the TX switch no longer holds the main loop for 3 s.
- The first AFSK receive groundwork (tone detectors and a sensitivity benchmark) is in, with no decoder using it yet.

The apps:

- The web app can back up a radio on the stock firmware before the first install: over USB-C it reads the model, region, settings and all 1000 channels into a checked file, and opens a saved file to show what it holds. It sends reads only.
- Radio › SWR sweep: the curve of SWR or return loss, the lowest point, the 2:1 and 1.5:1 bandwidths, saved sweeps to compare antennas, and CSV in and out. It shows stand-in data until the radio's sweep message is built.
- The app's serial link and the `pmr171` tool now hold RTS low and never raise it. A radio on the stock firmware with PTT by RTS on would have keyed for as long as the tool ran.

Build, tools and project:

- `tools/swd/run.py tx-row N ELF` runs one TX test row per call with guards and writes each row's reads to a file; `run.py` takes `--probe-type jlink`, which ran on a radio on 15 Dec 2026 ([docs/device-runs.md](../device-runs.md)); `run.py diag` shows the detectors' counts in the last key-up's record. Only the J-Link path has been on a radio.
- The PMR-171's screens, menus and link code build at -Os, which gives about 46 KB more room in flash bank 1.
- The firmware source is now in this repository under `uhsdr/`, not only in picocryptfan/pmr171-uhsdr. Changes come in by pull request ([CONTRIBUTING.md](../../CONTRIBUTING.md)).

## Coming <!-- to confirm at release: each line stays only if merged before the release is built -->

Open pull requests the coordinator may merge first: #135 (auto tune at SWR stays off by default, and starts only from a reading with at least 0.25 W forward) and #196 and #197 (the `tx-row hf` test rows). Delete this section if none merge.

## Tried on the radio

Since test.11, on earlier builds, FM only, into my antenna through the tuner:

- 16 Dec 2026: power at every step on 160, 80, 40, 20 and 17 m, with the outside meter's watts beside the radio's reading ([report](../reports/power-steps-16dec.md)). 10 m, 12 m, 60 m, 30 m and 15 m weren't measured: the antenna wouldn't tune or wasn't matched.
- 16 Dec 2026: two protection trips seen on the radio, a false "no SWR reading" 25 ms into a 17 m key-up (fixed here, not tried since) and the SWR trip stopping a 12 m tune.
- The web app's stock backup page ran against a second PMR-171 on its stock firmware from Windows, which showed the RTS line staying high; the fix is in this build.

Since test.11, on a second test radio (a board marked V4.2, installed over stock V3.7.2) that has run OpenPMR test.11 and master, into a dummy load or, from 19 Dec, through a 40 dB attenuator to a spectrum analyzer on a supply held at 12.0 V unless said. The runs on 20 Dec used master a972d84a or later; no run used the exact image of this build. Where a run used a pull request that isn't merged, the line says so ([#15](https://github.com/picocryptfan/openpmr/issues/15), [#130](https://github.com/picocryptfan/openpmr/pull/130), [#199](https://github.com/picocryptfan/openpmr/pull/199)):

- Transmit on nine HF bands, 160 to 10 m, and power range 1: at step 25, 11.5 to 19.1 W with a USB tone and 14.4 to 16.2 W in FM on four bands; range 1 reaches full drive. Steps 1 to 5 gave under 0.4 W on every band, and step 20 to 25 added 4 to 22 %. Harmonics at step 25: the second at -45.0 to -50.6 dBc, the rest lower.
- The watt limit, at its 21 W of that build: it tripped on 40 m and 12 m at step 25 and 13.8 V after about 1.3 s, and not at 12.0 V. The limit's reading was between 2 % low and 12 % high of the outside meter from 10 to 21 W.
- 10 m FM at 28.500 MHz: 14.7 W at step 1, 14.5 W at step 5 and 16.9 W at step 25. This used master with #198 and #200.
- CW at step 25 gave 9.4 W on 80 m, 4.0 W on 40 m and 9.2 W on 20 m before #130; with #130 (merged) the same radio gave 16.7, 18.7 and 15.1 W at 12.0 V, 18.8 W on 40 m at 400, 750 and 1500 Hz. Not measured: step 5, Tune in CW, the offset modes and keyed CW with its clicks.
- With #198, 14.8 V, USB tone, step 25: 14.6 to 25.0 W on nine bands (20.5 to 25.0 W from 80 m to 10 m), with the second harmonic at -43.9 to -44.8 dBc on 30, 80 and 40 m.
- The supply was cut during a 13 W key-up on 17 m: the radio started again in receive with its frequency, mode, step and audio source unchanged.

## Not yet tried

Everything else under "What it brings in" is built and tested on a computer only. The exact image of this build hasn't run on a radio yet. <!-- to confirm at release: the must-pass rows' results go here --> Not tried at all: the tuner's relays, VHF and UHF TX, voice in SSB (a USB tone was measured on an analyzer, not heard on a receiver), any load but 50 ohm, and CW's step 5, Tune in CW and offset modes.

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
- The app and the web app are Linux-first. [docs/manual/10-what-it-doesnt-do-yet.md](../manual/10-what-it-doesnt-do-yet.md) lists what the firmware and the apps don't do yet.

## What to test

You need an outside wattmeter into your antenna, and a supply current meter if you have one. Keep each key-up to 3 seconds, and don't go above what your antenna and your meter are rated for.

1. Install this build, turn TX Lock off (hold PA, or Settings › Transmit › TX lock), and pick a band your antenna is matched on.
2. At power steps 5, 10, 15, 20 and 25 in FM, note the outside watts and the radio's own reading, and send me the pairs with the band.
3. If a protection trips or a key-up is refused, send the text the radio showed and the band, step and mode.
4. In CW at step 25, key for 3 s and note the outside watts.
5. Receive only: RTTY and PSK on LSB and USB, FT8 on LSB, A/B hold, the Settings › Transmit rows, and the web app's SWR sweep and stock backup pages.
6. Report the band, frequency, mode, step, watts and SWR on both meters, the supply current, and the firmware name from the radio's About page.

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
