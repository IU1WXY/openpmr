# update-save: settings saved before a serial update (22 Dec 2026)

Branch `update-save` from master 31aa94b3b. radio-296-2 row 5: 7.131 MHz set about 80 s before `pmr171 fw update` came back as 7.130 MHz, and the store showed no change.

## What master does (read from the code)
- Serial update (UPDATE_BEGIN and on): the confirm's or notice's Yes, `fu_finish` (`pmr171_fwupdate_glue.c:142`), checks the floor and calls `Pmr171Update_SerialGo` (:51 here, :47 on master). On master that fills the handoff block and calls `Pmr171Update_Handoff` (`pmr171_fwprog.c`), which turns interrupts and DMA off and jumps to the writer. No save anywhere on that path: the power-off save (`UiDriver_PowerDownCleanup`, `ui_driver.c:5410`) and `UiDriver_SaveForRestart` (:5401) are not called. The writer erases sectors 1-9 only (`fwwriter.h:12`, `:41`) and restarts the radio at the end; the app never runs again in between, so a change not yet in the store is lost.
- ROM update (`Pmr171Update_EnterRom`, glue :80): saves already, `fu_enter`'s `h->save` (`fwupdate.c:129`) is `h_save` (glue :73), `UiDriver_SaveForRestart`.
- USB stick: the stock bootloader in sector 0 does it at start-up (`docs/install.md:5`); our firmware isn't running, so the last save is the one when the radio was turned off. Nothing to change in our code.
- Whether the VFO frequency is a store item: the power-off save writes it in the same call as every other setting, so this save covers what power-off covers. Not checked on the radio.

## Change (commit in the PR)
- `serupd.c`/`.h`: `su_yes(stock, hooks)`: the save once, then the handoff; in stock mode the handoff only. Host-tested.
- `pmr171_fwupdate_glue.c`: `Pmr171Update_SerialGo` runs `su_yes(0, ...)` with `UiDriver_SaveForRestart` as the save (the ROM path's save: the settings, a waiting channel save and erase). Master's BEGIN has no stock mode; #331 adds it, and its stock flag then goes in `su_yes`'s first argument (#331's stock path erases 10-13 anyway, left alone).
- Sectors 0, 14, 15 and the serial EEPROM: not touched; the save writes only the store, the same as power-off.
- A failed save doesn't stop the update. The writer leaves the store alone, so a failed save loses only the changes since the last save, as before this change; refusing the update instead would stop the one way to install a fix for a store that won't save (#340's full page).
- Not known: how long the save takes when it needs a store erase; the host waits up to 30 s for the writer's link (`fwupdate.py:225`, `link_s`).
- Also: a save runs even when the image carries no writer (the handoff returns, the update refused); a save is harmless there.

## Tests (worktree, 31aa94b3b plus the change)
- test_serupd: PASS (0 failing), with the new `t_yes` (save once before the handoff; none in stock mode). It can't fail before the fix: `su_yes` is new.
- test_fwupdate: ok (0 failed). Firmware build queued (`fw update-save test_serupd test_fwupdate`), not run by this job.

## Overlap
- #331 stock-answers: `serupd.c`/`.h`, `test_serupd.c` and `Pmr171Update_SerialGo` all change there (its `su_go`); a merge puts `su_yes` after `su_go`, with `img->stock`.
- #340 store-autosave: no shared file; it fixes the autosave this change no longer depends on for the update.

Next: the coordinator's build queue; on the radio, row 5 again (set a frequency, update at once, read it back).
