# pwr-watts: one power setting in watts, drive from the power table (16 Dec 2026)

Brief: `~/.local/state/openpmr/briefs/pwr-watts.md`; design: `docs/reports/power-watts.md` §1, §5 job 7. Branch `pwr-watts` stacks #53 (`pwr-table`, base 7b9df51c) and #50 (`cap-80m`, merged at 34b5ba7b: 10 commits, no conflicts). It holds both until they merge.

## Done
- 34b5ba7b: `origin/cap-80m` merged (10 commits, no conflicts). b4b45dde scales three of `test_pwrtab`'s expected factors by `eepromcal_drive_cap` (a change to existing tests, for the coordinator) and carries `test_watts` by mistake, so it compiles only with 12b443ac.
- 12b443ac, `firmware/pwrtab`: `pwrtab_tx_factor`, the drive for the setting: 0 ("steps") the user's step; no row the step; else `pwrtab_drive`'s factor, never past the slot's top (Q1), the user's step where not measured (Q2); falling table, out of range or no factor refused; between bands never over the neighbour. Every factor goes through `eepromcal_hfp_factor` (0.55 ceiling, 80 m cap). `pwrtab_loop_target_w`: the 28 MHz FM loop's target, the table's carrier, at most 20 W; off or not measured, step x 20 / 25.
- 835616eb, radio side: store 964 `EEPROM_PMR171_PWR_W` (0.1 W); `Pmr171EepromCal_TxFactor` (mode kind from `ts.dmod_mode`) in `SetBandPowerFactor` and `MoveFactor`; `txc_fmpl_step_w` takes a watts target; row "Power in watts", 0 "steps" or 1-50 W in 0.5 W, 0.5 W refused ("1 W at least, or steps").
- 4cb23160, 43cd442c, 5c58cb13: the row beside the power table rows, help in three lines, "Point watts" help in tenths (#53 review point 1); `test_fmapp` first unused 965; `test_settings` pins store 964; `docs/settings-app.md` §1.
- Tests that failed before (round 1): `test_watts` in `test_pwrtab` (every slot with a row, variants 2 and 3: table drive, top, 80 m cap, unmeasured, 0, neighbour, refusals, SSB and AM, loop target). Mutations of pwrtab.c: setting ignored 298 failures, neighbour rule dropped 1, loop target ignoring the setting 3, refused drive passed 2.
- Earlier rounds: host binaries and the rows check passed on 43cd442c, 27ae44bb and f3251493; builds rc 0, bank 1 under the floor before #64 (63824 B free on 43cd442c, 62912 B on f3251493). Bytes this job adds: not measured (a build of 34b5ba7b would settle it).

## Choices (mine, for review)
- Default 0, "steps": nothing changes until the owner sets watts. With watts set, every band runs on its step until its table is typed in, since no band is measured today.
- Every point with the setting on: the user's step as the fallback (Q2), also for the 3 slots with no drive row.
- The FM loop's target is held to 20 W (the stock's at step 25) and to the table's top.

## Not built (open points)
- The trim (±1 dB from the scaled meter) is not built. `power-watts.md` §2 has the scaled meter reading about 1 W at 23-25 W real at the default scale, and tx-plan rows 5-9 have not been done, so a trim from that meter would push the drive toward +1 dB. It waits for those rows.
- The on-screen text for Q1 ("14 W MAX") and Q2 ("STEP n, NOT MEASURED") is not built. `pwrtab_drive_t` carries what it needs (`st`, `top_dw`, `measured`).
- Review point 3 on #53 is not done: the web backup covers one point (point 2: second round).
- V/UHF cap: `TxFactor` returns 0 off the HF path, as `HfFactor` did, so V/UHF keeps UHSDR's factor at its lowest level. The glue is not host-tested, so no test covers this.

## Radio rows (the owner there, every key-up with the owner's OK; for the runner)
1. Flash this branch's image, with the stock backup at hand.
2. 40 m: type in the 40 m slot's points from a step sitting (pa-safety §3 A) through "Power table band/point", "Point step" and "Point watts".
3. 40 m FM, "Power in watts" 5 W: key up, read the owner's meter. Pass is 4.5-5.5 W.  Then the same at 10 W (pass 9-11 W) and 20 W (pass 18-22 W).
4. 20 W on each band that has its table, FM: within 10 %. A band whose top is under 20 W gives its top (Q1). On 80 m the cap holds.
5. A band with no table, 20 W set: the step's power, as today.
6. Settings, "Power in watts" 21 W: refused, the note "20 W MAX UNTIL SUPPLY CURRENT IS READ" whole on the bottom line (no key-up).

## Docs made out of date
- `power-watts.md` §1 (store id 964 used; the trim not built; §4's hold now built, at 20 W); `pwr-table.md` Next (review point 1 done).

## Second round (brief pwr-watts-2)
- 4f283336, #53 point 2: `pwrtab_edit_open`/`pwrtab_edit_set` save a point's step and watts together as one u16; a half alone is held, step 0 empties the point. Test `test_edit` (27ae44bb); mutation (each half written at once): 5 failures.
- A stale drive at key-up: none found. `RadioManagement_SwitchTxRx` calls `SetPowerLevel` on every switch to TX (`radio_management.c:1701`, after `Pmr171TxCarrier_Key`), reading mode and dial then; TX audio stays muted until after it. Checked by reading; `test_keyup_after_change` shows each state's drive.

## Review round (brief fix-66, review-66)
Commit f3251493 (code and tests). Each test below failed with its fix taken out of a scratch copy of `pwrtab.c` (21 failures), passes with it.
- Finding 1 (blocked merging): `pwrtab_tx_factor_cap` takes a step asked for (`cap_step`, 0 none); the drive is the lower of the setting's and that step's (slot and neighbour), and the 28 MHz loop's target the lower of both (`drive_t.lower`). The asked step's factor not known: refused. `radio_management.c` sets `pmr171_cap_now` with the step in effect when a tune with its own level is keyed or keying (SWR sweep, tuner, the user's tune power; `RadioManagement_Tuning`, since `ts.tune` takes `RadioManagement_Tune`'s result only after the key-up) or `Pmr171TxProtect_Stepped()` (the temperature step-down). Test `test_lower`, a row per path. `test_watts`'s "whatever the user's step" now says it holds only while no lower level is asked for.
- Finding 2: AM's hold at step 2 (`max_am_power`) is the cap in AM with watts set too. Held until the owner says whether Q3's AM rule (peak, carrier a quarter) lifts it.
- Finding 3: `drive_x10000` per kind in the model table: SSB, digital (DEMOD_DIGI) and TUNE 8438 (0.875 / 1.037, from tx-power-b, not measured on air here), FM, AM and CW 10000. CW is unchanged until `cw-drive-2` and runs under the set figure (9.3 W against FM's 23 W at one step). A band not measured keeps the step, no ratio. `test_keyup_after_change` now expects SSB at 0.8438 x FM. Test `test_kinds_and_notes`.
- Note 5: after `factor_at`, the factor is held to the top step's (made-up B row above its top: 0.4840, the top's).
- Note 6: a stored 0.1-0.9 W is refused at key-up (`Pmr171EepromCal_PwrWBad`, reason TXPR_BAD_SETTING), and the strip says "NO TX: POWER IN WATTS UNDER 1 W / SET 1-50 W OR STEPS". Refusing fails safe: read as steps, it would key at the hidden step, up to 25. Glue only: no host test.
- Note 7: a neighbour whose table is refused is compared with its step's factor (test in `test_kinds_and_notes`).
- Note 8: no glue host test (the glue isn't built on the host; a new harness).
- Also: `test_vupower`'s stub still named `Pmr171EepromCal_HfFactor`, while the cut-out calls `Pmr171EepromCal_TxFactor`: stub updated (not run at 8a532fc4).
- Not known: whether TUNE in CW mode drives as SSB's 1.037 (tx-power-b names TUNE without its mode); the ratio only lowers the drive.
- Tests on f3251493: test_pwrtab, test_vupower, test_txchain pass.
- Radio rows to add: 7. 40 m USB, 20 W set, a steady tone: PEP on the owner's meter within 10 %. 8. 40 m CW, 20 W set: record the watts (expected under 20 W until cw-drive-2). 9. TUNE with 20 W set and the tune power at step 1: step 1's watts, not 20 W.

## Round 2 (brief fix-66-2: review-protect findings 1-4)
- 90073741: `origin/watt-protect` (#61, holds #48) merged, 38 commits, 6 files in conflict, by hand with rerere off. Kept #61's one `ST_R_WATT` (always on) and #48's `ST_R_PA_TEMP`, added only `ST_R_PWR_W` and its setter; `EEPROM_PA_TEMP_LIMIT` 878, `EEPROM_FIRST_UNUSED` 965 (964 + 1), `test_fmapp` 965, `test_settings` TX rows 17 and key 964 let through, `settings-app.md` both rows.
- a14d6ab0: `origin/fm-10m` (#36) merged, 15 commits, 3 files in conflict (`txcarrier.h`, `pmr171_txcarrier_glue.c`, `test_meters.c`: both blocks kept). Finding 1: the loop runs `txc_fmpl_held_w` = `txc_fmpl_step_w` toward the watts target under `txc_fmpl_cap`; in steps it equals fm-10m's `txc_fmpl_held`. Cap step with watts set: `pwrtab_loop_cap_step`, the drive's step rounded up (my choice over the slot's top: the closer bound), at most the top, with a lower level asked for never above it. Tests: `test_txc_glue` (watts 2 W and 20 W, step set 1 and 25, a blind meter: P stops at the cap) and `test_pwrtab` (cap step, off, lower, not measured, 50 W). Not run against the uncapped code.
- 857aaaba, finding 4 (Q10): `txpr_pwr_w_refused` and `txpr_watt_refused`; power equal to the limit is taken, steps never checked. Notes: "30 W is over the 21 W limit", "15 W is under the 20.5 W power". The Settings page shows the note on its bottom line (amber, as other refusals); the link's SET_VALUE/SET_STEP get ERROR 3 (`Pmr171UiApps_RowSetLink`, no text); the UHSDR menu and the PA panel keep the old value silently. How the web app shows ERROR 3: not checked. Test `test_q10` in `test_txprotect` (new functions: no build before).
- 637172a9, finding 3: `txpr_step_w` gives the level itself on the step-down's first tick and on its release when watts are set, so the glue calls `RadioManagement_SetPowerLevel` and `pmr171_cap_now` is set, then cleared. Test `test_step_watts` (`txpr_step` keeps it, before). The glue call is not host-tested (no harness for `pmr171_txprotect_glue.c`).
- Not done (not this job): Q9's 20 W hold, finding 5's margin, #48's 70 °C help text.
- Tests on 637172a9: test_settings 6434664 checks 0 failed, test_fmapp, test_txcarrier, test_pwrtab, test_txc_glue, test_meters, test_txprotect ok; settings-rows-check 0 failing.
- Build `firmware-pmr171` on 637172a9: rc 0, 0 errors, 36 warnings, flash guard 59 checks 0 failed; layout FAIL, bank 1 60752 B free, under the 65536 floor until #64 merges.

## Round 3 (fix-66-3, traced) and round 4 (fix-66-4, built)
- Correction to round 2: the UHSDR menu has no power-in-watts or watt-protection row (`ua_menu_rows`, `uiapps.c:30`), so Q10 can't be reached there.
- ad6967b7, Q10: `Pmr171UiApps_RowSetLink` keeps the refusal's words and reason until `Pmr171UiApps_LinkWhy` takes them (1 power in watts over the watt protection, 2 the protection under the power). The PA panel's "Watt protection" shows the words on its key line (`st.msg`); the link's ERROR 3 to SET_VALUE and SET_STEP carries the reason as detail (`send_error_why`; taken before each set, so no stale reason). ERROR's one byte can't carry the figures. d8b050cc: `protocol.md` names details 1 and 2. Web: `settings.js` `set`/`step` map them, `errorText` shows them (test in `settings.test.js`). #77 needs the same map (`setWhy`) where it fills `#set-why`.
- ad6967b7, Q2: with watts set, a band not measured shows "STEP n, NOT MEASURED" on the strip and on the PA panel's power row (`mv_fmt_unmeasured`, `test_mainview`). n is the step in use, after the temperature step-down; the choice is in one place, `Pmr171EepromCal_PwrUnmeasuredStep` (`PowerStepSet()` there flips it to the set step). It works out the drive afresh (`tx_factor`, split from `TxFactor`, cap 0). Glue: no host test.
- Goal 3, the loop-cap tests against uncapped scratch copies: M1 `txc_fmpl_held_w` without its cap, 6 `test_txc_glue` failures; M2 the glue's cap step at 25, 6; M3 `pwrtab_loop_cap_step` always 25, 4 `test_pwrtab` failures. The unchanged copy passes. No test change needed.
- Tests on ad6967b7: test_mainview, test_setstate_glue, test_linkkeys_glue, test_send_glue ok; settings-rows-check 0 failing; node web/test 303 pass, 0 fail.
- Build `firmware-pmr171` on d8b050cc (code as ad6967b7): rc 0, 0 errors, 36 warnings, flash guard 59 checks 0 failed; layout FAIL, bank 1 60152 B free (600 B under round 2's 60752), under the 65536 floor until #64 merges.

## Round 5 (pwr-hold-20: the owner's answers of 16 Dec: the 20 W hold yes, AM lifted in watts yes, 21 W protection stays)
- bc8e6e54, the hold: `hold_dw` 200 (0.1 W) and `hold_until_current` 1 in the PMR-171's `pwrtab` model row, the fuse reason in its comment; `PWRTAB_CURRENT_READ` 0 (no sensor, no reading: Q8), so nothing lifts it. The glue now calls `pwrtab_tx_factor_held`: the set figure at most the hold, so a figure stored over it runs at 20 W; `hold_step` (the slot's step at its 20 W point) keeps the 28 MHz loop's cap step at or under that point (rounded down there, up under it as before). The "Power in watts" row refuses more with "20 W MAX UNTIL SUPPLY CURRENT IS READ" (`pwrtab_hold_refused`, built from `hold_dw`: 30 W gives "30 W MAX ..."), before Q10's check. The link: ERROR 3 with detail 0 (a detail 3 needs `protocol.md` and the web app: not done). Its fit on the Settings page's bottom line (F11): not checked.
- bc8e6e54, AM: `pwrtab_am_hold_step` gives the step-2 cap in steps only, `radio_management.c` takes it through `Pmr171EepromCal_AmHoldStep`. In watts AM reads the table at a quarter of the set peak (20 W set: the 5 W point's drive); a tune and the temperature step-down still win (`pmr171_cap_now`); a band not measured still runs on `st`, held at AM's step 2.
- Tests that failed before (mutants of a scratch `pwrtab.c`; the unchanged copy 0 failures): set figure not held 449 (`test_hold`), loop cap past the 20 W point 112, a reading not lifting the hold 30, AM's hold kept in watts 3 (`test_am_watts`). No existing test changed. `radio_management.c` and the glue: no host test.
- Not held: steps mode, and a band not measured in watts (Q2, the user's step). Today a step keys at whatever it gives: step 25 gave 22-27 W on FM on 80, 60, 40 and 17 m (`power-watts.md` §2), 80 m under cap-80m's scale. Proposal for the owner, not built: (a) a measured band: the step capped at its table's 20 W point, rounded down, the strip showing it; (b) a band not measured: a model-table step ceiling, the highest step under 20 W on every band in a measured run. Which step that is: not known here (`power-run-16dec.md` holds the readings; not read for this job).
- The watt protection's default stays 21 W: no change. Brief against the code: `PMR171_BUILD_WAIT` is not in `tools/build-uhsdr.sh`; it waits 25 min on the lock itself (`flock -w 1500`).
- Tests on bc8e6e54: test_pwrtab ok; settings-rows-check 0 failing. No other host binary builds a changed file.
- Build `firmware-pmr171` on bc8e6e54: rc 0, 0 errors, 36 warnings, flash guard 59 checks 0 failed; layout FAIL, bank 1 59376 B free (776 B under round 4's 60152), under the 65536 floor until #64 merges.

## Next
- The owner: the steps-mode and not-measured hold (proposal above); channels and CAT (review-66 finding 10); finding 5's margin.
