# Screen read by the firmware: design (screen-read part 5, not built)

Why: the SWD read needs SPI2 idle at the moment of a halt. On the radio (15 Dec 2026, 02:26-02:27 UTC, merge 28, code ebd1b25e) 400 halts over 27.8 s found none: SPI2 on (SPE 1) 368 times, SPE 0 with the receive FIFO not empty 30 times, the panel selected (PD7 low) twice. The restore can't put back what the firmware's own run expects (parts 3 and 4). The firmware knows when its panel bus is free; the tool doesn't.

## How it works
1. A request block in RAM, one symbol the tool finds in the ELF as `diag` does (`run.py diag ELF`): `magic`, `seq_req`, `seq_done`, `x`, `y`, `w`, `h`, `status`, then the pixel buffer.
2. The tool, with `--write` (as the RAM rows `key` and `ft8-mode` do, never flash), writes `x, y, w, h`, then `seq_req + 1`, with the core running (SWD memory access, no halt). It polls `seq_done` with a cap and reads the buffer once it matches.
3. The firmware, in the main loop where it already waits out a panel run (`UiLcdHy28_Pmr171_SpiIdle`, as `UiLcdHy28_Pmr171_SpiFor` does before it changes the divider): if `seq_req != seq_done` and the window fits the buffer, it selects the panel, sets CASET/RASET, sends RAMRD and reads the reply on PI3 with SPI2 in half-duplex receive (the path parts 2-4 used: 8 dummy clocks, the 18-bit format), stores RGB565, deselects, sets the window back and writes `seq_done = seq_req`. Its own code puts SPI2 back as its next transfer expects, and it empties the receive FIFO first (part 5 saw SPE 0 with the FIFO not empty 30 times; whether that data shifts a read is not known).
4. `status` names a refusal (window too big, panel busy past a cap) instead of a silent stall.

## Costs
- RAM: one band of 8 rows by 320 pixels in RGB565 is 5120 bytes, plus the header (8 words). 30 requests read the whole screen.
- Flash: the read routine and the poll; the size is not known until built (the build's size report settles it).
- Main-loop time: one band's RAMRD at the panel's read clock. The ST7789V's read clock limit is in its datasheet and is not checked here; one band per loop pass.

## What goes away
The halt, the register save, the idle guard, the restore and its read-back, and `check_ops`'s SPI2 writes: the tool writes only the request words and reads the buffer. `screen.py`'s decode (`pixels`, `png_bytes`) and `screen_compare.py` stay. RDDID by bit-bang stays as the first, firmware-free check.

## Not decided
Where the block lives (a section the linker keeps, next to `pmr171_diag`), its magic, and whether a request is served during TX: each needs the coordinator's word. No firmware change in this job.
