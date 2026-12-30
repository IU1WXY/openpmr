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

**Not known:** whether the tone's phase runs on through a change of 0x71 (A says its start phase is "not fully characterised"), how soon the change takes effect, and the deviation on this board. The test decodes both kinds of phase; rows A and B read the rest.

## 3. What each way can carry
| Sound | By the chip's tones | By sound at its input |
|---|---|---|
| APRS and packets, 1200 baud | yes | if row C finds the wire |
| DTMF, 1750 Hz burst | yes (tones 1 and 2), not built | same |
| Computer sound, voice keyer | no: any sound, not one tone | same |
| 9600 baud | no | no: the filter ends near 5 kHz at its widest |

## Next
Build the packet sender in this order: the driver's list of allowed words, a portable bit clock with its tests, the glue.
