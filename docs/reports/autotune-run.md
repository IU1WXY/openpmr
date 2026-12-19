# autotune-run: the auto tune trigger acts on a run of readings, not one

Branch `autotune-run`, stacked on `autotune-default` at 4b21b5a8 (#135). Finding S1 of the meter and tuner review: the auto trigger acted on a single meter result.

## Done
- e432f8e2: `tun_auto_want` (firmware/tuner/tuner.c) fires only on the 4th result in a row (`TUN_AUTO_RUN`) that has at least 0.25 W forward (`TUN_MIN_CALC_W`), an SWR above the setting, and the same band. Any other result (low SWR, under the floor, NaN forward, `TUN_SWR_FAILED`, a band change, a tune running, auto off) starts the run again. `tun_auto_restart` sets the run to 0; the glue (`pmr171_tuner_glue.c`) calls it on every tick in RX, so each key-up starts from 0. The glue passes `TUN_SWR_FAILED` when forward or reflected watts are not finite, so a failed reading never counts. A missing reading (no new meter result) is not fed to the trigger at all, as before.
- Unchanged: the setting and its off choice, the 0.25 W floor, once per band, the SWR trip and every other protection. Nothing differs by model.

## The run's length
- The meter makes one result per 5 calls (`METERS_PWR_SAMPLES`, firmware/meters/meters.h:20) of `RadioManagement_UpdatePowerAndVSWR`, which runs in the 10 ms block of the UI loop (ui_driver.c:8332, the 100 Hz sysclock; the call at 8375): a result every 50 ms when the loop keeps time.
- 4 results: a steady high SWR starts a tune after 200 ms of keyed TX (later if the loop runs late). One result among low ones never does.
- Trade-off: on SSB voice the run needs 200 ms of speech above 0.25 W with the SWR over the setting; pauses between syllables restart it. Not measured on the radio.

## Tests
- test_tuner on e432f8e2: 954 checks, 0 failed. New checks: one high result in every 3 over 40 results: no tune; a steady high SWR: a tune on the 4th result, once; a run broken by a low SWR, a result under the floor, a failed reading, NaN forward: starts again; a new key-up (`tun_auto_restart`): starts again; a band change: starts again. The earlier auto checks now feed a run (helper `auto_run`).
- Checked against the change undone, in copies outside the tree: the run test removed (the trigger fires on one result): 11 checks fail, every new one and the three earlier ones that expect a run; `tun_auto_restart` emptied: 1 fails, the key-up check.
- Builds on a852a0fe (code as e432f8e2), through tools/build-uhsdr.sh: firmware-pmr171 exit 0, firmware-pmr171-rx exit 0. No full suite (the merge-check queue runs it).

## Next
- Draft pull request open, base `autotune-default`; the coordinator's merge check and review. Not tried on the radio.
