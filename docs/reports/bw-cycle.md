# bw-cycle: the BW key steps through every width (15 Dec 2026)

Cause (fork 69d256ed). BW press runs `UiAction_ChangeFilterBW` (`ui_driver.c:7202`), which asked `AudioFilter_NextApplicableFilterPath(PATH_USE_RULES, ...)`. With `PATH_USE_RULES` a path counts only if it is in the mode's path memory slots 1-4 (`AudioFilter_IsInPathMemory`, `audio_filter.c:967`) or is Custom (path 87, SSB and CW only, `audio_filter.c:1025-1029`). Only FM's slots are filled (paths 1, 2, 3 by `AudioFilter_SetDefaultMemories`, `audio_filter.c:1324`, from `uhsdr_main.c:497`); the others load as 0 from the settings store (`ui_configuration.c:1132`). With nothing found, the search returns the path it started from. So: LSB, USB and DIGI (all filter mode SSB) went from the 3.2k BPF to Custom and stayed there; CW from 500 Hz to Custom and stayed there; AM never moved. FM did cycle 3.6k, 5k, 6k (the old-rule test shows it).
The FM reading of 1400 then 500, 500, 500: STATE took the width from `FilterInfo[FilterPathInfo[p].filter_select_id]` (`pmr171_oproto_glue.c:325`), but `filter_select_id` is a slot number (1 on all three FM paths, so 500 Hz), not a width id; `FilterInfo` is indexed by the width id (`audio_filter.c:1318`). The same lookup was in the link's filter set (`pmr171_oproto_glue.c:384`) and in the mode key's nearest-path search (`pmr171_modekey_glue.c:43`).

Fix (fork commit cb268f31, main commit 36372bef). `filtsel_bw_next` (`firmware/filtsel/filtsel.h`): each press takes the next width the mode allows, narrow to wide, then Custom where the mode has it (SSB, CW), then wraps to the narrowest. A width with several paths takes the one named as the mode's default (SSB: BPF), else its first. Narrow to wide is also the stock's order: its BW steps the paths in table order, which is narrow to wide, and wraps (`docs/stock-firmware.md:186`). The remembered path per mode is kept as before (`filter_path_mem[mode][0]`). The three width lookups now use `FilterPathInfo[p].id`. The BW key no longer reads UHSDR's path memory slots 1-4.
Presses to come round: CW 8 (7 widths, 300 Hz to 2.3k, + Custom), LSB/USB/DIGI 31 (30 widths, 300 Hz to 10k, + Custom), AM 21 (1.4k to 10k), FM 3.

Tests: `test_filtsel` 154 checks, 0 failed. Rebuilt with `-DBW_OLD_RULE` (UHSDR's rule in place of the fix): 9 failed (CW, SSB and AM cycles, the per-mode orders, BPF choice, default start). The STATE width fix has no host test (glue code); the radio row checks it.
Build: BUILD.

Radio row for the coordinator (receive only; read the screen's filter width and STATE `filter_hz` after each press; BW short press each time):
1. 14.074 USB: from 3.2k, BW 31 times: 3.4k, 3.6k, 3.8k, 4.0k, 4.2k, 4.4k, 4.6k, 4.8k, 5.0k, 5.5k, 6.0k, 6.5k, 7.0k, 7.5k, 8.0k, 8.5k, 9.0k, 9.5k, 10.0k, Custom, 300, 500, 1.4k, 1.6k, 1.8k, 2.1k, 2.3k, 2.5k, 2.7k, 2.9k, 3.2k.
2. 3.503 LSB: the same 31 steps from 3.2k (LSB shares USB's filter mode, so its remembered width is USB's).
3. 7.030 CW: from 500, BW 8 times: 1.4k, 1.6k, 1.8k, 2.1k, 2.3k, Custom, 300, 500.
4. 146.520 FM: from 3.6k, BW 3 times: 5.0k, 6.0k, 3.6k.
Start widths assume no width remembered from earlier tests; otherwise the order is the same, starting after the remembered one. Custom's STATE width is 4800 (its path's id). Not known: what the pushed SETTING carries for the width (not traced).
