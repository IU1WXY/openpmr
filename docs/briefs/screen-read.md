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

## Part 3 (15 Dec 2026, the coordinator: the whole screen; a fresh agent, with the radio)
Part 2 (`docs/reports/screen-read.md` § Part 2, a15647f8): RDDID 85 85 52 on PI3; a 16x16 region read with 0 and with 8 dummy clocks, neither compared with the screen. (The coordinator's `run.py diag build/flash/merge28-08566dd3.elf` at 01:40 UTC: problems none; the ELF is a positional argument, not `--elf`.) Call budget 35, hard: 5 for reading, 14 for the tool and tests, 12 for radio rows, 4 for the report.
1. The dummy count settled by evidence: read a region whose pixels are known (the frequency digits' area against panelsim's render of the same state from `tools/panelsim`, or a solid area of a known colour such as the strip's background) at each candidate; the one that matches.
2. The whole 320x240 frame to a PNG in as few halts as the watchdog and the guard allow (say how long the core is halted each time, and that the radio carries on: `diag` after); `run.py screen --write --out F.png` with no `--region` reads it all.
3. `tools/swd/screen_compare.py A.png B.png`: regions that differ, for A/B between builds; host tests.
4. Radio rows: the full frame at 3.503 MHz LSB on merge 28 (installed), looked at by you; a line for `docs/device-runs.md`; `docs/hardware-unknowns.md` row 68 settled.
5. A `## Part 3` in `docs/reports/screen-read.md` (at most 10 lines) with the PNG's path. Receive only, never key, no flash write. Commit identity trashphyer <trashphyer@pm.me>; plain one-line commit messages, no trailers; commit and push. No process of yours left running. Hand back at most 3 lines.

## Part 4 (15 Dec 2026, the coordinator: a clean read; a fresh agent, with the radio)
Part 3 (`docs/reports/screen-read.md` § Part 3, a935e10d; code c4ad3dec): the whole frame in one halt (41 s and 90 s), 8 dummy clocks; the restore read back DIFFERS both times, SPI2's SR at the end e0fe980f (EOT 1, RXP 1), and each read cost the firmware one panel DMA timeout and one SPI2 failure. A read that disturbs the firmware can't be used inside a check. Call budget 35, hard: 6 for reading, 14 for the tool and tests, 11 for radio rows, 4 for the report.
1. The restore exact: the summary names every register that differs (saved, written back, read back); find from RM0433 (SPI: TSIZE, CSTART, SUSP, EOT, the FIFO, IFCR) and the DMA stream's registers what has to be drained, cleared or re-armed so the firmware's next panel transfer starts as if nothing happened. Done when two reads in a row leave `diag`'s panel DMA timeout and SPI2 failure counts unchanged.
2. Halts as short as the read allows: bands of rows with the core running between them, if that keeps step 1's counters unchanged; each halt's length in the summary. Fewer SWD accesses where sound (e.g. block reads); nothing written to RAM the firmware uses.
3. `--dummy 8` the default (part 3's evidence), `--dummy` kept to override.
4. Radio rows (merge 28 installed, receive only, muted; you are the only job on the radio): two whole-frame reads a minute apart, `screen_compare.py` between them (only the scope, waterfall and meters should differ), `diag` before and after. No flash write, no key-up.
5. Checks: the host tests in `tools/swd` you change (not the whole 8-minute set; the merge check runs it). A `## Part 4` in the report (at most 8 lines). Commit identity trashphyer <trashphyer@pm.me>; plain one-line commit messages, no trailers; commit and push. No process of yours left running. Hand back at most 3 lines.
