# packet-bench: packet's deviation, and the longest frame (25 Dec 2026)

Branch `packet-bench`, from `batch-11` at 57f44ec8d. Code and tests a286024d4, changelog and `docs/protocol.md` 3e0197763, `test_digsend`'s cut dd97fd923. Computer only: no radio, no TX. Asked by @aramder's readings on #421 (25 Dec 02:29 UTC).
## Why the bench read a third
The level was as built, not broken on the way. Two causes, both on the path of our own I/Q modulator:
1. Narrow FM halves everything. The code's peak deviation, from the I and Q the modulator gives (`test_fmdev -v` on 57f44ec8d):

| | 1200 Hz | 2200 Hz | a frame's peak |
|---|---|---|---|
| narrow (2.5 kHz), before | 0.76 kHz | 1.42 | 1.69 |
| wide (5 kHz), before | 1.52 | 2.84 | 3.38 |
| narrow, now | 2.50 | 2.50 | 2.50 |
| wide, now | 3.00 | 3.00 | 3.00 |

2. The voice pre-emphasis was left on the packet, so the low tone got about half of the high one.

The readings fit narrow, not wide: the old narrow tones put the first sidebands 9.5 and 9.4 dB under the carrier (read: 10 and 12.5), the old wide ones 1.9 and 1.6. The post doesn't name the FM deviation setting. `aprs-flat.md` is receive only; its senders were made up at 3 kHz.
## Mended
`TxProcessor_FM` is told when the audio is own packet. It then skips the pre-emphasis, the TX filter and a held tone burst, and sets the deviation itself: `FM_PACKET_DEV_HZ` 3 kHz, never past the FM setting. A sub-tone keeps its own deviation, and in narrow its 173 Hz comes off the packet's (2.33 kHz). Carson's width: 10.4 kHz in wide, 9.4 in narrow. No RAM. The flash is not known until the build.
## Voice, not changed
- A full 1 kHz mic tone gets 2.31 kHz in narrow and 4.61 in wide, so voice isn't quiet by this fault.
- **Too wide at the high end:** the limiter comes before the pre-emphasis. A full 2.2 kHz tone gets 5.0 kHz in narrow and 10.1 in wide, twice the setting. Made-up speech peaks at 2.6 and 5.3 kHz with the default compressor.
- **Our own compressor at level 1:** the same speech at mic gain 25 peaks at 11.8 kHz in narrow and 23 in wide (level 10: 8.6 and 17). It needs a job of its own.
- The sub-tone is 173 Hz in narrow, where the code's comment says about 300, and 691 in wide.
## The BK4819 path (narrow FM from 28 MHz): not settled by the code
- The TX audio routine always sends the codec FM I/Q, never plain audio, whichever chip makes the carrier. The stock's routine does the same (its FM branch and last step, read in V3.7.2). The chip's deviation word is the stock's (0x40 = 0x34D0). Where its audio input is wired is not known, so what a packet, or voice, gets there is not known. That covers 2 m APRS in narrow FM. In wide FM every band uses our modulator.
- What settles it, on @aramder's bench: 28.500 MHz, "10 m and 6 m TX" allowed, step 1 (about 15 W on that radio), attenuator and analyzer, 3 s each: (1) narrow, no audio; (2) narrow, a 266-byte PACKET; (3) the same in wide, the control; (4) narrow, a 1 kHz mic tone. If (2) looks like (1), packets don't reach that chip, and need our own modulator in narrow too.
- On 20 m, the same frame should now show the first sidebands 10 dB over the carrier at 1200 Hz and 3 dB under it at 2200 Hz in narrow (sums).
## The frame
Nothing is short: the link, the buffers and the stuffing all take 328 bytes. `ax25_decode` refuses more than 256 bytes of information, the AX.25 default, and a 316-byte frame with fewer than 7 digipeaters has more. 266 fits. So the longest is 272 bytes with no digipeater, 328 with eight. The brief asked for 328 if RAM allows; RAM isn't the limit, so the code stays and `docs/protocol.md` gives the rule. Crypt's sealed frames are sized to the same 256.
## Tests
- New `test_fmdev`: 421 checks, 0 failed; on 57f44ec8d's code 262 fail. `test_aprs_glue`: 301, 0 failed; its new rows (272 and 328 sent and heard, 273 and 316 refused) pass on the old code too, since only the document was wrong.
- Eight rules undone once each, all caught: the 3 kHz limit, the narrow limit, the sub-tone's share, the burst, the pre-emphasis, the TX filter, and the 256 bytes both ways.
- 0 failed on dd97fd923: `test_fmdev`, `aprs_glue`, `aprs_glue_rx`, `digsend`, `txpeak`, `cwkeep`, `cwstop`, `usbkbd`, `pttover`, `vox_glue`, `ft817mode`, `packet`, `beacon`, `cryptlink`, `cryptdata`. ARM syntax check on 3e0197763 (the firmware files are the same since): 13 files, 0 errors. The full host suite was not run.
## Next
The queued build, then @aramder's 20 m row again in narrow and wide, then the four key-ups above.
