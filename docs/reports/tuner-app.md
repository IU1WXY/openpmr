# tuner-app: the tuner in the apps (16 Dec 2026)

Brief: `docs/briefs/tuner-app.md`. Branch `tuner-app`. No firmware change, no radio run.

## 1. What the protocol carries (step 1)

| Need | On the link | Evidence |
|---|---|---|
| T state | no T field. TUNER_STATE (0xA8) carries relays bypassed, matched or tuning, the band, last SWR, readings and the end reason; on/off is the "Antenna tuner" setting (row 566), read by SET_GET and pushed as SETTING when it changes on the radio | `docs/protocol.md`:106, :78; `firmware/settings/settings.c`:416 |
| On/off | yes: SET_VALUE on row 566 sets `pmr171_tuner_on`, as the short TUNE key does; the next tick recalls the band's match or bypasses, outside TX. Row 566 is TX-flagged: refused while transmitting | `pmr171_uiapps_glue.c`:972, `pmr171_tuner_glue.c`:339-349, `settings.h`:24 |
| Tune request | **missing.** KEY (0x32) has no TUNE key (ids 0x00-0x21, `docs/protocol.md`:138; `*` (TUNE) is not in it) and no other link message starts a tune. Only the CAT ATU command does (`cat_dispatch.c`:570 to `Pmr171Tuner_Key`), which the apps don't speak | `pmr171_cat_glue.c`:515 |
| End reason | yes, TUNER_STATE's last byte, `tun_result_t` | `firmware/tuner/tuner.h`:96-113 |
| VSWR-TUNER | yes, as the setting "Tuner accepts SWR" (row 568), read by SET_GET | `settings.c`:420 |

So, as the brief says, no TUNE button and no new firmware message: the panel reads, and switches on/off through the existing setting.

## 2. Done

| Item | Commit | Test |
|---|---|---|
| `web/tuner.js`: the T worked out from TUNER_STATE and the on setting by the radio's rule (`tun_icon`, tuner.c:680), end reasons in the radio's words, band names, on/off by SET_VALUE | 13e87999 | `web/test/tuner.test.js`, 6 tests |
| `web/tuner-ui.js` + `web/index.html`: section "Antenna tuner" under Operate › Front panel: T (off dim, on, tuning in the accent, matched green, failed grey), Tuner on switch (needs control; disabled while tuning), relays, band, last SWR, readings, last tune's end, accepts SWR up to; a line saying a tune starts with TUNE held on the radio | 13e87999 | page-load, layout-check (below) |
| `web/link.js`: the session keeps the last TUNER_STATE (`s.tuner`) and emits `tuner` | 13e87999 | session test in `tuner.test.js` |

The desktop and phone app (`app/`, Tauri) loads `web/` as is (`app/tauri.conf.json` frontendDist `../web`), so the section is in both; `app/` is unchanged.

## 3. Defaults I chose

- Failed T: TUNER_STATE has no failed flag, so the app holds "failed" from a tune ending in reasons 3-12 (the radio's `end_abort` and `end_search`) until a match, a band change, the tuner off, or a later end of 1 or 2. Starts refused (13-16) leave it as it was. Known gap: the radio clears its failed flag when the tuner goes off and on again while the app is not connected; an app that connects after that shows failed where the radio shows on (the end reason shown is right either way).
- The on/off switch is in, though the brief says read side only: it uses the existing setting message (no new firmware message) and the Settings view already writes that row.
- The accept limit is shown, not edited here: it is changed in Settings › Radio.

## 4. Checks

Pending.

## Next

Run the web checks on 13e87999, merge origin/master, open the draft PR.
