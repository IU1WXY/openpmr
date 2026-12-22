# nav-stop: one stop for every kind of sending (app dashboard, build job 5)

Branch `nav-stop` from `dash-frame` (#273). Brief: the coordinator's `nav-stop.md`. Written 22 Dec 2026, UTC.

## State: not done. web-smoke fails 3 checks this job brought in (below); the cause is not found.

## What changed
- `371c808e`: `web/txstop.js` (new), the hub. Every sender reports its start and end (`report(id, on, name)`) and hands over its stop
  (`source(id, fn)`). The bar's `#ptt` reads from it: idle "Hold to transmit"; held PTT "Transmitting. Release to stop"; anything
  else "Sending FT8. Stop" (FT4, JS8, CW, Olivia, RTTY or PSK, NBEMS, SSTV), red. A press on the button while a non-PTT source
  sends is a stop, never a key-up; Esc calls the same `oneStop()` (one Esc handler for the page: the old `releasePtt` line).
  The button stays enabled while anything sends, control or not (the old stops needed no control).
- Gone: `#ft8-stop` (and its CSS), `#js8-stop`, `#olivia-stop`, `#nbems-stop`, `#sstv-stop`, and both "Clear queue" buttons
  (`#cw-clear`, `#kbd-stop`): each sends the radio's stop, so each is a stop. Their code moved, unchanged, into `source()`.
- No send ends silently: an end the stop did not ask for (the radio ending a run, a lost link) leaves "Sending JS8 ended." on
  `#ptt-why`; a stop leaves "Stopped FT8."; a stop that throws says it failed. On a lost link `#ptt-why` is cleared first, so
  those lines stay.
- The tune (TUNER_STATE state 2; `link.js` now emits `tuner`) and the radio keyed by something else (TX_STATE with none of the
  page's sources on, not within 1 s of the page's own end) show as "Tuning. Stop at the radio" and "Keyed elsewhere. Stop there".
  The protocol has no message that ends either (opctl's PTT off releases only the link's own PTT, `firmware/opctl/opctl.c`),
  so the stop says the page has no stop for them. A-CALL (named in `docs/app-dashboard.md` § 1) has no source here: not known
  how the page would see it.
- `6f6a2053`: the CW queue's timer reports the end after its last word.
- `tools/web-walk.js`: its CW view action was `cw-clear`; now `cw-send`.

## Defaults I chose
- RTTY or PSK counts as sending only after Send (not while text is only queued with Queue). Olivia while it has text pending
  or queued in the radio. SSTV while armed or sending (states 1 and 2, as the old button's red). CW while words are queued or
  the radio is sending.
- With two sources on, the button names the later; the stop stops all.
- Space while another source sends still keys PTT, as before (no new refusal).

## Tests (light; on 6f6a2053)
- `node --test` on txstop, strip, shell, pages, ft8, js8, sstv, olivia, nbems, kbdtx, cw, session, nav, send: 90 pass, 0 fail.
- `web/test/txstop.test.js` (new, 7 tests): each source's name and its stop by the hub; FT4; two at once; the "ended" lines;
  tune and keyed elsewhere; a throwing stop; the stop buttons gone and the click and Esc wiring (static); and the FT8, JS8
  and SSTV panels loaded in a bare page: the radio's report names the source, the stop sends FT8_SEND, JS8_SEND or SSTV_SEND
  action 0, the radio's end says so. Olivia, RTTY or PSK, NBEMS and CW are covered only by the static wiring check.
- `tools/web-smoke.js` (no merge check was running), twice, on 371c808e and on 6f6a2053: 4 failed both times.
  "the radio's menu reads into the Settings view" (48 expected, 68 given) was there before (`docs/reports/dash-frame.md`).
  Three are this job's: "mouse hold transmits past the 1 s keep-alive", "forward power while keyed", "release stops": the page
  said "Stopped CW.", so the hub held CW as sending when the smoke pressed Hold to transmit, and the press stopped CW instead
  of keying. The fix in 6f6a2053 did not change it. Cause not found.
- `tools/layout-check.js`: not run (out of calls). Command: `node tools/layout-check.js OUTDIR` (usage not checked; read its head).
- Full web suite: not run (the merge-check queue runs it).

## Next
1. Find why `cw` is on in the smoke: log `cwSender.words`, `cwSender.rq` and `busyUntil` from `cwShowQueue` in the demo, and
   what the demo's TEXT_STATE for target 1 says after connect. Then rerun `node tools/web-smoke.js OUTDIR`.
2. Run layout-check (the bar's button text is longer while sending).
3. Docs made out of date: `web/README.md` lines 23 and 31 name "Clear queue" and FT8's Stop; `docs/app-review.md` 39 and 56.
4. A radio check later, with the owner there (the nav design's job 5).

## Notes
- One command of mine held an empty heredoc (`python3 - <<'X'`) against the rules; it ran nothing.
