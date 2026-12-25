# OpenPMR 1.0-beta1-test.14

Open firmware for the Guohetec PMR-171, with a companion app that controls and updates the radio over its USB-C cable (Linux, and Windows to try). This is a test build. It brings a new store for your settings and channels, more of the radio's controls in the app, and FT8, FT4, JS8 and APRS decoders that hear weaker stations. These notes list what changed since test.13. [CHANGELOG.md](../../CHANGELOG.md) has the longer list, and [the manual](../manual/README.md) explains the screens and settings.

Much of this has been tested on a computer only. "Tried on a radio" below lists what has been seen on one.

It runs on the PMR-171 only. The TBR-119 and Q900 don't have their tables yet.

## Read this before you update

- Make a backup in the app first: in Settings, press Read settings, then Back up, and in Channels, press Read channels, then Back up. Neither file holds your keys, so keep your own record of those.
- The first start moves your settings, key slots and channels to a new place on the chip, and keeps them. Don't switch the radio off during that first start. If the power is cut anyway, the old copies are still whole and the next start tries again.
- Going back to test.13 or older changes your settings with no message on the radio. Read "If you go back to an older build" below before you do.
- This build doesn't transmit on 10 m or 6 m until you turn on Settings › Transmit › 10 m and 6 m TX, as in test.13. On both bands the radio can also send weaker signals away from your frequency (see "Known not to work"). Turn the setting on only for a dummy load or tests. <!-- TX -->
- TX lock is on if your radio has no TX lock setting saved. Hold PA to turn it off or on. <!-- TX -->
- AM transmits almost no power at any step, and steps 1 to 5 give very little on most bands. <!-- TX -->
- Coming from test.11 or test.12? Also read "Read this before you update" in [the test.13 notes](release-notes-test13.md): there, any Bluetooth device in range can control the radio without pairing, and several things changed that affect your first key-up. <!-- TX -->

Before your first key-up, turn on Low power, set a low step, and use a band your antenna is matched on. <!-- TX -->

## If you go back to an older build

The old copy of your settings and key slots stays where it was, because this build only reads it. It is the old one: test.13 starts from your settings and key slots as they were at this build's first start. A TX lock you set since is gone, and a key you cleared since is back. <!-- TX -->

Its channels are the old ones from that day too, and it can't save channels. If this build has since copied its store over, which it does when the store fills up, the older build finds no channel list of its own. The channels stay in flash, and this build shows them again when you update. The channel part of this comes from the code, not from trying it.

When you update again, this build carries on from its own copy, so whatever you changed on the older build is dropped.

What to do:

1. While you are still on this build, make the two backups above.
2. Install the older build. The app and `pmr171 fw update` warn you and ask before they write it. An update from a USB stick can't ask.
3. On the older build, check the TX lock, TX range, power limit and key slots, and set again what differs. Use the backup file as your record. <!-- TX -->
4. After you update again, check them once more.

test.11 can't read test.13's or this build's settings and starts from its defaults. If the radio says its store is damaged, don't put an older build over it: that can erase what is in the store.

## What's new

### Settings, key slots and channels

- They now live together in flash sectors 12 and 13, in two copies that take turns. Sectors 14 and 15 and the serial EEPROM, which hold the stock firmware's data and your radio's calibration, are never written.
- When the store fills, it copies itself to the other sector, which takes about 1 to 4 s by my estimate (not measured). The radio does it at a start, or in receive after 30 seconds without a key or a transmission, and says so.
- If something is wrong with the store, the radio says so and keeps TX off: "STORE DAMAGED", "STORE CLOSED", "STORE READ ONLY" or "STORE NOT MOVED". Switch off and on first. The [manual's troubleshooting chapter](../manual/09-troubleshooting.md) has what each one means and what Reset store erases. <!-- TX -->
- "SAVE LOST: OLDER VALUE USED" means one saved change failed its check, so the value from before it is used. Check your TX lock, power limit and other settings. <!-- TX -->
- A key slot you clear or change keeps its old bytes readable in flash for a while ([install notes](../install.md)).

### The app

- The front panel's keys that did nothing from the app now work: R/X, NR, DSP, the point, A/B and SPLIT. Power is drawn but off, because only the button on the radio turns it on again.
- Tune and Stop in the tuner section. Tune does what holding TUNE on the radio does, so it transmits unless a stored match fits. <!-- TX -->
- VFO controls in the frequency box: A/B, A=B, Split, and RIT and XIT up to 1200 Hz each way.
- A Scan section: this band or the channels, up or down, with Skip and Stop.
- Preamp A or B, beside RF gain, and on the radio in Settings › Receive.
- Listen: the radio's receive audio over the USB cable, with the app's own volume and mute.
- The app's Stop (the transmit button while something sends, or Esc) now also ends most of what the app didn't start: an A-CALL slot, an APRS packet, VOX, and text another program or link is sending. It can't end the radio's own PTT, or a CW beacon that wasn't started from the app. <!-- TX -->
- A Stop that ends or cancels something also switches the APRS beacon off and says how often it was on. <!-- TX -->
- Fixed: Stop now works on a send the radio took over a second to answer, on a second Olivia send after a Stop, and on the last characters of an NBEMS form. <!-- TX -->
- When another program shares the app's link, what it sends, tunes or keys ends when it leaves. <!-- TX -->

### Digital modes

- FT8 and FT4 hear much weaker stations: about 4 dB weaker in FT8 and 5 dB in FT4 when the signal fades. On a crowded band of 20 stations, run on a computer, FT8 read 150 of 160 messages, where it was 108, and FT4 172 of 200, where it was 104. From 7.5 minutes of sound the radio recorded on 40 m on 24 December, the new decoder read 987 FT8 lines that WSJT-X read too, and 118 it did not, some of which may be false. The radio had listed 515 at the time. All of it was run on a computer.
- The FT8 and FT4 list comes in two parts: the strongest stations first, in time for a reply, and the weaker ones up to about 5 seconds into the next slot.
- JS8 keeps two stations within 10 Hz of each other apart, follows up to 30 messages at once (it was 8), and hears weaker stations, most of all on Slow: about 2 dB weaker than before, about 1 dB ahead of JS8Call on the same made-up signals.
- JS8Call now keeps the messages you send it with MSG, MSG TO:, QUERY, QUERY CALL and CMD. A message from a radio on an older OpenPMR shows as "(damaged)" and gets no ACK. Checked on a computer against JS8Call 2.3.1's own code, not on the air. <!-- TX -->
- APRS receive hears packets 1.3 to 1.9 dB weaker than before in white noise.

### Transmit, CAT and other programs

- CW: the button lets go when the link or control is lost, or the radio refuses the text, and the app says why. <!-- TX -->
- JS8's automatic replies go off in the radio when the link that turned them on loses control, gives it back or closes. <!-- TX -->
- A program's PTT off now ends TUNE, a tune and the SWR sweep too. <!-- TX -->
- CAT 0x61, 0x62 and 0x63 read and set the frequency, dBm and voltmeter calibration for as long as the radio stays on. By @IU1WXY. <!-- TX -->
- An FT-817 program can no longer change a calibration or the radio's model through its EEPROM write.

## Tried on a radio

On my radio, receive only, 24 Dec 2026, this exact firmware file, over an image of the same code but for the version name, whose settings had already moved to the new store:

- It went on over the USB cable, and the radio read it back as the file. After that and after two restarts, 209 settings and 35 channels read the same, the older copy in sectors 10-11 was unchanged, sectors 0, 14 and 15 matched the copies saved before, and the receiver heard.
- The radio had no keys saved, so moving key slots has not been seen.

Earlier the same day, receive only, on a build from before the last app and documentation changes, the move itself was run from test.13: the 209 settings and 35 channels were the same after it and after two restarts.

No key-up with this build's changes is recorded. What earlier builds did on a radio, transmitting included, is in the [test.13 notes](release-notes-test13.md#tried-on-a-radio). <!-- TX -->

## Never tried on a radio

- The app's new front panel, Tune, VFOs, scan, preamp, Listen and the wider Stop. <!-- TX -->
- The new FT8, FT4, JS8 and APRS decoders.
- Going back to an older build and updating again.
- The store's warning screens, Reset store, and a store copy that runs while the radio is on.
- The radio's own tuner matching an antenna, and auto tune. <!-- TX -->
- VOX, power in watts, the limits on heat and long sending, and TX off for a channel. <!-- TX -->

## Known not to work

- Leave the speech compressor on (it is by default, at 2). With it OFF, nothing limits loud audio in SSB, so a high mic gain distorts and drives the transmitter harder than it should. A fix is being checked for a later build. <!-- TX -->
- The radio's own FT8, FT4, JS8, SSTV, Olivia and APRS sends key the transmitter but put out almost nothing, by my reading of the code: the audio they give it is far too weak. @aramder has measured it since: an FT8 send at step 10 on 20 m gave nothing above the floor. A program that sends through the radio's USB sound isn't affected. I found this just after the release, and a fix is being worked on. <!-- TX -->
- Don't transmit with Settings › Transmit › TX audio from set to USB I/Q. By my reading of the code, it drives the transmitter to its limit whatever power step you set. The default (mic) and USB audio aren't affected. Also found just after the release. <!-- TX -->
- AM transmits almost no power at any step: 0.5 mW, measured on a bench. A fix is being checked for a later build. <!-- TX -->
- Steps 1 to 5 give very little on most bands, and on 40, 20 and 17 m steps 1 to 6 gave no power. Power hardly rises above step 20. <!-- TX -->
- Transmitting on 2 m and 70 cm is refused. <!-- TX -->
- FM on 10 m from 28 MHz ignores the power step: about 15 W or more at any step. <!-- TX -->
- The radio's SWR reads high into a good load: 1.3 to 2.6 into 50 ohm on a second radio ([#150](https://github.com/picocryptfan/openpmr/issues/150)). Trust an outside meter. <!-- TX -->
- The watts come from one radio's curve, so yours may differ. On 17 m at step 21 an outside meter showed a 33 W spike that the radio's meter missed. <!-- TX -->
- At full power on 13.8 V or more, the 20 W limit can trip in normal use. Lower the step or raise the limit. <!-- TX -->
- On 10 m and 6 m the radio can send weaker signals far from your frequency, the worst 24 dB below the carrier in the runs so far; the figures are in [#411](https://github.com/picocryptfan/openpmr/issues/411) and [known issues](../known-issues.md). It also sends pairs of weaker signals a few kHz either side, seen on 6 m and 20 m. The cause isn't known. Measured by @aramder. <!-- TX -->
- SSB is distorted at low power steps. <!-- TX -->
- The KEYER app records and plays received audio, but can't send yet.
- "Go back to the stock firmware" in the app refuses every file for now. Use the USB stick, below.
- The app's SWR sweep page can show only a made-up sweep or one saved as a CSV file. The radio can't send it a sweep yet.
- On a USB keyboard plugged into the radio, F1 transmits and F2 stops it. <!-- TX -->
- If you press the mic's PTT just as FT8 or another send ends, the radio may transmit instead of only stopping. Letting go ends it. <!-- TX -->
- PSK31, APRS and NAVTEX haven't decoded a real signal yet. Noise reduction hasn't been listened to, the S-meter hasn't been checked against a known signal, and some frequencies have birdies.
- A turn of the knob from the app failed once, and the app can lose control while it sends a key press.
- After crashes or a long stay in the updater, my radio's receiver went deaf twice. Turning it off and on with the POWER button cured it the second time. The cause isn't known.
- After a first install over the stock firmware, the radio can say "TX off: no calibration loaded" and forget its settings. Turn it off and on again. <!-- TX -->

[Known issues](../known-issues.md) has more, and [the manual's last chapter](../manual/10-what-it-doesnt-do-yet.md) lists what the firmware and the app don't do yet.

## What to test

Start in receive. These need no transmitting:

1. Your settings and channels after the update: is anything missing, changed, or in the wrong mode? Are your key slots still there?
2. The app's front panel: press each key and watch the radio's screen. Try the VFO controls, Scan, Preamp and Listen.
3. FT8, JS8, CW, RTTY and PSK31 beside another program on the same antenna (WSJT-X, JS8Call, fldigi): what did each one decode?
4. Going back to a backup: change a setting and a channel, then Restore the files you saved before the update.

If you have an outside wattmeter, and an antenna matched on the band: <!-- TX -->

5. Turn on Low power and turn TX lock off. In FM, key for 3 s at steps 10, 15, 20 and 25, and note the outside watts and the radio's each time. Stop at what your antenna, meter and supply are rated for. <!-- TX -->
6. Start a send from the app, or from another program, and press the app's Stop. Keep a hand on PTT: it should stop too. <!-- TX -->

Send the band, mode, step, both meters' watts and SWR, and your supply voltage. If the radio refuses or trips, send the text it showed. <!-- TX -->

## Install or update

You need the stock `FW-NEW.bin` for the version your radio came with before you start: it is your way back. It belongs to Guohetec, so it isn't here. The radio needs 11.0 V or more, on its battery or a supply.

Check the download first: `sha256sum -c SHA256SUMS` in its folder.

By USB stick, from the stock firmware (V3.6.0 or later) or any OpenPMR build:

1. Copy `FW-NEW.bin` to the top folder of a FAT32 stick of 8 GB or less. The stick that came with the radio works.
2. Turn the radio off, put the stick in the USB-A port, and turn the radio on.
3. Wait for "Finished.", then pull the stick out. The radio restarts. Don't leave the stick in, or the radio installs again at the next start.

From the stock firmware, turn the radio off and on once more before you use it. [docs/install.md](../install.md) has the error codes and what to do if it fails.

By cable, only if the radio already runs OpenPMR: press "Update the radio" in the app, or run `pmr171 fw update FW-NEW.bin`.

## Going back to the stock firmware

Put your stock `FW-NEW.bin` on the stick and install it the same way. OpenPMR never writes where the stock firmware keeps its channels and settings, or the chip that holds the calibration, and never touches the updater the stick uses. So the radio comes back as you left it. I did this on my radio on 7 Dec 2026, from an earlier build, and it matched the original backup byte for byte. Your OpenPMR settings, key slots and channels stay on the radio for when you update again, unless the stock file is as large as V3.7.7's, which erases only the older copy. Channels you change on the stock firmware in between are not brought in. If the radio won't start even with a stick, the [README](../../README.md#recovery-and-development-swd) has the way in through the debug port.

## Report a problem

Send a photo of the screen, what you did and what happened, the firmware name from the radio's About page, and the radio's model and hardware version.

- GitHub: https://github.com/picocryptfan/openpmr
- SimpleX: https://smp9.simplex.im/c#Ixki4hzee9br677QHpBZWGd1RBneFeV3H1YMBsyfN50
- Facebook group: https://www.facebook.com/share/g/1AQC6XLp1Q/

## Thanks

- Aram ([@aramder](https://github.com/aramder)): the [PMR-171 teardown](https://aramd.net/PMR-171-Teardown/), the bench measurements on a second radio, the code reviews, and in this build the review that shaped the settings store and Reset store.
- [@IU1WXY](https://github.com/IU1WXY): tracing the stock firmware, and in this build the CAT calibration commands.

GPLv3 or later ([LICENSE](../../LICENSE)). The firmware's source is in this repository under `uhsdr/`.
