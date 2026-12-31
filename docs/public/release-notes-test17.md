# OpenPMR 1.0-beta1-test.17

Open firmware for the Guohetec PMR-171, with a companion app (Linux, and Windows to try). This is a test build. [CHANGELOG.md](../../CHANGELOG.md) has everything since test.16. [The manual](../manual/README.md) explains the settings.

## Read this before you update

- Back up your settings and channels in the app first.
- From test.14 or older, read [the install notes](../install.md) first. You may need test.15, or a USB stick.
- From test.13 to test.15, update with the browser version or the new app.
- Update the radio and the app together.
- On 80 m a power step can now give up to about 1.9 times the watts. Power set in watts stays. Measure a filled-in 80 m power table again. <!-- TX -->
- Low voltage cutoff now works. If you had turned it on, the radio will switch off.
- CW "TX to RX delay" shows the real time, so a setting of 80 ms now reads 320 ms. <!-- TX -->
- FreeDV is gone from the radio. Run it on a computer over USB audio.
- For the new tuner search, pick quick in Settings › Radio › Tuner search. A radio that has saved its settings keeps the old one. <!-- TX -->

Set a low power for your first key-up, on a band your antenna matches. <!-- TX -->

## The main changes

- **2 m and 70 cm transmit, experimental.** Off until you turn on Settings › Transmit › V/UHF transmit at the radio, which warns you and asks. Everything here was measured on one bench radio by @aramder, and this build itself hasn't transmitted on these bands yet. <!-- TX -->
  - FM voice, narrow: about 3 W on 2 m, and 3 to 5 W on 70 cm from 435 to 450 MHz. <!-- TX -->
  - "Full power" is a third choice, for FM voice, with a warning of its own: about 10 W on 2 m, 6.5 to 7 W from 446 to 450 MHz, and 3 to 5 W from 435 to 446 MHz, on a 12 V supply. At 13.8 V expect up to a third more, by our sums. It is back at the lower power after the radio is switched off. <!-- TX -->
  - LSB, USB and CW on 2 m only, about 2 W at most. <!-- TX -->
  - APRS beacons and packets on both bands, in FM. We don't know yet whether other stations can decode them. Please tell us. <!-- TX -->
  - **SWR protection isn't proven on these bands,** so the radio may not stop at a bad SWR, and the SWR shown is a guide. Use a matched antenna, checked with your own meter, or a dummy load. <!-- TX -->

- **One setting for your call sign and grid.** "FT8 station" is now "Station call, grid", used by every mode. Without a GPS, an APRS beacon can send a rough position from a grid of 6 characters or more. A GPS fix that was had and lost is waited for: the grid never takes its place. <!-- TX -->

- **Backups, channels and updates in the app,** tried over USB on my radio. Settings: saved, changed and restored. Channels: written, edited, moved, exported and restored. When the connection was cut in the middle of a write, pressing Write again finished the rest. A full backup takes about 15 seconds and the update about 30. Every setting and channel was the same afterwards.

- **A faster tuner search.** On my radio it matched 40 and 20 m with about 1.5 s of sending each. 17 m needed no tuner. On 80 m it found nothing better and left the tuner out. <!-- TX -->
- **SWR sweep in one press,** from the radio or the app. It draws the whole band in about 3 seconds. <!-- TX -->
- **The radio says why power is held,** such as "hot 57C" or "low volts". The new "PA throttle from" setting chooses the temperature where that starts.
- **Squelch in every mode:** Settings › Modes › Squelch, not FM. Off to start.
- **Keys click,** as in the stock firmware (Settings › Sound › Key beep).
- **A new look for the app,** with new FT8 and JS8 pages and a much finer waterfall over USB.
- **JS8 hears all four speeds at once.**
- **APRS receive has read a real station,** on a user's radio with test.13.

## Other changes

- Back from the stock firmware: channel levels, hopping through stored channels, the bug keyer, your own frequency, voltage and S-meter corrections, sleep by CAT and CW text by CAT. Also GPS sentences to the computer, the call sign at start-up and the tone burst length.
- The desktop app lets your other devices listen and tune on your own network. They can't transmit. <!-- TX -->
- Changing frequency while transmitting now moves the carrier. <!-- TX -->
- A second program on the USB cable no longer takes away the first one's PTT off. <!-- TX -->
- A PTT press just as an FT8 send ends now only stops it. <!-- TX -->
- RTTY no longer prints junk on an empty frequency. SSTV starts on weaker pictures.

## Tried on a radio

On my radio, 30 Dec 2026, on earlier builds of this code:

- Settings, squelch in every mode (on a fading station and on empty noise), hopping and the key click, checked by the radio's own readings, not by ear.
- The quick tuner search, as above. <!-- TX -->
- The built-in GPS got its fix.
- Hold TUNE set my outside tuner going on 80, 40, 20 and 17 m. <!-- TX -->
- Watts asked and shown agreed from 5 to 20 W. <!-- TX -->
- The SWR sweep drew five HF bands. <!-- TX -->

This exact file was run on my radio on 31 Dec 2026, receive only. The update from the build before it, over the cable, kept every setting and channel, the seven decoders missed no audio, a saved setting came back after a restart, and V/UHF transmit was off. Nothing was transmitted with this file.

APRS receive was read on a user's radio. Everything else is tested on a computer unless the changelog says otherwise.

## Known not to work

- The SWR on the screen reads too high below about 3 W: a matched antenna can show 2 ([#150](https://github.com/picocryptfan/openpmr/issues/150)). Read it at 5 W or more, or use an outside meter. The own tuner has the right reading already. <!-- TX -->
- 10 m and 6 m can send weaker signals away from your frequency, and stay off until you turn them on.
- SSB is distorted at low power.
- The KEYER app can't send yet.
- RTTY, Hellschreiber and DSC on VHF haven't read a real signal yet.

[Known issues](../known-issues.md) has more.

## What we need tested before 1.0

Most of this has only been tried on one or two radios, and some of it on none. Pick anything you can do. "It works" helps as much as "it doesn't". The first four groups matter most.

### 1. 2 m and 70 cm

- Receive: a repeater, a weather channel or a handheld. Is it clear, and as sensitive as the stock was?
- FM voice at "Experimental" and at "Full power": the watts on your meter, the watts on the screen, your supply voltage and the frequency. Low, middle and top of each band if you can. 3 seconds is enough.
- How your voice sounds on another radio.
- CTCSS: does it open your repeater, and does tone squelch work on receive?
- USB, LSB and CW on 2 m: does the other station hear you well?
- SWR and PA heat on the screen while you send.
- After you turn the radio off and on, "Full power" should be back to "Experimental".

### 2. GPS and APRS

- Open Apps › GPS, with the antenna plugged in and a clear view of the sky. Do you get a fix, and how long did it take?
- If your GPS worked on the stock firmware and said "No GPS data" on our older builds, we really need you. Your radio likely has the other GPS part. This is the first build that reads it, and nobody has tried it yet.
- Are the time and the grid square right? Just say right or wrong, don't send your position.
- APRS receive: do you see stations?
- APRS transmit on 2 m or 70 cm: does your beacon reach a digipeater, an APRS map or a second radio? We don't know yet if anyone can decode it.

### 3. Power, SWR and the tuner on HF

- Watts on your meter beside the watts on the screen, at 5, 10 and 20 W, on any band. 30, 15 and 12 m need it most.
- SWR on your meter beside the screen, at 5 W or more.
- The radio's own tuner: which bands did it match, and the SWR before and after?
- The SWR sweep: is the dip where your meter or analyzer has it?
- FT8 or JS8 for ten minutes or more: how hot does the PA get, and does the radio turn its power down?

### 4. Voice, CW and digital

- SSB voice: how it sounds on another receiver, and on the right sideband.
- MIC gain, CMP, BAS and TRB: do you hear a difference?
- CW with a paddle, a straight key or a bug. VOX, and A-CALL.
- FT8 and JS8 contacts with the radio alone, and with WSJT-X, JS8Call or fldigi over USB.
- RTTY, Hellschreiber and marine DSC on VHF: does it read a real station?

### 5. The app and updates

- Windows: does it install, start and find the radio? We build on Linux and have not run the Windows installers ourselves.
- Backup, channel editing, and an update over USB. Is everything the same afterwards?
- Going back to stock with a USB stick. The app can do it over the cable too, but nobody has tried that on a real radio, so have your stock file on a stick first.

### 6. Things you plug in, and your ears

- Hand microphone keys, the PTT key on the front, headphones and headset.
- Bluetooth music, and a phone program over Bluetooth.
- RS232, and the PTT output on the ACC socket.
- Key click and squelch: do they sound right?

### What to send

The firmware name from the About page, your supply voltage, the band, what you did and what you saw. A photo of the screen is great, but cover your serial number. Post it on GitHub, in the SimpleX group or in the Facebook group (links below).

### Before you transmit

Use a matched antenna or a dummy load. For full power on 2 m the load has to take 15 W. Stop if the PA passes 50 °C, the supply falls under 11.5 V, or the radio keeps sending when you let go.

If you have a power meter, a dummy load, a NanoVNA or a spectrum analyzer, [a longer list](../reports/tests-needed.md) has every step.

## Install or update

Have the stock `FW-NEW.bin` for the version your radio came with before you start: it is your way back, and it isn't here. The radio needs 11.0 V or more.

Check the download first: `sha256sum -c SHA256SUMS` in its folder.

By USB stick, from the stock firmware (V3.6.0 or later) or an OpenPMR build (from test.13 or older, install test.15 first):

1. Copy `FW-NEW.bin` to the top folder of a FAT32 stick of 8 GB or less.
2. Turn the radio off, put the stick in the USB-A port, and turn the radio on.
3. Wait for "Finished.", then pull the stick out, or the radio installs again at the next start.

From the stock firmware, turn the radio off and on once more before you use it. [The install notes](../install.md) have what to do if it fails.

By cable, from OpenPMR test.15 on: press "Update the radio" in the app, or run `pmr171 fw update FW-NEW.bin`. Update the app along with the radio.

## Going back

To test.16, test.15 or test.14, save a backup in the app first. Your settings, channels and keys stay (tested on a computer). In test.15 and test.14 a few transmit settings come back on their safe choice ([known issues](../known-issues.md), 33). Check TX lock and your settings afterwards. <!-- TX -->

To test.13 or older, read [the steps in the test.14 notes](release-notes-test14.md#if-you-go-back-to-an-older-build) first: a TX lock you set since is gone, and a key you cleared since is back. <!-- TX -->

To the stock firmware, install your stock file from a stick, or use the app over the cable with V3.7.2, V3.7.6 or V3.7.7. The cable way hasn't been tried on a radio yet. [The install notes](../install.md#going-back-to-stock) have both.

## Report a problem

Send a photo of the screen, what you did, the firmware name and your radio's version.

- GitHub: https://github.com/picocryptfan/openpmr
- SimpleX: https://smp9.simplex.im/c#Ixki4hzee9br677QHpBZWGd1RBneFeV3H1YMBsyfN50
- Facebook group: https://www.facebook.com/share/g/1AQC6XLp1Q/

## Thanks

- Aram ([@aramder](https://github.com/aramder)): bench measurements on 10 m, 2 m and 70 cm, and code reviews.
- [@IU1WXY](https://github.com/IU1WXY): app fixes (#442) and stock firmware notes, the CW text command among them.
- Erwin ([@pe2six](https://github.com/pe2six)): the [PMR-171 Test Studio](https://github.com/pe2six/PMR171-Test-Studio), a virtual PMR-171 that runs our firmware file on a computer. We ran test.16 in it and our app talked to it; test.17 is next.

GPLv3 or later ([LICENSE](../../LICENSE)). The firmware's source is in this repository under `uhsdr/`.
