# screens-fix: the mode screens' strip, the PA heat note, the note's end (21 Dec 2026)

Branch `screens-fix`, from master 55747a5f. Brief: `screens-fix` (the sitting of 21 Dec and the screen audit, draft PR #207). Paths: `UM` = `uhsdr/mchf-eclipse/drivers/pmr171/pmr171_uimodes_glue.c`, `G` = `.../pmr171/pmr171_mainview_glue.c`, `UI` = `uhsdr/mchf-eclipse/drivers/ui/ui_driver.c`; line numbers are master's at 55747a5f. No radio. Aram's PR #200 not touched.

## Done (code commit 339f344a)
1. Mode screens' strip. Cause: the volts, the tune's T and the TX sign exist only in the main view's strip (`strip_right`, G 207-243; the TX sign G 299-301), which draws nothing while a mode screen hides the main view; the mode strips (`dec_strip` UM 200-222, `fdv_strip` UM 321-339, `ft_strip` UM 428-445, JS8 `strip` in `pmr171_js8_ui.c` 106-140) never called them, and `ft_strip` printed a fixed "RX" (UM 440). Fix: `Pmr171UiModes_StripRight` draws the volts (green, yellow or red, as the main view) and the T (the tuner's icon colour) right to left from the clock's left edge; every mode strip calls it. `Pmr171UiModes_StripSig` (volts, colour, icon, keyed) joins each strip's change test, so a change redraws the strip within the 100 ms poll. The text screen (CW, RTTY, PSK) gets a red "TX" first while keyed, as the main view's; FT8/FT4's "RX" is a red "TX" while keyed; FreeDV's existing "TX" now also shows for any key-up, not only its own sender; JS8 keeps its own red or amber TX mark.
2. PA heat guard. Cause: `txpr_tick` sets `hot_keyed` and `power_min` (`firmware/txprotect/txprotect.c` 280-286) and the glue steps the power down (`pmr171_txprotect_glue.c` 204), but nothing returned a text, so only the meter fell. Fix: while `power_min` holds, `Pmr171TxProtect_Tick` returns "PA HOT: POWER TO LOWEST" (`TXPR_HOT_MIN_TEXT`, `txprotect.h`), drawn again every 900 ms as the watt pass's note (so it stays up the whole TX); it goes first, and the watt pass note waits while it shows.
3. The note's end. Cause, from the code: every note (SWR trip and others) clears the spectrum's area and prints over it (`UiDriver_ShowTxProtect`, UI 3057-3075); its end calls `UiSpectrum_Init` (UI 565-576), which repaints the area blue whatever lay there; with a panel or the apps screen open, `UiSpectrum_Redraw` then returns at once (`ui_spectrum.c` 2200), so the area stays blue until another panel opens and closes; with a mode screen up, the blue lay over it the same way. Fix: at the note's end, the apps screen or a mode screen, when up, is drawn again whole in place of the spectrum (`Pmr171UiApps_Redraw`, `Pmr171UiModes_Redraw`); otherwise the spectrum is drawn and an open panel is drawn again on it (`Pmr171UiKeys_Redraw`). When the panel closes, its uncover redraws the spectrum as before. Not seen on the radio: the order of events at the sitting is from the code, not a capture.

## Not done
4. Channel screen (BAND held), the waterfall filling the screen while scrolling: cause not found. Read: the channel list is full screen (`pmr171_chanui_glue.c` 264-268) and hides the main view when it opens (322); its close starts a staged uncover with a clear (307-312, `Pmr171UiKeys_UncoverClear`); `UiSpectrum_Redraw` stops only for a panel, the apps screen, an uncover or SSTV (`ui_spectrum.c` 2200-2205), not for the list; the waterfall's rows come from `Pmr171MainView_WaterfallRows` (G 571-576). What would settle it: a panelsim scene that scrolls the list and records each frame's waterfall rows, or the owner's description of which rows fill (list open, or after it closes).
5. Watts and SWR on the mode screens (after #200 merges): the text screen and FreeDV would put #200's text in `dec_sm` (UM 224-235) in place of the S label while keyed, and the last key-up's after; FT8/FT4 after the "TX" in `ft_strip`; JS8 after its "TX n/m" in `strip`. Each needs the text in its change test.
- Left as it was, not in the brief: FT8's sending line `ft_tx` (UM 494-500) still says "TX even: off" while the panel sends.
- `Pmr171UiApps_Redraw` skips the update question and the model question (`fu_up`, `ma_q`): their own draws were not read, so a note over them is left until they redraw.

## Defaults chosen
- The heat note's words: "PA HOT: POWER TO LOWEST", upper case as the other protection notes.
- The heat note goes before the watt pass note when both hold (both mean the lowest step).

## Tests
- None run. The build (`tools/build-uhsdr.sh firmware-pmr171`, started 01:42 UTC on 339f344a) waited on the build lock behind merge check check-198 (running since 01:40 UTC, one more queued) and was stopped at 01:56 UTC by its process group, checked gone, to leave nothing waiting on the lock within the call budget. So the code is not compiled yet: not known whether it builds clean.
- Panelsim not run: a merge check was running the whole time (brief: heavy runs wait).
- No host test covers these glue files; no host test file changed.

## Next
1. `tools/build-uhsdr.sh firmware-pmr171` on the branch's last commit; fix any error or warning in the changed files.
2. Panelsim scenes `text`, `ft8`, `fdv`, `fdvtx`, `js8`, `js8tx` (`tools/panelsim`): check the strip's right side (volts, T) and the red TX in the keyed scenes; `fdvtx` and `js8tx` must still pass their boxes.
3. On the radio, receive only: open the PA panel, let a note show (any, for example A=B while keyed is not needed: a refused key-up's note), and check the panel comes back after 1 s.
