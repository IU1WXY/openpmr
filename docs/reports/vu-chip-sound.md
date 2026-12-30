# vu-chip-sound: packets on 2 m and 70 cm by the FM chip's own tones

30 Dec 2026, branch `vu-chip-sound`, cut from `vu-try` at 052b73243. No radio, no probe, no firmware build.

**Answer.** The processor has no proven road into the BK4819's sound input, so computer sound and the voice keyer stay refused on V/UHF FM. The chip has its own tone generator, and other people's firmware sends APRS with it. Packets at 1200 baud can go that way.

## 1. The microphone's road to the chip
- The stock keys narrow FM with the chip's own microphone input on (0x30 = 0xC1FE) and its sound path open (0x50 = 0x3B20). Read in code.
- The stock has no other road for made sound. Its transmit sound routine ends in the same I and Q step for FM on every band (`docs/reports/packet-bench-2.md`). So its computer sound and tone burst don't reach the chip in narrow FM, and its CTCSS does only because the chip makes it (0x51, 0x07). Read in code.
- Of the three codes on expander 1 bits 8-10, the stock writes 7 for the microphone's PTT, 1 for PTT source 0, and nothing for source 2 (computer control). They fit an analog switch by the codec. What each code joins is **not known**: no trace, photo or reading shows it.
- **The bench reading of 25 Dec doesn't settle the codec's output.** A packet gave 30 Hz of deviation and USB sound 15 Hz, but what the codec played then was a carrier 6 or 12 kHz off zero with a steady envelope. The chip's sound filter ends near 3.4 kHz at our width (source A), so it would hear next to nothing even if the wire were there. Plain sound at the codec has never been tried. Row C below settles it.
- SAI1 and the DAC pins: DAC1's two outputs are the PA's drive, and nothing found joins SAI1 to the chip.

## 2. What the chip can make by itself
The stock writes no tone or modem register at all: every call of its write routine was listed, and 0x58 to 0x5F and 0x70 to 0x72 are not there. The rest is from public sources, read as facts and not copied:
- **A:** `bastetfurry/bk48x9-knowledge-base` (GitHub), register notes measured on a UV-K5 V1 and two other handhelds.
- **B:** `nsnw/uv-k5-aprs` (GitHub), an APRS station for the UV-K5, which has a BK4819. Its author says it was tested on one radio.
- **C:** `bcanata/uv-k5-firmware-ta1js` (GitHub), with its author's on-air readings of the chip's modem.

| Question | Answer | Source |
|---|---|---|
| Tone generator on transmit | Tone 1: 0x70 bit 15 on, bits 14-8 level; 0x71 = Hz x 10.32444. While on, it mutes the microphone | A, B |
| 1200 and 2200 Hz | words 12389 and 22714, both inside its 6.3 kHz | A, B |
| 1200 baud | the processor rewrites 0x71 at each change of tone; the chip has no clock for it | B |
| The chip's own modem | sends 1200/1800 Hz, not 1200/2200; its 1200/2400 mode didn't work on the air | C |
| Its fastest rate | 6347 bit/s, so no 9600 | A |
| Deviation | level x 0x40's word; 6 dB an octave of pre-emphasis applies to the tones too | A |

**Not known, and the first decides whether this works:** does the tone's phase run on through a change of 0x71? If it does, every made-up packet decodes. If it starts again, most don't (section 5). Source B's firmware works the same way, but I found no reading of the phase in A, B or C. Also not known: how soon a change takes effect, and the deviation on this board.

## 3. What each way can carry
| Sound | By the chip's tones | By sound at its input |
|---|---|---|
| APRS and packets, 1200 baud | yes | if row C finds the wire |
| DTMF, 1750 Hz burst | yes (tones 1 and 2), not built | same |
| Computer sound, voice keyer | no: any sound, not one tone | same |
| 9600 baud | no | no: the filter ends near 5 kHz at its widest |

## 4. What is built
Behind `PMR171_VU_CHIP_TONES`, 0 as it ships, and the user's switch (`VU_OPEN_NOW`). Commits de318bd94 to be36d7ee7.
- **The key-up** is the microphone's own list, so levels, the 6 W stop, the SWR trip, the TX timer and TX lock are untouched. Added: the sound path shut and tone 1 on before the carrier, the path open after it. At the unkey the path shuts first, then the tone, so the microphone never opens between them.
- **The driver** lets three new words through, keyed only: 0x70 = 0xA200, 0x71 = 12389 and 22714. Every other value of 0x58-0x5F and 0x70-0x72 is refused, but 0x70 = 0.
- **The bits** come from timer 7, one interrupt a bit. The screen, touch and flash share the chip's bus, so the screen stands still during a packet and is drawn again after.
- **The end:** the packet done, its app gone, PTT, a trip, a new frequency or mode, or a lost write: the tones stop and TX goes off.
- **The level, 0xA200, is worked out, not read:** about 1.2 to 2.5 kHz at 2200 Hz from source A's figures.
- Not built: DTMF, the 1750 Hz burst, computer sound, the voice keyer. On 10 m and 6 m packets go as before.

## 5. Tests
On be36d7ee7: passed, each run by itself: `test_bktone` (47 checks) and `_on` (71, both switches on), `test_bk4819`, `test_txcarrier`, `test_txc_glue` and `_tones`, `test_aprs_glue` (307), `_tones` (357) and `_rx`, `test_bk_glue`, `test_scrjoint`, `test_scrhold`, `test_norflash`, `test_nor_snap`, `test_keyup_ops`, `test_txchain`, `test_txrefuse`, `test_txsweep`, `test_voicelim`, `test_vu_open_own`, `test_vu_ways_own` and `9`.
- `test_bktone` makes the sound the chip would make and decodes it with our own receiver. 40 packets a case, 60 and 260 bytes, clock 300 ppm off either way. Phase running on: 40 of 40, with each bit up to 300 us late. Phase starting again: 2 to 25 of 40 on time, 0 or 1 at 100 us late. The second is printed, not failed.
- **How late the timer's interrupt runs is not known.** It waits for the audio interrupt, whose length in transmit nobody has read here.
- 22 broken copies, 22 caught. One (a packet in wide FM) got by on ac9dabdc7: still refused, but with another word. A check for the word was added in be36d7ee7, and it's caught there.
- ARM syntax check: 30 files, 0 errors, with the switch at 0 and at 1, on ac9dabdc7.
- `test_spur` fails 6 checks here and the same 6 on 052b73243 (narrow FM on 2 m), so it came with `vu-try`.
- **Not run:** a firmware build (queued), panelsim, the full suite. The glue's own file (timer 7, the bus) is only syntax-checked: no host test runs it.

## 6. For the bench
An image with both switches on, 50 ohm load or attenuator, 146.520 then 446.000 MHz, narrow FM. "Before every test" of `docs/reports/tests-needed.md` holds.

**A. Does a packet decode?** Gear: a second receiver and a computer with Dire Wolf.
1. Set the call sign, turn V/UHF transmit on, and set the receiver to the same frequency.
2. Send one APRS beacon. Write down whether Dire Wolf shows it, and its audio level line.
3. Send ten more, 30 seconds apart. Write down how many it shows.
4. If none decode, save a recording of the receiver's sound: it shows whether the phase starts again.

**B. Deviation, tones and stray signals.** Gear: spectrum analyzer, 40 dB attenuator, a receiver with a flat discriminator output.
1. During a beacon read the deviation at 1200 and at 2200 Hz. We want 2200 Hz at 2.5 kHz or a little under.
2. Read both tones' frequencies and the time of one bit (833 us), and the latest edge.
3. Read the strongest stray signal, and compare it with the microphone's narrow FM at the same level.

**C. Does the codec's sound reach the chip?** Needs a bench image that isn't built: a plain 1 kHz tone on both codec channels in narrow FM.
1. Key with expander 1 bits 8-10 at 7, then at 1. Read the deviation each time.
2. More than 500 Hz means the wire is there, and computer sound and the voice keyer can follow.

## Next
1. Read the queued firmware build (`fw vu-chip-sound`, the switch at 0). Then review, and an image with the switch at 1 for rows A and B, once `vu-try` has its setting.
2. If row A decodes and row B's level is right, set the switch to 1 and mend refusal 80's words. If the level is off, change `BK4819_TONE_ON` alone.
3. Build row C's image.
