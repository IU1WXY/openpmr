# sb-poweroff: a mode's sideband pick survives a power-off

Brief `~/.local/state/openpmr/briefs/sb-poweroff.md`, branch `sb-poweroff` from master 3760ca18. No radio, no SWD.

## Overlap
PR #97 (`cw-r-cat`) and #98 (`chan-recall-mode`) don't fix this: neither touches `pmr171_modekey_glue.c`, `uikeys` or the settings store.

## Cause
`uhsdr/mchf-eclipse/drivers/pmr171/pmr171_modekey_glue.c:26`: `static uint8_t sb_mem[UK_MODES]`, each mode's last sideband (0 none, 1 USB, 2 LSB), is RAM only. RTTY and PSK take their side from it (`sb_start`, `Pmr171ModeKey_DigiStart`), FT8, FT4, JS8, WSPR, Olivia, NavTex, DSC, Feld Hell, SSTV and WeFax too (`Pmr171ModeKey_Set`). `ts.digi_lsb` isn't in the settings table either (`ui_configuration.c`), so a start in RTTY or PSK comes back on USB.

## Done
1. Test first (commit below): `firmware/test/test_modekey_glue.c`, save, a simulated restart, restore.

## Next
The fix: `uk_sb_keep`/`uk_sb_restore` in `firmware/uikeys`, saved in three store ids, `Pmr171ModeKey_SbLoad` after the settings load.
