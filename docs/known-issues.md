# Known issues for test.13

This is the list for 1.0-beta1-test.13, the 1.0 candidate. It comes from test reports, from reading the code and from a few runs on a radio, so read an item that says "not confirmed" as a suspicion. "Fix" names the pull request that fixes the item. A pull request counts only once it is in the build you install: the release notes of each build say which ones are. Where a line says "no fix yet", nobody is working on it.

If you meet something that isn't here, [Report a problem](../README.md#report-a-problem) says what to send.

## Transmit and power

1. The radio's own power reading comes from a curve fitted on one radio, where it reads within -5 to +6 % of an outside meter from 1 W up on nine bands (CHANGELOG, `docs/reports/meter-fit.md`). It isn't checked on a second radio yet. Check it against an outside meter: turn on Low power (Settings › Transmit), so steps 5 and 10 are used as set, then key 3 s each at steps 5, 10, 15 and 25 and send the pairs. No fix yet.
2. Steps 1 to 6 gave no power on 40, 20 and 17 m, and the power flattens above about step 20. On a PMR-171 with board variant 2 on power range 0, test.13 doesn't go below step 8 on 160 m, 9 on 80 m, 14 on 40 and 20 m and 13 on 17 m unless Low power is on. Choose steps by an outside meter. No fix yet.
3. Steps 26 to 30: a channel saved at one of them comes back at that step, but in FM on every board, and in every mode on every board but A 2, the radio transmits at step 25's power. The main view shows it as "PA H 25 (28)" (step in effect, then the step you set), and the channel programmer as "step 25 (28)". Keep channels at step 25 or below.
4. FM on 10 m from 28 MHz puts out about 15 W or more at any step: a second test radio gave 14.7 W at step 1 and 16.9 W at step 25 (28.500 MHz, 20 Dec 2026, 12.0 V), and one other reading was 21 W at step 1 (16 Dec 2026; `docs/reports/power-steps-16dec.md`). Check the antenna and supply before a first key-up there, and check the SWR in USB first. On 10 m the radio can also send weaker signals far from your frequency, at a quarter, a third, a half or two thirds of it: on 14 MHz, for example, when you're on 28. They come and go from one key-up to the next, by up to 20 dB. In CW on 28.0 and 29.0 MHz, at 1.4 to 12.6 W, 3 of 12 power settings gave one less than 43 dB below the carrier at 12.0 V, and 6 of 12 at 13.8 V. The worst was 31 dB below. FM on 28.5 MHz did it too. USB with a steady tone did it less, and voice in SSB hasn't been measured. On 21.2 MHz one key-up in CW had one 37 dB below. 12 m in CW, and FM on 40 and 20 m, were clean. The stock firmware has a line of its own in CW on 28.5 MHz, on 19.000 MHz, 38.5 dB below at 6.4 W. Whether it does the rest too isn't known yet. Until a later build fixes this, I suggest you leave 10 m alone, except into a dummy load. All measured by @aramder on 23 and 24 Dec 2026. Fix for the power step: #318, not in this build and not tried on a radio (issue #15).
5. The SWR reading is wrong: it reads high into a good load, 1.3 to 2.6 into 50 ohm (issue #150), and on test.11 it showed none where an outside meter read 1.9. Trust an outside SWR meter. No fix yet.
6. SSB is distorted at low steps (third-order products 6 to 13 dB below each tone at step 10). SSB with voice hasn't been measured at full power, and which sideband goes out hasn't been checked on a receiver. No fix yet.
7. At full drive on a 13.8 V or higher supply the watt limit can trip in normal use (25.0 W at step 25 on 12 m). On 17 m at step 21 a 33 W spike showed that the radio's meter could not see. Lower the step. No fix yet.
8. Derating and the duty budget use placeholder figures until a PA heat run sets them, so they can cut the power or refuse a key-up sooner than needed. No fix yet: the figures are set after the heat run.
9. There is no supply-current stop. Whether test.10's change to the PA9 line fixed the idle current on one radio is not known. No fix yet.
10. 2 m and 70 cm transmit is refused until its power has been read on a bench. No fix yet.

## Tuner and keyed changes

11. The radio's own tuner is off by default, and it hasn't matched an antenna on a radio yet; its relays have moved on one radio, into a 50 ohm load. Use an external tuner, and leave TUNE alone, or a band your antenna already matches.
12. A tune (TUNE held) trips only over an SWR of 10, however often you repeat it: time spent at an SWR of 3 to 10 doesn't add up to a trip. The tune's own time limit and the duty budget still end it. Don't repeat TUNE into a bad load. No fix yet.
13. Fixed in test.13: a mode change by FT-817 CAT while keyed is refused, and channel mode applies no channel settings while keyed (#311, #260, #277).
14. Fixed in test.13: a refused tune key-up ends the tune (#233).

## Channels, settings and the link

15. Fixed in test.13: every channel comes back in the mode it was saved in (#98, #108). A channel's filter can differ by how you entered it; the cause is not known.
16. A stale power step can come back after an older build saved the channel: no byte tells that build's write apart, so this is a known gap (`firmware/chanui/chanui.c`, the comment above `ext_read`). No fix yet.
17. Fixed in test.10, after it showed on test.9: the first start after installing over the stock firmware could fail to set up the settings store, so transmit said "TX off: no calibration loaded" and nothing was kept. An install started by power-on and one by USB stick over the stock haven't been tried since. If you see it, turn the radio off and on again and tell me.
18. A knob turn from the app failed once. Control can end during a key press sent from the app. Two link losses (about 72 s and 184 s into a run) were seen once and not again. The cause is not known. No fix yet.
19. Hamlib's own PMR-171 driver (model 40001) reads no S-meter, power or SWR. Use the rigctld server in test.13's app with Hamlib model 2 instead (#220, #250). Fix for Hamlib's driver: #217 (a patch, a draft).

## Receive, modes and the apps

20. The S-meter isn't checked against a known signal, noise reduction hasn't been listened to, and some frequencies show birdies. Within 12 kHz of a filter edge the filter follows the radio's oscillator, not the signal. No fix yet.
21. FT8 and FT4 decode real signals on the radio, and JS8 decoded 6 messages on 40 m in 5 minutes on 23 Dec 2026. PSK31, APRS and NAVTEX haven't decoded a real signal, and sending digital modes is untried. No fix yet.
22. Switching to CW can move the dial to 7.030 MHz. The one path found was the FT8 tile: closing it put the dial back to where it was before. From test.13, picking a mode after FT8 keeps the frequency; holding MENU to leave FT8 for the apps still puts the old mode and frequency back. Whether there is another path is not known (noted on #213).
23. The Settings app has drawing faults on some screens, the USB audio panel drives nothing, and the calibration trims are read only. test.13 hides the Freq. calibration row, which did nothing (#188). The rest has no fix yet.
24. The apps are Linux first (Chromium, Chrome and Edge; Firefox, Safari and phones are untried). "Go back to the stock firmware" in the app refuses every file for now, so use the USB stick. The web app can back up a radio on the stock firmware but can't install over it, so the first install is by USB stick. Fix: #331 (going back from the app), not in this build.
25. The About screen's Board row shows the model and the board variant, A 0 to A 3, not the board's marking, so it won't match what is printed on your board. The V4.0 you may have seen is the stock firmware's About screen. Whether your radio has a GPS or compass module is not known; without one the GPS app says "No GPS data". No fix yet.
26. After a crash or a long stay on the rescue screen, the receiver may hear nothing: the noise is low on every band and no station comes through. Restarting or updating doesn't bring it back. Hold POWER for 3 s to switch the radio off, then turn it on again. This was seen twice on one radio, on 30 November and 23 December 2026, and on 23 December the POWER button cured it. The cause is not proven. The likeliest is the receive chip's control lines, which nothing drove while the rescue screen was up. test.13 holds them still from the first step of our firmware, in the rescue and during an update too. The stock bootloader runs before that, and nothing of ours holds them then. Whether that ends the fault is not known yet, so tell us if it happens to you.
27. JS8Call drops a message this build sends with JS8's MSG command, because the check letters at the message's end are missing. That comes from JS8Call's own code, not from trying it on the air. It is fixed for the next build.
28. If you press the mic's PTT just as FT8 or another send ends, the radio may transmit instead of only stopping. Letting go ends it.
29. On a USB keyboard plugged into the radio, F1 transmits and F2 stops it.
30. In the app, the transmit button stops what you send from the app. If the radio takes over a second to answer a send, the button can go back to "Hold to transmit" while the radio still sends it. The app can't stop a beacon, VOX or A-CALL that is already sending. Press PTT on the radio to stop any of these. The first part is fixed for the next build.
