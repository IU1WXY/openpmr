# Report: chan-recall-mode (a recalled channel came up in the wrong mode)

Branch `chan-recall-mode`, from master 6f8ae341. Found by Aram on #72 (code only); no radio used.

## The fault
`recall()` in `pmr171_chanui_glue.c` set the mode before `df.tune_new`, through `set_mode()`, which asks
`RadioManagement_IsApplicableDemodMode()`. Under the LSB/USB auto-select (default: on, 60 m aside) that
judges LSB or USB by the old dial and refuses the other; its AM, CW, DIGI and FM checks are the mode
key's skips. A refused mode leaves the old one, so a TX on the channel went out in it. `restore_vfo()`
(leaving the channels) and the memory scan's retune had the same order. DIGI's side was set by the
auto-select from the old dial too (a 14.074 MHz DIGI channel came up DI-L from 7.1 MHz).

## Recall paths found
- Channel list enter and recall keys (`act()`: CUI_A_ENTER, CUI_A_RECALL); CAT 0x42 (`Pmr171ChanUi_CatMode`)
  goes through the same `act()`.
- Memory scan: `scan_tick()` retune and its stop recall.
- Leaving the channels: `restore_vfo()`.
- The operator protocol only reads channels (`memmap_chan_get`); it recalls none.

## Fix (commit in the PR)
- `set_mode()` sets the mode, CW side and DIGI side exactly, with no auto-select or mode-skip check;
  FM still needs the I/Q shift (`ts.iq_freq_mode` off leaves the mode; whether that can happen on the
  PMR-171 is not known).
- `recall()`, `restore_vfo()` and the scan set `df.tune_new` first, then the mode.
- `save_vfo()` keeps `ts.digi_lsb`, so leaving the channels restores DI-L or DI-U as it was.

## Defaults chosen
- A DIGI channel comes up DI-U: the channel record has no DIGI side field (stock CAT modes), and USB is
  the project's default. Saving DI-L to a channel still stores plain DIGI; a side field would need a
  record format change (not done).
- Mode skips (AM, CW, DIGI, FM off for the mode key) no longer stop a recall: the saved mode wins.

## Tests
`firmware/test/test_chanrecall_glue.c` (target `build/test_chanrecall_glue`, in `make test`): cuts the
real `set_mode`, `set_cat_mode`, `recall`, `restore_vfo` out of the glue and the real
`RadioManagement_IsApplicableDemodMode` and `RadioManagement_SSB_AutoSideBand` out of
`radio_management.c`. 12 checks: 7.1 LSB from 145 FM and from 14.2 USB; 14.2 USB from 7.1 LSB; 3.6 USB
under auto ON; FM with FM off for the mode key; CW-L, AM and DIGI with mode skips; DIGI side from a
7.1 dial; a split channel; `restore_vfo` to USB and to DI-L. On master's glue all 12 fail; on the fix,
all pass. The scan path has no host test (its retune needs `scan_step`); it got the same order change.
No full host suite run (the merge-check queue runs it).

## test.11
Yes: test.11 has the same fault. The fork's tag `v1.0-beta1-test.11` (eaf48bce4, in the old fork repository)
has `recall()` calling `set_cat_mode()` before `df.tune_new`, and `set_mode()` asking
`RadioManagement_IsApplicableDemodMode()`. For the known-bugs list.

## Firmware build
`tools/build-uhsdr.sh firmware-pmr171` on e2f2b81d, started detached (pid 3616302); it waited on CPU
load, then built. It had not finished when the job's call budget ran out, so bank 1 free is not known.

## Next
Read the build log's end for its result and bank 1 free (pid 3616302; log
`scratchpad/chan-recall-mode/build1.log` of the job's session), then put them here.
