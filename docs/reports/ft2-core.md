# ft2-core: FT2 encode and decode, host-built and tested

Branch `ft2-core`, brief `docs/briefs/ft2-core.md`, 15 Dec 2026 UTC. Theirs: POTACAT (github.com/Waffleslop/POTACAT) at `371bb2e6`, GPL-3.0-or-later, Copyright 2024-2026 Casey Stanton (its `NOTICE`); Decodium 3.0 (iu8lmc/Decodium-3.0-Shannon at `55aee72f`, GPL-3.0, a WSJT-X fork) and the 4.0 tree (iu8lmc/Decodium-4.0-Core-Shannon at `f2579b58`), read only. Nothing of theirs was run but POTACAT's C, built here as the test reference.

- FT2 is FT4's frame at twice the rate. 4-GFSK, BT 1, h 1 (POTACAT `ft2_constants.h` FT2_SYMBOL_BT, `ft2_encode.c` hmod; Decodium `gen_ft2wave.f90`:15). 288 samples a symbol at 12 kHz: 41.67 baud, tones 41.67 Hz apart, 4 tones = 167 Hz wide (`ft2_constants.h`; Decodium `ft2_params.f90` NSPS=288). 105 symbols, 2.52 s: a ramp symbol, Costas groups of 4 at symbols 1, 34, 67, 100, 87 data symbols, a ramp (`ft2_constants.h`; `ft2_params.f90` NN2=105, NZ2=30240; `genft2.f90`:29-32, 81-83 the same Costas arrays).
- Message, coding: FT8's 77 bits, scrambled with FT4's 77-bit sequence, CRC14, LDPC (174,91), Gray-mapped bit pairs (`ft2_encode.c` steps 1-4; Decodium KK=91; `genft2.f90`:33 rvec, its first 16 bits checked against FT4's). Test `test_frame`: POTACAT's waveform and ours both carry exactly ft8_lib's `ft4_encode` tones, 0 of 105 different.
- Slot: POTACAT counts 3.8 s cycles from the epoch (`lib/ft8-engine.js`:85, 826-828), has no even/odd slots ("FT2 is async", :830) and keeps one idle cycle between sends (:831-834); its decode fires 500 ms into the cycle (:1246-1247). Decodium's buffer is 3.75 s (`ft2_params.f90` NMAX=45000); its T/R period wasn't read.
- POTACAT's decoder, one pass: 200-3000 Hz in 20 Hz steps, quarter-symbol time steps, a hard match count of the 16 Costas tones (at least 10), the best 120, soft bits from a 4-tone DFT, belief propagation (25 iterations), CRC, de-duplication (`ft2_sync.c`, `ft2_decode.c`). No OSD, subtraction or a priori. By reading, not run: its de-dup loop (`ft2_decode.c`, `do { } while`) never ends once 50 different messages fill its table.
- Others found, not read: kosciej/wsjtx-ft2libre, FxxMorgan/wsjtx-ft2h (an experimental variant with 16-bit frames).

Done, each pushed: `65e8f589` POTACAT's five FT2 files in `firmware/third_party/ft2/` with `LICENSE`, `NOTICE.POTACAT` and a README; one change (`ftx_message_decode` takes three arguments in our ft8_lib 2.0; theirs is newer: `message.c`, `message.h`, `text.c`, `text.h` differ, the coding files are the same). Host reference only: it allocates and holds 45 600 samples. `d6fd6a00`, `5fcc0e41`: `firmware/ft2/` (ours, `ft2.h`): the engine in fx's shape (feed at 12, 24 or 48 kHz, poll, cut, decode, a list of `struct fx_decode`, sends through `fx_tx_fill`), ft8_lib's FT4 decoder at 288-sample symbols, its own candidate search over the whole slot (ft8_lib's looks 10 blocks from the start, 0.24 s at this rate); `ARENA_FT2` in `arena/arena.h`; `make ft2-table`, `make ft2-size`, `test: run-ft2`. `firmware/ft8/` unchanged.

SNR table (`ft2-table` at `5fcc0e41`, 10 trials a step, random 300-2600 Hz and start 0.05-1.05 s, AWGN):

| dB in 2500 Hz | -14 | -12 | -10 | -8 | -6 | -4 |
|---|---|---|---|---|---|---|
| ours | 0 | 3 | 10 | 10 | 10 | 10 |
| POTACAT's | 0 | 0 | 3 | 9 | 9 | 9 |
| our SNR estimate (mean) | | -8.3 | -7.6 | -6.2 | -4.7 | -3.8 |

-20 to -16 dB: 0 for both. The estimate reads high at low SNR (FT4's constant kept; to tune). The run took 343 s on this PC, almost all of it POTACAT's 90 decodes.

- RAM and flash: the arena take is 63 820 bytes (host, 64-bit; WSPR's is 222 492). `ft2.o` on the M7 at -Os: 3 781 text, 8 data, 4 bss; deepest stack `ft2_decode` 320 bytes plus ft8_lib's (`ft8-size`). FT2 also links fx's send and parse and ft8_lib, shared with FT8. Decode time on the M7: not known.
- Tests at `5fcc0e41`: test_ft2 71 checks, 0 failed; test_ft8, test_fxring, test_fxclock, test_fxrun, test_arena, test_js8, test_js8run, test_wspr all pass. Key lines taken out, each fails test_ft2: the tone spacing (26 FAIL lines), the symbol length (26), the whole-slot search cut to ft8_lib's range (13).
- Found: our ft8_lib 2.0 doesn't round-trip free text ("TNX BOB 73 GL" lists as "<...> <...> 73"), "CQ 123 K1ABC FN42" ("CQ 123 +00") or "CQ PJ4/K1ABC" ("CQ <...> "): the message code FT8 and FT4 use too. Left out of the set; whether POTACAT's newer `message.c` fixes it isn't checked.
- Next, ft2-radio: glue in the fork beside the FT8 glue (open in the arena, feed, poll, decode, send through the TX check, the idle cycle between sends), measure decode time on the M7 against the 3.8 s cycle (slice it as `fx_decode_step` does if needed). ft2-app: FT2 in the web app's FT8 panel, 3.8 s cycle. Not known: on-air compatibility with Decodium and POTACAT (Decodium's period, slot start and dt reference not read; no on-air test).
- Docs out of date: `docs/coverage.md` FT2 row.
