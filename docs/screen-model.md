# Screen model: plan B for reading the screen back (screen-read, 14 Dec 2026)

Used only if `tools/swd/run.py screen --write` finds no line that carries the panel's reply
(`docs/hardware-unknowns.md` row 68). No firmware change in screen-read; this is the design for the job that makes it.

## What it is
A fixed record in RAM, `pmr171_screen_model`, that the drawing code fills each time it draws a field:
what it drew, where, and how many times since the last screen clear. A radio check reads it over SWD with
the core running, like `diag`, and compares it with what the check expects. It catches the 14 Dec faults:
a blank scope (the scope slot's drawn flag and point count) and a doubled voltage readout (two voltage
slots in use, or one slot drawn at two positions).

## Layout (little-endian, 248 bytes)
- Header, 8 bytes: magic `0x4D524353` ("SCRM"), and a sequence word, odd while the firmware writes a
  slot and even when it is done, so the reader retries a read that straddled a write.
- 12 slots of 20 bytes: field id (u8), flags (u8: bit 0 drawn, bit 1 cleared since), draws since the
  last clear (u16), x and y of the last draw (u16 each), value (i32), aux (i32), the tick of the last draw (u32).
- Slots: 0 frequency (value in Hz), 1 mode (value the mode code), 2 filter (value the bandwidth in Hz),
  3-6 the voltage readouts (value in mV; one slot per place a voltage is drawn, so two in use is the
  doubled readout), 7 the scope (value the points drawn, aux the minimum and maximum, 16 bits each),
  8 the waterfall (value the lines drawn), 9 the S-meter (value the segments lit, aux the reading),
  10 and 11 spare.
- RAM: 8 + 12 x 20 = 248 bytes, in the AXI SRAM with the other `pmr171_` records; no flash.

## Reading it
`tools/swd/run.py screen-model ELF`: the record's address from the ELF, one `mdw` of 62 words with the core
running, a re-read while the sequence word is odd (at most 5 tries, then it says so), and one line per slot
in use: the field, its value, its position, its draws and the age of its last draw. Host tests on recorded
words: the decoder, the retry, a doubled slot and an empty scope flagged.

## Limits
It shows what the firmware meant to draw, not the pixels: a fault between the drawing code and the panel
(the bus, the panel's own state) stays out of sight. The owner's eyes, or a pixel read, still settle those.
