# FT2 from POTACAT

The FT2 encoder and decoder of POTACAT (https://github.com/Waffleslop/POTACAT), `lib/ft2/`, at commit `371bb2e6f49d4e15cbc5eb728e076ac50b4bfa4e` (14 Dec 2026).

- Copyright 2024-2026 Casey Stanton (`NOTICE.POTACAT`, POTACAT's `NOTICE`). These files carry no header of their own, so they come under POTACAT's licence: GPL-3.0-or-later (`LICENSE`, a copy of POTACAT's).
- Files: `ft2_constants.h`, `ft2_encode.c`, `ft2_decode.c`, `ft2_sync.c`, `ft2_sync.h`. Not taken: their `build.sh` (Emscripten), the JavaScript wrapper and tests, the WASM build, and their copy of ft8_lib.
- Built against our ft8_lib (`../ft8_lib`, 2.0). Their copy of ft8_lib differs from ours only in `ft8/message.c`, `message.h`, `text.c` and `text.h`; the files FT2 uses for coding (`encode.c`, `crc.c`, `ldpc.c`, `constants.c`, `decode.c`, the FFT) are the same.
- Changed by OpenPMR, 14 Dec 2026: `ft2_decode.c` calls `ftx_message_decode` with three arguments, as ft8_lib 2.0 takes it (theirs passes a fourth, `NULL`). Nothing else.

Used only by the host tests (`test/test_ft2.c`), as the reference our own FT2 (`firmware/ft2/`) is checked against. It allocates with `calloc` and holds a 45 000-sample buffer, so it isn't built for the radio.
