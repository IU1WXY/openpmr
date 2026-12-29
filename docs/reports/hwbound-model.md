# hwbound-model: the TX hardware bound by model and board variant

29 Dec 2026, branch `hwbound-model`, from master a89c75f78. No radio, no transmit. It closes the gap [txrange-check.md](txrange-check.md) named: the bound was one PMR-171 table for every board.

## What changed (90093e9b1)
- `txp_bounds` (`firmware/txpolicy/txpolicy_plans.c`) has one row per board, by model id and variant A, with that board's ranges, filter entries, low-pass settings and PA. Its one row is the PMR-171's (6, 2). Its values are untouched.
- `txp_bound_for(model, a)` gives the row of exactly that pair, or none. There is no "any variant" row and no fallback.
- `txp_settings_t` carries the board (`model`, `a`). `txp_settings_default` leaves both unknown, so a caller that names no board is refused. On the radio `Pmr171TxPolicy_GetSettings` fills them from `pmr171_board`, the board found at start-up.
- A board with no row is refused with "Unknown board" in all three TX ranges, Wide open too, by every check: `txp_check` and `txp_check_tx` as well, which used to answer from the PMR-171's bound whatever the board. A caller saying "known" does not get past it.
- A change of board while keyed asks the check again (`txp_settings_same`).
- Hopping: on a board with no row the hop set is not held to a bound, since nothing is sent there. It used to be held to the PMR-171's. Each hop's own TX check is refused.

On a PMR-171 of variant 2 nothing changes.

## Tests
- `test_txbound` (new) runs the real policy over the shipped row and a made-up second model. It checks every model and variant a byte can name, each board's own edges to the hertz, filters and PA, and 11 boards with no row in every range and mode. It also checks that `rfp_board_rows` and `txp_bounds` name the same boards.
- `test_txp_glue`: five other boards refused through the radio's own glue, in each TX range. `test_hop`: the hop set and the hop check on a board with no row.
- The tests that pin the PMR-171's edges keep their values. Their settings now name the board, through `test/txp_pmr171.h`.
- One expectation changed, in `test_txpolicy`: no settings at all (NULL) used to mean "allowed inside the bound". It now means no board, so refused. Nothing in the firmware passes NULL.

On 90093e9b1: all 47 test targets whose Makefile rule names the policy, and 4 of the 18 V/UHF step builds, were built and run, all exit 0 (`test_txbound` 181,503 checks, `test_unknown_board` 337,664, `test_tuner` 428,610, `test_pwrfloor_glue` 1,844,820). The ARM compiler, syntax only, over the 48 files the change reaches: 0 errors. The full suite was not run.

Eight broken copies, each caught by a test that ran and failed: the variant ignored, the model ignored, the first row given for no match, the caller's "known" trusted, the board left out of the change check, the defaults naming a PMR-171, the glue's variant fixed at 2, and the hop set held to a bound on a board with none. Unbroken copies passed.

## What else is and is not keyed
An unknown board reaches none of these on transmit: the key-up is refused first. `test_unknown_board` holds that for the 26 TX sources it finds in the tree. I found no place where an unknown board transmits on this radio's figures, so nothing else was mended.

| Table | Keyed by | A board with no row |
|---|---|---|
| V/UHF drive, least watts (`txcarrier.c` `vu_bands`) and forward and reflected (`meters.c` `vu_rows`, `vu_if_rows`), with `vu_bench.h`'s figures | model and variant 2 | no row |
| `vu_open.h`'s switches | not keyed: one per image | they act only through keyed rows |
| V/UHF modes and which band is confirmed (`txswitch.c`) | model, any variant | no row |
| Measured watts (`wattstab.c`), drive windows, bias share per band | model and variant 2 | no row |
| The shape of the watts table (its set figures and level by kind) | not keyed | not reached without a row |
| Watts tops and models (`pwrtab.c`), drive caps, calibration limits | model, any variant | no row |
| HF drive by the step | model, variants 0 to 2 | no row |
| Steps' top | model, any variant | the stock's 25 |
| Coupling: the band edges and the calibration ids (`eepromcal.c`) | not keyed; the values are the unit's own | the reading takes model and variant; a band with no value takes the default |
| Protections (`txprotect.c`), TX switching (`txswitch.c`) | model, any variant | no key-up |
| Tuner relays | model and variant | no tuner |
| In the policy itself: which band-pass entries have a known filter (`TXP_BPF_TIED`), the 74 MHz split between the PAs in Wide open, Wide open's ends | not keyed | refused before they are read |

## Before a second board gets a row
Adding a board to `rfp_board_rows` alone does not let it transmit: it also needs its own row in `txp_bounds`, and `test_txbound` fails until both name it. Three things would still lend it the PMR-171's figures:
1. The protections, TX switching, meters and V/UHF rows are looked up by the saved model setting (`pmr171_rfpath_model`, the PMR-171 by default), not by the board found.
2. Another variant of the PMR-171 would take every "any variant" row above.
3. The three values in the policy itself, the table's last line.

A radio whose owner answered "not a PMR-171, TX at your own risk" transmits on the matched row's tables, this bound included. That is the owner's choice of 8 Dec 2026 and is unchanged.

## Next
The firmware build is queued (`fwrx hwbound-model`), its result not known here. Then the merge check. No radio step is needed for the change itself: a PMR-171 of variant 2 gets the same answers as before.
