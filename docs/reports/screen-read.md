# screen-read report (14 Dec 2026)
Brief: `docs/briefs/screen-read.md`. Branch `screen-read`. No device; nothing run on the radio.
## Can the panel be read?
- Not on PI2 (SPI2 MISO), high confidence. The fork reads RDDID, RDDST and RDDPM on PI2 after `St7789_Init` (`ui_lcd_hy28.c`, `UiLcdHy28_St7789_Read`: select low throughout, 0x00 clocked out on PI3). All 150 `diag` records in `~/Work/pmr171-re/swd/runs/` (30 Nov 22:38 to 14 Dec 21:23 UTC) show 00 in all 11 bytes, the last with the panel drawing (image `b2c-a57da37f`, about 4 million panel commands, SPI2 at /8). PI2 has a pull-down (`hardware-unknowns.md` row 58), so 00 is no driver. The earlier panel-diag run read while the panel was held in reset; these later ones were not.
- The stock never reads the panel (`hardware-reference.md`, Display).
- Not known: whether the panel answers on its SDA line, PI3. The firmware drives PI3 low through its reads, so it could not see such a reply. New row 68 in `docs/hardware-unknowns.md`; the radio settles it with RDDID through the tool (85 85 52 on a line).
## The tool (commit e2ed2508)
- `tools/swd/run.py screen --write`: RDDID only. Halts the core, then the guards: PD7 and the other SPI2 selects (PB13, PG3, PD6, PG7) high, SPI2 CR1 CSTART clear, and the pins in the firmware's modes. If a guard fails, the core resumes and the row tries again, 5 times in all, then refuses without writing anything. SPI2's registers are not written: PI1, PI3 and PI8 become GPIO outputs, bit-banged in mode 0 through BSRR, with PI3 made an input for the reply and PI2 and PI3 sampled from one IDR read. Then PI1, PI3, PI8 and PD7 levels and GPIOI MODER are restored, read back and compared, and the core resumes, also after an error. Every write goes through an allow list (`check_ops`).
- `--region x,y,w,h` (at most 1024 pixels): CASET, RASET, RAMRD, the 18-bit read format to a PNG (`--out`, default in the runs folder), then the whole-screen window. The dummy clocks before the pixels are not known: `--dummy`, or the offset where most bytes end in two zero bits, reported as such. A frame of 76,800 pixels is too slow bit-banged; it needs SPI2 or a RAM routine (Next).
- One openocd with its Tcl port on localhost (`screen.py`, `OcdTcl`), closed in `finally`.
- Defaults chosen: 5 guard tries 50 ms apart; 256 accesses per Tcl script; the window put back to 0-319, 0-239, since the fork sets its window before every draw (`UiLcdHy28_SetActiveWindow`).
## Plan B
`docs/screen-model.md`: a 248-byte RAM record of what each field last drew, read by `run.py screen-model`. Not built.
## Tests
`tools/swd/test_screen.py`, 12 tests, with a fake core, GPIO and panel: RDDID found on PI2 and on PI3, the idle line, the guard (panel selected, transfer in flight, the bus coming free), restore after a lost link, the allow list, pixel decode and PNG, region limits, the Tcl script, `--write` and the dry run. `tools/capped.sh python3 -I -m pytest -q tools/swd` on e2ed2508 (the code; later commits are docs): 310 passed. Not run: anything on the radio, a real openocd Tcl session.
## Radio rows for the coordinator (no TX, no flash)
1. `python3 -I tools/swd/run.py screen --dry-run`: nothing sent.
2. `python3 -I tools/swd/run.py screen --write`: RDDID. Pass: "85 85 52" on one line. Note the time.
3. If a line reads: `screen --write --region 0,0,16,16`, then compare the PNG with the screen's top-left corner.
4. If neither line reads: plan B.
## Next
- If step 2 reads: a full-frame path (SPI2 in receive, or a RAM routine), then a whole-screen check.
- `docs/device-runs.md` has no screen row yet.
## Part 2 (15 Dec 2026)
- Why PD7 was low: the fork takes it low for a whole draw and lets it go only in `UiLcdHy28_LcdSpiFinishTransfer` (`ui_lcd_hy28.c`), after waiting out the DMA run (`UiLcdHy28_Pmr171_SpiIdle`); `SpiPixels` returns "with the last run on the wire". Fork read at 69d256ed0; that it matches merge 28's source is not checked.
- The guard (a98c83ad) now keys on what marks a transfer: DMA1 stream 4 EN (the panel stream), and with SPI2 SPE set, CR1 CSTART set or SR TXC clear. PD7 found low is held low and never written; found high, each frame takes it low as before. Other SPI2 selects still must be high. Restore also reads back GPIOD MODER.
- Tests: `tools/capped.sh python3 -I -m pytest -q tools/swd` on a98c83ad: 317 passed. New: read with PD7 held (probe and region), DMA in flight refused, TXC clear refused, stale flags with SPE off, another device selected. The fake panel now ends a read at a new command.
- Radio, merge 28, receive only, no flash write, no key-up (records in `~/Work/pmr171-re/swd/runs/`):
  1. 01:38:09 UTC `screen --write`: PD7 low, held; SPI2 CR1 1001 SR 101a, DMA off. RDDID on PI3 (SDA): 85 85 52 after 1 dummy clock; PI2 all 0. Restore read back as saved. The panel answers on its SDA line (settles `hardware-unknowns.md` row 68; the row is not yet updated).
  2. 01:38:15 `--region 0,0,16,16`: PI3 PNG `screen-20261215T013824Z-pi3.png`; dummy offsets 0 and 8 both score 1.00, so the dummy count is not known. 01:38:37 `--dummy 8`: `screen-20261215T013847Z-pi3.png`. Neither compared with the screen yet.
  3. `diag` after: first refused (no `--elf`); then with `--elf build/flash/merge28-08566dd3.elf` (01:39:14) it printed nothing and left no record; why is not known. The radio carrying on is not shown: next, rerun `run.py diag --elf build/flash/merge28-08566dd3.elf`.
- Next: compare the two PNGs with the screen's top-left corner to settle the dummy count; update row 68; a full-frame path.
