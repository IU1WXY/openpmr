# tuner-hidden: the tuner's "auto" row hidden

Brief `docs/briefs/tuner-hidden.md`. Owner's yes, 16 Dec 2026: hide "Auto tune at SWR" (id 567), keep "Tuner time limit" (569) and "Tuner readings" (570).

## Done
- Row 567 set to `ST_M_NONE` in `firmware/settings/settings.c`, as the CW threshold row was (decoders-own). Store id and stored value stay; the glue still reads and writes it.
- Tests updated for 5 hidden rows, not 4: `test_settings.c` (count and the allowed ids), `test_menuwalk.c`, `test_uiapps.c`.
- `development/hidden-settings.md`: a new section with the owner's reason (the stock has no such row).
- `tools/settings-rows-check.py`: passes (0 failing). The web app's `web/settings.js` only maps stock names to ids on import; left as it is.

## Not checked
- Host tests (`flock ... tools/capped.sh make -s -C firmware check test`, log `build/tuner-hidden-tests.log`) had not finished when this job ran out of calls (the machine was loaded; an earlier unlocked run was stopped by me). Status: NOT KNOWN. The next step is to run them and read the last line.
- No `uhsdr/` code changed, so no image build and no txtick run were done. Firmware under `firmware/settings` is linked into the image, so a build is worth one run before merge.
- Whether a stored non-off value for 567 still acts once tunes are allowed, with the row hidden: not checked.

## Next
Run the host tests under the build lock and read the last line; fix any count I missed.
