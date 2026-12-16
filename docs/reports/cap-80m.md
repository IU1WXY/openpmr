# cap-80m: 80 m held to about 20 W at the top step

Job: `docs/briefs/cap-80m.md`. Branch `cap-80m`. Status: code in, host tests pass; the uhsdr build was running at hand-back.

## What changed
- 6052e328: `eepromcal_drive_cap(model, variant, band_index)` and its table `drive_caps[]` in `firmware/eepromcal/eepromcal.c`, keyed by model id and board variant as the `hfp_rows` and filter tables are. One entry: the PMR-171, any variant, band index 1 (`EEPROMCAL_BI_80M`), scale `EEPROMCAL_CAP_80M` 0.8607 = sqrt(20 / 27). Every other band, model and variant: 1, no cap.
- `eepromcal_hfp_factor` multiplies its answer by the cap after its 0.55 ceiling, so a row past the ceiling is still lowered. That function is the only place the PMR-171's HF drive meets the band and the step: `Pmr171EepromCal_HfFactor` (glue) and `radio_management.c` set `ts.tx_power_factor` from it for every mode, the key-up check's `hf_pf` and `eepromcal_hfp_move` read it too. DAC1 values take no step (`txsw_drive_cal`) and are unchanged.
- The cap can't raise: a table entry above 1, negative or NaN is ignored (scale 1). A refusal stays a refusal. The SWR trip, TX range, TX lock and key-up checks are not touched.

## Defaults chosen
- Power taken as the square of the I/Q drive factor: an assumption, not measured. The radio row checks it.
- Keyed by the stock's band index, not by frequency: index 1 is the row that gave the 27 W, and it is 80 m in every plan (ITU 1-3: 3.5-3.8/4.0/3.9 MHz). In the ALL plan the stock's index 1 runs 3.5-5.3515 MHz, so the lower part of 60 m on that plan is capped too, as is any frequency off-band whose nearest slot is 80 m (the glue takes the lower of the two neighbours). That only lowers drive.
- The cap applies to CW, SSB, AM, FM and tune alike: CW at step 25 on 80 m (22 W measured) should fall to about 16 W by the same assumption.

## Tests
- `firmware/test/test_eepromcal.c` `test_drive_cap`: the table (only PMR-171 index 1 capped, all in 0-1); every variant 0-3, range 0-1, step 1-25, band: 80 m is the pre-cap value times the cap, every other band equal to the pre-cap value exactly, never above; the top step gives 27 x cap^2 = 20.0 W; a row past 0.55 still capped; refusals unchanged.
- `firmware/test/test_txsweep.c`: through the glue's lookup (`eepromcal_band_index_tx`), 3.6 MHz is the capped slot in every plan and variant 1-3, 7.1 MHz not.
- Host tests (`make -s -C firmware check test` under the build lock) on 32902c05 (code 6052e328): no FAIL line, no make error; `eepromcal: ok (0 failures)`, `txsweep: 160344 frequencies, 160398 checks, 0 failures`.
- Host tests on both sides: read as the library (`test_eepromcal`) and the glue's lookup (`test_txsweep`, which takes the band slot as `Pmr171EepromCal_HfFactor` does). The glue itself (uhsdr) has no host harness for `HfFactor`.
- uhsdr build (`tools/build-uhsdr.sh firmware-pmr171`, it compiles `firmware/eepromcal/eepromcal.c`) and `tools/txtick`: see the build section below.

## Radio row for the owner (not run: no radio runs in this job)
1. Flash this branch's image. Receive only until step 2.
2. 80 m, FM, power step 25, the owner's own meter through the tuner: expect about 20 W (was 27 W).
3. 80 m, CW, step 25: expect about 16 W (was 22 W), if power follows the square of the drive.
4. Any other band at step 25 (40 m): expect as before (power-run-16dec).
If step 2 reads well off 20 W, the square-law assumption is wrong and the scale is re-set from the reading.

## uhsdr build and txtick
- Started detached after the host tests, chained: pid 1855784, log `build/cap-80m-build.log` (gitignored) in the worktree, on 32902c05. Result: see the hand-back or that log's `build exit` line.

## Notes
- The brief's `sed` for "Written WHEN" also changed the same words in its rules line (47ef5d3c); harmless.
- `docs/reports/pa-safety.md` (draft PR #28) says the owner said no to a 20 W cap; the brief, dated later, says the owner said yes to 80 m on 16 Dec 2026. Followed the brief.

## Next
- The build chain (pid 1855784) was still waiting its turn for the build lock at hand-back (call budget reached); its result is not known. When `build exit 0` and the txtick line show in `build/cap-80m-build.log`: `git merge origin/master` (not done: it would change sources under the running build), push. If it fails: fix in `eepromcal.c`, rerun.
- Draft PR opened without the merge; the brief named no issue number for a `Fixes`/`Part of` line.
