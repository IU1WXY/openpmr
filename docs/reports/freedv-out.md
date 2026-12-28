# No FreeDV on the radio (freedv-out)

Running record, 28 Dec 2026. Brief: `docs/briefs/freedv-out.md`. Branch `freedv-out`, from `master` 10426a874.
State: the firmware cut and the host tests are done but for `test_t9`, which fails 102 checks. The object comparison, panelsim, the app and the words are not done. 

## Done
| Item | Commit | Evidence |
|---|---|---|
| The firmware without FreeDV: modem, screen, MODE-hold panel, settings rows, TX path, build flags | a77842068 | `armsyn.sh`: 702 files, 0 with errors, on 82230c476 |
| The host tests' build without FreeDV: `test_fdv700`, `test_send_glue_fdv`, `test_fdvframe`, `test_fdvair`, `test_fdv` out; `test_voicelim` without its codec part (455,714 checks), every other mode's kept; `test_romtab` (6,349) and its data file generated anew, the same 1,919 words | "Host tests: ..." | each run passed |
| `test_pttend`, from `test_fdvtail`'s rows that were not about FreeDV: whoever holds the PTT, a release, a stop, a lost link, a refusal, CAT's power off and the TX timer, in DIGI, USB and CW. The same test on 10426a874's sources, with `USE_FREEDV` on, ends every over at the same ms | the same | 0 lines differ |
| Every other test that names FreeDV: 23 built and passed, among them `test_uikeys` (the Modes list has every mode once and not number 9), `test_settings` ("Mode" steps 8 to 10 and back, no FreeDV row) and `test_txchain` (codec 1 refused with crypt on as RTTY is, keyed without) | "Tests: ..." | each run passed |
| The sources nothing links: `drivers/freedv`, `freedv_uhsdr.*`, `freedv_test_data.c`, `pmr171_fdv*` | 82230c476 | the same run |

## What used it (brief 1)
- The datac modem (`firmware/datac`) and `ldpc16` use `firmware/third_party/codec2`, not `drivers/freedv`. The submodule stays.
- The noise reduction shared FreeDV's buffer (`mmb`) and its `COMP` type: both are now in `audio_nr.h`. By the declarations `mmb` goes from 10,368 to 8,192 bytes; the four noise-reduction buffers are the same size.
- `pmr171_romtab` built three FreeDV tables at start (`hanning`, `gt_alpha5_root`, the 700D Q filter). They are out, and `test_romtab --emit` matches the data file. Its count of free words between the tables is 18, not 19: one 89-word table went.
- `firmware/fsk` is our own code and stays.

## Numbers kept
- `DigitalMode_Gone1` = 1, `UK_MD_FDV` = 9 and `ARENA_FREEDV` keep their places. RTTY and BPSK keep 2 and 3.
- Refusal 75 stays in the table; nothing sends it. Store id 562 and link items 4102 and 4103 are never to be used again. Id 562 is not yet in `NEVER` in `tools/check-store-ids.py`.
- "Mode" choice 9 is named "-". `st_step` steps over it, and setting it is refused through `Pmr171ModeKey_Set`.

## A radio left in FreeDV
`fdv_gone()` in `pmr171_modekey_glue.c` runs at the end of the settings load, after both VFOs' band memories are read. A start-up mode or band memory in FreeDV becomes LSB if FreeDV's kept sideband pick was LSB, else USB. `test_modekey_glue` runs it for each side, each start-up codec and both VFOs' band memories: nothing else moves and nothing is keyed.
A channel record holds a stock CAT mode, and `set_cat_mode` starts plain DIGI for a DIGI one, so no channel path to FreeDV was found there. The channel tests have not been run.

## For the TX review (xhigh)
- `radio_management.c`: the three FreeDV tail blocks in and around `RadioManagement_HandlePttOnOff`, `tail_on` and `RadioManagement_TailOn` are out. `RadioManagement_LettingGo` is now only "release asked for, not yet taken". `Released`, `TailStop` and `TailLinkGone` stay, for the closing tone and stops.
- `radio_management.c` key-up checks: the 700D check is out, and the crypt check always passes `PMR171_CRYPT_NO_DIGI`. `RadioManagement_IsTxAtZeroIF` lost its FreeDV term.
- `tx_processor.c`: the FreeDV case, its function and its lines in `TxProcessor_SoundClear` are out.
- `pmr171_vox_glue.c` `.ending` is 0; `pmr171_oproto_glue.c` no longer asks `TailOn` for `own`.
- `ts.digital_mode` 1 has no case in the TX processor. The digital-mode menu row and `UiAction_ChangeDigitalMode` step past it.

- Seen while testing, the same on 10426a874: the app's PTT on, sent in the same pass as another holder's release, does not hold the over: TX ends, and that PTT keys nothing (`test_pttend`'s first form of the check). Not changed here.
- 40dc91371 was pushed with 4 checks of the new `test_pttend` failing: the checks were wrong (the base failed the same 4), and the commit after it mends them.

## Flash and RAM (layout check)
| | Before | After |
|---|---|---|
| Flash | waits for the build | waits for the build |
| RAM | waits for the build | waits for the build |

## Not done
- `test_t9`; the test of "Mode" set to 9; the object comparison for the TX paths. The full host suite has not run (the merge-check queue does).
- `tools/panelsim`, `tools/modem-hosts`, `tools/freedv`, `tools/mockup-shot.js`, `tools/settings-rows-check.py`, `tools/legacy-symbols.txt`.
- The app; `development/hidden-settings.md`; manual, README, known issues, protocol, roadmap.
- Other boards' project files (`.cproject`, `.project`, embitz) still list the removed sources.
- The firmware build is not queued: the coordinator does that. The pull request is not open.

## Next, in this order
1 and 2: done (see Done).
3: done but `test_t9`: 102 checks fail on 67b741d4d, the first at line 41 (`t9_merge_count == n`). The cause is not known: look first at what the cut changed in the T9 list and at how its merge table is generated. `test_datac` passed (149). 4: done but the refusal of "Mode" set to 9 (`mk_set` in `pmr171_modekey_glue.c`; no test cuts it out yet).
5. Compare the TX objects per function against 10426a874 (`git archive` it into a new folder), compiled with armsyn's own lines.
6. The app: ask `SET_DESC` for `O.MODE_ROW` from choice 9 on connecting. Hide FreeDV in the strip only when the radio names that choice something else; an older radio names it "FreeDV", and one that gives no answer keeps it. Leave "-" out of the settings page's list. Regenerate `web/settings-table.js`; keep the old-version rows in `web/test/fixtures/settings-words.json`. This needs no new capability bit.
7. Panelsim stand-ins and scenes, the other tools, then the words. FREEDV in `web/spots.js` names other stations' spots: leave it.
8. `armsyn.sh` with 0 errors, then a draft pull request, and hand back for the build and the TX review.
