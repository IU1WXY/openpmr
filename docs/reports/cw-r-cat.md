# Report: cw-r-cat (CW is a carrier with no sideband, from CAT too)

Brief: `~/.local/state/openpmr/briefs/cw-r-cat.md` (17 Dec 2026). Branch `cw-r-cat`, from master d0d49621. Code commit 2550ff9c.

## Paths that set `ts.cw_lsb` or pick CW-R/CW-L, and which run in firmware-pmr171
1. FT-817 CAT (`cat_driver.c`, built as `pmr171_ft817.c` with the `Ft817Cat_` prefix): runs in the image; the CAT glue sends it every USB packet that is not PMR-171 CAT. Mode set 3 (CW-R) set `ts.cw_lsb`; mode read gave 3 for CW with it set.
2. PMR-171 CAT and the operator protocol's link (`cat_dispatch.c`, `cat_rsel_from_cat` and `cat_rsel_from_link`, applied by `Pmr171Cat_ModeApply`; `pmr171_oproto_glue.c` line 413 uses the link one): run in the image. CAT's CW-L and the link's mode 3 set `ts.cw_lsb`.
3. Channels (`pmr171_chanui_glue.c`, `set_cat_mode`): a CW-L record set `ts.cw_lsb`.
4. UHSDR's alternate mode from CW (`RadioManagement_NextAlternativeDemodMode`): flipped `ts.cw_lsb`.
5. The side from the CW offset mode (`RadioManagement_CalculateCWSidebandMode`): used at settings restore (`ui_driver.c` 1052), a band change (`ui_driver.c` 3590), UHSDR's menu (`ui_menu.c` 1315, 1353) and after the menu app (`pmr171_uiapps_glue.c` 736). It gave LSB in offset modes 1, 4, 7 and, below 10 MHz, 2, 5, 8.
6. The virtual keyboard (`ui_vkeybrd.c` 780, in `files.mak`): set `ts.cw_lsb` from its button. Whether the PMR-171 UI ever opens it was not checked.
7. The mode key (`pmr171_uikeys_glue.c` 257-278): only puts back the value it read, so it sets nothing new.
8. `ts.cw_lsb` itself is not stored in settings: power-on sets it false (`uhsdr_main.c` 298), then path 5.

## What changed (2550ff9c), PMR-171 only (`PMR171_BOARD`, or PMR-171 glue)
- Path 1: CW-R is taken as CW; the mode read gives 2 (CW) for CW always. FT-817 programs accept 2 as CW. Other boards: unchanged.
- Path 2: CW-L and CW-R set CW and read back as CW (CAT `CAT_M_CWR`, link 2). These are #72's exact lines (`cat_dispatch.c`, `cat_dispatch.h`, `test_catmode.c`), so the two branches merge clean there.
- Path 3: a CW-L record tunes as CW. Path 4: no flip (#72's exact lines). Path 5: always false, so the LSB and auto offset modes act as their USB ones. Path 6: false.
- The carrier itself: `RadioManagement_GetCWDialOffset` no longer reads `ts.cw_lsb`, and the TX carrier glue (`pmr171_txcarrier_glue.c`) gives `txc_cw_offset` a `cw_lsb` of 0. So a stale `ts.cw_lsb` from any path missed here moves neither the dial offset nor the BK4819's TX offset, in any offset or SHIFT mode.
- Receive still reads `ts.cw_lsb` (`audio_convolution.c`, `radio_management.c` 2457, the scope markers); no path above sets it now.

## Tests (host, on 2550ff9c)
- New `test_cwside` (with `-DPMR171_BOARD`) and `test_cwside_other` (without): the real FT-817 mode set and read, `GetCWDialOffset`, `CalculateCWSidebandMode` and `NextAlternativeDemodMode`, cut out of their text, at 7.030 MHz, offset modes 0 to 8. Both ok, 0 failed.
- Against master's `radio_management.c` and `cat_driver.c`, `test_cwside` failed 27 checks: FT-817 CW-R in modes 0-8 (carrier moved in 6-8), the alternate mode in 0-8 (moved in 6-8), the offset-mode side in 1, 2, 4, 5, 7, 8 (moved in 7, 8), a stale `cw_lsb` in 6-8.
- `test_txc_glue`: new loop over modes 0-8, tune off and on, `cw_lsb` 0 and 1 gives one offset. Against master's glue: 7 fails (the input check and modes 6-8 tune off and on: 650 Hz against -650 Hz, 750 against -750 Hz). On the branch: ok.
- Changed expectations, both the brief's behaviour change, not a weakening: `test_txc_glue` line 292 now expects the glue to pass `cw_lsb` 0 when `ts.cw_lsb` is 1; `test_catmode` rows for CAT CW-L and link 3 now expect CW back (#72's rows). `test_catmode`: 64751 checks, 0 failed.
- Not covered by a host test: path 3 (the channel glue) and path 6 (the virtual keyboard). The carrier guard covers them on TX.
- No full suite run (the merge-check queue runs it).

## Firmware build
- tools/build-uhsdr.sh firmware-pmr171 on 2550ff9c: layout: bank 1 806664 B used, 110840 B free; sectors 8-9 259687 B

## Overlap with #72 (sideband-free-3, open)
#72 clears `ts.cw_lsb` in the CAT glue and changes the same `pmr171_chanui_glue.c` area: expect a small conflict there when one merges after the other. The other shared lines are identical.

## Docs made out of date
None found by name; `docs/protocol.md` on master was not checked for CW-L wording (#72 updates it).

## Next
Draft pull request, then the coordinator's review and merge check.
