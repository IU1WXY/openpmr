# meter-reads: the power average restarts at key-up; a failed read is dropped

Job report, 19 Dec 2026 (UTC). Brief: meter-reads (coordinator), from meter-tuner-review-1 S2 and S3; issue #15. Branch `meter-reads`, from origin/master 4ba3bc82.

## Done
- S2 (commit in "Commits" below): `meters_key()` (firmware/meters) restarts the 5-read forward and reflected average on any change of keyed. The glue calls it in `Pmr171Meters_UpdatePowerAndVSWR` before each read, from `ts.txrx_mode`, so the first TX result holds TX reads only. The edge is taken at the read itself, not from txprotect's tick: the main loop runs `Pmr171TxProtect_Tick` before `RadioManagement_UpdatePowerAndVSWR` (ui_driver.c 8289, 8378), so an edge seen there could come after a mixed result.
- The unkey: restarted too. No protection needs it (txprotect, txlast and the FM loop act only keyed), but without it the first receive result holds up to 4 TX reads, which the meter shows and which sets the sweep's and the tuner's `rd_new` with a TX-mixed value. It costs nothing.
- The floors are unchanged; #133's floor on `fwd_x1_w` is neither removed nor duplicated.
- S3: a failed conversion is `METERS_READ_FAILED` (0xFFFF) from the glue's `Pmr171Meters_ReadCount`; a real count is capped at 0xFFFE, so the flag never collides with a reading. `Pmr171Meters_Read` keeps returning 0 on a failure for the keys' reads (pmr171_uikeys_glue.c). The meters drop a pair with a failed read and count failures in a row.
- Forward and reflected: no result comes while reads fail, so in normal TX txprotect's no-SWR-result watchdog (250 ms) trips NO SWR READING. During a sweep or a tune that watchdog is held off (`swr_scan`, txprotect.c 137); at `METERS_PWR_FAIL_RUN` (5) failures in a row `meters_pwr_failing()` lifts the hold in the txprotect glue, so it trips there too. The run's 5th failure also restarts the average.
- Battery and PA temperature: at `METERS_ADC1_FAIL_RUN` (4, 320 ms) failures in a row both become unknown (battery 0, the early first temperature cleared too). Keyed: NO TEMP trips and unkeys. Unkeyed: key-up refused (NO TEMP, then BATTERY). The fan goes full on a failed sensor (lights glue). After the reads recover, a full 32-read average (2.56 s) brings them back.

## Defaults chosen
- `METERS_PWR_FAIL_RUN` 5 (one result's reads), `METERS_ADC1_FAIL_RUN` 4 (the early temperature's reads). New constants; no existing threshold, power step or loop cap changed.
- A failure in either read of a pair drops the pair.

## Tests (host, firmware/Makefile targets)
- test_meters: `test_reads_keyup` (a key-up inside a part-filled average, and the unkey), `test_reads_failed` (a single failed forward or reflected read, a real 0 count still counted, a run of 300 failures), `test_reads_adc1` (battery and NTC failing).
- test_txprotect: `test_reads_fail` (failing reads in normal TX and in the scan hold, which a sweep and a tune both set; a control with the hold not lifted never trips), `test_reads_adc1_fail` (keyed NO TEMP, then refusals).
- test_txcarrier: `test_reads_fm_first_step` (4 receive reads in the average: without the restart P steps up, with it P holds).
- The new tests call the new API, so they can't run on the base commit; the controls in them show the old behaviour.

## Open pull requests whose lines this meets
To be filled at the hand-back.

## Commits
To be filled.

## Next
The sweep's per-point restart (coordinator's scope addition, 19 Dec 10:19 UTC), then the two firmware builds, then the draft pull request.
