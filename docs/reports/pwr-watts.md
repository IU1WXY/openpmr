# pwr-watts: one power setting in watts, drive from the power table (16 Dec 2026)

Brief: `~/.local/state/openpmr/briefs/pwr-watts.md`; design: `docs/reports/power-watts.md` §1, §5 job 7. Branch `pwr-watts` stacks #53 (`pwr-table`, base 7b9df51c) and #50 (`cap-80m`, merged at 34b5ba7b: 10 commits, no conflicts). It holds both until they merge.

## Done
- 34b5ba7b: `origin/cap-80m` merged. After it, three of `test_pwrtab`'s old assertions failed (cap-80m scales the 80 m slot's factor inside `eepromcal_hfp_factor`, which pwrtab reads). b4b45dde multiplies those three expected factors by `eepromcal_drive_cap`: a change to existing tests, for the coordinator to check. That commit also carries the new `test_watts` by mistake, so it compiles only with 12b443ac.
- 12b443ac, `firmware/pwrtab`:
  - `pwrtab_tx_factor`: the drive factor for the setting. With the setting at 0 ("steps"), the user's step, as before. A slot with no table row: the step. Otherwise `pwrtab_drive`'s factor: OK and MAX never go past the slot's top (Q1); a slot not measured uses the user's step (Q2). A falling table, a figure out of range or no factor: refused. Between bands it never gives more than the neighbour slot's drive for the same setting (tx-vu-3's rule). Every factor comes from `eepromcal_hfp_factor`, so the 0.55 ceiling and cap-80m's 80 m cap hold.
  - `pwrtab_loop_target_w`: the target for the 28 MHz FM loop. It is the carrier the table gives for the setting, never above the stock's own 20 W target at step 25. With the setting off, or the band not measured, it is the step's target (step x 20 / 25), as today.
- 835616eb, the radio side:
  - Store id 964 (`EEPROM_PMR171_PWR_W`, `EEPROM_FIRST_UNUSED` 965), `pmr171_pwr_w` in 0.1 W.
  - `Pmr171EepromCal_TxFactor`: as `HfFactor`, plus the setting and the mode's kind from `ts.dmod_mode` (AM, LSB/USB as SSB, all else steady).
  - It is used by `RadioManagement_SetBandPowerFactor` and by the move-while-keyed factor (`MoveFactor`).
  - `txc_fmpl_step_w`: the loop takes a target in watts; `txc_fmpl_step` is unchanged for its callers. The txcarrier glue aims at `Pmr171EepromCal_LoopTargetW`. There is a panelsim stub.
  - Settings row "Power in watts": TX row, 0 "steps" or 1-50 W in 0.5 W steps. It reads as "12.5 W". Setting 0.5 W is refused ("1 W at least, or steps"). A set recomputes the factor.
- Review point 1 on #53 (835616eb, 4cb23160): the "Point watts" help now says the value is in tenths of a watt ("123: 12.3 W").
- 4cb23160, 43cd442c: the row sits beside the power table rows, with its help kept to three lines. `test_fmapp` first unused is 965. `test_settings` pins the row to store 964 and lets key 964 through its store-id range check (`< 877 || == 964`).
- 5c58cb13: `docs/settings-app.md` §1 row.

## Tests that failed before the change
`test_watts` in `test_pwrtab`. It checks, on every slot with a row and on variants 2 and 3:
- each setting gives the table's drive, not the step's;
- the slot's top: 32 W top, 32-50 W set, the factor stays at step 20;
- the 80 m cap at every setting from 1 to 50 W;
- an unmeasured band gives the step's factor exactly;
- setting 0 gives the step;
- between bands, the lower drive;
- refusals: falling table, 0.5 W, 50.1 W, no factor;
- SSB peak and AM quarter;
- the loop target.

Mutations of pwrtab.c, each run on `test_pwrtab`:
- the setting ignored (step always): 298 failures;
- the neighbour rule dropped: 1;
- the loop target ignoring the setting: 3;
- a refused drive passed through: 2.

## Choices (mine, for review)
- Default 0, "steps": nothing changes until the owner sets watts. With watts set, every band runs on its step until its table is typed in, since no band is measured today.
- Every point with the setting on: the user's step as the fallback (Q2), also for the 3 slots with no drive row.
- The FM loop's target is held to 20 W (the stock's at step 25) and to the table's top.

## Not built (open points)
- The trim (±1 dB from the scaled meter) is not built. `power-watts.md` §2 has the scaled meter reading about 1 W at 23-25 W real at the default scale, and tx-plan rows 5-9 have not been done, so a trim from that meter would push the drive toward +1 dB. It waits for those rows.
- The on-screen text for Q1 ("14 W MAX") and Q2 ("STEP n, NOT MEASURED") is not built. `pwrtab_drive_t` carries what it needs (`st`, `top_dw`, `measured`).
- Review points 2 and 3 on #53 are not done: step and watts are still saved apart, and the web backup covers one point. Point 2 matters now: a half-edited point that still rises is used once the setting is on.
- Not checked: whether a mode change recomputes the factor before key-up. The kind (SSB, AM, steady) is read when `RadioManagement_SetPowerLevel` runs. `radio_management.c:1701` calls it, but I did not read that context.
- V/UHF cap: `TxFactor` returns 0 off the HF path, as `HfFactor` did, so V/UHF keeps UHSDR's factor at its lowest level. The glue is not host-tested, so no test covers this.

## Tests
- Host, by hand, on 972b276c (the code as of 43cd442c): test_pwrtab ok (0 failures), test_settings 6434492 checks 0 failed, test_fmapp ok, test_txcarrier ok, test_uiapps 68343 checks 0 failed, test_menuwalk ok. `settings-rows-check` on 43cd442c: 0 failing. The full suite was not run here; that is the merge-check queue's job.
- Build: `tools/build-uhsdr.sh firmware-pmr171` on 43cd442c. Compile: rc=0, errors=0, 36 warnings; flash guard 59 checks, 0 failed. Layout FAIL: bank 1 853680 B used, 63824 B free, under the 65536 floor. This is expected until #64 (flash-room-3) merges.
- Bytes this job adds to bank 1: not known. A build of 34b5ba7b (the base with both pull requests) would settle it. I did not run one, to stay inside the call budget.

## Radio rows (the owner there, every key-up with the owner's OK; for the runner)
1. Flash this branch's image, with the stock backup at hand.
2. 40 m: type in the 40 m slot's points from a step sitting (pa-safety §3 A) through "Power table band/point", "Point step" and "Point watts".
3. 40 m FM, "Power in watts" 5 W: key up, read the owner's meter. Pass is 4.5-5.5 W.
4. The same at 10 W (pass 9-11 W) and 20 W (pass 18-22 W).
5. 20 W on each band that has its table, FM: within 10 %. A band whose top is under 20 W gives its top (Q1). On 80 m the cap holds.
6. A band with no table, 20 W set: the step's power, as today.

## Docs made out of date
- `power-watts.md` §1: store id 964 is now used, and the trim is not built.
- `pwr-table.md` Next: review point 1 is done.

## Second round (brief pwr-watts-2)
- 4f283336, #53 review point 2: `pwrtab_edit_open`/`pwrtab_edit_set`. A point's step and watts reach the store only together, as one u16; one half alone is held and the store and drive stay as they were. Step 0 empties the point at once. The link's Point rows use it and show a held half as typed; choosing another band or point drops the held half. The "Point step" help says so. Test: `test_edit` in `test_pwrtab` (27ae44bb). Mutation, each half written at once as before: 5 failures.
- Point 2, a stale drive at key-up: none found, no fix. `RadioManagement_SwitchTxRx` calls `RadioManagement_SetPowerLevel` on every switch to TX (`radio_management.c:1701`, after `Pmr171TxCarrier_Key` at 1678). That reaches `Pmr171EepromCal_TxFactor`, which reads `ts.dmod_mode` and the TX dial frequency at that moment. TX audio stays muted until `ts.audio_dac_muting_flag` is cleared after that call (`audio_driver.c:3043` clears the TX buffers while it is set). The FM loop's target (`LoopTargetW`) reads the drive from that call. A move while keyed takes `MoveFactor`. `radio_management.c` is not built on the host, so that order was checked by reading it. `test_keyup_after_change` (27ae44bb) shows the drive for each state: FM, AM, USB, another band, between two bands, back to FM. Each drive comes from that state; each change that should move the drive does.
- b4b45dde carries `test_watts` by mistake and compiles only with 12b443ac. History is left as it is.
- Tests on 27ae44bb: test_pwrtab 0 failures, test_settings 6434492 checks 0 failed, settings-rows-check 0 failing.
- Bank 1 free, base 34b5ba7b against head 27ae44bb: not measured. The head build ran over 6 minutes, and I stopped it at the call budget; the base build never started. So the bytes added are still not known.

## Review round (brief fix-66, review-66)
Commit f3251493 (code and tests). Each test below failed with its fix taken out of a scratch copy of `pwrtab.c` (21 failures), passes with it.
- Finding 1 (blocked merging): `pwrtab_tx_factor_cap` takes a step asked for (`cap_step`, 0 none); the drive is the lower of the setting's and that step's (slot and neighbour), and the 28 MHz loop's target the lower of both (`drive_t.lower`). The asked step's factor not known: refused. `radio_management.c` sets `pmr171_cap_now` with the step in effect when a tune with its own level is keyed or keying (SWR sweep, tuner, the user's tune power; `RadioManagement_Tuning`, since `ts.tune` takes `RadioManagement_Tune`'s result only after the key-up) or `Pmr171TxProtect_Stepped()` (the temperature step-down). Test `test_lower`, a row per path. `test_watts`'s "whatever the user's step" now says it holds only while no lower level is asked for.
- Finding 2: AM's hold at step 2 (`max_am_power`) is the cap in AM with watts set too. Held until the owner says whether Q3's AM rule (peak, carrier a quarter) lifts it.
- Finding 3: `drive_x10000` per kind in the model table: SSB, digital (DEMOD_DIGI) and TUNE 8438 (0.875 / 1.037, from tx-power-b, not measured on air here), FM, AM and CW 10000. CW is unchanged until `cw-drive-2` and runs under the set figure (9.3 W against FM's 23 W at one step). A band not measured keeps the step, no ratio. `test_keyup_after_change` now expects SSB at 0.8438 x FM. Test `test_kinds_and_notes`.
- Note 5: after `factor_at`, the factor is held to the top step's (made-up B row above its top: 0.4840, the top's).
- Note 6: a stored 0.1-0.9 W is refused at key-up (`Pmr171EepromCal_PwrWBad`, reason TXPR_BAD_SETTING), and the strip says "NO TX: POWER IN WATTS UNDER 1 W / SET 1-50 W OR STEPS". Refusing fails safe: read as steps, it would key at the hidden step, up to 25. Glue only: no host test.
- Note 7: a neighbour whose table is refused is compared with its step's factor (test in `test_kinds_and_notes`).
- Note 8: no glue-level host test added. `Pmr171EepromCal_TxFactor` reads `ts`, `pmr171_board`, `pmr171_txcal` and the store, and the glue file isn't built on the host; a test of it would be a new harness, not a test in this job's binaries.
- Also: `test_vupower`'s stub still named `Pmr171EepromCal_HfFactor`, while the cut-out calls `Pmr171EepromCal_TxFactor`: stub updated (not run at 8a532fc4).
- Not in this round: Q10 (finding 4), channels and CAT (finding 10), the loop's units (9).
- Not known: whether TUNE in CW mode drives as SSB's 1.037 (tx-power-b names TUNE without its mode); the ratio only lowers the drive.
- Tests on f3251493: test_pwrtab 0 failures, test_vupower ok, test_txchain 0 failed. Other binaries don't build the changed code.
- Build (`firmware-pmr171`, f3251493): rc 0, 0 errors, 36 warnings; layout FAIL, bank 1 62912 B free, under the 65536 floor (this base before #64).
- Radio rows to add: 7. 40 m USB, 20 W set, a steady tone: PEP on the owner's meter within 10 %. 8. 40 m CW, 20 W set: record the watts (expected under 20 W until cw-drive-2). 9. TUNE with 20 W set and the tune power at step 1: step 1's watts, not 20 W.

## Next
- The owner's answer on AM (finding 2), then Q10 with #61, then channels and CAT (finding 10).
