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

## Checks on the final commits
Not run yet.

## Next
Run the checks (brief item 4) on the committed heads; fill in sizes and counts.
