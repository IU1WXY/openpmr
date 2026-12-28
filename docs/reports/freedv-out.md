# No FreeDV on the radio (freedv-out)

Running record, 28 Dec 2026. Brief: `docs/briefs/freedv-out.md`. Branch `freedv-out`, from `master` 10426a874.
State: the firmware cut is done and passes the ARM syntax check. The host tests, panelsim, the app and the words are not done. No host test has been run on this branch, and `make test` will not build until step 1 of Next.

## Done
| Item | Commit | Evidence |
|---|---|---|
| The firmware without FreeDV: modem, screen, MODE-hold panel, settings rows, TX path, build flags | a77842068 | `armsyn.sh`: 702 files, 0 with errors, on 82230c476 |
| The sources nothing links: `drivers/freedv`, `freedv_uhsdr.*`, `freedv_test_data.c`, `pmr171_fdv*` | 82230c476 | the same run |

## What used it (brief 1)
- The datac modem (`firmware/datac`) and `ldpc16` use `firmware/third_party/codec2`, not `drivers/freedv`. The submodule stays.
- The noise reduction shared FreeDV's buffer (`mmb`) and its `COMP` type: both are now in `audio_nr.h`. By the declarations `mmb` goes from 10,368 to 8,192 bytes; the four noise-reduction buffers are the same size.
- `pmr171_romtab` built three FreeDV tables at start (`hanning`, `gt_alpha5_root`, the 700D Q filter). They are out, and `romtab_half` was cut to match. `test_romtab --emit` has not confirmed it yet.
- `firmware/fsk` is our own code and stays.

## Numbers kept
- `DigitalMode_Gone1` = 1, `UK_MD_FDV` = 9 and `ARENA_FREEDV` keep their places. RTTY and BPSK keep 2 and 3.
- Refusal 75 stays in the table; nothing sends it. Store id 562 and link items 4102 and 4103 are never to be used again. Id 562 is not yet in `NEVER` in `tools/check-store-ids.py`.
- "Mode" choice 9 is named "-". `st_step` steps over it, and setting it is refused through `Pmr171ModeKey_Set`.

## A radio left in FreeDV
`fdv_gone()` in `pmr171_modekey_glue.c` runs at the end of the settings load, after both VFOs' band memories are read. A start-up mode or band memory in FreeDV becomes LSB if FreeDV's kept sideband pick was LSB, else USB. No test yet.
A channel record holds a stock CAT mode, and `set_cat_mode` starts plain DIGI for a DIGI one, so no channel path to FreeDV was found there. The channel tests have not been run.

## For the TX review (xhigh)
- `radio_management.c`: the three FreeDV tail blocks in and around `RadioManagement_HandlePttOnOff`, `tail_on` and `RadioManagement_TailOn` are out. `RadioManagement_LettingGo` is now only "release asked for, not yet taken". `Released`, `TailStop` and `TailLinkGone` stay, for the closing tone and stops.
- `radio_management.c` key-up checks: the 700D check is out, and the crypt check always passes `PMR171_CRYPT_NO_DIGI`. `RadioManagement_IsTxAtZeroIF` lost its FreeDV term.
- `tx_processor.c`: the FreeDV case, its function and its lines in `TxProcessor_SoundClear` are out.
- `pmr171_vox_glue.c` `.ending` is 0; `pmr171_oproto_glue.c` no longer asks `TailOn` for `own`.
- `ts.digital_mode` 1 has no case in the TX processor. The digital-mode menu row and `UiAction_ChangeDigitalMode` step past it.

## Flash and RAM (layout check)
| | Before | After |
|---|---|---|
| Flash | waits for the build | waits for the build |
| RAM | waits for the build | waits for the build |

## Not done
- Host tests and `firmware/Makefile`; the new tests of brief 4; the object comparison for the TX paths.
- `tools/panelsim`, `tools/modem-hosts`, `tools/freedv`, `tools/mockup-shot.js`, `tools/settings-rows-check.py`, `tools/legacy-symbols.txt`.
- The app; `development/hidden-settings.md`; manual, README, known issues, protocol, roadmap.
- Other boards' project files (`.cproject`, `.project`, embitz) still list the removed sources.
- The firmware build is not queued: the coordinator does that. The pull request is not open.

## Next, in this order
1. `firmware/Makefile`: remove the rules and `test:` lines for `test_fdv700`, `test_send_glue_fdv`, `test_fdvframe`, `test_fdvtail`, `test_fdvair` and `test_fdv`, with their files under `firmware/test`. Before removing `F7D`, `F7D_O` and `FFR_RB`, grep for other users. Keep `H7SIN_O` for `test_armsin`.
2. `test_voicelim`: take the FreeDV codec part out and keep every other mode's assertion. In `build/romtab_plain.c`, drop `rn.h` and `hanning.h`; then `make run-romtab` must match the data file.
3. Build and run each test that names FreeDV (`git grep -liE 'freedv|fdv' -- firmware/test`), then those cutting code from the changed files (`test_vox_glue`, `test_pttover`, `test_vfoctl_glue`, `test_digsend`, `test_txchain`, `test_t9`).
4. New tests: `fdv_gone` with each side, both VFOs, and RTTY and PSK untouched; "Mode" stepped 8 to 10 and back; "Mode" set to 9 refused with nothing changed; no `UK_MD_FDV` in the Modes list.
5. Compare the TX objects per function against 10426a874 (`git archive` it into a new folder), compiled with armsyn's own lines.
6. The app: ask `SET_DESC` for `O.MODE_ROW` from choice 9 on connecting. Hide FreeDV in the strip only when the radio names that choice something else; an older radio names it "FreeDV", and one that gives no answer keeps it. Leave "-" out of the settings page's list. Regenerate `web/settings-table.js`; keep the old-version rows in `web/test/fixtures/settings-words.json`. This needs no new capability bit.
7. Panelsim stand-ins and scenes, the other tools, then the words. FREEDV in `web/spots.js` names other stations' spots: leave it.
8. `armsyn.sh` with 0 errors, then a draft pull request, and hand back for the build and the TX review.
