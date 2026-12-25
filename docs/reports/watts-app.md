# watts-app: power in watts in the app, on the link and in the files (25 Dec 2026)

Job 4 of setting power in watts, on `watts-app` from `watts-power` (a1dab6d76). Done but for the low-power line in the app ("Next"). No radio was used, nothing was keyed, and no firmware has been built.

## What can now key more or less power than before
1. **The app's power box** sends 0.1 to 20 W to a radio with bit 5 of the second capability word. The radio refuses what its watt protection doesn't allow. An older radio gets a step, as before.
2. **A program on the app's Hamlib server**: RFPOWER sets the same step as before. With the radio's "100 % means 20 W" on (off by default), 1.0 is 20 W and 0 is 0.1 W.
3. **A channel** written, copied, restored or imported keeps its watts, where it became the step under them before. It is sent as watts alone, or as a step with watts 0. An older radio gets the step, or the write is refused.
4. **A settings file**: watts under 1 W are left out on a radio before `watts-power`, which would store them and refuse to key.

## Where to look first
1. `chanui_ext_power_next` (`firmware/chanui/chanui.c`): which of a step and watts wins when CHAN_SET has both. An older app sends back watts it doesn't know beside a step the user changed: the step must win.
2. `wire` in `web/channels.js`: what goes to which radio.
3. `set_level` in `app/src/rigctld.rs`: the percent.
4. `Pmr171EepromCal_LinkDw` (`pmr171_eepromcal_glue.c`): only told, never keyed.

## This part of the job
1. **Python codec** (83b065f9c): tags 0x0D and 0x0E, bit 5, the step tops and the two figures in STATE. Five good and two bad vectors, which the C, Python and web tests all read. The `pmr171` command line sets no power and has no channel files, so it did not change.
2. **`usbctl.py`** (c1a024d0e): R4 and R10 put watts back as watts and read them back; a failure is loud and fails the row. They set nothing if the watts can't be read. R10 skips while "100 % means 20 W" is on. X and K rows already refuse with watts set. T1 to T3 set a step and put back neither a step nor watts, as before: not changed.
3. **Hamlib's client** (14e579bfb). With `has_power2mW=1` it asks the server and hands on the figure, or shows an error for -11. With 0 it works the figure out from the range in `\dump_state`, whose power is not stated: the installed 4.7.2 then printed 0 mW. So 1 is right. A new test runs the real `rigctl -m 2`.
4. **A fault found**: a step's own power read 0 on every band with the built-in table, so the app said "Step 9 is set." with no watts. Fixed in aece6891a and 1e6c98a18. A step over the hold or the watt protection still has no figure.
5. **aece6891a holds a broken line**: an undo run was cut off, and its line (a step told as the band's most) was committed and pushed. 1e6c98a18 puts it right. Don't build or review the commits between them.
6. The demo radio listed the watts tag it doesn't keep; it no longer does (14e579bfb).
7. `docs/rigctld.md` and `CHANGELOG.md` (19febf8db).

## The page in a browser
Chromium, with the demo radio made to answer as an old radio, as a new one, and as a new one set to steps. At 390 and 820 px wide: the right label, value and note, nothing past the edge, no script errors, and the channel table's choices right. At 1280: the new radio's box, value and note the same; the last runs for the old radio and the one set to steps failed, the page still loading on a busy computer. An earlier run at 1280 had the right label and value for both, but with the power box closed. "Power set by" (store id 1015, 0 Watts, 1 Steps, the same on `watts-screen`) turns the box to steps. Picture: `~/.local/state/openpmr/watts-app-power-390.png`.

## Tests
- C, on the code of 1e6c98a18: `test_pwrfloor_glue` and `test_memmap`, 0 failures. On the same code of their own parts: `test_chanui`, `test_chanui_keyed`, `test_oproto`, `test_helloack_glue`, `test_streams_glue`, `test_setstate_glue`, 0 failures. `armsyn.sh` since a1dab6d76: 39 files, 0 errors.
- Web, on 19febf8db: 865 passed, 0 failed. 1e6c98a18 changed no web file; a run on it was cut off by its time limit, with no result.
- `pmr171/tests` 184 passed, 2 skipped (83b065f9c). `tools/usbctl/test_usbctl.py` 807 passed (c1a024d0e).
- Rust: the 42 Hamlib server tests passed (14e579bfb). The app's other Rust tests were not run again.
- Undone one at a time, with a test that failed: 17 C rules, 11 rules of the app. Those that no test had caught got one.
- Rust, undone the same way: RFPOWER as watts, another step's watts, another band's, `mW2power`, and the flag in `\dump_state`: a test failed for each.

## Not checked
- Rust rules whose undo run did not finish, because a merge check started: RFPOWER 0 as 0.1 W, RFPOWER read as watts, over 20 W refused, and the two lines in `hub.rs`. `power_in_watts` has a check for the first three.
- `wattset_on_step` in `LinkDw`: with it undone no test fails. The table gives nothing on those bands anyway.
- The six new `usbctl.py` and codec rules were not undone.
- `tools/panelsim`: its stand-ins were edited in the first part, not built.
- The time the two figures take on the radio is not known.

## Next
1. **The low-power line in the app.** The limits are on `origin/watts-screen` (4a2929745): `Pmr171Tuner_PowerLimits(hz, &trip_dw, &tune_dw)`, 0.1 W for the mode in use, 0 not known. A trial merge into this branch has one conflict, `firmware/Makefile`. Then: put both at the end of STATE after `top_dw` (`docs/protocol.md`, `oproto.c`, `web/oproto.js`, `pmr171/oproto.py`, the vectors), and the line in `wattsView`, in the words of `tun_power_note`.
2. In that merge, let `LinkDw` take its figure from `Pmr171EepromCal_KeyedDw`, which `watts-screen` checks against the drive.
3. The Rust and `usbctl.py` undo runs above.
4. The build, after the merge: `fw watts-app test_oproto test_memmap test_chanui test_chanui_keyed test_pwrfloor_glue test_helloack_glue test_streams_glue test_chanrecall_glue test_setstate_glue test_vfoctl_glue`.
