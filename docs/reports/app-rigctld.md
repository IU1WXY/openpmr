# Report: app-rigctld (21 Dec 2026)

Brief: `~/.local/state/openpmr/briefs/app-rigctld.md`. Branch `app-rigctld`, from master `a299ea5f`. No radio used.

## Done

- `f3029abe` App: `app/src/rigctld.rs`, a rigctld-protocol server on 127.0.0.1 (port 4532 by default), off by default; `web/rigctl.js` answers its link requests through the page's own Session, control and PTT; the setting in Settings, This app; `link.js` keeps the latest METERS and gains `off()`; `app.js` exposes `window.pmrRig`.
- `2d87e52d` Two failing tests fixed (brief app-rigctld-2): `extended_replies_and_unmapped_commands` expected the old frequency after `+F 7074000`, which the fake keeps (test wrong). `rigctl -m 2` hung on `M PKTUSB 0`: Hamlib 4.7.2's `rig_set_mode` first sends `\get_lock_mode`, and `netrigctl_get_lock_mode` reads a value line and then one more line (netrigctl.c 2794-2811); rigctld answers `0` then `RPRT 0` (rigctl_parse.c 5857-5887, no ARG_OUT at 384). The server answered `RPRT -11`, so rigctl waited for a second line until killed (server wrong; seen in a `rigctl -vvvvv` trace). The server now answers `\get_lock_mode` as rigctld does. The test's expectations also changed, from that run: `i` prints 0 while split is off (Hamlib answers it itself, rig.c `rig_get_split_freq`), and RFPOWER prints `0.4`.
- Same commit: a port already in use now gives "Port N on 127.0.0.1 is already in use by another program (another rigctld?): choose another port." (`start_error`), tested on a port held by the test. Tests use port 0 (a free port); none uses 4532.
- Docs: `docs/rigctld.md` (setting up WSJT-X, JS8Call, fldigi and others; what is mapped).

## Design

- The page holds the radio's link (link.js over the serial bridge), so the Rust server parses Hamlib's text and asks the page for six link operations (state, set_state, meters, ptt, get_setting, set_setting) over a Tauri channel; the page answers with `rigctld_reply`. The mapping, error codes and PTT ownership live in Rust and are tested there on a fake link.
- PTT: `T 1` calls app.js's `pressPtt` (needs control, the same PTT keep-alive, so the radio's TX gate and protections apply), then waits up to 1 s for PTT_STATE: on gives RPRT 0, a refusal RPRT -9, no answer releases the key and gives RPRT -5. The client that keyed is recorded; when it disconnects, or the server stops, the radio is unkeyed. If the page itself stops, the radio's own 1 s PTT timeout unkeys it.
- `\dump_state` follows rigctld's protocol 1 as Hamlib 4.7.2's `rigctld -m 1` prints it and `netrigctl_open` reads it (checked against `~/Work/hamlib` at 814b01163).

## Mapped and not

Mapped: frequency, mode and passband (LSB, USB, CW, AM, FM, PKTLSB, PKTUSB), VFO read (set only to the VFO in use), PTT, split read, split TX frequency (only while split is on), RFPOWER (power step / 25), STRENGTH, SWR, RFPOWER_METER_WATTS, the TUNER function (settings row 566 "Antenna tuner").
Not available (RPRT -11): split on or off and changing VFO (no link field), split mode, CWR (CW is its own mode), RFPOWER_METER (no full-scale watts on the link), SWR while receiving, every other level, function and command.

## Defaults chosen

- Port 4532, bound to 127.0.0.1 only; off until ticked; kept in localStorage.
- Ranges in `\dump_state`: 0 to 4294967295 Hz (the link's u32) for RX and TX, so Hamlib restricts nothing and the radio's TX range and TX lock decide.
- STRENGTH: S9 = -73 dBm below 30 MHz, -93 dBm above (IARU Region 1).
- METERS older than 2 s count as none. Page answer wait 1.5 s; `timeout=1500` in `\dump_state`.
- Errors: no link EIO (-6), no control or refused ERJCTED (-9), timeout ETIMEOUT (-5), radio ERROR 3 EINVAL (-1), 4, 7 and 9 ERJCTED, 1, 14 and 15 ENAVAIL, others EPROTO (-8).

## Dependencies

- `serde_json = "1"` as a dev-dependency (tests only); it was already in Cargo.lock through tauri.

## Tests

- Web: `node --test web/test/rigctl.test.js web/test/cw.test.js`: 9 pass, 0 fail (on f3029abe's tree, before commit).
- Rust, coordinator's run on 22c16f5b: 20 passed, 2 failed (the two above).
- Rust, on 2d87e52d: `cargo test --no-fail-fast rigctld::tests::` (a merge check was running, so only the rigctld tests): 17 passed, 0 failed, 6 filtered out; Hamlib 4.7.2's `rigctl -m 2` test included (rigctl installed).

## Next

- Owed: the whole `cargo test` on 2d87e52d, once `pgrep -f '[t]ools/merge-check.sh'` shows none: `cd ~/Work/pmr171-wt/app-rigctld/app && ../tools/capped.sh 8G timeout 2400 nice cargo test --no-fail-fast`. `app/target` is kept for it; delete it after.
