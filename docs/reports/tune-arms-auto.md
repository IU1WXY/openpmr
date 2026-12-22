# tune-arms-auto: a short TUNE press arms auto tune at SWR 2.0

Pull request #233 (draft) into `autotune-run` (#168, on #135). Branch `tune-arms-auto` from `origin/autotune-run` 7a7dfe99. No radio.

Why: the owner, 21 Dec 2026, asked that ours work as the stock does: a short TUNE press switches the tuner on and it waits for a high SWR; a long press tunes at once.

## Done

- 719d3603 (code and tests):
  - `PMR171_TUNER_AUTO_DEFAULT` is 20 (SWR 2.0) in `pmr171_tuner_glue.h`; it feeds the store's default (`ui_configuration.c:639`) and the start value (`pmr171_tuner_glue.c:53`). Comments in both headers updated. The library's own default (`tun_cfg_default`) stays off; the glue sets `auto_x100` from 567. 566 (Antenna tuner) stays off by default. The short TUNE press already switches the tuner on or off (`Pmr171Tuner_Key`, glue :293), so nothing else changed there.
  - Aram's first condition, built: `tun_auto_hold` (`tuner.c:783`, field `auto_held`, `tuner.h:241`) makes `tun_auto_want` say no (`tuner.c:795`) until `tun_auto_restart` at the next key-up. The glue's `auto_source_held` (glue :391) holds a key-up while CAT's PTT (`CatDriver_CatPttActive`: our CAT and the FT-817 driver), the app's link PTT (`Pmr171Oproto_PttActive`, PMR171_CAT builds), the CW beacon, the CW text sender, an Olivia send, an APRS send, a digital mode (`DEMOD_DIGI`) or the computer's audio (`TX_AUDIO_DIG`, `TX_AUDIO_DIGIQ`) is active; a hold also drops a pending auto tune (glue :423).
  - Help of 566 and 567 (`settings.c:428-430`) rewritten; 566's no longer says tunes are held off (see Found).
  - panelsim's `stubs.c` gains `Pmr171Olivia_Keyed` and `Pmr171Aprs_Holding` (it builds the tuner glue without those senders).
- 7a2ff161 (docs): the CHANGELOG line and the manual (`04-settings.md`, `05-transmitting.md`, `10-what-it-doesnt-do-yet.md`).

Tests that would fail before the change: test_settings "Auto tune at SWR: 2.0 by default" (the glue defined the default as OFF); test_tuner "a held key-up: no auto tune" and the hold checks (no `tun_auto_hold` before); test_tune_glue "CAT's PTT: held" and the other source checks (no `auto_source_held` before). Not run against the old code: they don't compile there.

## Aram's three conditions (review of #135, `docs/reports/autotune-default.md:43-46` on `origin/autotune-default`)

1. No auto tune after a transmission from CAT, the app, a digital mode or the beacon: built here (above). Choices made that Aram or the owner may want changed:
   - The computer's audio (`TX_AUDIO_DIG`/`DIGIQ`) counts as a digital mode, so SSB voice from a computer also never auto tunes.
   - The app's link PTT counts as the app. Not checked: whether the Bluetooth mic's PTT reaches the radio through `Pmr171Oproto_PttActive` (`pmr171_oproto_glue.c:185`); if it does, a Bluetooth mic key-up never auto tunes either.
   - VOX is not held: Aram's review lists VOX among the paths, but not in the three conditions. A digital program keyed by VOX is held only through its audio source or mode.
   - The CW text sender is held as "the app" (it sends text from the link).
2. A message on every link: partly met, not built further. TUNER_STATE goes to every app session on each tuner state change (glue :528-537, `Pmr171Oproto_PushTuner`), so an auto tune's start reaches the app. CAT links (our CAT, FT-817/Hamlib) get nothing: those protocols have no message the radio sends unasked. Whether TUNER_STATE meets "a message", and what to do for CAT links, is a choice for Aram and the owner.
3. The correct power text: met on this branch. The auto tune says "Auto tune, lowest power" or "Auto tune at tune step" from `level_for`, the power it keys at (glue :379, `level_for` :343; fix-133-5), and the long press likewise (glue :306-307; fix-133-14); test_tune_glue cuts both out and checks them.

The 0.25 W floor on the scaled reading (:47): not done here. The glue gets `m->pwr.fwd_w` (`pmr171_meters_glue.c:130`), which Aram's review says is the scaled reading, so a Power meter scale of 500 % or more lets readings from 0.05 W through. #107 (open on 21 Dec 2026) fixes it.

## Found

- 566's help said "Tunes are held off for now: its relays are untested", and the CHANGELOG line said so too, but `tools/build-uhsdr.sh:202` builds firmware-pmr171 with `-DPMR171_TUNER_RELAYS` (master too), so tunes run in that image. I dropped the claim from the texts I rewrote; other docs that may say it were not searched.
- Aram's review of #135 said a default that keys the radio without the operator asking is his call to make. This pull request needs his approval.
- A radio that already has a value saved for 567 keeps it (`autotune-default.md:40`); radios that saved off stay off.

## Defaults chosen

567 default 20 (2.0), as the brief. TUN_AUTO_RUN (4 results in a row) unchanged.

## Checks

On 719d3603: test_tuner 1313 checks, 0 failed; test_settings 6433454 checks, 0 failed; test_tune_glue 0 failed. Full host suite: not run (merge-check queue). firmware-pmr171: not run. A merge check (worktree check-222) had run 20 minutes at 13:49 UTC, past what this job's budget could wait; no build of mine was started or left on the lock.

## Docs out of date

None known beyond Found's first point.

## TX integration review 2: M1 and L3 (refusal-ends-tune, 22 Dec 2026)

- M1 confirmed: in P_KEY the engine waits up to TUN_PREP_MAX_MS (1 s) for TX while the glue asks
  RadioManagement_Tune(true) every tick, so a refusal that clears within 1 s (FM closed by the first ask,
  hop turned off) keyed the tune late. 2533b7b92: a refused key-up (TX not up after the ask, any reason) ends
  the tune at the next tick (tun_in_t.key_refused, TUN_RES_UNKEYED, no new end code); the user presses again.
  Test 43b5ab36b (test_tuner_glue): failed on 845499568 (asked 1, keyed 2), passes on 2533b7b92.
- test_tuner_glue did not build on this branch (b0142710): auto_source_held and relay-rest-hf outgrew its
  stubs. 845499568 adds them (stubs only).
- L3: a voice keyer clip (Pmr171Keyer_Holding) now never starts an auto tune (2533b7b92). Test 43b5ab36b
  (test_tune_glue) did not build before it (its keyer stub unused, -Werror), passes after. The Bluetooth mic
  and the link were held already: CatDriver_CatPttActive returns true for both (pmr171_cat_glue.c:896).
  Whether the operator's own Bluetooth mic should be held is not decided here.
- Tests on 2533b7b92: test_tuner_glue 72 checks, test_tuner 1428, test_keygate_glue 23, test_tune_glue: 0 failed.
- Firmware build on 2533b7b92 (tools/build-uhsdr.sh firmware-pmr171): rc=0, errors=0, warnings=36 (whether any is new: not compared).

## Aram's review at 140222183 (22 Dec 2026)

- Point 1: TX up and not the tune's (`tx && !ts.tune`: the dit paddle, an FT8, APRS or keyer hold, USB VOX) ends a
  pending tune ("Tune stopped") or a running one (TUN_RES_PTT), so Tune(true) never takes that TX over; the dit
  line is in .ptt (3ac2ba6de). Tests 4dbc2ae2e (test_tuner_glue, through the tick): 4 failed on 4dbc2ae2e, 0 on
  3ac2ba6de. The tune's own unkey sets RX and ts.tune in one call, so its gaps don't read as another TX.
- Point 3: panelsim builds the tuner glue (mainbuild.py:24): stubs for Pmr171Keyer_Holding, Board_DitLinePressed
  (ae4dd8741) and Pmr171TxSwitch_Ran (7a85add7d: the stall guard's, not on master, reached through
  txswitch_glue.h). panelsim (mainbuild.py --relays) on 7a85add7d: both elfs built; on ae4dd8741 its link failed on Pmr171TxSwitch_Ran.
- Point 5: the gate's comment in radio_management.c no longer says the tune asks again (3ac2ba6de).
- Not changed, open: point 2 (latch tx_by, allow only LINE/PADDLE), point 4's other tick tests (a held key-up
  with high SWR, a hold mid key-up; reset() turns auto off), point 6 (the armed state persists; the T icon),
  point 7 (the Bluetooth mic), point 9 (a computer on the mic jack counts as the operator).
- Tests on 7a85add7d: test_tuner_glue 82 checks, test_tuner 1428, test_keygate_glue 23, test_tune_glue: 0 failed.
- Firmware build on 7a85add7d (tools/build-uhsdr.sh firmware-pmr171): rc=0, errors=0, warnings=36.

## Next

firmware-pmr171 through `tools/build-uhsdr.sh` on the last commit, once no merge check runs.
