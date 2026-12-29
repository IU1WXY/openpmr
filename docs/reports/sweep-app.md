# sweep-app: the app starts the radio's own SWR sweep and draws it

29 Dec 2026, branch `sweep-app` from `sweep-fix` (32ef77bc5, #526). Host tests only: no radio, nothing keyed.

**For the transmit reviewer**
1. **A program can now start the sweep.** SWEEP (0xDD) op 1. The only call that begins one is `Pmr171SwrSweep_Start`, from `sweep_start` (`pmr171_oproto_glue.c`); the message keys nothing, the sweep's own tick does, through the key-up chain as before.
2. The sweep itself is as `sweep-fix` left it. Its glue gained a counter, `Pmr171SwrSweep_Stop` (what MENU does, and nothing with no sweep on) and `Pmr171SwrSweep_EndLine` (the words of the page's last line, copied from `swr_end_text`).
3. What may start it: a link in control (`oproto_needs_control`), TX lock and TX disabled asked first as for TUNE, not on the air by any route, the dial inside a band. Then the sweep's own refusals: a scan, a tune, split, V/UHF, stray signals, and the TX policy and protections at its first point, unkeyed.
4. What ends it: a stop from any link with no control needed, any program's PTT off, PTT at the radio, the link's loss, control given back or a new session. Off the air by the next pass in the tests.
5. **No keep-alive**, as TUNE has none: a client that hangs with its port open leaves the sweep to its own end, 6 s keyed at most.
6. **The SWR trip is off in a one-pass sweep** (`sweep-fix`, its point 2), so a program can now start that too.

## What was done
- Protocol: `docs/protocol.md` 0xDD, capability word 2 bit 10; `oproto.c/.h`, `pmr171/oproto.py`, `web/oproto.js`, six good and seven bad vectors. TX refusal code 87 was not needed: free again.
- Radio (d45b09bdf): a second start never stops a sweep (the starter gets the state, anybody else ERROR 7 detail 2). Outside every band it refuses; the radio's own page sweeps 20 m there. State and points are pushed to every session, points in order, what found no room at the next poll. Off in the receive-only image (ERROR 14, no bit).
- Hub (de1b568fc): a paired device's start is refused by `remote_rule`, with sending from afar on too; stop and ask pass. A sweep a client started ends when it leaves, and with any Stop from afar.
- Page (56d865db7): `sweep.js` `Run`, one key, the chart over the whole band from the first point. The end says nothing when the sweep is done; a refusal, another end or a curve not trusted shows the radio's words. The stand-in button shows in the demo only; the demo radio's sweep is marked made up. Nothing built for a last chart per band: the page had only saved sweeps to draw over.
- A paired device doesn't see bit 10 (`REMOTE_CAPS2`), so its page keeps the key off and says why; pushed states and points still draw there, by the code (not run).

## Tests
- Link: `sweeplink.h`, in `test_tuneoff`: the real sweep, tuner, PTT stop and key-up code behind two real links. Seven refusals; five ends at four points each (before the first pass, points 1, 12 and 24); a second start; another link's loss; no room; a late page; the flat mark.
- Host: 30 tests that read the changed files, on eb2069e01: 28 passed, 2 didn't build (`test_linkkeys_glue`, `test_restart_glue`: no stand-in for `sweep_gone`). Mended in 68370e989, where both pass. After eb2069e01 only tests changed; `test_tuneoff` ran again on b92aa432a, 3647 checks, 0 failed.
- Page, on b92aa432a: 108 in the eleven files that use the changed code, 0 failed. Codec: Python 30 passed, C 169 good and 207 bad vectors.
- ARM syntax since 32ef77bc5, both images: 40 files, 0 errors, on 68370e989.
- Broken copies on b92aa432a: 20, all caught (15 radio, 5 page). A run before it caught 18: the second start and the full port fell after the sweep's end in the test. Mended there.

**An expectation changed because the behaviour did:** `sweep.test.js` held that the sweep page sends nothing to the radio. It now holds that SWEEP is all it sends, from one place, a start only from the key. `test_helloack_glue` expects the new bit. `remote_tests.rs` held that PTT off is the only stop that passes from afar; the sweep's stop passes now, as the brief asks.

## Not run
- The app's Rust tests, new ones among them: no build folder for them exists and the rules allow no new one. **The hub's code has not been compiled.** `cd app && ../tools/capped.sh 8G timeout 2400 cargo test -p openpmr-link` (the crate's name as in `app/link/Cargo.toml`), through `heavy.sh`.
- The full suite and the panel simulator. The firmware build is in the build queue.
- On a radio: nothing.

## Not on this branch
- `app/connector/src/page.rs` (the page inside Dashboard): put 0xDD with first byte 1 in its refusal list, with a test; 0 and 2 pass. `hub::stops()` now holds the sweep's stop as well: whatever counts that list there changes by one.

## Next
1. The Rust tests, then the firmware build's result.
2. The transmit review, then a radio run with `sweep-fix`'s: from the app, 40 m, one press; stop half way; pull the cable half way and watch the unkey.
