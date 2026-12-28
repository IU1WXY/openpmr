# The home app shares its radio with paired devices: listening and tuning only (remote-link)

28 Dec 2026. Branch `remote-link` from `master` b2069593d. It grew from `remote-lan` (#259, `docs/reports/remote-lan.md`), merged in with its commits (fe910f81f: 3,868 commits behind, 5 files in conflict, `master`'s side kept in each). No radio, no firmware build, no network but this computer's own.

## Least sure of
1. **Not every key on the radio is seen.** The radio has no message that says "a key was pressed". The hub sees a hand by what changes: the frequency, mode, filter, power, split, VFO, a menu row the radio pushes, a key-up, a tune, a scan. Opening a menu and changing nothing takes nothing back. A volume turned within 1 s of the device's own change may be missed. Whether the radio pushes a row changed on its front panel was not checked on a radio. A new message from the firmware would close this.
2. **A beacon set on the radio itself** (CW or APRS) goes out on whatever frequency the radio is on, one a device tuned to included. The hub refuses a device's changes while it knows of something sending (on the air, FT8, JS8 and its automatic replies, WSPR, a picture, a tune); it can't see those two rows. Nothing a device sends keys them.
3. **`spake2` has never had an independent audit** (its own README says so). It guards the pairing alone, for 5 minutes and 3 tries.
4. **100.64.0.0/10 is answered now**, where the review of #259 had it closed: private networks between one's own devices use it, and so do some internet providers. A stranger there gets a TLS refusal, or up to 3 tries while a code is open.

## What was kept, changed and left out of remote-lan
- Kept: the server's frame, one deadline for the handshake, the counts and the back-off, the private files, the store's lock around find and revoke, TLS 1.3 with the computer's certificate pinned, WebSocket frames, the sequence that must rise, the latch after an unkey, and its key-up tests.
- Changed: the device shows a certificate of its own in TLS, in place of a secret key sent in the hello, so a stranger is refused by TLS and hears nothing else. A slow device's frames wait in a box of its own: before, 256 waiting frames ended the line. The two roles are now "listen" and "listen and tune". The idle time is 15 s, as Dashboard's side counts on (it was 10).
- Left out, as the radio on `master` has no messages for them: RELAY, the radio's own paired list and its prompt, and the 11 tests on those. A guest's 1 h and 24 h limits went too, with 2 tests: Remove and "Cut them off" do that. Two more tests: a device's FT8, JS8 and text sends that stop with it (none can start one; `master`'s hub tests cover the stop), and a late unkey answer that must not latch the next key-up (it does now, the safe way round; it matters only once sending opens). Joining the radio's prompt later takes PAIR, PAIR_LIST and RELAY from `pair-prompt` and `remote-key` in the firmware, the hub's RELAY wrap back from d15940e98, and a radio slot kept with each device.

## What a device may send (`remote_rule` in `app/src/hub.rs`)
- Any: HELLO, BYE, PING, PONG, CONTROL 0, STATE_GET, MEM_GET, CHAN_INFO_GET, CHAN_READ, SUBSCRIBE to streams 1 to 4 (state, meters, spectrum, text), SET_GET of Volume and FM squelch.
- "May tune", with control: CONTROL 1, STATE_SET with the receive frequency, mode, filter and `by` only, SET_VALUE of Volume and FM squelch inside their limits.
- Everything else gets ERROR 15 (detail 2; detail 3: listed, but this device only listens), types nobody knows included. The hub asks this for each frame before it does anything with it; the older `guests` policy still runs after it.
- `REMOTE_MAY_SEND` is false: the one constant that would let a tuning device send PTT. A test fails if it opens. FT8, text, tune and the rest are not behind it: they are on no list.
- It is told only state, meters, streams it asked for, received text and decodes, memories and channels. Its place (GPS), keys, menus and log stay at home.

## Pairing
8 digits from the system's random numbers, 5 minutes, 3 tries counted as each starts, used up by the first right one. SPAKE2 (the device A, the computer B) with both certificates' SHA-256 and TLS's exported key in the names, so an answer carried over from another TLS session fails. The device confirms first (HKDF and HMAC from `ring`, laid out as RFC 9382 does); a wrong one hears the line close and no reason. A new device listens until "May tune" is ticked.

## The person at home
- A hand on the radio, or Ask for control in the app, ends the device's control at once (ACCESS reason 6 or 3). After a hand it gets none for 5 s.
- The page keeps control once it has it, so a device could never tune. Default I chose: a device allowed to tune may take it when nobody at the computer has changed anything for 60 s and nothing is being sent; the page is told, and has it back after.
- "Cut them off" ends every session before the press returns, marks the devices, and drops the code. They stay out until "Let back in", after a restart too.

## Lines that break
15 s without a frame ends a session. One session a device: a new one ends the old. Nothing is resumed (no TLS tickets), so nothing can be replayed. Limits: 24 connections, 8 from an address with no paired key shown, 4 devices at once, 16 on the list, 5 s for the handshake, 2 KiB a message, 50 frames a second (100 at once), 8 waiting stream frames, 256 KiB of the rest, 5 s for a write. The computer's last word: cut, removed, off, no radio, again, slow, full, wait, not saved.

## Crates (all may go in a GPLv3 program)
Direct: rustls 0.23.49 (Apache-2.0, ISC or MIT; TLS), ring 0.17.14 (Apache-2.0 and ISC; its cryptography, HKDF and HMAC), rcgen 0.13.2 (MIT or Apache-2.0; the certificate), tungstenite 0.24.0 (MIT or Apache-2.0; WebSocket), spake2 0.4.0 (MIT or Apache-2.0; the code), socket2 0.6.5 (MIT or Apache-2.0; the send buffer; in the lock already). `Cargo.lock` gained 26 names, curve25519-dalek 4.1.4 (BSD-3-Clause) among them. One download from crates.io. A check for known faults was **not run**: `cargo audit` isn't on this computer. The Windows build with ring was not tried here; `windows-app.yml` will show it.

## Tests
- On 2411ef5eb: `cargo test --offline`, in a sandbox with no devices and no network: 157 passed, 0 failed, 1 ignored (the ignored one is the child process of the kill test). `master`'s hub tests pass unchanged. 34 are remote.rs's.
- They cover: each of 256 types at both levels against `web/oproto.js`'s list; 50 refusals one by one, and 10 settings rows on and off, over the line with nothing reaching the radio; every settings row; every STATE_SET mask; stock CAT bytes and garbage; 8 kinds of hand; `road.py`'s cases (its road ported); each end killed with SIGKILL; 20 connections at once; a far end that reads nothing.
- Broken copies: 21 rules undone one at a time, on 75aacddce's app code: 19 of the first 20 caught by a test that failed. The one missed was SPAKE2's names without the TLS session: the confirmation's keys hold the session as well, so the rule still stood. The test now checks the secret itself; undone again on 268efc731, that copy failed, as did one more rule, the radio's own take-back.
- Page: `node --test web/test/` 983 passed, 0 failed. The list of what sits atop every view, in `nav.test.js`, now names the new line. Pictures of 8 views at two sizes: the line shows in each. Not run: `tools/layout-check.js`. #477's three looks aren't in `master`; the page uses the colours by name.

## The far end (remote-2, 28 Dec 2026): written, NOT COMPILED
A merge check held the computer from start to end of this job, so `cargo` never ran on it: the Rust below has not been compiled and not one of its cases has been run. The page's part is tested.
- `app/src/road.rs`: the two roads to a radio, each with a hub at this end: `cable` (from `hub_open`) and `line` (TLS and WebSocket to the home app). It keeps the homes a device knows, in `remote-homes.json` (0600), says every fault in words, and whether to try again by itself.
- `app/src/connector.rs`, the program `openpmr-connector`: Dashboard's messages on a pipe, one loop that never waits for the radio. With `--listen-only` on the cable it is a paired device of its own hub, so the list in `remote_rule` stands between it and the port.
- `app/src/commands.rs`: the page's Tauri commands, moved out of hub, remote, rigctld and serial so that the connector builds without the window's library.
- Home end, two changes: a paired device's HELLO_ACK names only the capabilities it may use, and a line to a radio at home is never shared on to a third device (`Hub::is_far`).
- Page: `web/home-ui.js` (Connection, My radio at home), Connect by name, and "Not available from here" for a view, a refusal and the power box. The page tests: 7 files touched, 73 passed on e6d8cf6c4; the whole folder before the last edit 985 of 989 (3 were the extra call taken out since, 1 in `stops.test.js` passed when run again).
- Packing: `cargo tauri build` should put both programs in the package, and `connector.json` goes to `/usr/share/radio-connectors/openpmr/`. Not tried. An AppImage hides the connector from Dashboard; where Dashboard looks on Windows is not known.

### Choices made, to look at
1. "Turned off at home" is not tried again by itself (the agreed rule 6), and the home app says the same when it closes. So after the home computer restarts, the far end needs a press of Connect.
2. Stop can't end what someone at home sends: `remote_rule` refuses PTT off too. The connector refuses `stop` with a reason, and its `state` stays `sending: true`; Dashboard may then kill and restart it after 1 s. Taking PTT off from a device would mend it, and is a change to what remote-1 holds.
3. The connector sends on the cable (`send` in `can`), held to a finger's repeats; its ranges are the firmware's own table.
4. No sound: that is `remote-3`. A distress call that the radio decodes (DSC) isn't passed on yet, only the text decoders.
5. The spectrum's levels are the radio's own scale, not calibrated dBm.

## Next
1. When no merge check runs: `cd ~/Work/pmr171-wt/remote-link/app && ~/Work/pmr171-open-source/tools/capped.sh 4G cargo test --offline -j2` (its `target` is a copy of check-476's), and mend what doesn't compile.
2. `python3 app/connector/tests/run.py app/target/debug/openpmr-connector app/target/debug/deps/openpmr-<hash> --check <tools/radio-connector/check.py of origin/radio-connector>`: both roads, `road.py`'s cases, the codes, and `check.py` four ways on a simulated radio (`sim_radio.py`).
3. Broken copies of the new rules; `tools/layout-check.js` for the new section; a package built and looked into.
4. `remote-3`: sound (Opus). Stream 5 is refused until then.
5. A security review, with the four points at the top.
6. On a radio: which changes on the front panel the hub sees, and the 60 s hand-over with the page open.
