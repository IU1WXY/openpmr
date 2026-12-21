# keys-fix: keys the owner found wrong at the 21 Dec sitting

Branch `keys-fix` from master `2d58af90`. Brief `keys-fix` (four items), then brief `ptt-key` (part 2: items 2 and 4, the pull request). No radio used.

## 1. A long `.` press keys TX: not changed, needs the owner's word
- Path: code 29 is `.` (`firmware/keys/keys_map.c:18`, from the owner's taps, likely), mapped to `UK_DOT` (`firmware/uikeys/uikeys.c:238`); its long action is `UK_A_CARRIER` with the transmit flag set (`uikeys.c:33`), and the glue starts the carrier (`uhsdr/mchf-eclipse/drivers/pmr171/pmr171_uikeys_glue.c:948`, `carrier()`, `uk_carrier_start` at line 834). The carrier ends on any key, a PTT press or 30 s (`UK_CARRIER_MAX_MS`, `uikeys.h:349`).
- `docs/keys-plan.md` gives a held `.` that job ("5 W carrier, sends"; the owner's decisions of 2 Dec keep `.` "as today"), as the stock does (manual; `docs/reports/hold-trace.md` § 5), while the owner called it unwanted at the sitting. Not changed.
- Question for the owner: should a held `.` stop keying TX (yes recommended: a carrier from a held key is easy to start by accident)? If yes: make `[UK_DOT]`'s long action `NONE` in `uikeys.c:33` and add a host test that `uk_key` for a long `UK_DOT` returns no transmit action.

## 2. The front panel PTT does nothing: fixed in 3b0a1853
- Cause: code 30, the matrix pair PD13 driven, PH6 read (`keys_map.c:17`, named "?"), had no case in `uk_key_of_code` (`uikeys.c:215-246`) and no other reader, so the key did nothing.
- Stock (high, from the local SWD backup): its main-screen key table (`0x080e8968`) gives code 30 a handler that sets the PTT source byte the mic PTT sets and raises the mic PTT's TX request (`0x080460e0`); a second press unkeys. The stock toggles; ours keys while held and unkeys on release, as the mic PTT does (the brief).
- Fix: `KEY_PTT = 30` (`keys.h`), named "PTT" (likely) in `keys_map.c`. `Pmr171Keys_Scan` takes code 30 from the radio's own matrix scan only, before the hand mic's, link's and SWD keys are added, and takes it out of the bits the key map sees (and out of the link's and the SWD key's), so it never reaches a key map action and no link or scripted key keys TX. Each scan hands its level to `Pmr171PttPin_Panel` (`pmr171_pttpin_glue.c`).
- The press runs the mic PTT's own actions: `Pmr171PttPin_Exti`'s body is now `press(line, held)`, called by the mic's EXTI edge and by the panel key's debounced press with `PTTPIN_LINE_PTT`, so the same `pttpin_edge` row (RX-only refuses, CW-type modes start the keyer's dah) and the same `RadioManagement_Request_TxOnLine`. The TX checks are at the switch for every source: TX disabled at `radio_management.c:1474`, TX lock, TX range and the protections at `:1498-1503` (`Pmr171TxPolicy_KeyUp`, `Pmr171TxProtect_KeyUp`).
- The release: `Pmr171PttPin_Held(PTTPIN_LINE_PTT)` is now the mic pin or the panel key held, so `Board_PttDahLinePressed` (`uhsdr_board.c:887`) and the release poll (`radio_management.c:2261`, `pttpin_release`, SysTick) unkey on the panel key's release as for the mic, and every other reader of "PTT held" (tuner, SWR sweep, TX protect, CW keyer) sees it as the mic PTT.
- Before Init (`uhsdr_main.c:521`), as for the mic's lines, the panel key does nothing, so the start-up screen's "any key" scans can't key TX.
- Defaults chosen: debounce 20 ms (as `keys_default_timing`); `PTTPIN_PANEL_STALE_MS` 300 ms. The key is read by the main loop's scan (every 10 ms, `ui_driver.c:8420`, not gated by TX), not a pin: if scans stop while it is held, it reads released after 300 ms and TX ends by the release path; a key still down when scans come back gives no new press. The 300 ms is a choice, not a measured loop time.
- Logic in `firmware/pttpin` (`pttpin_panel_step`, `pttpin_panel_held`), host-tested in `test_pttpin.c`: debounce and press, one press per hold, 3 s held keeps TX, release ends TX within the hold, a 10 ms bounce gives nothing, the stale time, no new press after it, the ms clock's wrap. The TX lock and trip refusals are the switch's, shared by every source and not covered by a host test of this path.

## 3. A short Power press does nothing: fixed in 7d667f10
- Cause: PC8, the Power key (`docs/reports/rx-power-run.md` row 8), was never fed to the key scan: `km_direct` returned 0 for input 0 (`pmr171_keys_glue.c:74-82` before the fix).
- Fix: the power glue keeps the key's level for the scan, `Pmr171Power_KeyDown()`, 0 until PC8 is set up and until the press that powered the radio on is released, so a power-on never gives a short; short Power gives "next meter" (`uikeys.c:34`, `docs/keys-plan.md`). A long Power press (`UK_A_POWER_OFF`) now does nothing in the glue; the power glue still switches off at 3 s. No host test: all glue.

## 4. Switching to CW moves the dial to 7.030 MHz: one firmware path found, not changed
- No firmware source sets 7.030 MHz (`git grep 7030000`: host tests, panelsim, and the CAT trial rows `tools/rx-trial-rows*.txt`, `cw-40m --hz 7030000`).
- The mode key's apply moves the dial only for `um_dial_digital` modes (`pmr171_modekey_glue.c:172-218`, `uimodes.c:455`); CW is not one. Band memory is not used on a mode switch.
- The FT8 tile does move it: `ft8_open` (`pmr171_uiapps_glue.c:2499-2513`) saves the dial before it and goes to the band's FT8 dial; `ft8_back` (`:2526-2545`, polled at `:2756`) ends it when the mode changes, and `ua_ft8_end` (`firmware/uiapps/uiapps.c:939-940`) puts the old dial back when the FT8 dial wasn't tuned. So: dial at 7.030 (the runner's CAT rows), FT8 tile (7.074), then CW from the Modes list or the mode key: the dial goes back to 7.030. That is a dial move on a switch to CW.
- Not changed: it is the designed behaviour, asserted by `test_uiapps.c:665` ("a mode picked stays, the dial goes back", with CW), and whether the owner had opened the FT8 tile is not known. If the owner's rule covers it, the change is in `ua_ft8_end` (no dial back on a mode change, only on MENU) with that assertion changed: the owner's call, through the coordinator.
- What settles it on the radio: set 7.030 MHz, open the FT8 tile, then pick CW: the dial reads 7.030 if this is the path. Then from 7.074 USB without the tile, pick CW: it should stay at 7.074.

## Tests and build
- Host, on 3b0a1853: `test_pttpin` all passed; `test_keys` 0 failures; `test_keyscreen` 33 checks, 0 failed. No full suite (merge-check queue).
- Build `tools/build-uhsdr.sh firmware-pmr171` on 7d667f10: rc=0, 0 errors, 36 warnings, checks ok. On 3b0a1853: rc=0, 0 errors, 36 warnings, layout, saicheck and the negative tests ok; its last line: bool order check: 202 PMR-171 files, 0 failing

## Next
1. Item 1, owed (the coordinator, about 02:20 UTC: the owner said yes, a held `.` must never key TX; this job's budget ran out): drop `UK_A_CARRIER` from `[UK_DOT]`'s long action (`uikeys.c:33`) and its glue use (`pmr171_uikeys_glue.c:948`), say in `docs/keys-plan.md` that a held `.` no longer sends a carrier (TUNE gives one), and add a host test that a held `.` never sets a TX request.
2. Item 4: the owner's word on the FT8 tile's dial restore, or the radio reading above.
3. Device check of item 2 (needs the owner there: it keys TX): a press keys and the release unkeys, at the lowest power, with TX lock on (refused) and off.
