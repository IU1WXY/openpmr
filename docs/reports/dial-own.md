# dial-own report (in progress)

Branch `dial-own` here and in the fork.

## Path and its delays (static trace, fork 08566dd3)
- SysTick, 1 ms: `Pmr171Keys_EncoderEdge` feeds `keys_quad` (`pmr171_keys_glue.c:343`).
- Main loop, 10 ms block (`ui_driver.c:8259`): `UiDriver_CheckFrequencyEncoder` reads `UiDriverEncoderRead(ENCFREQ)` (`ui_rotary.c:179`) and moves `df.tune_new` (`ui_driver.c:3673`).
- The LO: only `STATE_UPDATE_FREQUENCY` (`ui_driver.c:8444`), one state of 8 (`ui_driver.h:275`), one state a main-loop pass; each pass also runs `UiSpectrum_Redraw` (`ui_driver.c:8316`). So a detent waits up to a whole state cycle: 8 passes with their redraws, plus the 10 ms rewind (`ui_driver.c:8550`).
- Lost steps: `Pmr171Tune_Step(.., pot_diff > 0, ..)` (`ui_driver.c:3806`) moves one step a read, whatever the count: two detents in one read gave one step.

## Done
- `keys_dial_take` in `firmware/keys` (the dial's read, ours), `test_dial` in `test_keys`: 0 failures.

Next: the fork's glue, counters, tune-first in the 10 ms block, the guard, run.py diag.
