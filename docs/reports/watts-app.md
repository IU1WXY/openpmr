# watts-app: power in watts in the app, on the link and in the files (25 Dec 2026)

Job 4 of setting power in watts, on `watts-app` from `watts-power` (a1dab6d76). Not finished: "Next" has the rest. No radio was used, nothing was keyed, and no firmware has been built.

## Done
**The radio's side of the link (91fdc3654), the text of it in `docs/protocol.md` (ea17db0a1)**
1. Channel tag 0x0E, u16 watts in 0.1 W, 0 while the channel's power is a step. A radio lists it in CHAN_INFO only when its board has the built-in table. Older radios skip the tag, by the parser they have.
2. An older app keeps a tag it doesn't know and sends it back beside a step the user may have changed. So with both sent, the watts count only with the step the radio keeps beside them, or when both are what the channel holds. Any other step wins. That app's copies and backups keep the watts; its CSV has only the step.
3. Bit 5 of the second capability word: the radio takes watts.
4. STATE ends with two more figures, by the radio's tables: what the power in use gives, and the most the band gives under the hold and the watt protection. They are worked out only when a STATE is sent, and never cause one. The time that takes on the radio is not known.

**The app (3b81fa428)**
1. The power box is in watts on a radio with bit 5. It shows "This band gives 14.5 W at most." when the figure is over it, and "Step 9 is set, about 3.2 W." for a saved step. Refused watts say why. On an older radio the box is as before.
2. The box holds steps when the radio's row "Power set by" says Steps. **That row doesn't exist yet**: `watts-screen` makes it. I put store id 1015 (0 Watts, 1 Steps) in `codes.md` for it. Another id or order: change `POWER_BY` in `web/oproto.js`.
3. Channels: the table and the bulk edit take watts or a step. Watts go alone to a radio that lists the tag; an older one gets the step beside them, or, with no step, the write is refused with the reason.
4. Files: a "Power W" column beside "Power step", and CHIRP's Power both ways up to 20 W. With both columns filled, watts win on a radio that takes them. Watts typed in the app but not yet written export with step 1 beside them, so an older app sets less. Files without watts load as steps.
5. Settings files: watts under 1 W are left out, as missing, on a radio before `watts-power`, which would store them and refuse to key.
6. The Hamlib server: RFPOWER sets the same step as before. With "100 % means 20 W" on, it sets watts. `power2mW` and `mW2power` answer by that rule; with the row off, only for the power in use on the frequency in use, because the radio tells no other step's watts. Else they answer -11.
7. The "100 % means 20 W" row was already in the app's settings list from `watts-power`.

## Tests
- On the code of 91fdc3654: `test_memmap`, `test_chanui_keyed`, `test_pwrfloor_glue` (372,497 checks), 0 failures. Just before the last small rename in it: `test_chanui`, `test_oproto`, `test_helloack_glue`, `test_streams_glue`, `test_chanrecall_glue`, `test_setstate_glue`, `test_vfoctl_glue`, 0 failures. `armsyn.sh` since a1dab6d76: 39 files, 0 errors.
- On the code of 3b81fa428: the app's tests, 861 passed, 0 failed (new: `web/test/watts.test.js`).
- The Hamlib server's Rust tests: 117 of the app's own passed, 0 failed, on the code of 3b81fa428 (all of them; `power_in_watts` is new). Nothing there was undone to see it fail.
- Undone one at a time: five rules of `web/channels.js` (watts kept from an older radio, watts sent alone, watts 0 with a step, the figure at or under, an old file's watts cleared); `watts.test.js` failed for each. The C rules were not undone.

## Not checked
- Whether Hamlib's NET rigctl client uses `has_power2mW=1` from `\dump_state` as meant. It was 0. Hamlib 4.7.2 is on this computer.
- The power box in a browser: no picture was taken.
- `tools/panelsim`: its stand-ins were edited, not built.
- The settings-file rule (item 5) and the page's reading of "Power set by" have no test yet.

## Next
1. The low-power line in the app. The radio's two limits (auto tune, SWR trip) come from `watts-screen`, by band; take them from there, not from typed figures.
2. `pmr171/pmr171/oproto.py`: tag 0x0E, bit 5, STATE's two figures and its watts, the command line's channel files; then `pmr171/tests`.
3. `tools/usbctl/usbctl.py`: `POWER_WATTS`. Check each place that puts a step back after a run: on this firmware that ends watts, so watts found set must be put back as watts.
4. Tests for the settings-file rule and for "Power set by"; undo the C rules one at a time (`chanui_ext_power_next`, `memmap_chan_set`, `LinkDw`).
5. `docs/rigctld.md` (the RFPOWER row, `power2mW`, `mW2power`), `CHANGELOG.md`, one picture of the power box and the channel table.
6. The firmware build, once the worktree is finished: `fw watts-app test_oproto test_memmap test_chanui test_chanui_keyed test_pwrfloor_glue test_helloack_glue test_streams_glue test_chanrecall_glue test_setstate_glue test_vfoctl_glue`.
7. A review of what the link can set.
