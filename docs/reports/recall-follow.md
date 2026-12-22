# recall-follow: Aram's two follow-ups on #260

Branch `recall-follow`, from `recall-keyed` 075a6194 (#260's head, approved). Code in e7f054ae and 4721b426 (e7f054ae alone does not build its test: a run line names the row 4721b426 adds).

## 1. Power-off keyed: save without applying
- `Pmr171ChanUi_PowerOff` now returns at once while `ts.txrx_mode == TRX_MODE_TX`: no mode, filter path, I/Q, split or power change mid-TX.
- Why not unkey first: that would put a second TX switch outside the PTT handler, and no caller reaches it keyed today. Checked: the power key's hold and CAT 0x0C's off (`ui_driver.c` STATE_HANDLE_POWERSUPPLY, `glue_power_off`) and the low-voltage off all need RX; the update's save (`fu_enter`) runs only after `fu_why` refuses TX and a waiting key-up; `UiDriver_PowerDownCleanup(false)` does not call PowerOff. So the guard only closes a path that cannot be reached now.
- Keyed, the saves still store the VFO's own: `Pmr171ChanUi_SaveOwn` gives them `vfo_own` while a channel is applied, as the autosave does. Not covered keyed: a HERE move still waiting with a channel applied saves the VFO's own frequency, not the moved one (at RX the move's frequency is kept, review-260f 4).
- Test `k_poweroff_keyed`: on 9, keyed, PowerOff changes nothing and SaveOwn gives the VFO's frequency, power, tone and split. On 075a6194's glue: 2 failed.

## 2. Keyed move off an applied channel: at once where safe
- `Pmr171ChanUi_FreqMoved`, keyed with a channel applied: the VFO's own tones are set at once; its power is set at once only when it is no higher than the power in effect (a higher level index is less power: `PA_LEVEL_FULL = 0`, and steps are `PMR171_POWER_STEPS - step`). A raise, the split and the rest wait for the HERE apply at RX, as before.
- Why not refuse the move: the glue hears of a move only after its caller made it (`FreqMoved` returns nothing), so a refusal would mean a check before each of the 18 move sites in 10 files. A keyed move never raises power, as the keyed-move rules already require.
- Split stays until RX: changing it keyed moves the TX frequency, which only the keyed-move path's own checks should do. Not changed.
- Tests `k_move_keyed` (VFO level 1, a raise: tones at once, power at RX) and `k_move_keyed_lower` (VFO level 4: both at once). On 075a6194's glue: 1 failed each.

## Tests
- On 4721b426: test_chanui_keyed 0 failed (105 rows ok), test_chanui 0 failed; both built under `nice` with no errors or warnings.
- Before (the new test file over 075a6194's glue, `CKG_SRC`): test_chanui_keyed 4 failed, all in the three new rows.
- The brief asks for "the 14 suites #260's report lists": `docs/reports/recall-keyed.md` names 13 suites and no list of them ("which they are is not known", its round 16 line). Only the two above were run; the merge-check queue runs the full suite. No firmware build run.

## Left for review
- Aram's low points (HERE sets split off, WriteOwn's cw_lsb, digi_lsb and DCS, a USB TX-off bit keyed) are not in this job.
- Setting CTCSS keyed changes only the subaudible generator's frequency (`set_tones`); whether the stock or the radio has any trouble with a tone change mid-TX is not known: not tested on the radio.

Next: the coordinator merges #260, then this pull request (base `recall-keyed`).
