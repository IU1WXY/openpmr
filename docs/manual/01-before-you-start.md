# 1. Before you start

## What OpenPMR is

OpenPMR is open-source firmware for the Guohetec PMR-171 HF/VHF/UHF transceiver, with a companion app that controls and updates the radio over its USB-C cable. It is built on UHSDR and licensed GPLv3 or later. The source of each build is published with it.

It is for the PMR-171 only. The Q900 and TBR-119 share the hardware family, and the firmware keeps its model-specific parts in tables keyed by model, but neither radio has been tried and their tables aren't shipped. On either, use receive only.

<!-- source: README.md -->

## Your first hour

Do these in order. You need the radio charged (11.0 V or more), the USB stick that came with it, and an antenna that is matched for a band you want to hear, or a dummy load.

1. **Note your stock version and keep a copy of it.** On the stock firmware, hold MENU for the list of apps and open ABOUT. Get that version's `FW-NEW.bin` from Guohetec or your dealer and keep it somewhere safe. It is your way back, and it isn't part of this project.
2. **Install OpenPMR** from the stick: [chapter 2](02-install-update-back.md#install-by-usb-stick). It takes a few minutes, and your stock settings and channels stay on the radio.
3. **Set your call sign.** Press MENU on the main screen, open Settings (press 8), then Modes › FT8 station, and enter your call sign and 4-character grid. The knob picks a character, ▶ moves on, ◀ deletes.
4. **Set where you transmit.** In Settings › Transmit, set Region, and TX range if you want Regional instead of the default, Filters ([chapter 5](05-transmitting.md#tx-range-and-region)). TX lock is off in a release. A test build turns it on when the radio has no TX lock setting saved, so check it there.
5. **Receive first.** Connect the antenna (the HF socket below 74 MHz, the other for VHF and UHF). Press BAND and pick a band, press MODE and pick the mode, turn the knob to tune. Pressing the knob changes the tuning step. AF sets the volume.
6. **Transmit once at low power, into your antenna.** Pick a band your antenna matches, other than 17 m, 10 m and 6 m, and a frequency nobody is using. Press PA and set Power to 2 W. If a line says "Under ... W: no SWR trip", turn up one stop. Pick FM with MODE, so that holding PTT sends a steady carrier, and hold it for 2 or 3 seconds. The screen shows the power and the SWR, as in "2.0 W SWR 1.3". If the SWR is over about 2, stop and fix the antenna or its feed line before going on. Then pick your voice mode.
7. **Know the way back.** Put your stock `FW-NEW.bin` on the stick and install it the same way, or use the app ([chapter 2](02-install-update-back.md#going-back-to-stock)).

Never key up without an antenna or a dummy load connected.

<!-- TX -->
<!-- source: docs/install.md, docs/stock-firmware.md, firmware/settings/settings.c, firmware/mainview/mainview.c, docs/tester-guide.md -->

## A radio that isn't a PMR-171

On a radio that isn't a PMR-171, the radio asks at start-up: "Is this radio a PMR-171?", showing the model it has saved. Turn the knob to pick, press MENU or the knob to answer. If you say no, it asks "Enable TX at your own risk?". Both questions start on No, so two presses leave the radio receive only. The answer is kept in Settings › System › Model check.

<!-- source: docs/tester-guide.md, docs/settings-app.md -->

## What you need

- The radio, charged. A power cut part way through an update leaves no working firmware. An update needs 11.0 V or more, from the battery or a 12 V supply.
- The right power socket. The charging jack and the DC input are both 5.5 x 2.5 mm, so a plug for one fits the other. The DC input runs the radio: 9 to 18 V, and Guohetec recommends 13.8 V at 6 A for full power. The charging jack only charges the battery, with the original charger (16.8 V): it doesn't run a radio with no battery fitted. Guohetec's manual shows which is which: check before you plug in.
- Stock V3.6.0 or later on the radio now. Guohetec says versions below V3.6.0 kept the factory data differently. OpenPMR hasn't been tried over one, so don't install it over one yet.
- A copy of the stock `FW-NEW.bin` for the version your radio runs now.
- A USB stick for the first install: the one that came with the radio. Only that stick has been tried. Another must be FAT32 and 8 GB or less ([chapter 2](02-install-update-back.md#install-by-usb-stick)).
- To transmit: an antenna matched for the band, or a dummy load, the safest load for a first test.
- For the app: a computer with Chrome, Chromium or Edge, or the desktop app, and a USB-C cable.

<!-- source: docs/tester-guide.md, README.md, docs/install.md -->

## What OpenPMR keeps from your radio

OpenPMR never writes where the stock firmware keeps your channels and settings, and never writes the chip that holds your radio's calibration. It never touches the bootloader, the stock's small program at the start of the flash that installs `FW-NEW.bin` from a USB stick, so the stick stays a way back to stock. OpenPMR copies your stock channels into its own store once, at the first start, and keeps its own settings and channels in separate flash sectors.

<!-- source: README.md, docs/install.md -->

## How this manual marks things

Some features are complete and seen on a radio, some are built but not yet seen on one. The words for each state are in the [contents page](README.md), and [chapter 10](10-what-it-doesnt-do-yet.md) lists what is missing. If the radio does something this manual doesn't say, tell the project ([chapter 9](09-troubleshooting.md)).
