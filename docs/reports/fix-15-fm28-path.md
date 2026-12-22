# fix-15-fm28-path: FM on 10 m follows the step (issue #15), 22 Dec 2026

Branch `fix-15-fm28-path` off master 9dbee000e. No radio, no key-up. Source: the fm28-analysis review (Aram's 28.5 MHz FM readings of 20 Dec: about 14.5 W at steps 1 and 5 on the direct path).

## What changed (code commit 50ea27c40)
- `txsw_row_t` gains `fm_hi_hz`: FM at 2.5 kHz keys the BK4819 direct (no IF) from this frequency up; 0 means the stock's 28 MHz (`TXC_FM_HI_HZ`). The PMR-171 row sets 30 MHz, so all of 10 m takes the IF path; 6 m stays direct. No other model has a row, so every other model keeps 28 MHz.
- `txc_in_t` gains `fm_hi_hz`; `txc_fm_hi` uses it (0: 28 MHz). The txcarrier glue fills it from `txsw_row(v.b, TXSW_ANY_VARIANT)`, the same model id it uses for `txc_iq_path`. The txswitch glue finds its row by `pmr171_rfpath_model` instead; whether the two ever differ was not checked.
- On the IF path, FM at 28.5 and 29.6 MHz keys the same sequence as FM at 5 kHz: 0x36 is the IF path's value, never the direct floor (0xFF90), and the power loop stays off. The step in effect then sets the drive, as on every other band, and so does every hold that lowers it (#299's derate, the duty cap).
- Hop (choice not in the brief): `hop.c`'s FM edge for model 6 is now 30 MHz, so a hop's path check matches the key-up. That is a second record of the edge, keyed by model only; hop doesn't link txswitch.
- The tuner glue's FM-hi refusal goes through `txc_fill`, so it follows the row by itself; only its comment changed.

## Tests (all on 50ea27c40; host binaries only, no full suite)
- On master the new checks don't build: `txc_in_t` and `txsw_row_t` have no `fm_hi_hz` (3 errors in test_txcarrier, 4 in test_txc_glue, 1 in test_txswitch). Logs in the job folder.
- test_txcarrier: FM 2.5 kHz at 28.5 and 29.6 MHz with the 30 MHz edge keys the IF sequence (BK4819 at dial + IF, 0x36 not the marker 0xFF90); 5 kHz unchanged; edge cases 29.999999 / 30.0 / 50.5 MHz, edge 0 (28 MHz), edge 28 MHz. ok.
- test_txc_glue: PMR-171 (A 2, B 6) at 28.5 and 29.6 MHz, steps set/in effect 1/-, 5/-, 25/-, 25/1: not refused, keyed, no direct 0x36 (0xFF90-0xFF97), loop off after 50 readings. A switch that keyed no HF path (TX range, trip, TX lock) writes nothing. 50.5 MHz stays direct; model 3 at 28.5 MHz stays direct. ok.
- Changed tests (the path they covered moved): the fm-10m loop test now keys at 50.5 MHz; the glue's switch stub keys HF under 74 MHz (the PMR-171 row's HF path) instead of 30 MHz; the tune-fm28 test refuses an FM tune at 50.4 MHz and now expects an FM tune at 28.4 MHz to key at the tune level, as USB does; test_hop's 27-29 MHz FM hop is now one path (HOP_OK), with a new check that the cell edge sits at 30 MHz.
- test_txswitch: the PMR-171 row's `fm_hi_hz` is 30 MHz; model 3 has no row. all passed.
- test_txprotect 0 failed, test_hop 78 checks 0 failed, test_tune_glue 0 failed, test_txswitch_fill all passed.
- test_banddrive is not on master (no such test or source), so it was not run.
- The protections: txprotect takes no path input (`txprotect.h` names no FM path), so the SWR trip, PA temperature and watt limit act the same on either path. What the IF path adds is that the step, and every hold that lowers it, now reaches the drive on 10 m FM. These host tests can't show the drive rising from step 1 to 5 to 25: the codec drive by step is UHSDR's audio path, outside these libraries. That needs the radio readings below.
- Firmware build: queued to the coordinator's build queue (`fw fix-chan-mode ...`); its result is not known at this report's commit.

## Radio readings needed (Aram, at his radio, his OK for each key-up)
1. On master, before the fix: 28.500 MHz FM at 5 kHz deviation, steps 1, 5, 10, 15, 20, 25, 12.0 V: watts, 2nd and 3rd harmonics, a 0-60 MHz spur scan, deviation. This is the path FM at 2.5 kHz now takes.
2. On this branch: the same ladder at 2.5 kHz, plus a sub-tone key-up, and 29.600 MHz at step 25. Every step below 10 must read well under 14.5 W, and step 25 under the watt limit.

## Next
Coordinator: the firmware build's result, then the merge check. 6 m keeps the direct path's floor until a 6 m USB ladder shows the IF path follows the step there.
