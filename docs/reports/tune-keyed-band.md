# tune-keyed-band: can the frequency move while a tune carrier is keyed (21 Dec 2026)

Brief: `~/.local/state/openpmr/briefs/tune-keyed-band.md`. Branch `tune-keyed-band` from master 1e030df4. No radio.

## Finding: yes, the front panel's dial keys move it while keyed
Every main-loop frequency change goes through `RadioManagement_ChangeFrequency` (`uhsdr/mchf-eclipse/drivers/ui/radio_management.c:984`). Keyed, it unkeys on a move the TX policy refuses or one off the key-up's TX switch band (:992), puts the dial back on a move that would switch a filter relay (:1030), and lets any other move go on, still keyed. So a move inside the key-up's filter changes the carrier's frequency while `ts.tune` is keyed, and the tuner core never saw it (the glue passed `.hz = 0` in TX, `pmr171_tuner_glue.c:441` before this change).

Paths that write the dial, and whether they are refused while keyed (file:line under `uhsdr/mchf-eclipse/drivers/`; confidence from reading the code, not run on the radio):

| Path | Where | Keyed |
|---|---|---|
| Knob | `ui/ui_driver.c:3810-3813` | refused (RX only) |
| Link's knob steps | `ui/ui_driver.c:3779` | refused (RX only) |
| BAND keys, band change | `ui/ui_driver.c:3714`; BAND hold `:7682` | refused |
| Front panel LEFT/RIGHT, TUNE10/TUNE100, typed frequency, band list pick | `pmr171/pmr171_uikeys_glue.c:903, 908-909, 912`; `band_to` `:263` skips only the band memory in TX (`:272`, `:289`), then `tune_to` `:191-196` writes `df.tune_new` and retunes with no TX check | **moves while keyed** (inside the filter) |
| Key route while keyed | `pmr171/pmr171_uikeys_glue.c:1022`: `tx_watch` ends only the DOT hold's carrier, then `apply()` `:1052` | keys act during a tuner tune |
| Hand mic keys | `pmr171/pmr171_uikeys_glue.c:183`: not read in TX | refused |
| CAT set frequency | `pmr171/pmr171_cat_glue.c:251` | refused |
| CAT VFO swap, CAT band | `pmr171/pmr171_cat_glue.c:305`, `:767` | refused |
| Link STATE_SET (RX/TX frequency) | `pmr171/pmr171_oproto_glue.c:402`, `firmware/opctl/opctl.c:263` (`!ptt && !tx && !tx_req`) | refused |
| Satellite tracking | `pmr171/pmr171_sat_glue.c:231` | refused (waits for receive) |
| Channel scan | `pmr171/pmr171_chanui_glue.c:365` | refused |
| FT8 back | `pmr171/pmr171_uiapps_glue.c:2670` | refused |
| SWR sweep | `pmr171/pmr171_swrsweep_glue.c:93`; a running sweep stops the tune (`pmr171_tuner_glue.c`, `stop_key`) | ends the tune |
| Not checked for a TX refusal | channel recall `pmr171/pmr171_chanui_glue.c:220, 222`; mode key `pmr171/pmr171_modekey_glue.c:234`; `cat/cat_driver.c:795, 1064` (FT-817 driver); `ui/ui_driver.c:7097, 7255`; `ui/lcd/ui_spectrum.c:2454`; `ui/ui_vkeybrd.c:391, 663` | each still meets `ChangeFrequency`'s TX branch; the fix below covers them whatever they do |

## Fix (commit c85c66ab)
1. `tun_in_t` gains `keyed_hz` (`firmware/tuner/tuner.h`): the carrier's frequency while keyed, 0 not given. The glue passes `.keyed_hz = keyed ? hz : 0u` (`hz` is `tx_hz()`, `keyed` is `TX && ts.tune`).
2. `tun_tick` (`firmware/tuner/tuner.c`, after the fix-133-13 line) ends the tune with `end_abort(t, TUN_RES_STOP)` when keyed and `keyed_hz` is more than `tun_reach_hz(t, t->hz)` from the tune's start: the core's normal stop ("Tune stopped"), carrier off the same tick, no match stored, relays to bypass as for any stop (`docs/reports/tune-power.md`, fix-133-13 item 1). Within the reach the tune goes on: a CW offset or a small step is not a move off the match.
3. Kept: `.hz` stays 0 in TX, so fix-133-13's exact gap compare never runs while keyed. Its reason is not written in `docs/reports/tune-power.md` (fix-133-13) or the code comments; what the code shows: while keyed, `df.tune_new` holds the dial plus the XIT put on the air at key-up (`radio_management.c:1491-1496`) and `tx_hz()` leaves `Pmr171UiKeys_XitHz()` out, so an exact compare in TX would depend on that bookkeeping. The new check uses the reach instead of an exact compare.

## Defaults chosen
- The threshold is the layout's reach (`reach_ppm`, 5000 by default, `tuner.c:26`: 35.5 kHz at 7.1 MHz), the brief's "the core's own reach"; the end reason is `TUN_RES_STOP`, as the gap's.
- The relays go to bypass (the core's stop), not back to the band's stored match: the brief named both "the core's normal stop" and "relays back to the band's state"; this follows the core's stop. A recall afterwards is the tick's usual one.

## Tests (on c85c66ab)
- test_tuner: 1322 checks, 0 failed. New block "keyed move" (`firmware/test/test_tuner.c`, before "lowest power never came"): keyed at 7.1006 and 7.135 MHz ends as a run without the input; 7.136 and 7.000 MHz end at the first keyed tick with `TUN_RES_STOP`, no key-up after, no match stored. With the new core check turned off: 2 failed (rows 3 and 4, test_tuner.c:1117, "keyed ticks 960, result 1").
- test_tune_glue: 0 failed.
- Firmware: not built. `tools/build-uhsdr.sh firmware-pmr171` on c85c66ab, started 13:09 UTC, waited the whole time on a merge check running in another worktree ("waiting: a merge check is running (at most 25 min)"); stopped at 13:19 UTC before its build started, as the call budget was out.

## Docs out of date
None found by name; the tester guide was not searched for a line on dial keys during a tune.

## Next
Draft pull request #226 is open. Left: the firmware build `tools/build-uhsdr.sh firmware-pmr171` on c85c66ab (or on the merge check's merge, which builds it anyway).
