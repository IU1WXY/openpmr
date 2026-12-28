# app-hand: a tap in the app is the user's hand (28 Dec 2026)

Branch `app-hand`, cut from `sb-pick` (#475, 6715ffa98); the pull request comes after #475. No radio, no probe.

## 1. The app's PTT on in the pass another holder lets go
- Cause: with the release asked for and not yet taken, `ts.txrx_mode` is still TX, so `opctl.c`'s `ptt()` answered "another source" and the release then ended TX.
- Mend: one condition in `radio()` (`pmr171_oproto_glue.c`). TX that is up only for a plain release (`RadioManagement_LettingGo`) isn't another source, as a carrier already isn't. The PTT is then asked every check (TX lock, TX range, protection) and holds the over from there, as CAT's PTT does. A stop isn't a plain release, so a PTT on after a stop is refused as before. The TX timer runs on: it is one over.
- Tests (`test_pttend`, `one_pass`): six holders whose release is a message, by the app on USB and on Bluetooth, in two modes. Before the mend 48 of the new checks failed, all of them the over not held. The rest already passed and still do: TX ends in the handler's next pass when the app lets go, its link goes or lapses in the same pass or later, control is taken back, TX lock refuses, a stop comes first, or the app's press comes before the other release (refused, as before).
- A bare stop request while the app holds the PTT doesn't end the over; it doesn't for any holder today ("ESC while the PTT is held" in the same test).

## Next
- Part 2: the by-hand field of STATE_SET, the app's side, mode, band and dial.
