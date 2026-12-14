# osc-own: the Si5351 entry points rewritten as ours (H5)

Brief `docs/briefs/osc-own.md`. Branch `osc-own` in both repositories.

## The 9 entry points (UHSDR `osc_si5351a.c`, PMR-171 build) and what became of each
On this radio the Si5351 is not the LO and is never retuned (the old driver's own PMR-171 branches; `docs/hardware-reference.md` line 215). Our `drivers/pmr171/pmr171_osc_glue.c` (`osc_pmr171`) replaces it; `osc_si5351a.c` is filtered out of the PMR-171 build (fork `Makefile`), kept for the generic one.
1. `Si5351a_Init` -> `Pmr171Osc_Init`: probe (`Pmr171Si5351_Ready`), the stock's receive state from `si5351_rx_plan` at 26 MHz, `osc` set; called by `Osc_Init` (`osc_interface.c`).
2. `Si5351a_IsPresent` -> `Pmr171Osc_IsPresent` (`uhsdr_board.c` rf_board, `osc->isPresent` at start-up).
3. `Si5351a_SetPPM` -> no-op: the old one set a crystal figure read only by the retune path, never reached here. Callers still pass `ts.freq_cal / 10`; nothing about the calibration moved.
4. `Si5351a_PrepareNextFrequency` -> returns `OSC_OK`, no write (the old one stored the frequency, read by nothing).
5. `Si5351a_ChangeToNextFrequency` -> `OSC_OK`, no write.
6. `Si5351a_IsNextStepLarge` -> false. 7. `Si5351a_ReadyForIrqCall` -> false (the soft bus has no lock).
8-9. `getMinFrequency` / `getMaxFrequency` -> `Pmr171Tune_Limits()` as before.
Dead state dropped: the old `si5351a_state` (next/current frequency, crystal figure) had no reader on this board.

## Tests
`firmware/test/test_osc_own.c` (`make run-oscown`): old and new built together on the host; start-up writes the same in the same order (present, absent, again); every band 100 kHz to 2 GHz as dial and LO (-12 kHz), temp factor -1..1, and just outside the limits: same results, no writes; PPM at -149.9..149.9 (`uhsdr_board.h:67`): no writes; limits, name, type, next-step, IRQ answers equal. A mutated glue (27 MHz crystal, IRQ true) gave 190 failures. `firmware/test/test_osc_guard.sh`: the guard refuses the 3 new names as global, local, `.constprop`/`.isra`; passes our glue's names.
Guard: `Si5351a_Init`, `Si5351a_SetPPM`, `Si5351a_PrepareNextFrequency` in `tools/legacy-symbols.txt` (H5).

## Checks on the final commits (main 41315afd code, fork 56c948e5)
- Host: `make -C firmware run-oscown` (test_osc_own ok, 0 failures; guard test ok) and `build/test_si5351` ok, on fork 56c948e5 (the glue file there is the same as at db411e1d bar one include line).
- Per the coordinator's change (14 Dec): only these plus one `firmware-pmr171` build; not run here: `make test check` (started, stopped at the coordinator's word), the rx build, panelsim, pytest.
- First build on fork db411e1d failed (rc 1): the bool order check, the glue header pulled in `<stdbool.h>`, breaking `uhsdr_board.c`; fixed in 56c948e5.
- Build on fork 56c948e5: still running at hand-back, pid 588774, summary /home/user/.claude/jobs/8d7d82b5/osc-own/bsummary.txt
    main 223e7a46 fork 56c948e5 start 23:07:02

## Radio rows for the coordinator (no device here)
1. Start-up: `diag` reads Si5351 registers 3, 16-18, 26-41, 42-57: the same as on merge 28 (register 3 0xFC, CLK0 26 MHz, CLK1 22 MHz from PLL B, CLK2 off).
2. Each band tuned (160 m to 70 cm), the LO read back by `diag`: the same as merge 28, and the Si5351 registers unchanged after each.
3. Frequency calibration changed to its limits: Si5351 registers unchanged.

## Finding
Stopping a detached run by the script's process group left `timeout` and its `make` running: GNU `timeout` puts itself in its own process group. Stopped by that group, confirmed empty. A guide line for GUIDE section 4 (Processes): stop by session (`ps -s`), or run steps without `timeout` under a group kill.

## Next
Coordinator: the merge check's full set; the radio rows above.
