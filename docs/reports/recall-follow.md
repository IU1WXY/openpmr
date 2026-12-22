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

## Round 2 (recall-follow-2, review-277's findings; code 539effe4)
- Rank 2 and 3, fixed in 539effe4: `Pmr171ChanUi_FreqMoved` keyed now only notes the move (its frequency, clamped).
  `RadioManagement_ChangeFrequency` gives its word through the new `Pmr171ChanUi_MoveTaken(dial_freq, taken)`: refused
  in the unkeying branch and by the relay rule, taken just before `MoveFactor`, and nothing during the TX switch.
  Taken, with a channel still applied: the VFO's tones, and `SetPowerLevel` only when `vfo_own.power > ts.power_level`
  (strictly less power); the drive factor is then held at or below its value before the call, and `MoveFactor` caps it
  for the new frequency after. A refused move sets no tones and no power. The note clears at RX (the HERE apply has it).
- A frequency the clamp changes after `FreqMoved` doesn't match the note, so its tones and lowering wait for RX (safe).
- Goal 2, traced: a key-up before the RX apply waits for it. Both TX switches check `Pmr171ChanUi_KeyUpWait()` first
  (radio_management.c: tune before its `SwitchTxRx(TRX_MODE_TX,true)`, the PTT request before `SwitchTxRx(TRX_MODE_TX,false)`;
  the mic's PTT, CAT, VOX, keys and apps all key up through the PTT request), it is 1 while `want.set`, and the Tick's
  apply runs at RX whether a key-up is asked or not. So no re-key with a raise or a split pending: no fix needed.
- Tests, each failing on 8d745dd6's code (old glue and old radio_management.c; logs in the job folder):
  - test_chanui_keyed: the stub's `SetPowerLevel` now sets `ts.tx_power_factor` from scratch (`pf_fresh`). New rows:
    an equal-level move (no power call, factor kept), a lowering and a second keyed move (factor never raised, no second
    call), a move the relay rule refuses (no tones, no power, then the VFO's at RX), and a re-key before the RX apply
    (held, split on until RX, then keyed on the VFO's settings without split). The two round-1 move rows now let
    ChangeFrequency take the move first. On 8d745dd6: 5 failed (equal 1, factor 2, refused 2); the re-key row passes
    there, as goal 2 found.
  - test_txmove: the cut (tools/txmove_cut.awk) now runs on through the relay rule and the move's factor. New rows: the
    relay rule refuses (word "refused", factor kept, TX on), taken (word before `MoveFactor`), an unkeying refusal, the
    TX switch's own call (no word). On 8d745dd6: 3 failed.
- Runs on 539effe4: test_chanui_keyed 0 failed, test_chanui 0 failed, test_txmove 0 failed, no build warnings.
  Not run: the full host suite, the firmware build, the radio.
- Left for review: `UiDriver_DisplayBandForFreq`'s own `HandlePowerLevelChange` on a band change (review-277: not traced
  whether it runs keyed) is unchanged; `SaveOwn` keyed after a move still saves `vfo_own.rx` (unreachable now).
- Next: the coordinator's merge check of #277.
