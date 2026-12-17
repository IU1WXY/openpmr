# chan-recall-2: Aram's #98 follow-ups

Branch `chan-recall-2`, on #98's head bda13e77. Host tests only; no radio.

## Done (6bf284ba)

All in `pmr171_chanui_glue.c`, each with checks in `firmware/test/test_chanrecall_glue.c`.

1. UP, DOWN and the knob while keyed. `act()` now holds a recall, a channel entry or a VFO restore while TX is requested or on (`ts.ptt_req` or `TRX_MODE_TX`), in `tx_held`, the hold the list close already used. `tx_release()` does it once the radio is back in RX, on the channel the knob ended on. Nothing changes the frequency or mode on the air. Checks at lines 176-189.
2. An RTTY or PSK band scan through an FM priority channel. `scan_begin()` keeps the scan's own mode, side and DIGI codec (`scan_own_save()`); a band step goes back to them, and only a priority channel (`o.on_prio`) takes its record's mode. A SAM scan comes back as SAM the same way. Checks at lines 191-200.
3. `save_vfo()` keeps `digital_mode`, and `restore_vfo()` puts it back through `set_mode_dig()`, which turns the old codec off first, as the mode key does. Checks at lines 202-207.
4. The CW shift: `recall()`, `restore_vfo()` and the scan set the dial once more after the mode. Checks at lines 209-220.

## Before the fix

The new checks were run against copies of the new glue with one fix undone at a time: fix 1 undone fails lines 178, 180, 182 and 185; fix 2 fails 195 and 200; fix 3 fails 203, 205 and 207; fix 4 fails 211, 214 and 219. Against bda13e77's glue itself the test doesn't build, since `act()`, `keyed()` and `scan_own_save()` aren't there.

## Choices

- A recall turned to while keyed is held, not dropped: the channel shown stays the channel the radio goes to at RX, as the existing list close does.
- A band scan's priority channel whose record mode matches the scan's is given the record's mode (for DIGI, RTTY or PSK stays on, as a recall keeps it).
- Two existing scan checks gained `scan_own_save()` and `.on_prio = 1`, so the stubbed `scan_step()` says what `scan.c` says on a priority visit (`o->on_prio`, scan.c line 117). Their assertions are unchanged.

## Not done or not known

- `pmr171_decoder` (the mode key's decoder) isn't touched when the codec comes back; whether the RTTY or PSK decoder needs restarting after a scan or a VFO restore is not known. A radio receive test with RTTY would settle it.
- Not tried on a radio.

## Tests on 6bf284ba

- test_chanrecall_glue: ok. It is the only test that cuts from this glue file.
- Firmware build (`tools/build-uhsdr.sh firmware-pmr171`): see Next.

## Next

- The firmware build, owed: a merge check was running at hand-back (2026-12-17 08:40 UTC), so it wasn't started, per the brief.
