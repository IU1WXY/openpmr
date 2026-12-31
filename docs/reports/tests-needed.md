# Tests we need, most important first

Updated 30 December 2026. This list is kept up to date: a test leaves it when it's done, and the order changes when a release waits on something else.

It's for @aramder's bench first, and for anyone else with a PMR-171 and the gear named in the row. You don't have to do them all, or in one sitting. Start at the top and stop when you like. One test done well helps more than five in a hurry.

## The list

| # | Test | Why we need it | What waits for it | Gear | Time |
|---|---|---|---|---|---|
| 1 | [First key-ups with the V/UHF switch](#1-first-key-ups-with-the-vuhf-switch) | The next test release has a switch for FM on 2 m and 70 cm, and for sideband and CW on 2 m, off by default. A second pair of eyes before people use it | trust in the switch: **test.17** is better with it, but doesn't wait | 50 ohm load or attenuator, power meter | 14 key-ups, 45 minutes |
| 2 | [SWR on HF into known loads](#2-swr-on-hf-into-known-loads) | The SWR on the screen reads wrong at low power. We have a better curve, but nobody has checked it on a known mismatch | the SWR shown, when the SWR trip acts, the new tuner search for everyone: **1.0** | 50 ohm, 2:1 and 3:1 loads, NanoVNA, power meter | 11 key-ups a band, 3 bands |
| 3 | [The stock's stray signals in sideband](#3-the-stocks-stray-signals-in-sideband) | We let sideband go out on 2 m and 70 cm only if it's as clean as the stock. We don't have the stock's figure on 70 cm | sideband on 70 cm, and taking the mark off 2 m sideband: **1.0** | spectrum analyzer, 40 dB attenuator, stock firmware | 4 key-ups |
| 4 | [SWR protection on 70 cm and 2 m](#4-swr-protection-on-70-cm-and-2-m) | We've never seen the radio protect itself from a bad antenna on these bands | more than 6 W on 2 m and 70 cm, and taking off the "experimental" mark. **1.0 doesn't wait for it**: the stock has no such protection there by its own manual, so ours is an extra | bad load, NanoVNA, probe | 8 key-ups, about an hour |
| 5 | [The stock's SWR cut and SWR scan](#5-the-stocks-swr-cut-and-swr-scan) | Ours should be as quick as the stock's | the last word on our trip time and sweep: **1.0** | stock firmware, power meter or scope, bad load | 4 key-ups |
| 6 | [Most power and heat on 2 m and 70 cm](#6-most-power-and-heat-on-2-m-and-70-cm) | To set the top of the power setting, and how long a key-up may last | more than 6 W on 2 m and 70 cm: **1.0 or 1.1** | attenuator for 20 W, power meter, 12 to 15 V supply | after test 4 |
| 7 | [Stray signals on 10 m and 6 m](#7-stray-signals-on-10-m-and-6-m) | A line at half the carrier on 10 m, and one near the carrier on 6 m | both bands on by default: **1.0** if it can be solved, else after | spectrum analyzer | an evening |
| 8 | [Long sends and heat](#8-long-sends-and-heat) | WSPR sends for nearly two minutes. We want the real heat, not the radio's own sensor alone | long digital sends at more than 4 W: **1.0** | 50 W load, thermocouple on the PA | 5 long key-ups |
| 9 | [Voice and sideband](#9-voice-and-sideband) | Nobody has listened to our sideband on a second receiver and written down how it sounds | known issue 6: **1.0** | second receiver, microphone | 10 minutes |
| 10 | [ACC socket's PTT pin](#10-acc-sockets-ptt-pin) | Amplifiers are switched by it | a line in the manual: **1.0** | multimeter | 2 key-ups |
| 11 | [S-meter against a known signal](#11-s-meter-against-a-known-signal) | By the code ours reads 13 dB more than the stock's | the S-meter's figures: **1.0** | signal generator | receive only |
| 12 | [The tuner's two smallest coils](#12-the-tuners-two-smallest-coils) | One radio's two smallest coils do nothing. Is that one radio, or all of them? | how fine the own tuner can tune: **1.0** | bad load on HF | 1 tune |
| 13 | [Power on more HF bands](#13-power-on-more-hf-bands) | The watts setting is checked against a meter on some bands only | true watts on 30, 15 and 12 m, and on a second radio: **1.0** | power meter, 50 ohm load | 15 key-ups |
| 14 | [Install and app on Windows](#14-install-and-app-on-windows) | We build on Linux and rarely see Windows | Windows files with **1.0** (Linux doesn't wait) | a Windows computer | 30 minutes, no transmitting |
| 15 | [GPS with the older part](#15-gps-with-the-older-part) | Some radios have a cellular module with a GPS in it (Quectel MC25) in place of the plain receiver. From test.17 ours reads it; no radio with it has tried yet | known on both kinds of radio: **1.0** | a radio with that part, its GPS antenna, open sky | 15 minutes, no transmitting |
| 16 | A last look at the transmit code | A second maintainer reads what changed in transmit before the tag | **1.0** itself | none | at the release candidate |
| 17 | [APRS on 2 m or 70 cm](#17-aprs-on-2-m-or-70-cm) | From test.17 the V/UHF switch opens APRS and 1200 baud packets too. No radio has sent one, and we don't know whether another station can decode it | the words "no radio has tried it yet" on the warning page | a digipeater or IGate in reach, or a second radio with an APRS decoder | 10 beacons, 30 minutes |
| 18 | [The packets' tones](#18-the-packets-tones) | Our packets are made by the FM chip's own tone maker. Their deviation has been worked out, not measured | the same | spectrum analyzer, 40 dB attenuator | 3 packets |

Being done on @picocryptfan's radio, so not on this list: power, tuner and SWR on 80, 40, 20 and 17 m, every receive test, and the ways to key over USB.

## Before every test

- Each key-up is your own choice. If something looks wrong, let go and tell us: that is a result too.
- Write down the firmware (About page), the supply volts, and what was on the antenna port.
- Check the load with the NanoVNA **at the radio's end of the cable**, on the test's own frequency. Write down what it says.
- 3 seconds a key-up unless the test says otherwise, 30 seconds between them.
- Stop if the PA passes 50 °C, the supply falls under 11.5 V, or a carrier doesn't end when you let go.
- Never key into an open port.

**Making a known bad load**

- **2:1:** a T piece with two 50 ohm loads on it. Your attenuator can be one of the two. It then sees half the power.
- **2:1 to 3:1 from cable alone:** 10 to 20 m of thin coax (RG-58) with its far end shorted. The cable's own loss sets the SWR. On 70 cm about 15 m should come out near 2:1, and nearer 3:1 on 2 m. What the NanoVNA says is what counts. Anything from 1.8 to 3.2 will do.

## The tests, step by step

### 1. First key-ups with the V/UHF switch

This one starts when we post the build. No probe needed.

1. Settings, Transmit, V/UHF transmit. It should warn you, and ask twice.
2. 50 ohm load or attenuator on the V/UHF port. FM, microphone.
3. 446.000 MHz: key 3 seconds. Note the outside meter's watts beside the radio's own.
4. The same on 430.100, 435.100 and 449.900 MHz. On an analyzer, note the strongest other line at 430.010 MHz: nobody has read it there yet, and the stock's was -11 dBm at 446.000 MHz (test.18 on).
5. 146.520 MHz: the same, then 144.100 and 147.900 MHz.
6. If the build has sideband and CW on 2 m: 146.520 MHz, USB, a few spoken words, then CW, a few slow letters. Note the watts, and on an analyzer the strongest other line at 144.050 MHz.
7. Now "full power" in the same setting. It should ask once more. Then steps 3, 4 and 5 again, FM, 3 seconds each, 30 seconds between, the outside meter beside the radio's own. We expect about 10 W on 2 m, 5.5 W on 430.100, 4.8 W on 435.100, 6.9 W on 446.000 and 6.5 W on 449.900 at 12 V. At 13.8 V it may be a third more. Your load and attenuator have to take 15 W.
8. Switch the radio off and on. The setting should say "experimental".
9. Only if step 7 went well, and only into a load: 146.520 MHz at full power, one key-up of up to 2 minutes, with the TX timer set to 2 minutes. Write down the PA heat every 5 seconds. At 50 °C the power should go down by itself to about 3 W.
10. Turn the switch off again. A key-up on either band should be refused, with the reason on the screen.
11. Listen on a handheld: is the voice clear?

Send us: the watts at each frequency, by both meters, a photo of the last-transmission page after each key-up, and how it sounded.

### 2. SWR on HF into known loads

FM carrier, 3 seconds, on 3.600, 7.100 and 14.200 MHz. Any build.

1. 50 ohm load: about 1, 2, 5 and 10 W.
2. 2:1 load: the same four.
3. 3:1 load, if you have one: 1, 2 and 5 W. The SWR trip may end these. The counts still tell us what we need.

For each: true watts, the SWR on the radio's screen, both detectors' counts, and their counts at rest just before the key-up.

### 3. The stock's stray signals in sideband

1. Stock firmware on the radio. V/UHF port into the 40 dB attenuator and the analyzer.
2. 446.000 MHz, USB, one steady tone. Check first that the tone reaches the transmitter: the carrier should be there, and steady.
3. Sweep wide with max hold, then sit on the strongest other line with zero span and note peak and median.
4. The same on 144.200 MHz.

Note how each was read (one tone or two, max hold or not): we compare like with like.

### 4. SWR protection on 70 cm and 2 m

What we want to know: when a third or a ninth of the power comes back, does the radio see it, and does it cut?

1. Put the good 50 ohm load on the V/UHF port. 446.000 MHz, FM.
2. Key 3 seconds at the lowest power, then once at the next level up. Note the true watts, and the forward and reflected counts.
3. Put the bad load on. Read it with the NanoVNA at 446.000 first.
4. Key the same two again. Note the same figures. If the screen says VSWR-HIGH, note how many milliseconds it took. That is a pass.
5. If the reflected count doesn't move at the lowest power, stop there and tell us.
6. The same on 146.520, with the bad load read again there.

The exact settings for the bench image are in the group's sheet (rows 13, 39 and 14). What we'd send back to you: the finished build with SWR protection set from your figures.

### 5. The stock's SWR cut and SWR scan

1. **The cut:** stock firmware, HF, a load just over the stock's SWR limit, lowest power. How long from key-down until the power goes? A scope or the supply's current log shows it. The code says somewhere between 0.2 and 1.5 seconds.
2. **The scan:** stock firmware, 50 ohm load, the VSWR scan on 40 m, then 20 m. Watts, seconds from start to end, and whether it stays keyed.
   **Read this first:** the scan runs at full drive whatever power is set, by our reckoning 11 to 19 W for about 4.3 seconds, and it can't be stopped by hand. Check that your attenuator, scope and supply are ready for that.

### 6. Most power and heat on 2 m and 70 cm

After test 4 has passed.

1. FM at the highest setting on 146.520 and 446.000 MHz, at 12.0, 13.8 and 15.0 V: watts and supply current.
2. Five minutes of 70 cm FM into the load at the usual power: the PA temperature each minute, and whether the watts fall. Stop at 60 °C.

### 7. Stray signals on 10 m and 6 m

The findings so far are in [issue 411](https://github.com/picocryptfan/openpmr/issues/411). What is still open:

1. 29.3 to 29.7 MHz near full power, CW: which power settings keep the line at half the carrier 43 dB down, at 12.0 and 13.8 V.
2. 6 m, FM: the line near the carrier with each build we post for it.

### 8. Long sends and heat

1. A thermocouple on the PA's case or its heatsink, another on the outside of the radio.
2. Carrier into the 50 W load for 110 seconds at 2, 4, 5 and 10 W on 14.100 MHz, cooling back to 30 °C between them.
3. Every 10 seconds: both temperatures, the radio's own PA reading, and the watts.
4. The same at 10 W on 3.600 MHz.

### 9. Voice and sideband

1. 7.150 MHz LSB and 14.200 MHz USB into the load, a second receiver near it.
2. Is it on the right sideband? Is the voice clear, and does it sound the same at 1 W and at 10 W?
3. A recording from the second receiver is the best answer you can send.

### 10. ACC socket's PTT pin

1. Multimeter between the ACC socket's PTT pin and ground. HF load on, lowest power.
2. Note the reading at rest and during one short key-up.
3. If it's easy, the same with the stock firmware.

### 11. S-meter against a known signal

Receive only.

1. Signal generator on the HF port, 7.100 MHz, -73 dBm. That is S9.
2. Note the S-meter in OpenPMR, with preamp and attenuator off. Then -93 and -53 dBm.
3. The same three with the stock firmware.
4. The V/UHF port, 146.520 and 446.000 MHz, FM 2.5 kHz, a 1 kHz tone at 1.5 kHz deviation: the S-meter at -73 dBm, and the lowest level at which you can still hear the tone clearly. Ours first, then the stock.
5. No signal, the port into 50 ohm: tune 146.440 to 146.560 MHz slowly. Is there a weak carrier every 40 kHz? We see them on one radio with a probe and a computer beside it, and don't know where they come from.

### 12. The tuner's two smallest coils

1. The bad load on the HF port. 14.200 MHz, about 5 W set.
2. Turn the radio's own tuner on and hold TUNE once.
3. Settings, Tuner state (read only): write down every line it shows. It names a coil that does nothing.

### 13. Power on more HF bands

FM carrier, 3 seconds, 50 ohm load.

1. 10.125, 21.200 and 24.940 MHz at 5, 10 and 20 W set: the outside meter's watts.
2. The same on 7.100 MHz in CW.
3. Tell us the board version printed inside the radio if you know it. Don't open it for this.

### 14. Install and app on Windows

1. Start the companion app from the release's folder with `start-windows.bat`. What does Windows say?
2. Connect the radio by USB. Does the app find it?
3. Settings: read them, and make a backup. Channels: the same.
4. The waterfall and the sound for ten minutes: any gaps?

### 15. GPS with the older part

For anyone whose GPS page says "No GPS data" on test.16 or older, and whose GPS worked on the stock firmware. It needs test.17.

1. GPS antenna plugged in, with a clear view of the sky. Turn the radio on.
2. Open Apps, GPS. Wait ten minutes. What does the first line say, and when did it change?
3. Is the time right, to the second, against a phone?
4. Is the grid square right? Don't send us your position: "right" or "wrong" is enough.
5. Turn the radio off and on. How long until the fix is back?

If your GPS page already shows numbers, your radio has the plain receiver. Steps 2 to 5 help there too, on any version.

### 17. APRS on 2 m or 70 cm

Does anyone decode it?

1. Set your call sign (Settings, Modes, Station call, grid) and let the GPS get a fix. Pick FM, 2.5 kHz, and your area's APRS frequency.
2. Turn on Settings, Transmit, V/UHF transmit. Listen until the frequency is quiet.
3. Set APRS BEACON to its shortest interval, let one go out, and turn it off.
4. Look for your call on an APRS map site, or on the second radio. Write down yes or no, and the decoder's audio level if it gives one.
5. Do it ten times, a minute or more apart. Write down how many were seen.
6. Photograph Apps, ABOUT, last row, and send it with the numbers.
7. If none decode, send a recording of the second radio's sound.

### 18. The packets' tones

1. V/UHF port into the 40 dB attenuator and the analyzer. The V/UHF switch on, 146.520 MHz, FM 2.5 kHz.
2. Send a beacon, and note the deviation on the analyzer. Row B of `vu-chip-sound.md`, section 6, says what to set and what to expect.
3. With a probe on, read `pmr171_pktlast` after each packet: `run.py symbol pmr171_pktlast`.

## Sending results

Any of these is fine: a new [issue](https://github.com/picocryptfan/openpmr/issues), or a message where you got this link. A photo of the screen with a line of text is enough. Tell us the number of the test, the firmware, and what you saw. Say so if you want to be named in the release notes, or not.
