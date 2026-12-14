# mode-row-push report (14 Dec 2026)

Branch `mode-row-push` (main from d7d9bedf; fork worktree unchanged at 08566dd3, so nothing pushed there). App fix `0eb3f734`.

**The firmware already pushes the Mode row on every way the mode changes; no firmware change.** The row is not stored: `ST_R_MODE` reads `Pmr171ModeKey_Now()` live (`pmr171_uiapps_glue.c:442`), which depends only on `ts.dmod_mode`, `ts.digital_mode`, `pmr171_ft8_mode` and `pmr171_decoder` (`pmr171_modekey_glue.c:61-80`, `uk_mode_heard`/`uk_mode_of`, `uikeys.c:409-441`). `Pmr171Menu_PushPoll` (`pmr171_menu_glue.c:365-383`) hashes every row of the table, 4 rows each 10 ms (the existing rate limit, `:26-27`), and pushes SETTING with `OPROTO_SF_PUSHED` when a hash changes, to every port with `settings_on` (`pmr171_oproto_glue.c:686-694`; on after SET_GET, which the app sends at connect, `web/app.js:49`). So any path that moves those four variables gets the row pushed, whichever path it is.

**radio-check-14 item 4 (2) "no SETTING pushed" was the check script, not the radio.** Its raw log (`$CLAUDE_JOB_DIR/tmp/rc14/r4-raw.jsonl`, job 8d7d82b5) shows STATE_SET LSB out at t=14.807 and SETTING in at t=15.530, push seq 234, item 0x1031, flags 0x03 (NUMBER and PUSHED), value 0: pushed 0.72 s after the change. `rc14.py`'s `pushed()` didn't list it (the frame came in as the STATE_GET after it went out; why the list missed it was not traced). Item (3): the MODE press only opened the panel, the row stayed 1, so no push was due.

| Way the mode changes | Where | App learns the row, before and after |
|---|---|---|
| MODE key panel, mode tiles | `Pmr171ModeKey_Set`, `pmr171_modekey_glue.c:84` | pushed SETTING (poll), and STATE: unchanged |
| App's SET_VALUE on the row | `pmr171_uiapps_glue.c:953`, reply from `after()`, `pmr171_menu_glue.c:236` | the reply; no push to the same port, by design |
| App's STATE_SET, CAT | `Pmr171Cat_ModeApply`, `pmr171_cat_glue.c:217` | pushed SETTING (seen on the radio, above), and STATE |
| Memory recall, band memories, decoders' tune | not traced one by one | pushed SETTING: they can change the row only through the four variables above |

**Sideband on a digital row, from the code:** FT8, FT4, JS8, WSPR and Olivia exist only on USB (`uk_mode_of` needs base USB), so STATE_SET LSB there leaves the row for plain LSB, as radio-check-14 saw; `pmr171_ft8_mode` is not cleared by it, so going back to USB brings FT8 back. DIGI, RTTY, PSK31 and FreeDV keep their row on DIG-L (`Pmr171Cat_ModeApply` keeps `digital_mode` when already on DIGI). NavTex, DSC, Feld Hell, SSTV and WeFax follow the decoder, not the sideband (`uk_mode_heard`). App (`0eb3f734`): on the five USB-only rows Sideband shows USB and is disabled; elsewhere it flips as before. `strip.test.js` gains a case for each group; it fails before the fix (`S.USB_ONLY` missing).

**Gap found, not fixed (fork, for the coordinator):** `after()` marks a row seen for both ports, so a SET_VALUE from one link is never pushed to a second link that also has settings on. The second link learns a mode change only through STATE.

**Checks** on `0eb3f734`: `node --test web/test/` 290 of 290 pass; `node tools/page-load.js` pass. Firmware, builds, panelsim and swd: see Checks below.

**Radio rows for the coordinator:** (1) MODE key to FT4 at the radio, link open with SET_GET done: SETTING 0x1031 value 12 pushed; note how long after the key. (2) FT8, then Sideband in the app: disabled, shows USB. (3) RTTY, then DIG-L: the row stays RTTY.

## Checks
`tools/job-checks.sh` on 92561cd3 (code as 0eb3f734), started 22:47Z, stopped by me at 23:02Z for the call budget (wrapper 556237, then the run's own session 556239 with its make and test_packet, by group; ps -s 556239 empty): `make -C firmware check test` had not finished; 29 suites had printed ok, none FAIL. **Not run:** the rest of make test check, panelsim, swd pytest, both firmware builds. No firmware or fork file changed (fork at 08566dd3, as the base).

Next: run `tools/job-checks.sh` on this branch's last commit; then the fork gap above, as its own job.

## Part 2: a change over one link reaches the other links
- Fork `1a356e841`: `after()` (`pmr171_menu_glue.c`) no longer marks a changed row seen for everyone. It puts the row on an owed list with the asking port (`Pmr171Oproto_AskPort()`, the port's SET_VALUE, SET_STEP or new for SET_TEXT). `Pmr171Menu_PushPoll` sends owed rows first, within the same 4-a-pass rate, as SETTING with `OPROTO_SF_PUSHED` to every port reading settings except the asker (`push_but`, `pmr171_oproto_glue.c`). This matches how the radio's own changes go out, and the asker still learns from its reply. With a full list (8 rows), the scan pushes to every port, the asker too.
- Main `f8984b25`: `mw_reply_seen`, `mw_owed_peek` and `mw_owed_drop` (`firmware/menuwalk`), with a two-link case in `test_menuwalk.c`: a set from A reaches B and not A; the radio's own change reaches both; A then B before a scan, A gets B's; asker unknown, both; list full.
- Checks: test_menuwalk ok and test_setstate_glue ok (compiles the link glue) on f8984b25 + 1a356e841. `tools/build-uhsdr.sh firmware-pmr171` rc 0, 36 warnings, 0 errors, bank 1 75412 B free, its post-build checks passed. Left for the merge check: make test check, panelsim, the rx build, pytest.
- Radio row: two links (USB and Bluetooth) with settings read; set the Mode row from one link and watch for SETTING 0x1031 with flags 0x03 on the other, and no push on the first.
