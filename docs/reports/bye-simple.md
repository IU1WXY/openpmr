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
- RAM: one bitmap of 256 bytes, and since review-264b a 16-bit tick per ring slot (4096 bytes,
  replacing 392 of stamps). Whether it fits, and the flash: not known until the coordinator's build.

## Tests (host, on 3eefe079)
- New `test_usbq` (real decoder, KISS port and usbq; the CAT side recorded): 69 checks, 0 failed.
  Built `-DUSBQ_AS_MASTER` (the decoder never calls `usbq_bye`: master's routing), 19 failed, all
  marked "new": BYE then CAT in one packet and in the next; BYE then FT-817 PTT ON then OFF, both, in
  order, the OFF queued while the ON waits at the cap; the runner's BYE, close, reopen, CAT 3 ms
  later; 400 sessions round the ring. Unchanged both ways: KISS data holding C3 5A and a whole BYE
  frame (split and whole) never ends a session nor reaches FT-817; BYE then HELLO at once claims
  again; a claimed session with no BYE keeps every packet. Each run at ticks 1000, 2^31 and 2^32.
  Command: `make build/test_usbq && ./build/test_usbq`; master's: the same gcc line plus `-DUSBQ_AS_MASTER`.
- On 0c610065: test_usbq 98 checks, 0 failed (18 failed on 1493095b's code);
  test_oproto, test_cat, test_rtsrule, test_opports, test_kissport, test_catptt_glue, test_catfreq_glue: 0 failed each.
- On afc2b9be: test_usbq 77 checks, 0 failed; test_oproto, test_cat, test_rtsrule, test_opports, test_kissport, test_catptt_glue, test_catfreq_glue: 0 failed each (run with no merge check running).

## Review-264 fixes (bye-simple-2, 42922ddc)
- R1: the drain judges and feeds each packet at its own arrival (`take_stamp`); `r1_stall` failed
  4 of 75 on 3eefe079's usbq.c. R2: `port_closed` calls `usbq_bye` for a BYE held at the cap.
  R3a/R3b: the hand-off takes a packet whole or not at all; a gap tells the CAT side. N1 and N2 below change R3 and R1.

## Review-264b fixes (bye-simple-3, 0c610065)
- N1: a CAT packet with no room stays queued and the drain stops for the pass (usbq.c, `cat_wait`,
  `cat_waits` counts); `Ft817Cat_DropPort` drops only the USB bytes past the last whole 5-byte
  command from `cat_tail`. Gap marks are taken, and the CAT side told, before the hand-off (not
  after, as the review put it): the cut must go before the next command lands behind it.
- N2: a 16-bit tick per start slot (`at_ms`), rebuilt from the newest arrival; no fallback.
- N3: `usbq_settle` clears a mark at `head` as the queue closes, telling the CAT side if the last
  packet was its. N4: the A5 hand-off needs room in the stock ring for the whole packet.
- N5 (R3c): test_usbq runs the glue's real routing, gate, link side, hand-off, FT-817 buffer and
  `port_closed` (`test/glue_cut.awk`); the real oproto link decodes. New: N1 (the unkey waiting;
  the unkey in one drain with a full buffer), R3b's cut command, N3, N4, N2 (73 packets), R2
  (a held BYE, then DTR falls). On 1493095b's code 18 of 98 checks failed, every new N case.

## Limits
- A port closed without a BYE, then a CAT frame within ms of the reopen: still lost, as on master
  (the bytes behind a DTR change aren't marked).
- A lone `A5` packet behind a BYE goes to FT-817, as master's gate does with no session.
- A packet that waited 65.5 s or more behind the newest one gets a wrong arrival (N2's tick).
- The cut-command drop assumes 5-byte commands: in clone mode, or with another link's bytes
  in the cut, what it drops is not the cut alone. A CAT wait holds the USB bytes behind it.

## What a radio re-run should show (R1, R2, R6 on the coordinator's build)
- "0x2E after a link session" answered on try 1 every time: 0 retries (rx-3 had 19: R1 15, R2 3, R6 1).
- Every other row as rx-3. A retry left means a cause this doesn't cover: the frames log's gap from BYE to CAT then says which.
