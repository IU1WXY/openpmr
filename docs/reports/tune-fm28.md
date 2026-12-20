# tune-fm28: a tune's key-up known as a tune before the TX checks run

Brief: `~/.local/state/openpmr/briefs/tune-fm28.md` (not in the repository). Branch `tune-fm28`, from master dfd90147. Nothing keyed, no radio.

## The fault (confirmed by reading the code and by a host test)

- Every tune keys through `RadioManagement_Tune(true)` as `ts.tune = RadioManagement_Tune(true)`: the "." hold (`pmr171_uikeys_glue.c`:827), the SWR sweep (`pmr171_swrsweep_glue.c`:95), the tuner (`pmr171_tuner_glue.c`:327) and UHSDR's own tune (`ui_driver.c`:7382).
- `RadioManagement_Tune` runs the key-up inside `RadioManagement_SwitchTxRx(TRX_MODE_TX, true)`, and `ts.tune` is only set from its return. The key-up checks (`Pmr171TxCarrier_FmHiRefused` at `radio_management.c`:1535, `Pmr171TxCarrier_Key` at :1680) read the mode through `txc_fill`, which took `in->tune` from `ts.tune`: 0 at that point.
- So a tune in FM at 28 MHz or above was keyed as plain FM at the BK4819's level, not refused as `txc_fill` means it to be; and CW's tune offset (750 Hz) was not used at the key-up either.
- Host test (commit below, before the fix): `FM 28.4 MHz tune: the key-up check knows it's a tune (0)` and `refused ... (tune 1, mode 1, glue 1, level 1)`: keyed, in TX, at the tune level.

## Done

Commits are listed under Next until each is pushed.

## Next

- Fix: a flag in the txcarrier glue, set by `RadioManagement_Tune` over its key-up only.
