# store-autosave: autosaves skipped with 993 free slots (22 Dec 2026)

Job store-autosave, branch `store-autosave` from origin/master 31aa94b3b. No radio.

## Findings (origin/master, from the code)
1. Threshold: `uhsdr/mchf-eclipse/drivers/ui/ui_driver.c:3056`, `Pmr171Flash_FreeSlots() < MAX_VAR_ADDR`. `MAX_VAR_ADDR` is `EEPROM_FIRST_UNUSED - 1` = 994 (`ui_configuration.h:757,762`). Why: pf2-fix (`docs/reports/pf2-fix.md` item 3) kept the autosave from starting a page transfer (about 2 s of erase in use) by asking for room for a save that writes every value; that was 668 then, and it grew with each new id.
2. At the threshold: nothing. The save is skipped, counted in `pmr171_autosave[2]`, and tried again every 60 s, so it is skipped for as long as the page has fewer than 994 free slots, about a quarter of each page's 4094 slots. Nothing tells the user: `pmr171_autosave` is only a RAM counter (it is read nowhere else).
3. The power-off save and a menu save don't check free slots (`Pmr171Flash_FreeSlots` has no other caller). They write through `Flash_UpdateVariable` and `Flash_WriteVariable`, which does the transfer itself when the page is full, so they don't fail for this reason. They compact only when the page actually fills.
4. One slot per changed value: `Flash_UpdateVariable` writes only values that differ from the store. A save after a few changes takes a few slots, so the page stays in the skip zone over many saves and power cycles. The autosave stays off until the power-off and menu saves fill the page.
5. A fault, not a design choice: pf2-fix accepted losing changes to a pulled battery during the last 668 slots, and pf2-fix-2 (item 4, never done) planned "skip only when free slots < changed values + a margin". There is no `docs/known-issues*` file, and no report covers the skip at 994.

## Fix
- `Pmr171Flash_CountBegin`/`Pmr171Flash_CountEnd` (`uhsdr_flash.c`): while counting, `Flash_UpdateVariable` writes nothing and counts the values that differ. With fewer than `MAX_VAR_ADDR` free slots, the autosave runs `UiConfiguration_SaveEepromValues` once to count, then skips only if free slots < count + 16. The margin of 16 is my choice, not measured: it covers a value that changes between the count and the save. The power-off and menu saves are unchanged. No other flash sector is touched; the serial EEPROM is not touched.
- Running the save twice: its other effects (the VFO band copy, `Pmr171ModeKey_Now`) only copy the current state, so a second run changes nothing. That was checked by reading the code, not by a run. The count's cost near a full page (a second pass of table look-ups) was not measured.
- panelsim stubs the two new functions. `test_flash_store` gains `case_count_only`.

## Tests
`test_flash_store` built from d88b5e48c's code (built just before that commit, same files), run beside a merge check (load 12-15): case 28 ("power loss before each step of a transfer", which never turns on the count) hit its 600 s alarm (signal 14), so it timed out and did not fail an assertion. The full result is in the pull request's comment. The firmware build and `test_flash_store` are queued (`fw store-autosave test_flash_store`). Device steps (owed, receive only): 1. Install, and fill the page to under 994 free slots. 2. Change a setting and wait 15 s. 3. `pmr171_autosave[0]` goes up, `[2]` stays the same, and the store holds the new value.
