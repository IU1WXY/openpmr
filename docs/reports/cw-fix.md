# cw-fix: CW power at every pitch, and the carrier on the dial (17 Dec 2026)

Brief `~/.local/state/openpmr/briefs/cw-fix.md`. Base `0de59b68` (master). Design: `docs/reports/cw-pitch.md` (#110, on branch `cw-pitch`) section 3. Firmware not built (the coordinator queues it); no radio.

Where the brief and #110 differ: #110 says the fix waits for the owner's answer to its question 1 (the sidetone) and row 2; the brief says build it now. Built as the brief says; question 1 is still open (see Risk).

## What changed (commit ae3c1b3b, glue test ccb00f57)
1. CW goes out translated on the PMR-171: `RadioManagement_IsTxAtZeroIF` is false for CW under `PMR171_BOARD` (`radio_management.c`). So CW takes the trans-on I/Q trim pair as FM, and the TX tune frequency is built as FM's.
2. CW's baseband carrier sits at the translate frequency whatever the pitch: in `TxProcessor_CW`, after the sidetone copy, `Pmr171TxCarrier_CwEnvelope` (new, the glue) calls `txc_cw_envelope` (new, `firmware/txcarrier/txcarrier.c`): I = |I + jQ|, Q = 0, the CW generator's envelope on 0 Hz at the same level. Then UHSDR's own `FreqShift` by `AudioDriver_GetTranslateFreq()`, the call SSB makes, puts it at -translate, where FM and SSB's carrier go. Only when the translate frequency isn't 0 and CW isn't at zero IF.
3. CLK2 follows: `txc_si_offset` no longer leaves CW out (q x translate, as FM).
4. The carrier on the dial in every CW offset mode (the owner's yes, 17 Dec 2026 13:33 UTC): `txc_cw_offset` returns 0 in modes 0-8. Before, modes 6-8 moved the BK4819 by the pitch. The TX filter's signal (`Pmr171TxCarrier_CwOffset`, `radio_management.c:1855`) is then 0 too.
5. The audio block (`a_block`) still gets the tone at the pitch. Whether the PMR-171's speaker plays that block or the I channel in TX is not known (#110 question 1).

Why this is backed: #110 rules out every code stage and places the cut after the codec, "before the IF"; Aram's finding there is a 3 to 4 dB drive gap on all five bands, which one high-pass in the baseband fits. FM's 12 kHz passes. With this change CW leaves the codec at FM's frequency at every pitch, so whatever the analog stage is, it treats every pitch as it treats FM. No corner frequency or part is assumed.

## Tests (each failed before its fix)
- `firmware/test/test_txcarrier.c`, cw-fix block 1, carrier on the dial: through `txc_bk_hz` and `txc_si_offset`, the exciter model of `txcarrier.h` (IF = CLK2/4 + q x baseband, RF = BK4819 - IF), with CW's baseband at -translate: 864 cases (iq modes 1-4, pitches 400/750/1500, offset modes 0-8, CW-U/L, tune or not, plain or mirrored). On a730d39c (master's code): fails, 864 of 864 off the dial. On ae3c1b3b: passes.
- cw-fix block 2, the tone's level: the CW generator's I/Q (sin and cos of one amplitude, as `softdds_genIQSingleTone`; a 5 ms raised-cosine rise and fall; I and Q swapped for CW-L as `TxProcessor_CW` does) at 400, 750 and 1500 Hz through `txc_cw_envelope` in 32-sample blocks, read at 0 Hz, the frequency FreqShift moves to the translate offset. Tolerance: #110 gives no figure, so I chose 0.01 dB of the generator's own level. Master's baseband (the tone unchanged, a730d39c): 6 of 6 fail (-88 to -207 dB at 0 Hz). On ae3c1b3b: all within 0.01 dB.
- Changed tests that stated the old design: `test_txcarrier.c` CW's CLK2 offset 0 became -12000; the shift-mode offsets (+/-600, +/-750) became 0 for modes 6-9, every side, tune and path; the CW key-ups in modes 6-8 (14.2 and 7.03 MHz) now expect the BK4819 at dial + IF; the CW retune expects the dial. `test_txc_glue.c`: the zero-IF stub follows the PMR-171's function (CW not at zero IF) and CW's CLK2 offset is FM's (ccb00f57).
- Counts: `test_txcarrier` ok, `test_txc_glue` ok, `test_txsweep` 160374 checks 0 failures, `test_bandfollow` ok (txcarrier, txsweep and bandfollow on ae3c1b3b, the glue test on ccb00f57). Before the fix, `test_txcarrier` ran 7 failing checks on 5642b2f0 (a730d39c's code plus the report). The full suite was not run (merge-check queue).

## Choices I made (defaults)
- The envelope-then-FreqShift path, not a second DDS: the carrier's sign is SSB's by construction, and the level is kept at the DAC (the complex amplitude is unchanged).
- With translation off (`iq_freq_mode` 0) CW stays as on master: the tone at the pitch, no BK4819 shift. A DC carrier would hit the same cut. The carrier is then a pitch off the dial in every mode. Not the default mode.
- Tune in CW gets the same envelope: one carrier on the dial. If a two-tone tune signal is set, CW tune now sends its envelope as a carrier, not two tones.
- RTTY and PSK, which #110 says go out at zero IF too, are not changed: the brief covers CW only.
- CW typed text in a non-CW mode now goes out translated, on the dial. On master it went out untranslated while CLK2 had the mode's offset: an inference from the code, not measured.

## Risk, for the owner
- #110 question 1 is open: if the speaker plays the I channel in TX, CW key-down now gives a keyed whistle at the translate frequency (12 kHz by default) and no tone at the pitch. Radio row 2 below settles it.
- The drive changes: CW now reaches the exciter at FM's frequency, so CW's watts should rise towards FM's at the same step. The SWR trip and the power steps still hold. Not measured.

## Radio rows (block G of the sitting; each key-up needs the owner's OK; 40 m, 7.030 MHz, CW, straight key)
1. Offset mode 0, steps 5 and 25, pitch 400, 750 and 1500 Hz, 3 s each: the owner's watts and a second receiver's reading of the carrier (on 7.030.000 MHz?); `run.py diag`'s last key-up record each time. FM at steps 5 and 25 beside them.
2. During each key-down in row 1: does the speaker play a tone, at the pitch, at 12 kHz, or none?
3. Step 25, pitch 750, offset modes 6, 7 and 8: the second receiver's reading (on the dial in each).
4. Tune in CW at step 5: the second receiver's reading (on the dial).

## Docs made out of date
None found outside reports and briefs (`grep` for the shift modes and zero IF); `docs/reports/cw-pitch.md` section 3 is this design.

## Next
The coordinator: queue `tools/build-uhsdr.sh firmware-pmr171` and the merge check; the owner: rows 1-4.
