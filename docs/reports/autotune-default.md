# autotune-default: "Auto tune at SWR" on by default at 2.0

Brief: `autotune-default` (17 Dec 2026). The owner said yes (17 Dec 2026, about 21:50 UTC). Branch `autotune-default`.

## What changed
- Setting 567 (EEPROM_PMR171_TUNER_AUTO, "Auto tune at SWR"): the default is now 20 (SWR 2.0) instead of 14 (off). The stored value is SWR x10; 14 is still "off" and the range 14-80 is unchanged.
- The default lives in two places, both changed: `pmr171_tuner_glue.c` (the variable's start value) and `ui_configuration.c` (the store's default). A new `PMR171_TUNER_AUTO_DEFAULT 20u` in `pmr171_tuner_glue.h` feeds both. Comments in the glue header and `ui_configuration.h` updated.
- Help text in `firmware/settings/settings.c`: "2.0 by default. The tuner tunes when the SWR goes above this, once it is on. Off: never."
- CHANGELOG line under "Transmit and protection".

## Not changed, on purpose
- "Antenna tuner" (566) stays off by default. Auto tune acts only once the tuner is on, so nothing tunes until a user turns the tuner on.
- The tuner library's own default (`TUN_AUTO_OFF`, `firmware/tuner/tuner.c`, checked by `test_tuner.c` "defaults") stays: the glue overwrites `auto_x100` from the setting (`pmr171_tuner_glue.c:178`), so the library default is not what the radio uses.
- Searched for other places that state the default: `tools/settings-rows-check.py` (names the row only), `tools/panelsim` (lists the row, holds no default), `firmware/test/test_settings.c` (range 14-80 only), `development/hidden-settings.md` (the row is not hidden). None needed a change. Older reports (`docs/reports/tuner-plan.md`, `settings-g89.md`) and `docs/status-archive.md` record the earlier "off by default" as history and are left alone. No manual text names it.

## A radio that already holds a value for 567
`UiReadSettingEEPROM_UInt8` (`ui_configuration.c`) keeps a stored value that is in range 14-80, so such a radio keeps it (a saved "off" stays off). Only a radio with no stored 567, or one out of range, or after a reset to defaults, gets 2.0. No migration added.

## Checks
- `tools/build-uhsdr.sh firmware-pmr171`: exit 0.
- `make -C firmware check` part ran in the first `check test` run: settings-rows-check 0 failing, the other checks ok (that run was cut off by my own timeout in the test part).
- The full `test` target was started again and stopped by me: it sat in `test_flash_store` (unrelated) for over 10 minutes on the shared machine; it had passed `test_fwwriter`, `test_ft2` and earlier with 0 failures. Not a full run.
- The tests the change touches, built and run on commit 4fdd9351 (code unchanged since the first commit): test_settings 6433141 checks, 0 failed; test_tuner 942 checks, 0 failed; test_menuwalk ok; test_tune ok; test_uiapps 67780 checks, 0 failed.
- No test sets the default of 567 (they check the range 14-80); none was added: the default is in `ui_configuration.c`, which no host test builds.
- Not run: the full host suite (merge-check queue), the radio.
