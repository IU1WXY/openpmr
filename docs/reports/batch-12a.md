# batch-12a: the mends for the next test release, without power in watts (25 Dec 2026)

Branch `batch-12a` from `origin/batch-11b` (39e1c9a19), `master` 3c8966423 merged in. Last code 8c8ef44f3, last test change 468e477e1. Computer only: no radio, no key-up, no firmware build, no pull request.

## The merges
1. `packet-bench-2` 7384f547b: 216fe2f64, no conflict.
2. `am-bench` 38a575f9d: 7b9613292, one test file. Then `batch-12`'s answers for the same places: 7ebfd2529.
3. `cw-live` 30a6e87db: c73080a4b, the Makefile's test list.
4. `freedv-tail` 567c635bf: 63d62fe11, the changelog.
5. From `batch-12`: our own sends' ceiling at 1.037 (babfad99d) and the true middle of the spectrum sent (8833c14f5).
6. From `tx-guards`: only 10 m FM's hold (dbdc9ff4a), the same code as at 09a0156d9.

## Left out
- **The no-power trip (code 77) of `tx-guards`.** It needs more than the table: `Pmr171EepromCal_CarrierW` uses `wset_in` and `wattset_on_table` (`firmware/wattset`) and `Pmr171Meters_RxVolts` (`rxvolts.c`), which come with power in watts. It would have to be rewritten here, then reviewed. The branch's later commits were not looked at one by one.
- `batch-12`'s change to AM on a power table the user filled in. There AM still takes a quarter of the figure, as in batch 11, so its peak is well under the watts set.
- `band-4m`, and the FM review's findings 2 and 3 (watts).

## What meets
- **Key-up clears**: each filter once, in `TxProcessor_SoundClear`: `am-bench`'s second clears of the voice filter, the Hilbert pair and the EQ are out. FM's low-pass and FreeDV's tail are cleared there too. AM's own start stays in `TxProcessor_PrepareRun`.
- **AM**: the envelope peaks at the step's own drive (1.0), the audio is held to 90 %, and the limiter's 1.037 leaves it the same to the bit (`test_voicelim`).
- **AM's map** is made after each write of the power factor: four writes in two functions. The build of `test_ambench` stops if a write is added.
- **FM**: the limiter, low-pass and tones are `packet-bench-2`'s, unchanged by the other branches.
- **Unkeying in FreeDV's tail**: the other three branches add no TX-off path (searched).
- **#422**: its receive retune and `freedv-tail`'s refused retune are in one function. Text merged cleanly, but `test_rxlo` stopped building. With its stand-ins, `test_rxlo` and `test_fdvtail` pass. The RTTY and FT8 mends pass (`rttytx`, `ft8`, `fxrun`).

## The FM review, finding 1 (9dfd6fdbf)
`test_aprs_glue` and `test_keyer_glue` now check at each key-up that the path rule knows of the packet or the clip, and that it is dropped after TX. The check is where the test's radio keys, not in the request: a packet's flag is set just after its request, in the same main loop pass. A packet's flag also stays one pass (10 ms in the test) after TX ends.
Finding 7 (manual, README and known issues still say another chip makes all narrow FM from 28 MHz) is not done.

## Room
ARM objects (`-fno-lto`), batch-11b against this branch: bank 1 +7,330 B, sectors 8-9 +480 B, RAM about +3,040 B.

| | Free on batch 11 | Left | Over the floor |
|---|---|---|---|
| Bank 1 | 40,020 B | 32,690 B | 8,114 B |
| Sectors 8-9 | 7,072 B | 6,592 B | 2,496 B |

An estimate: the link drops unused functions, optimizes across files, and may add C library maths. The build gives the real figure.

## Tests
- 0 failed: 57 test programs at 9dfd6fdbf, before the hold and the merge of `master`. At 8c8ef44f3, 36, among them `fdvtail` (6,039 checks), `txc_glue`, `txcarrier`, `spur`, `aprs_glue` and `keyer_glue`. `rxlo` at 468e477e1.
- Four tests didn't build after the merges and lacked only stand-ins, now added: `fdvtail`, `refusal_send`, `vfoctl_glue`, `rxlo`. No check was loosened.
- `make check` exit 0. Web tests: 854 passed, 0 failed.
- ARM syntax, transmit and receive-only: 750 files, one error each, the missing `js8_tables.c`, which only the full build makes. The two files changed since: 0 errors.
- Each of 15 rules undone once in a copy: 15 caught (built, ran, exit 1). One, AM's map after a power set, passes `pwrfloor_glue`; `rmsteps_glue` catches it.
- Not run: the firmware build, panelsim, cargo, the Python tests, the full host suite.

## Next
The build, not queued:
`fwrx batch-12a test_ambench test_wattstab test_voicelim test_digsend test_fmdev test_txpeak test_txmove test_rmsteps_glue test_pwrfloor_glue test_banddrive test_fdvtail test_fdvframe test_btmod test_vox_glue test_tuneoff test_pttrefuse test_refusal_send test_rxlo test_vfoctl_glue test_chanui_keyed test_cwfilt test_afxbp test_aprs_glue test_keyer_glue test_txc_glue test_txcarrier test_spur test_streams_glue`
