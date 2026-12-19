# il2p-3: receive IL2P frames sent at the lower FEC level

Brief: il2p-3 (19 Dec 2026). Branch `il2p-3` from `il2p` at 40aa0bdb (#170). Host only, no radio, no firmware build.
Code commit: 603eb20f. Result: not done. `test_il2p` fails 1 check of 1158 (see Finding).

## What changed
- `il2p.c`: a header with byte 0 bit 7 = 0 is now decoded at the lower level, by Aram's measured rule (#170, Dire Wolf 1.8.1, payloads of 2 to 257 bytes): blocks of up to 247 bytes, parity bytes a block `2 * (small / 62 + 1)`, the same for every block. One function (`lay_out`) gives the block split and parity for both levels.
- Done as at the higher level, because they weren't measured (said so in the code comment too): a 1-byte payload; payloads over 257 bytes (more blocks, split the same way; nothing past 328 fits here); the larger of two unequal blocks first; the blocks' scrambling and the code's first root (0).
- The 2-parity code is the header's code; the 4, 6 and 8 codes are made on the stack once a frame, so no new static RAM.
- `low_fec` kept, now counting frames decoded at the lower level (they are also in `frames`). Kept because Aram notes the level only matters if stations still send it, and the count shows that.
- Transmit unchanged: always bit 7 = 1, 16 parity bytes. No lower-level encoder in the firmware: the tests build lower-level frames from Aram's table themselves (`mk_low`), so the decoder isn't checked against its own split.

## Tests (`make run-il2p`, on 603eb20f): 1158 checks, 1 failed
- New `test_low_level`: payloads of 2, 61, 62, 123, 124, 185, 186, 247, 248 and 257 bytes, type 1 and type 0 (18 frames, 3 of them two blocks): all decode, each is shorter than at the higher level, 50 trials each of 1 bad byte in the header and 1 in each block were all fixed, and each came out of the bit receiver with `low_fec` 1.
- `test_low_fec` now expects the bit-7 = 0 frame to decode: it and our frame back to back both come out, `low_fec` 1.
- Higher-level checks unchanged and passing, except the one below.

## Finding (needs a decision)
- `test_il2p.c:376`, `taken == 0`, fails: of 2,000,000 random headers, every 1024th one that is sound gets 360 random payload bytes; 1 of those was taken as a frame (counted by a copy of the test with a print, not committed). It passed on 40aa0bdb (Aram: 1081 of 1081).
- Not checked which header type or size it was. The lower level has 2 to 8 parity bytes a block and no CRC, so random bytes after a sound header can pass far more easily than with 16; that is the likely cause, not confirmed.
- I did not weaken the check. Options for the coordinator: (a) refuse a lower-level frame unless its AX.25 address field is well formed (there's no AX.25 parser in `ax25.h` yet); (b) keep refusing the lower level, as #170 does; (c) accept the false-frame rate and change the check, after measuring it.

## Sizes (M7, `-std=c11 -Os -mcpu=cortex-m7 -mthumb`, il2p.o)
- Code 2882 to 2974 B (+92). Static RAM 135 B, unchanged; `struct il2p_rx` unchanged.
- Stack (`-fstack-usage`): `il2p_decode` 352 to 432 B, `il2p_rx_level` 72 to 88 B.

## Docs made out of date
- `docs/reports/il2p.md` item 4 (lower level refused) and the `low_fec` line in its Tests section.

Next: the coordinator picks an option above; then Aram checks this receiver against his 256 `-I 0` files.
