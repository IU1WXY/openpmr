# tuner-cw-carrier: the tune carrier in CW, the mode put back after

Brief `docs/briefs/tuner-cw-carrier.md`. No radio, no TX.

## What the stock does (`docs/stock-firmware.md`, tuner bullet)
The stock's key helper saves the mode and the power level, sets CW, steps the level down once when it is FULL, keys, runs the tune step, then unkeys and restores (high for the code). Not clear from the doc, so not built from it:
- which CW side (CW-U or CW-L) the stock sets: ours keeps the user's own CW side (`ts.cw_lsb`), USB-side by default;
- whether the stock restores the filter: the doc says "the mode and power level"; ours restores the filter as the brief asks;
- what "mode 4", where the stock refuses keying, is.
- a power-off in the middle: the stock keeps its saved mode in RAM; what it saves at power-off is not traced.

## Done
1. `firmware/tuner`: `tun_mode_take` / `tun_mode_give`, a keeper for the radio's mode, CW side, DIGI side, digital mode, filter and dial. A second take while held keeps the first (never saves CW as the user's mode); give works once. Commit: see below.
2. `test_tuner`: every mode (LSB, USB, CW, AM, FM, DIGI, each with its own sides and filter) through eleven ends: matched, failed, refused by the TX range, refused by TX lock, refused at the key-up, an SWR trip, PTT, stop, power up, unkeyed, power-off in the middle. Each comes back the same; the range and lock refusals never key.

## Next
The glue (`pmr171_tuner_glue.c`): take and set CW before `tun_start`, give back at every end and in a new `Pmr171Tuner_PowerOff` called before the power-off save.
