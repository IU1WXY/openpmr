# Working on the radio without the ST-Link: the last software (28 Dec 2026)

Branch `stlink-free`, from master b2069593d. It holds #379 (PEEK) and #384 (SCREEN_GET) and replaces both. No radio was used.

## What was done
- 5cef73211, fbcf20021: `dev-peek` and `screen-usb` merged onto master, 14 and 3 conflicts. Message ids 0xD3 to 0xD6 and bits 1 and 2 of the second capability word were still free. The refusal check is now layout check 9, as master's check 8 is the tables in RAM.
- 68f74534f: what a merge alone would have lost or left open.
  - The screen hold (#342) and the screen read met only in a test image before. Their two joint fixes are here: a draw dropped by the hold leaves a key page's rows marked, and a screen read is refused as busy during a hold. No host test covers them, as `ui_lcd_hy28.c` has none.
  - The refused list, brought from 23 to 28 Dec. Refused now: V/UHF's levels, factors and learned curves, the 10 m guard's factor, the power table's copy, the CAT calibration hold, the settings on their way to the store, the store's index (it holds every setting's value) and the RS-232 jack's bytes. About 130 other new variables were looked at and named readable, with the reason.
  - `tools/devpeek-secrets.py` fails on a source file with a variable in RAM that its list doesn't know. Before, a new file with a secret of no listed type and no key header passed.
- f51595271: `tools/swd/usbshare.py`, `usb-bin/openocd`, `usbwhich.py`. The probe could read beside a program that held the USB port; PEEK alone couldn't, as the port opens once. The share gives the program its port and the readers a socket, and an `openocd` that does only reads. Scripts written for the probe run unchanged, but for flash reads.

## A release holds none of it
Without `PMR171_DEV_PEEK=1` the code isn't compiled. Layout check 9 fails any image not named `*-devpeek.elf` that holds PEEK's functions, list or mark, and `publish-firmware.sh` refuses the mark. The negative tests for both ways are in `bank2-negtest.sh`.

## Tests
| Suite | Result |
|---|---|
| `test_usbshare`, `test_usbpeek`, `test_usbscreen`, `test_screen`, `test_screen_compare` (pytest, no devices visible) | 238 passed, on f51595271's files before the commit |
| `devpeek-negtest.sh`, `bank2-negtest.sh` | 33 of 33, 62 of 62, on 68f74534f's files before the commit |
| `test_devpeek`, `test_scrread` | 2,565 and 280 checks, 0 failed |
| 12 link glue tests (helloack, setstate, streams, linkkeys, linkburst, linktxoff, opports, usbrx, refuse, chan, unknown_board, btcat) | all passed |
| ARM compiler, syntax, development and release flags | 0 errors, f51595271 |

- The secrets list was checked against a normal image of nearly the same sources, with the refusals read from this branch's code: only the variables that a development image alone has were left over. The development image itself is the real check.
- Two tests needed changes: `test_devpeek.c` for the link's new `caps` field, and the stand-in ELF of `diag_rig` in `test_run.py`, which now starts with a valid vector table as `elf_image` asks.

## Not checked
- The firmware builds were queued, not finished, when this was written: a release and a receive-only image, and the development image. Whether the development image fits is not known until then.
- The full `test_run.py` and `test_usbctl.py`, and `cargo test` in `app/` (the hub refuses a guest's PEEK), were not run: the merge check does.
- The share has only met a stand-in radio. What its reads cost the radio beside a full audio stream is not known.

## Defaults chosen
- V/UHF's own levels can't be read over USB, as they are this unit's calibration. Reading them for the V/UHF bench still takes the probe.
- A program that closes its port closes the radio's port too, so an unkey on a closed port works as it does without the share.
- No dependency, permission or changelog change: a release doesn't change.

## Next
The queued builds' results; then the receive-only comparison and the day without the probe.
