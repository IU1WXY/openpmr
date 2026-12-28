# PMR-171 emulator

*[In italiano](README.it.md)*

This runs the OpenPMR firmware on your computer, with the radio's screen, keys and knob in a browser page. It's the same `.elf` you build for the radio, so the menus, the drawing and the signal processing are the firmware's own code. The board around it is modelled in [Renode](https://renode.io).

Use it to look at a menu, try an app or show someone a screen without having a radio on the desk. It proves nothing about RF, calibration or transmitting: those still need a radio.

## Getting started

You need Python 3.8 or later, Renode (1.17.1 is the version we tried) and a firmware `.elf`. On Windows, Renode runs inside WSL, so install it there; the rest works from Windows.

1. Download Renode's Linux portable build from its [releases page](https://github.com/renode/renode/releases) and unpack it into `~/renode`. If you keep it somewhere else, point `RENODE` at the program, or on Linux put it on the PATH. On Windows, set `RENODE` in Windows and give the full path inside WSL, such as `/opt/renode/renode`: what you set in `.bashrc` isn't read here.
2. Build the firmware: `tools/build-uhsdr.sh firmware-pmr171`.
3. Start it with `python3 tools/emulator/emu.py`. On Windows, double-click `emu.cmd`.

The page opens at http://localhost:1710 and the picture appears after about 20 seconds. To try another build, give its `.elf` as an argument, or drop the file on `emu.cmd`.

The start-up screen complains about the serial EEPROM and says TX is off. That's expected here: the emulated EEPROM is blank, so there is no calibration to transmit with.

## What's real and what isn't

| Part | In the emulator |
|---|---|
| Processor, menus, drawing, DSP | the firmware itself |
| Screen, keys, knob, the eight I/O expanders | modelled |
| Signals on the spectrum and the S-meter | made up, and the same on every frequency |
| Battery | always 13.7 V |
| Calibration EEPROM | blank |
| BK4819, NOR flash, GPS, USB, Bluetooth, network | missing |
| Headphone audio | missing |
| Transmitting | always refused |
| Bootloader | not run: the firmware starts directly |

The keys carry the front panel's names. NR and TUNE are `C11` and `C14` in the code.

A long press starts at one and a half seconds, so hold a key for about two; on a busy computer, hold it longer. Hold POWER for three seconds and the firmware saves its settings and stops, but nothing cuts the power here, so the picture stays. Start the emulator again to switch the radio back on. Each start is a fresh one: settings aren't kept.

To keep up with the clock on a desktop PC, the emulated processor runs at 50 million instructions a second (the real one manages up to 400) and audio blocks arrive at half their normal rate. Anything the firmware times by counting audio blocks therefore takes twice as long. If the computer is busy with other work, the whole radio slows down but nothing else changes. The settings are at the end of `pmr171.resc`.

Times the firmware measures with the processor's cycle counter run fast: the countdown on the rescue screen goes about nine times too quickly. The counter is pushed ahead on purpose, or short waits would take most of the computer's time (`models/FastDwt.cs`).

Some bugs won't show up here. There is no data cache, DMA transfers are instant (audio aside) and RAM starts at zero, so a missing cache flush, a race with a transfer or a variable nobody set can work in the emulator and fail on the radio.

## Checks

- `python3 tools/emulator/check.py` starts the firmware, turns the knob both ways, opens and closes the MODE menu, hammers the keys and restarts the firmware. It takes about a minute.
- `tools/emulator/run.sh selftest.resc` tests the I2C bus, the keys and the knob without any firmware. Look for `SELFTEST PASS`.

If something goes wrong, `build/emulator/emulator.log` has Renode's messages.

## Files

| File | What it does |
|---|---|
| `emu.py`, `emu.cmd`, `panel.html` | start everything and serve the front panel |
| `bridge.py` | runs Renode and carries the page's requests to it |
| `run.sh` | adapts Renode's STM32H7 description and starts Renode |
| `pmr171.resc`, `pmr171.repl` | the radio: which parts there are and how they're wired |
| `models/H7Spi.cs`, `H7Dma.cs`, `FastDwt.cs` | replace three Renode models that stopped the firmware or slowed it down; each file says why |
| `models/ST7789.cs` | the panel, decoded the way `tools/panelsim` does it |
| `models/SoftI2CBus.cs`, `Pmr171Keys.cs`, `Pmr171Web.cs` | the I2C bus with its chips, the keys and knob, the link to the browser |

## Where the models come from

The models were written for this emulator, from ST's reference manual and the firmware's own drivers, and they are GPL-3.0-or-later like the rest. `ST7789.cs` is a port of the panel in `tools/panelsim/check.py`. `H7Spi.cs`, `H7Dma.cs` and `FastDwt.cs` replace models of Renode's own (MIT licence). We compared them with those line by line: they share the declarations a Renode model needs and a few short, ordinary lines such as `IRQ.Unset();`, and nothing was copied. Renode itself isn't included: `run.sh` adapts the STM32H7 description from your own copy each time it starts.
