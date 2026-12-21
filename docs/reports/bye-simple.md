# bye-simple: the first CAT frame after a link BYE (21 Dec 2026)

Branch `bye-simple`, code commit 3eefe079. Replaces the per-packet tracker of #258 (left a draft).
No firmware build and no radio run by this job: the coordinator builds.

## Where the brief's picture differs from the code
- Master holds the port by two things, not one: `op_open` (ours queued or open) and `rts.hello`
  (a HELLO since DTR rose, master `pmr171_oproto_glue.c:150`), and a BYE clears neither. With the
  port left open after a BYE, master gives every later packet to the link until DTR falls or the
  5 s idle close. The radio runner closes the port after its BYE (`tools/usbctl/usbctl.py:554-555`
  on usb-run-2), so DTR fell; there `op_open` alone lost the frame. This branch leaves `rts.hello`
  set at a decoded BYE, as master does: the queue only stops honouring it for routing (`byed`,
  usbq.c `usbq_put`). The RTS rule (`rts.hello` blocks RTS keying until DTR falls) is unchanged.
- "Draining" is not a flag of its own: it is `byed && open`, so it ends when `open` clears.

## Design as built
- `firmware/oproto/usbq.{h,c}`: master's ring, gap marks and `open`, moved out of the glue, plus a
  packet-start mark per byte (written by the interrupt with each byte, so the main loop never
  clears it) and `byed`. Host-testable; the glue supplies the gate, the byte feed and the CAT side.
- Interrupt (`usbq.c:14`, glue `:165`): master's gate. Queued when `open`, when claimed and not
  `byed`, or when the gate wants it (`opq_wants`, glue `:144`: `oproto_link_wants` or
  `kiss_port_wants`, and the CAT not in a stock frame or clone mode). Cat glue `:132`: while
  `open`, every packet queues behind ours, even with a stock frame open, so none overtakes.
- BYE decoded on USB (glue `:946`): `usbq_bye` sets `byed` and marks the next byte as a packet
  start (the rest of the BYE's packet is a fresh packet).
- Main loop (`usbq_pass`, `usbq.c:49`; glue `:1566`): while `byed`, each queued packet goes
  through the same gate as a fresh one (`usbq.c:68`). Wanted: byte by byte to the KISS port and the
  decoder, as master. Not wanted: whole, in ring order, to `Pmr171Cat_UsbHandOff` (cat glue
  `:142`), which runs master's CAT side (`cat_take`, `:154`: A5 A5 to the stock ring, else FT-817)
  with the interrupt masked. The per-pass cap (`port_hold`) still applies.
- `usbq_settle` (`usbq.c:87`, glue `:1576`): when the decoder and KISS port are idle and the ring is
  empty, `open` clears with the interrupt masked (master's rule); from then the interrupt routes
  directly. `byed` stays until a HELLO (glue `:927`) or an unplug (`usbq_reset`, glue `:1612`).
- No byte counters: ring indices are modulo the ring; tick values only as master used them.

## Cost
- CAT bytes behind a BYE act in the main loop's pass that decodes the BYE, not at the interrupt:
  one pass later at most, or the next pass when the frame cap (`MW_PASS_FRAMES`) stops the pass.
  The pass time on the radio: not known (not measured). CAT packets after the drain route as master.
- RAM: one bitmap of 256 bytes. Flash: not known until the coordinator's build.

## Tests (host, on 3eefe079)
- New `test_usbq` (real decoder, KISS port and usbq; the CAT side recorded): 69 checks, 0 failed.
  Built `-DUSBQ_AS_MASTER` (the decoder never calls `usbq_bye`: master's routing), 19 failed, all
  marked "new": BYE then CAT in one packet and in the next; BYE then FT-817 PTT ON then OFF, both, in
  order, the OFF queued while the ON waits at the cap; the runner's BYE, close, reopen, CAT 3 ms
  later; 400 sessions round the ring. Unchanged both ways: KISS data holding C3 5A and a whole BYE
  frame (split and whole) never ends a session nor reaches FT-817; BYE then HELLO at once claims
  again; a claimed session with no BYE keeps every packet. Each run at ticks 1000, 2^31 and 2^32.
  Command: `make build/test_usbq && ./build/test_usbq`; master's: the same gcc line plus `-DUSBQ_AS_MASTER`.
- On afc2b9be: test_usbq 77 checks, 0 failed; test_oproto, test_cat, test_rtsrule, test_opports, test_kissport, test_catptt_glue, test_catfreq_glue: 0 failed each (run with no merge check running).

## Review-264 fixes (bye-simple-2, 42922ddc)
- R1: each packet's arrival is kept with its start mark (`st_ms`/`st_at`, 64 kept; past that a
  packet takes the time of the one before it, which leans to the link), and the drain judges and
  feeds each packet at that time (usbq.c `take_stamp`, the gate in `usbq_pass`). `usbq_pass` still
  returns the newest packet's time for the 5 s idle close. Test `r1_stall` (KISS frame split
  behind a BYE, the pass 700 ms late): on 3eefe079's usbq.c 4 of 75 checks failed (the tail and a
  PTT OFF, 11 bytes, went to FT-817); on 42922ddc 0 failed.
- R2: `port_closed` calls `usbq_bye` for a BYE held at the cap on port 0 (oproto glue). No host
  test: the glue's `port_closed` isn't built on the host (R3c below).
- R3a: `Pmr171Cat_UsbHandOff` hands a packet to FT-817 only when `Ft817Cat_Room` has room for all
  of it; else it is dropped whole, counted (`cat_drops`) and the CAT side told. R3b: a gap mark
  at a CAT packet, or behind one, calls `Pmr171Cat_UsbLost`: `Ft817Cat_DropPort` drops the USB
  bytes the FT-817 driver hasn't taken (a cut command with them); other links' bytes stay.
  Test `r3_cat`: 0 failed on 42922ddc. It can't build on 3eefe079 (no `cat_lost` hook there).
- Not done: R3c, test_usbq driving the real glue (an awk cut-out of `opq_wants`, `opq_link`,
  `port_closed` needs stubs for the port table, `set_port`, the KISS ports and clone mode); the
  test's gate and CAT side are still copies. The held-BYE-then-DTR case waits on it.

## Limits
- A port closed without a BYE, then a CAT frame within ms of the reopen: still lost, as on master
  (the bytes behind a DTR change aren't marked).
- A lone `A5` packet behind a BYE goes to FT-817, as master's gate does with no session.

## What a radio re-run should show (R1, R2, R6 on the coordinator's build)
- "0x2E after a link session" answered on try 1 every time: 0 retries (rx-3 had 19: R1 15, R2 3, R6 1).
- Every other row as rx-3. A retry left means a cause this doesn't cover: the frames log's gap from BYE to CAT then says which.
