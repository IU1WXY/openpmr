# dial-own report (14 Dec 2026)

Fork `dial-own` e172143ff, this repository `dial-own` dc6213df (code). Line numbers are the fork's at e172143ff.

## The path and its delays (static trace, no radio)
- SysTick 1 ms: `Pmr171Keys_EncoderEdge` (`pmr171_keys_glue.c:350`) feeds `keys_quad`; a detent counts at rest.
- 10 ms block (`ui_driver.c:8264`, `SCTimer_ENCODER_KEYS`): `UiDriver_CheckFrequencyEncoder` (`:3673`) reads the dial and moves `df.tune_new`. The block waits for the pass in progress, whatever that pass holds (`max_pass_ms` 95 in `linked-off`'s row on).
- Before the fix the LO was written only in `STATE_UPDATE_FREQUENCY` (`:8465`): one state of 8 (`ui_driver.h:275`), one state per main-loop pass, each pass with its `UiSpectrum_Redraw` (`:8331`), then a rewind to the next 10 ms (`:8571`). So a detent waited up to 8 passes with their redraws, plus 10 ms.
- Lost steps: `Pmr171Tune_Step(.., pot_diff > 0, ..)` moved one step per read, so 2 detents held over a long pass gave 1 step. UHSDR's read summed the size of each change (`de_detent += abs(delta)`), so a bounce of +3 then -1 counted as a step back.
- Speed curve: `uitime.h:94-97` says "2 counts a detent", but the read gives 4 (`USE_DETENTED_VALUE`), so x10/x40/x100 come at 4, 8 and 15 detents/s, not 8, 16 and 30. This makes tuning faster, not slower: left unchanged, for the owner to decide.
- Off-radio evidence: none of the knob's own timing was ever measured. Only the radio can show the pass lengths and the detent-to-LO times: the counters below.

## Counters (`pmr171_linkdiag` words 30-34, kept by `Pmr171LinkDiag_Clear`)
`dial_detents`, `dial_timed`, `dial_last_ms`, `dial_max_ms` (first detent stamped at the SysTick poll, timed to the end of `UiDriver_FrequencyUpdateLOandDisplay`; up to 1 ms early), `boot_pass_ms` (longest pass since boot). `tools/swd/run.py diag` prints a `dial:` line and a `main loop:` line (an older image: none). Test `test_diag_dial`.

## The fix
- `keys_dial_take` (`firmware/keys`): counts each detent and carries any part of one with its sign. `UiDriverEncoderRead` on the PMR-171 calls it through `Pmr171Keys_DialSteps` (`ui_rotary.c:192`). `CheckFrequencyEncoder` tunes `Pmr171Tune_Steps` by detents (`:3817`). The speed curve is fed the same counts as before.
- Tune first: in the 10 ms block a moved dial calls `UiDriver_FrequencyUpdateLOandDisplay(false)` and the memory label at once (`:8283`), before this pass's redraws. That function writes the LO before the digits (`ui_driver.c` `UiDriver_UpdateFrequency`). The state machine then finds nothing to do. This adds a new call site for the frequency apply; the apply itself is unchanged. Bandpath-fix's review should look at it.
- Guard: `UiRotaryEncoderInit` added to `tools/legacy-symbols.txt` (K2). On the PMR-171 it is compiled out, with its four calls, so no encoder timer is started. Panel stubs added for the two new calls.
- Host tests on dc6213df: `test_keys` 0 failures (new `test_dial`: one detent one step, a bounce never counts back, a fast spin and the wrap keep every step, decoder and read together). `test_uitime` ok. `test_run.py -k diag` 21 passed. No mutants run.

## Build
`tools/build-uhsdr.sh firmware-pmr171` started 23:20 UTC (from `ps` etimes), pid 621980, log `$CLAUDE_JOB_DIR/tmp/do-build/fw1.log`. It waited on the build lock, and at 23:30 UTC it had passed the flash guard host test (59 checks, 0 failed) and was still building. Its result (rc, warnings, layout, bank 1) is **not checked**.

## Radio rows (coordinator)
1. Flash the image, `diag`: note `dial:` and `main loop:`.
2. The owner turns the knob slowly (about 2 detents/s) for 10 s; `diag`: detents rise, `dial_last_ms`/`dial_max_ms` stay under 20 ms; the frequency moves one step per detent.
3. Fast (a quick spin) for 5 s; `diag`: `dial_max_ms`, `boot_pass_ms`. Every detent tunes (count against the frequency moved, with the step and multiplier).
4. With the linked view closing (95 ms uncover) during a turn: `dial_max_ms` shows the pass's hold.
