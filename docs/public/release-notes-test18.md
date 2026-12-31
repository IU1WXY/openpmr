# OpenPMR 1.0-beta1-test.18

Open firmware for the Guohetec PMR-171, with a companion app (Linux, and Windows to try). This is a test build. A small one: it mends what testers of test.17 met on 2 m, 70 cm and GPS. [CHANGELOG.md](../../CHANGELOG.md) has everything since test.17. [The manual](../manual/README.md) explains the settings.

## What is new

- **70 cm FM from 430 to 450 MHz.** Test.17 opened only 435 to 450 MHz, and below that said "TX off: V/UHF drive not known". FM voice, APRS and packets now go out there too, once "V/UHF transmit" is on. <!-- TX -->
- **FM on 2 m and 70 cm no longer stops at 6 W.** A user's radio on a full battery pack showed 9.9 W on 2 m, and test.17 ended it: "WATT PROTECTION: 9.9 W > 6 W". The stop is now 25 W on 2 m and 14 W on 70 cm, or your own Watt protection if that is lower. <!-- TX -->
- **Heat and long sending no longer stop a V/UHF transmission early.** With the PA at 50 °C, or after two and a half minutes of sending within five, test.17 could stop and say the PA was too hot. That was our mistake: the radio asked for less power than it can send there, and gave up. Now it drops to its lowest power and carries on. The limit itself (70 °C) still stops it. <!-- TX -->
- **GPS: a new way of looking for it.** The radio now asks for the newer GPS part, a cellular module, before it speaks to the older kind. In test.17 it did that the other way round, which may have kept the newer one silent. If your GPS worked on the stock firmware and not on ours, please try this build. Nobody has tried it on a radio with that part yet.
- **"Parts in this radio".** Apps › ABOUT has a new row for it. Press the knob, and one page shows your board, the GPS part and what the radio heard from it, the compass, Bluetooth, the PA's heat and the supply. It holds no serial number, call sign or position, so you can photograph it for us.
- **The "Last V/UHF transmission" page** in ABOUT now shows the power and the SWR, which were missing on the radio in test.17. It also shows where the PA's heat started, the most it reached, and what it was 6 seconds later. <!-- TX -->

## Power on 2 m and 70 cm

Watts depend on your supply. These were measured by @aramder on one bench radio, in FM, at 12 V: <!-- TX -->

| Frequency | Experimental | Full power | Stock firmware |
|---|---|---|---|
| 2 m | 3.3 W | 10.4 W | 11.1 W |
| 430 MHz | 5.5 W | the same | 6.6 W |
| 435 MHz | 4.8 W | the same | not measured |
| 440 MHz | 3.5 W | the same | not measured |
| 446 MHz | 3.9 W | 6.5 to 6.9 W | 6.7 W |

On 2 m radios differ: a user's showed 9.9 W at "experimental" from a full pack, by the radio's own meter. The stock firmware gave about a third more on 2 m at 13.8 V (15 W), and a quarter more on 70 cm (8.2 to 8.4 W). We expect ours to rise with the supply too, but have measured only one point, 5.4 W on 435 MHz. <!-- TX -->

**SWR protection isn't proven on these bands,** so the radio may not stop at a bad SWR. Use a matched antenna, checked with your own meter, or a dummy load. The stray signals from 430 to 435 MHz haven't been measured yet. <!-- TX -->

## Read this before you update

- Back up your settings and channels in the app first.
- From test.15, 16 or 17, install it by cable or USB stick. The app is test.17's but for one line of help, and the Windows installers are test.17's own files: update it if yours is older.
- From test.14 or older, read [the install notes](../install.md) first, and "Read this before you update" in [the test.17 notes](release-notes-test17.md).

Set a low power for your first key-up, on a band your antenna matches. <!-- TX -->

## Tried on a radio

The [release page](https://github.com/picocryptfan/openpmr/releases/tag/v1.0-beta1-test.18) says what this exact file did on my radio, receive only. This build itself has not transmitted yet, and nobody has tried the GPS search on a radio with the newer part. <!-- TX -->

The rest is tested on a computer. A user's radio has sent on 70 cm with test.17. <!-- TX -->

## Known not to work

As in [test.17](release-notes-test17.md#known-not-to-work). [Known issues](../known-issues.md) has more.

## What we need tested first

These five would help most:

1. **70 cm FM on 430 to 435 MHz**, 10 seconds into a matched antenna or a load: your meter's watts, your supply voltage, and a photo of ABOUT's "Last V/UHF transmission" page. <!-- TX -->
2. **The same on 446 MHz and on 2 m**, for as long as you usually talk. Does it still stop, and what does the screen say? <!-- TX -->
3. **GPS**, five minutes outside: a fix or not, and a photo of "Parts in this radio".
4. **APRS transmit on 2 m or 70 cm:** can a digipeater, a map or a second radio read your beacon? <!-- TX -->
5. **Receive on 2 m and 70 cm:** a repeater or a handheld. Is it as good as the stock was?

[The longer list](release-notes-test17.md#what-we-need-tested-before-10) from test.17 stands: power and SWR on HF, the tuner, voice, CW, digital modes, the app, the Windows installers, and things you plug in.

Before you send a photo of the main ABOUT page, cover your serial number.

## Install or update

Have the stock `FW-NEW.bin` for the version your radio came with before you start: it is your way back, and it isn't here. The radio needs 11.0 V or more.

Check the download first: `sha256sum -c SHA256SUMS` in its folder.

By USB stick, from the stock firmware (V3.6.0 or later) or an OpenPMR build (from test.13 or older, install test.15 first):

1. Copy `FW-NEW.bin` to the top folder of a FAT32 stick of 8 GB or less.
2. Turn the radio off, put the stick in the USB-A port, and turn the radio on.
3. Wait for "Finished.", then pull the stick out, or the radio installs again at the next start.

From the stock firmware, turn the radio off and on once more before you use it. [The install notes](../install.md) have what to do if it fails.

By cable, from OpenPMR test.15 on: press "Update the radio" in the app, or run `pmr171 fw update FW-NEW.bin`. If your app is older than test.17's, update it too.

## Going back

To test.17, test.16, test.15 or test.14, save a backup in the app first. Your settings, channels and keys stay (tested on a computer). In test.15 and test.14 a few transmit settings come back on their safe choice ([known issues](../known-issues.md), 33). Check TX lock and your settings afterwards. <!-- TX -->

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
- Erwin ([@pe2six](https://github.com/pe2six)): the [PMR-171 Test Studio](https://github.com/pe2six/PMR171-Test-Studio), a virtual PMR-171 that runs our firmware file on a computer. We ran test.16 in it, and our app talked to it.
- Everyone who tried test.17 on 2 m, 70 cm and GPS and told us what went wrong. This build is the answer to that.

GPLv3 or later ([LICENSE](../../LICENSE)). The firmware's source is in this repository under `uhsdr/`.
