# vu-aprs: APRS and 1200 baud packets on 2 m and 70 cm, with the experimental switch

30 Dec 2026, branch `vu-aprs`, cut from `vu-try` at bca0bd853, with `vu-chip-sound` (da5e025d1) merged in (35be647cb). No radio, no probe, nothing keyed: everything here is tested on a computer only. The code is in 0cd4281f1.

**Answer.** With setting 638 on, APRS beacons and 1200 baud packets from KISS and from a link go out in narrow FM wherever the microphone does on 2 m and 70 cm, by the FM chip's own tones. With it off, nothing changes. On 31 December a bench receiver decoded one beacon at close range (section 8). How they do at a distance is **not known**.

## 1. What goes and what doesn't
| Asked for, setting on | Answer |
|---|---|
| Beacon, KISS packet, a link's packet, narrow FM | goes, by the chip's tones |
| The same in wide FM (5 kHz) | 81, "narrow FM only here"; it said 80 before |
| Computer sound, the voice keyer | 80, now "mic or packet only here" |
| 9600 baud packets | the firmware has no such way to send, so there is nothing to refuse |

- With the setting off, a packet gets the same refusal as before, not 87: "nothing changes" was the rule. Naming the switch there would be kinder, and is a small change.
- The microphone's key-up gains one write with the setting on: tone off (0x70 = 0). With it off, not even that.

## 2. How late a bit may be
- **What could hold it.** The groups are 4 bits of level and none below. At level 0: the audio's two DMA interrupts, SysTick, the faults, and SPI2's and three unused DMA streams, which raise nothing here. At 1: USB. At 14 and 15: all else. The linked development image of 30 Dec holds the same handlers; its start-up code is inlined, so I read the levels in the source.
- The longest audio block read on a radio is 103.5 us, in receive (`cpu-idle.md`). In transmit it is **not known**.
- **What I chose.** For the length of a packet the audio, SysTick and USB go one level down together, and the bit timer alone has level 0. Who may interrupt whom among the others stays the same. The levels go back at the packet's end, whatever ends it.
- **What still holds it:** stretches with interrupts off, and the main loop's own writes to the chip. Both are short in the code; neither is timed.
- **Shared bus:** while keyed, only the main loop drives SPI2 (the power loop's 0x36, the unkey), and it holds the timer off for each write. The screen, the flash and a development image's screen read are refused.
- **SysTick can't run under the timer,** and the HAL's SPI send waits by SysTick: a stuck bus would have hung there, keyed. So the interrupt sends by SPI2's registers with a counted wait.
- **The limit:** two bits in a packet over half a bit (417 us) late, or one lost write, and the packet ends in the interrupt itself: sound shut, tone off, then TX off. A bit missed altogether ends it at the next one. A beacon ended so turns APRS BEACON off, as any beacon that drops.
- **A fault mended on the way:** leaving the interrupt before the timer's flag had cleared could have entered it twice and slipped a bit.

## 3. Source B, looked at once more
`nsnw/uv-k5-aprs` at cf03df1 (25 Nov 2026). Its readme says it was tested on one UV-K5 with a BK4819, and lists Dire Wolf as handy for testing. I found nothing in its readme, code comments or issues (it has none open) on what decoded its packets, at what level, or whether the tone's phase runs on. So the evidence isn't good enough, and the words stand: we don't know.

## 4. For the bench
- **`pmr171_pktlast`,** seven words, in every image: "PKL1", packets since the start, bits gone out and in the packet, the latest bit in ns, bits over half a bit late, the packet's time in us, and how it ended (1 whole, 2 late, 3 a write lost, 4 cut short). Read it with `run.py symbol pmr171_pktlast`; I haven't run that.
- **About's last row** says "packet, press to see it", and its page "0.9 s, a packet".

## 5. For `docs/reports/tests-needed.md`
That page isn't on this branch (it is on master and `vu-17`), so these are to be added there at the join:

**APRS on 2 m or 70 cm: does anyone decode it?** Gear: a digipeater or IGate you can reach, or a second radio with an APRS decoder. "Before every test" holds.
1. Set your call sign (FT8 STATION) and let the GPS get a fix. Pick FM, 2.5 kHz, and your area's APRS frequency.
2. Turn on Settings › Transmit › V/UHF transmit. Listen until the frequency is quiet.
3. Set APRS BEACON to its shortest interval, let one go out, and turn it off.
4. Look for your call on an APRS map site, or on the second radio. Write down yes or no, and the decoder's audio level if it gives one.
5. Do it ten times, a minute or more apart. Write down how many were seen.
6. Photograph Apps › ABOUT, last row, and send it with the numbers.
7. If none decode, send a recording of the second radio's sound.

**Deviation and tones** (needs a spectrum analyzer and a 40 dB attenuator): row B of `vu-chip-sound.md`, section 6, with `pmr171_pktlast` read after each packet.

## 6. Tests
- **Host,** on 42eb7cf6d, 57 programs, each by itself: all passed. New: `test_bktone_glue` (4789 checks: the timer's interrupt bit by bit, on time, late, missed, a write lost, cut; the levels during and after) and `test_bktone_off`.
- **Setting off changes nothing:** 10944 key-up and unkey lists over 19 frequencies, every mode, width, sound and path are the same, register for register, as in a build with the chip's tones left out. `test_aprs_glue` sends by beacon, KISS and link with the chip not keyed: none reaches the tones.
- **Every way to ask:** `test_vu_ways9` keys a packet exactly where narrow FM from the microphone keys, and nowhere else.
- **Broken copies:** 22, all caught. One was written wrong at first (it broke both builds it compares); written right, it's caught.
- **Web:** 39 passed. **`test_usbctl.py`:** the 239 on refusals passed.
- **ARM syntax,** against bca0bd853, on 42eb7cf6d: development image, 175 files, 0 errors. The plain image: 175 files, 0 errors.
- **Tests whose held answer changed:** `test_vu_ways` (a packet keys now; in wide FM it's told 81), `test_txc_glue` (81 for that), `test_vu_open` and `test_txrefuse` (80's words with the setting on), `test_uiapps`.
- **Not run:** a firmware build (queued: `fw vu-aprs`), panelsim (the warning page has a fifth line, 16 px apart, which nobody has seen drawn), the full suite.

## 7. For the transmit reviewer, in this order
1. `bkt_levels` and `TIM7_IRQHandler` in `pmr171_bktone_glue.c`: the audio and SysTick a level down while keyed. The stall guard runs in SysTick.
2. `Pmr171Bk_SendIrq` in `pmr171_bk4819_glue.c`: SPI2 by its registers; tested only on stand-in registers.
3. `wide` in `vu_no`, and `txc_key`'s 0x70 = 0.

## 8. First packet on a bench (31 December 2026, by @aramder)
test.18 on @aramder's radio at 12.0 V, 146.520 MHz, narrow FM, the switch at "experimental". The V/UHF port went into a 40 dB attenuator with an RTL-SDR beside it, and Dire Wolf's `atest` read the recording.

- **1 beacon sent, 1 decoded.**
- `pmr171_pktlast`: 650 of 650 bits, the latest 1,240 ns late, none counted as late, ended whole. The limit is 417,000 ns.
- Our tones swing the signal less than a handheld's. By the decoder's levels ours are about 1.6 kHz at 1200 Hz and 2.1 kHz at 2200 Hz. The whole packet read 2.29 kHz, the handheld's 2.85 to 2.87 kHz (4 of its 4 packets decoded).
- The carrier was on for 0.56 s and sat 119 Hz low. The handheld's packets lasted about 2 s.
- A 3 s FM key-up just before it, at 0xFF82: 3.66 W on the analyzer, 3.65 W by our firmware's own estimate, 2.65 A, PA 20 °C.

One strong packet, no path: it says nothing about weak signals. If stations at a distance miss our beacons, look first at the lower deviation and at the 267 ms of flags before the frame. That is a guess, not a finding.

## Next
1. Read the queued build, and draw the `vt` and `about` scenes in panelsim.
2. At the join into `vu-17`: section 5's rows into `tests-needed.md`.
3. Ten beacons on the local APRS frequency, heard at a distance: test 17 of `tests-needed.md`.
