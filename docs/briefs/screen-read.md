# screen-read: read the radio's screen back over SWD, so checks don't need the owner's eyes (work plan phase 1, item 3)

Agent: pmr171-dev, Opus high (it drives the MCU's SPI while the firmware is halted). Call budget 50, hard: 18 for reading and tracing, 20 for the tool and its host tests, 8 for checks, 4 for the report. Never guess (a hard rule since 8 Dec 2026): every claim with its source; what you can't settle is "not known" with what would settle it. No device: the coordinator tries the tool on the radio with the owner. Written 14 Dec 2026 by the coordinator.

## Why
The 14 Dec photo showed a blank scope and a doubled voltage readout that no radio check caught, because no check could see the screen. `docs/work-plan.md`: every radio check compares every value it reads; the owner looks at the screen until it can be read back by SWD.

## Start
Worktree `/home/user/Work/pmr171-wt/screen-read` (branch `screen-read`; the fork worktree only to read). `docs/hardware-reference.md` line 98 on: an ST7789V on SPI2, 320x240 landscape, RGB565. Read by search: the panel's pins and SPI2 set-up in the fork (the LCD driver, `UiLcdHy28`, its CS and D/C lines, whether SPI2's MISO pin is configured), the stock's in `docs/stock-firmware.md`, and `tools/swd/run.py`'s halt, read and write helpers and its guards.

## What to do
1. **Can the panel be read?** The ST7789V reads over 4-line SPI only if its SDO (or SDA in 3-wire mode) reaches an MCU pin. Settle from the docs and code whether that path exists (the pin, its mode, anything the stock does with RAMRD 0x2E or RDDID 0x04). Add what's not known to `docs/hardware-unknowns.md` with how the radio will settle it (e.g. RDDID read back as 0x85 0x85 0x52 by the tool).
2. **If it can, the tool**: `tools/swd/run.py screen [--out file.png] [--region x,y,w,h]`: halt, save SPI2's registers and the GPIO state it touches, wait until no transfer is in flight, set the window and send RAMRD, read the pixels (the panel's 18-bit read format), restore every saved register and the panel's window, resume. A guard refuses when the firmware holds the bus mid-transfer. Host tests on a recorded byte stream (decode, the restore list, the guard). First step on the radio is RDDID only.
3. **If it can't**, the plan B in one page: a RAM record the firmware keeps of what it last drew per screen field (frequency, mode, filter, the voltage readouts and their count, the scope trace drawn or not with its min and max, the S-meter), with its RAM cost, read by `tools/swd/run.py screen-model`; no firmware change in this job.
4. Checks: `tools/capped.sh python3 -I -m pytest -q tools/swd`.

## Leave alone
The firmware (this job changes only `tools/swd/` and docs), flash writes of any kind, TX, calibration and the serial EEPROM, `STATUS.md`, `README.md`, `docs/public/`, `vendor/`, `swd/`. Scratch under `$CLAUDE_JOB_DIR/tmp/sr-*`.

## Report
`docs/reports/screen-read.md`, at most 25 lines: can it be read (with evidence), the tool or plan B, tests, and the radio rows for the coordinator (RDDID first). Commit and push after each item (`git push -u origin screen-read` the first time). No process of yours left running. Hand back at most 3 lines, naming every check not run.

## Part 2 (15 Dec 2026, the coordinator, after radio-check-16; a fresh agent, with the radio)
`docs/reports/radio-check-16.md` (branch `radio-check-16`, 57e87f16): `screen --write` was refused twice by its guard: PD7 low, the panel always mid-transfer. Call budget 35, hard: 8 for reading (your part 1 report `docs/reports/screen-read.md`, the fork's panel driver: does it hold PD7 low between transfers, and what DMA or SPI state marks a transfer in flight?), 15 for the tool and its host tests, 9 for radio rows, 3 for the report.
1. The guard keyed on what really marks a transfer in flight (SPI2 busy, TXC, the DMA stream's enable and count), not on PD7 if the firmware holds it low between transfers; with the core halted and no transfer in flight, the read goes ahead with PD7 as the firmware left it (ST7789V takes a new command with CS held low), and every pin and register is put back.
2. The radio (the owner's standing rule, 15 Dec 2026: tests always allowed, never TX, nothing that can't be recovered): merge 28 is installed, receive only; you are the only job on the radio now. Row 2 (RDDID), then row 3 (a 16x16 region to PNG) if a line answers; `run.py diag` after, to show the radio carried on. No flash write, no key-up.
3. A `## Part 2` in `docs/reports/screen-read.md` (at most 10 lines). Commit identity trashphyer <trashphyer@pm.me>; commit and push. No process of yours left running. Hand back at most 3 lines.
