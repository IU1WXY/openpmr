# CAT 0x07 in V3.7.6: the CW-text sender, not the PTT key

Reading the V3.7.6 image (base 0x08020000), CAT opcode 0x07 does not reach a
PTT key/unkey path. It feeds the CW-text sender. The plain key/unkey pair in
this image is 0x00 (key) and 0x01 (unkey).

This differs from the V3.7.2-based model in `docs/stock-firmware.md` and in
`firmware/cat` (`cat_proto.h` has `CAT_PTT = 0x07`, and `cat_dispatch.c`'s
`case 0x07` returns `d0 <= 1 ? d0 : NONE`), where 0x07 is PTT with d0 0 = key,
d0 1 = unkey. Everything below is static V3.7.6; none of it was tried on a
radio.

## The dispatcher

The command runs through one dispatcher (0x08058380). It reads the command
byte at `ts+0x517`, bounds it to 0x00-0x67, and jumps through a halfword table
at 0x080583a6. Opcodes with no entry land on a shared echo/no-op at
0x08059368.

## 0x07 reaches the CW-text sender

The 0x07 slot points at 0x08058512, a tail call into the CW-text sender
(0x08053a24) followed by the echo path:

- The sender checks a busy byte (`ts+0x5d`) and the mode byte (`ts+0xb3`).
  Outside CW mode (mode is not 2) it clears its 0x80-byte buffer, parks a 0x69
  "busy" marker in `ts+0x517`, and returns. No transmit.
- In CW mode it also wants the keyer set to KEY (`ts+0x11a` is 2); otherwise it
  bails the same way.
- With CW and KEY it walks the frame payload (length at `ts+0x518`, bytes from
  offset +3), taking each byte up to 0x7a as ASCII text to send.

So a host that sends `07 00` hands the sender one 0x00 byte, not a key-down
request. Nothing on this path calls the TX-key routine.

## 0x00 and 0x01 are the key/unkey pair

- 0x00 (0x08058476) calls the TX-on routine at 0x08095bec. That routine gates
  on the TX-enable flag (`ts+0x1e1`, bit 3) and, when it is allowed, sets the
  TX-request byte and starts the switch to transmit.
- 0x01 (0x080584c2) calls the TX-off routine at 0x08095c54, unless the
  FM-broadcast state `ts+0x64` is 1, in which case 0x01 toggles the FM radio
  instead.

Both match what `firmware/cat` already does for 0x00 and 0x01, so only 0x07 is
out of step.

## 0x02 and 0x08

`stock-firmware.md` groups 0x02 and 0x08 with the active session commands. In
this image both have no table entry and land on the echo/no-op at 0x08059368:
they read no data and change nothing.

## What does NOT change

0x07 still puts a V3.7.6 radio into transmit, because it sends CW. The
receive-only rule ("don't send 0x07, it keys TX") stays correct. What changes
is only the shape of the command: 0x07 is "queue CW text to send", not "hold
the key while d0 says so", and the plain key/unkey is 0x00 / 0x01.

Whether V3.7.2 truly keyed on 0x07 (a real change between releases) or the
V3.7.2 read mislabelled a CW-text command cannot be told from the V3.7.6 image
alone. A 0x07 frame sent to a V3.7.6 radio, watched for CW against a held
carrier, would settle it.
