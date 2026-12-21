# keys-fix: keys the owner found wrong at the 21 Dec sitting

Branch `keys-fix` from master `2d58af90`. Brief `keys-fix` (four items). Budget about 60 calls; stopped with items 1, 2 and 4 open (see Next). No radio used.

## 1. A long `.` press keys TX: not changed, needs the owner's word
- Path: code 29 is `.` (`firmware/keys/keys_map.c:18`, from the owner's taps, likely), mapped to `UK_DOT` (`firmware/uikeys/uikeys.c:238`); its long action is `UK_A_CARRIER` with the transmit flag set (`uikeys.c:33`), and the glue starts the carrier (`uhsdr/mchf-eclipse/drivers/pmr171/pmr171_uikeys_glue.c:948`, `carrier()`, `uk_carrier_start` at line 834). The carrier ends on any key, a PTT press or 30 s (`UK_CARRIER_MAX_MS`, `uikeys.h:349`).
- The brief says to remove it unless `docs/keys-plan.md` gives a held `.` that job. It does: the table row for `.` says hold "5 W carrier, sends", and the owner's decisions of 2 Dec keep `.` "as today". The stock does the same (manual: `.` long is a 5 W carrier; `docs/reports/hold-trace.md` § 5).
- So the brief's own condition says keep it, while the owner called it unwanted at the sitting. Not changed. Question for the owner: should a held `.` stop keying TX (yes recommended, since a carrier from a held key is easy to start by accident)? If yes: make `[UK_DOT]`'s long action `NONE` in `uikeys.c:33` and add a host test that `uk_key` for a long `UK_DOT` returns no transmit action.

## 2. The front panel PTT does nothing: input found, not wired yet
- Finding (high for the stock code, medium that it is the PTT button): the stock's main-screen key table (`0x080e8968`, 12-byte entries: code, short handler, long handler; read from the local SWD backup) gives code 30 a short handler `0x0804ce0c` and a long one `0x08094370`. The short handler sets `ts+0x1c` (the PTT source byte the mic PTT also sets) to 1 and calls `0x08094308`, which raises the TX request `0x080460e0` (the mic PTT's, `docs/hardware-reference.md` TX/RX sequence) and sets a keyed flag (`0x24033e00`); pressed again with that flag set, it calls `0x08094370`, which calls `0x080460f0` and clears the flag. The long handler is `0x08094370` too. So in the stock, code 30 is a TX on/off key.
- Code 30 is the matrix pair PD13 driven, PH6 read (`keys_map.c:17`, named "?"), the one matrix code left with no name: every other front panel key has a code, so this is the panel PTT by elimination too.
- Ours: `uk_key_of_code` has no case for 30 (`uikeys.c:215-246`), so the key does nothing. That is the cause.
- Stock difference: the stock toggles TX on a short press; the brief asks for the mic PTT's behaviour (key while held, unkey on release). The fix below follows the brief.

## 3. A short Power press does nothing: fixed in 7d667f10 (build result below)
- Cause: PC8, the Power key (`docs/reports/rx-power-run.md` row 8), was never fed to the key scan: `km_direct` returned 0 for input 0 (`pmr171_keys_glue.c:74-82` before the fix). Only the power glue read it, for the 3 s off.
- The stock's short press: the meter ("Press Power for the SWR meter", manual p. 14, `docs/stock-firmware.md`); `docs/keys-plan.md` gives Power press "next meter", already mapped (`uikeys.c:34`, glue `UK_A_METER`, `Pmr171MainView_NextMeter`).
- Fix: the power glue keeps the key's level for the scan, `Pmr171Power_KeyDown()`, 0 until PC8 is set up and until the press that powered the radio on is released (`power_key_t.seen_released`), so a power-on never gives a short; `km_direct` input 0 returns it. A long Power press reaches `UK_A_POWER_OFF`, which had no glue case and would have shown "Not in this image yet" before the 3 s off: it now does nothing (the power glue still switches off at 3 s).
- Files: `pmr171_power_glue.c`, `pmr171_power_glue.h`, `pmr171_keys_glue.c`, `pmr171_uikeys_glue.c`. No host test: the change is all glue (no host test binary covers these files).

## 4. Switching to CW moves the dial to 7.030 MHz: cause not found
- No firmware source sets 7.030 MHz: `git grep` over the tree finds 7030000 only in host tests, `tools/panelsim/main/sim_main.c:1303` (the simulator's CW start) and the receive trial rows `tools/rx-trial-rows.txt:7` and `tools/rx-trial-rows-cat.txt:8` (`cw-40m --hz 7030000 --mode 2`), which set it over CAT. Branches `sitting-cw` and `cw-fix` add none in `firmware/uimodes`, `firmware/uikeys` or the glue.
- The mode key's apply (`pmr171_modekey_glue.c:165-240`) moves the dial only for the modes `um_dial_digital` lists (`firmware/uimodes/uimodes.c:455`); CW is not one, so the Modes list's CW keeps the frequency.
- Paths not yet read that could bring 7.030 back: the FT8 tile's restore `ua_ft8_end` (`pmr171_uiapps_glue.c:2535`, puts back the mode and dial from before an app) and UHSDR's band memory (`UiDriver_SelectBandMemory`, a band's stored dial and mode). Whether the sitting's runner set 7.030 by CAT before the owner switched to CW is not known: the sitting's run log would settle it.

## Tests and build
- Build `tools/build-uhsdr.sh firmware-pmr171` on 7d667f10: rc=0, 0 errors, 36 warnings, layout, legacy, saicheck and EEPROM negative test ok; run ended; its last line: bool order check: 202 PMR-171 files, 0 failing
- No host tests changed or run (no change touched a host-tested file).

## Next
1. Item 2: in `firmware/keys/keys.h` add `KEY_PTT = 30` and a small debounced step (`keys_ptt_step`: level from the raw bits, press edge out) with a host test in `firmware/test/`; in `Pmr171Keys_Scan` (`pmr171_keys_glue.c:179`) take code 30 from the physical bits before `keys_step_src` (and out of the link and SWD bits), and on its press call a new `Pmr171PttPin_PanelPress()` in `pmr171_pttpin_glue.c` that runs the same `pttpin_edge(PTTPIN_LINE_PTT, ...)` actions as `Pmr171PttPin_Exti`; OR its held level into `Board_PttDahLinePressed` (`hardware/uhsdr_board.c:887`) so the release poll (`radio_management.c:2261`, `pttpin_release`) unkeys as for the mic. Check that the key scan runs during TX (it does for the carrier's "any key ends it", by `uk_carrier_tick`'s key argument; confirm in `ui_driver.c:3197`'s caller).
2. Item 1: the owner's yes or no above.
3. Item 4: read `ua_ft8_end` and the band memory path; ask how the owner switched to CW (Modes list, mic B, link app).
4. Open the draft pull request once items 1-2 are in.
