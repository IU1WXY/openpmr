# sb-digi: plain DIGI and FreeDV keep a sideband pick of their own

Brief: `sb-digi` (coordinator's brief file). Branch `sb-digi`, from `origin/sb-poweroff` at b922b4f5 (#203), stacked on #203. 2026-12-20 UTC.

## How UHSDR sets the side today (traced)
- Plain DIGI (no codec) and FreeDV use the same flag as RTTY and PSK, `ts.digi_lsb`: the screen's DI-L/DI-U (`ui_driver.c` 1751), receive through `RadioManagement_LSBActive(DEMOD_DIGI)` (`radio_management.c` 2473, `audio_driver.c` 2767), and FreeDV's transmit, which swaps I and Q by the same call (`tx_processor.c`, `TxProcessor_FreeDV`).
- UHSDR's own side by frequency (`RadioManagement_IsApplicableDemodMode`, LSB/USB auto-select) is compiled out on the PMR-171 since #72; so before this job plain DIGI and FreeDV took whatever `ts.digi_lsb` held last (RTTY's or PSK's pick, or a CAT-named side).
- RTTY's and PSK's pick reaches `ts.digi_lsb` through `Pmr171ModeKey_DigiStart` -> `sb_start`, called at each way into DIGI or codec change: the DIGI toggle (`ui_driver.c` 803), the band memory (3681), the A/B swap (`radio_management.c` 2757), the settings load (`Pmr171ModeKey_SbLoad`), and the MODE key's `Set` (`sb_start(m)`).

## Done
1. Code and tests, 963ca2bd: `uk_sb_kind` gives `UK_MD_DIGI` and `UK_MD_FDV` `UK_SB_DIGI` (`firmware/uikeys/uikeys.c`). `Pmr171ModeKey_DigiStart` starts plain DIGI (`DigitalMode_None`) and FreeDV (under `USE_FREEDV`) on their own pick, USB until one (`pmr171_modekey_glue.c`). `sb_now`, `sb_set`, `Pmr171ModeKey_Now` and the MODE key's `Set` follow from the kind with no other change.
   - Store: no new id. #203's 3 ids (992-994) hold 2 bits for each of 24 modes; DIGI is mode 11 and FreeDV 9, both inside id 992's slots and already covered by `uk_sb_keep`/`uk_sb_restore`, which now keep them because `uk_sb_mode` is true. `EEPROM_FIRST_UNUSED` unchanged. An old store has 0 there: USB.
   - Tests that failed before the fix (base code with the new tests): test_uikeys 10 failed, test_modekey_glue 15 failed.
   - test_uikeys `test_sideband3`: DIGI and FreeDV moved from the no-side list to the side table (the old assertion held the old rule, which the brief changes); a pack/restore round trip; an empty store gives none (USB); CW, AM, FM, APRS stay none, also under an all-LSB store.
   - test_modekey_glue: the test now mirrors UHSDR's codec order with `USE_FREEDV` (None, FreeDV, RTTY, BPSK); new block: DIGI USB the first time, DIGI on LSB noted, FreeDV starts on its own USB, RTTY and PSK on theirs, back to DIGI's LSB, restart restores DIGI and FreeDV on LSB, an empty store gives USB, CW/AM/FM/APRS keep no pick.
2. Docs, f6228a2e: CHANGELOG's Digital modes line (#203) names plain DIGI and how the MODE key's LSB/USB now acts in DIGI; README's known-bug sentence about plain DIGI removed. `development/hidden-settings.md` not changed: no setting hidden or removed.

## Which pick wins when the codec changes
The new codec's own pick, at every caller of `DigiStart`: RTTY -> none gives DIGI's pick, none -> FreeDV gives FreeDV's, and back to RTTY gives RTTY's. Each codec's pick is kept for it. RTTY and PSK behave as in #203 (test_modekey_glue's #203 block and test_modeset_glue pass unchanged).

## Behaviour change (as the brief foresaw)
In plain DIGI, LSB or USB from the MODE key's list (or the Modes row) on the other side now flips DIGI's side and stays in DIGI; on the side it has, it leaves for plain SSB. Before, either went to plain SSB.

## Findings for the coordinator (not changed)
- CAT DIGI with no side named (`Pmr171Cat_ModeApply`, `pmr171_cat_glue.c` 222-237) keeps whatever `ts.digi_lsb` held (for example RTTY's LSB), and the next `Pmr171ModeKey_Now` then notes that as DIGI's pick. Giving CAT DIGI's own pick instead would change test_modekey_glue's line-87 check ("the user's LSB above 10 MHz"), so it needs a decision.
- The band move in `pmr171_uikeys_glue.c` 276 sets `ts.digital_mode` without `DigiStart`; same effect for RTTY/PSK before this job and now for DIGI/FreeDV.
- FreeDV is compiled only without `IS_SMALL_BUILD` (`uhsdr_board_config.h` 119-127; the Makefile sets it for `BUILDFOR=F4-512KB`). Whether the PMR-171 image has FreeDV was not checked; public text names plain DIGI only.
- Plain DIGI's transmit: `tx_processor.c` has no DEMOD_DIGI branch without a codec except the DIGIQ audio source; not traced further.

## Defaults chosen
USB for DIGI and FreeDV until the first pick (the owner's rule). FreeDV's `DigiStart` branch under `#ifdef USE_FREEDV`, as the rest of the glue.

## Tests, on 963ca2bd (host, single binaries, no warnings)
test_uikeys 11124 checks 0 failed; test_modekey_glue ok; test_modeset_glue ok; test_settings 6433142 checks 0 failed. No full suite, no firmware build, no panelsim, no radio. f6228a2e is docs only.

## Dependencies, permissions
None added; no permission changes.

## Device steps (for the coordinator, receive only)
1. Build and flash; pick DIGI (DI-U); pick LSB from the MODE key: DI-L, still DIGI. Pick RTTY: RT-U. Pick DIGI: DI-L.
2. Power off and on in DIGI: DI-L.

## Next
Coordinator: build, flash and the device steps; decide the CAT finding.
