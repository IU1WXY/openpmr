# App: the radio's link in a hub (part 1)

Job 7 of the USB control plan (#237, `docs/reports/usb-control-plan.md` on `usb-control-plan`, section 3 and job 7).
Branch `app-hub`, stacked on `app-rigctld` (#220, a draft): its pull request is based on that branch.

## Design
- Threads: the hub (`app/src/hub.rs`) owns the serial port. One reader thread feeds the radio's bytes to the hub, one
  ticker thread calls `tick` every 50 ms (PING, the PTT lapse, old routes). Clients hand the hub whole or partial
  frames; each client has its own decoder. The hub's state sits behind one lock, and the write to the port happens under it, so
  frames reach the radio in the order the hub took them. Sinks (a Tauri channel, an in-process queue) never call back.
- The page: `NativeTransport` calls `hub_open`, `hub_write` and `hub_close` (the same arguments as `serial_*` had);
  bytes come back on the same data channel and `lost` on the events channel. The page is a `Local` client. Its
  HELLO goes to the radio as before and the hub keeps the HELLO_ACK. The demo radio stays in the page and never
  touches the hub. `serial_open`, `serial_write` and `serial_close` are gone, so nothing else owns the port.
- Sequence numbers: every client frame goes out with a hub sequence number. A reply with that number goes back to
  its client only, with the client's own number restored. Frames with no route (pushes) go to every client unchanged,
  and so do METERS, TX_STATE, SPECTRUM, PTT_STATE and every ACCESS that ends control.
- rigctld: `HubLink` (in `hub.rs`) implements rigctld's `Link` on the hub as a `Local` client: STATE_GET, STATE_SET,
  SET_GET, SET_VALUE and PTT become frames. METERS come from the hub's latest METERS with their age. A key-up waits up
  to 1 s for PTT_STATE, then repeats PTT on every 250 ms until rigctld unkeys. The page's `rigctl.js` answers are no
  longer asked; the requests channel is ignored (part 2 removes it).
- Lending: one holder, `Local` (the page and rigctld, both run by the person at the computer) or one `Remote`
  client. A remote client gets control with CONTROL only when nobody holds it. The person at the computer takes it back
  with one CONTROL, and the remote gets ACCESS listen, reason 3; if it was keyed, PTT off goes first. A remote's
  CONTROL release answers ACCESS listen, reason 5, and the hub keeps the radio's control. Any ACCESS from the radio
  that ends control (reason 6 included) clears the holder and the key, and goes to every client.
- Gate: a client without the lend may send only reads (HELLO, PING, CONTROL, STATE_GET, SUBSCRIBE, SET_GET, MENU_READ,
  MEM_GET, CHAN_INFO_GET, CHAN_READ, LOG_GET, TEXT_STATE_GET, SET_DESC, UPDATE_GET) and PTT off. Anything else gets
  ERROR 4 (listen-only) from the hub and never reaches the radio. The role hook `Policy` runs first on every
  non-read frame; `allow_all` passes everything today, and job 9 fills it in (guests, and power-off from any remote,
  stock CAT 0x0C included).
- PTT: the holder's PTT on repeats pass through as they come. The hub sends PTT off at once when the keyed client
  goes (detached, or its sink fails) and when its repeats stop for 1000 ms. It never sends PTT on of its own, and the
  radio's own 1 s keep-alive is untouched.
- Keep-alive: once a HELLO_ACK is seen, the hub sends PING every 2 s and answers the radio's PING itself. Clients'
  PINGs are answered by the hub. The page skips its own 2 s PING on the hub (`hubPings`). The radio's PONG to the hub's PING
  goes to every client, so the page still sees the drop counts.

## Done
In progress; see the commits on the branch.

## Next
Code `hub.rs` and its tests, the page's transport, then cargo and node runs.
