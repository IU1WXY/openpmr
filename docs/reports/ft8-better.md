# FT8 and FT4 receive: a decoder of our own, as near WSJT-X as the radio can take

23 Dec 2026, and after its review 24 Dec 2026. Branch `ft8-better`, from `master` at `4d5ba482d`, with `dec-cmp-weak` merged in for its harness and `batch-9` (`6034adbf3`) in `1f2cff3fc`. Code at `57f028cf7` (the FT8 and FT4 rows were run on `8c4549fb6`; the last commit changes only FT4's later passes, and FT4's strong-neighbour, crowded and noise runs were done again on it, its steady and fading ones were not). Measured on a PC with made-up signals and the radio's own code (level stage, 256 KiB arena); nothing here has been on a radio yet.

## Against WSJT-X
Of the wanted frames, decoded. WSJT-X 3 is `jt9 -d 3` as shipped, without a priori decoding. SNR in 2500 Hz. The same audio went to all three; false decodes are shown as +n.

| Signals (SNR, dB) | Of | Old | WSJT-X 3 | Now |
|---|---|---|---|---|
| FT8 steady, -23/-22/-21/-20 | 128 | 0/0/0/7 | 0/12/55/118, 50 % at -20.9 | 26/82/122/127, 50 % at -22.3 |
| FT8 fading, -21/-19/-17/-15 | 96 | 1/5/23/53, -15.4 | 5/47/78/89, -18.6 | 20/65/89/91, -19.7 |
| FT8 faster fading, same SNRs | 96 | 0/2/16/48, -15.1 | 2/31/78+1/96, -18.3 | 3/30/76/95, -18.3 |
| FT8 beside a strong one, -21/-20/-19 | 48 | 0/4/15 | 20+1/43/47 | 39/47/47 |
| FT8 crowded: 20 signals, 40 signals | 160, 240 | 108, 126 | 145, 212 | 150, 217 |
| FT4 steady, -19/-18/-17/-16 | 130 | 0/0/0/3 | 7/49/103/129, -17.7 | 25/80/115/124, -18.2 |
| FT4 fading, -17/-15/-13/-11 | 130 | 1/12/32/60, -11.0 | 29/73/108/118, -15.2 | 49/99/117/125, -16.4 |
| FT4 crowded, 20 signals | 200 | 104 | 165 | 172 |
| FT4 beside a strong one, -17/-16/-15 | 50 | 0/1/9 | 41/50/50 | 40/46/50 |
| FT8, clock 100 ppm off, -20 | 128 | not run | not run | 125 |

Ahead of WSJT-X by 0.5 to 1.4 dB at the 50 % point in steady and slow fading signals, a few frames ahead in crowded bands, and level in faster fading. Behind it by a few frames in one case, a weak FT4 signal beside one 30 dB stronger, where the first version found only 29/39/41: its later passes looked again no further than 60 Hz from a subtraction, and FT4 now looks 250 Hz off. FT4 steady at -16 dB is 124 against 129.

## Step by step
FT8 steady at -21 dB, of 128, unless said. The first four were measured on early versions and older test audio, so they compare with each other and not with the table above.

| Step | Result | Commit |
|---|---|---|
| 1. The slot's audio is kept (3000 S/s complex, 8 bits, 19.5 s), so a decode can run into the next slot | no slot lost in any run, at up to 3 ms a step; before, a decode that ran late cost the next slot's start | `0d55733be` and before |
| 2. Fine time and frequency for each candidate, belief propagation (BP) only | 8 to 9; the old decoder 0 | same |
| 3. Ordered statistics after BP (order 2, 800 pairs) | 26 to 27 | same |
| 4. Bits read again against the carrier that the likely tones show, 6 rounds | 57 to 62 | same |
| 5. Subtraction, 4 passes; crowded band, of 240 | 1 pass not measured on this audio; 2: 189, 3: 210, 4: 216. On older audio without subtraction 90, with 3 passes 139, of 160 | same |
| 6. The frame placed again from all its symbols | 50 % point from -20.98 to -22.3 dB | same |
| 7. Three (FT4: four) symbols read together | taken out again: 30/81/121 with it, 26/82/122 without, at -23/-22/-21 dB; saved 464 B | `c8b0c4fda` |

## False decodes
30 minutes of noise: 0 in FT8 (120 slots), 0 in FT4 (240 slots). In the crowded band and all signal runs with the final code: 0 (WSJT-X had 2 in the same runs). FT4 gave one false decode in 240 noise slots before ordered statistics were held to frames with 10 of 16 Costas tones right.

## What it costs
- RAM: nothing outside the mode arena but a few bytes in the glue, and 90 B for the panel's last two lines. High water 249,688 B for FT8 and 228,624 B for FT4, of 262,128 (before: 246,068 and 115,516).
- Flash, bank 1: +9,814 B by the ARM compiler, file by file, not linked (17,265 B against 7,451 B linked before). The review's changes add 547 B to the decoder, engine, send controller and glue and 198 B to the panel, counted the same way (`-flto` off): **about 120 B over the 10,240 B limit** without the panel's. A linked build gives the real figure; none was made.
- Time: instructions counted on a PC. A slot takes 791 M (FT8, 40 signals), about 307 M (FT8, 8 signals) and 651 M (FT4, 20 signals); the old decoder took 255 M. The longest step is 1.30 M; the old one's was 2.08 M, which the radio took 8.5 ms for. The 5.3 ms a step and 9.3 ms a pass given here before were estimates from that one ratio, not limits: only `slice_max` read on the radio settles it. Steps start for 1,920,000 cycles (`FT8_SLICE`), which is 4.8 ms at the radio's 400 MHz, not the 4 ms its comment says; left as it is. Which clock the 8.5 ms was worked out with is not known.
- The decode starts at 13.7 s into an FT8 slot (FT4: 6.0 s) and lists its first pass at once; later passes add lines at the end of the same list. The sequencer gets the new lines only while they are in time to answer. Transmit timing and what is drawn while keyed were not changed.

## Left out, and why
- A priori decoding for the calls in a contact (goal 6): not written. Nothing of the flash limit is left, and the receiver is level with or ahead of WSJT-X without it in nearly all the rows above. It can follow if the linked size leaves room.
- The candidates of a crowded slot that a slow radio doesn't reach before the kept audio runs out (19.5 s) are dropped; the slot after is not touched.

## After the review
Each with a test that failed first; the commit is where the fix is.
1. `cut()` wrote before the kept audio when the mode opened 0.5 to 1.5 s into a slot: `b >= 0` first (`0f6b137e5`). `test_fxdec` opens FT8 at 600 to 1450 ms and FT4 at 700 to 1400 ms, every 50 ms, plain and under `-fsanitize=address,undefined`. The other block numbers were read one by one (`get`, `keep`, `fxd_start`, `map_right`, `scan_lag`): none slips below 0.
2. The sequencer hears a slot once (`32367642a`). A late line goes to `fx_run_rx_more`: until our key-up, the sequence stands as if the longer list had come the first time; after it, or in a run started since, nothing changes. FT4 on `master` hears an answer only after its next CQ has started, then goes the same way. Through the radio's own glue, noise in every slot (C a CQ, R a report, 7 RR73):

| Case | FT8, `master` and now | FT4, `master` | FT4, now |
|---|---|---|---|
| An answer, then silence | CRRRR | CCRRRR | CRRRR |
| They send R-10 again | CR77 | CCR77 | CR77 |
| Only the panel's fifth CQ is answered | CCCCCRRRR | CCCCC, not answered | CCCCCRRRR |
| R-10 after our third report | CRRR7 | CCRRR7 | CRRR7 |

3. The picked row stays on its text in every order; gone, it keeps its place or the last one, as on `master` (`a8967ca04`).
4. The review's five mutations are caught, and seven more in the glue and the list (`0f6b137e5`, `32367642a`, `c669f4d73`, `72f09253b`).
5. A slot given up for the next leaves neither its count nor its place in the push behind; FT4's range is held to 288 columns (`69873d64b`). Found with it: a list cut short by a slow link made the next one start in its middle.
6. The filter and tone tables lie after the kept audio, past the uncached 96 KB (`ff0c23b7b`).
7. At 51 lines the decoder used to stop. Now the weakest line goes for a stronger one, never one to us or the picked one, and the panel holds 50, not 48 (`c669f4d73`). A longer list costs 116 B of arena a line and 45 B in the panel; FT8 has 12,440 B free.

The decode is the same: ten cells (68 FT8 and FT4 slots with signals, 60 of noise) give the same lines, byte for byte, before (`1f2cff3fc`) and after (`72f09253b`). Of the wanted frames: FT8 steady -21 dB 122 of 128, fading -17 dB 87 of 96, 40 signals 215 of 240; FT4 steady -17 dB 108 of 130, fading -13 dB 119 of 130, 20 signals 178 of 200; noise 0.
Also: `weak_gen.c` shaped its pulse sqrt 2 too wide against WSJT-X (`pi * sqrt(2 / ln 2)`), so older comparison tables' FT8 and FT4 rows don't compare with these. `lost_subblocks` is now `lost_slots`.

## Tests
On `72f09253b`, 0 failed: test_fxdec 773 checks (and under the sanitizers), test_send_glue 1940, its receive-only build 657 and FreeDV build 1958, test_fxrun 170, test_uimodes 603 (twice), test_js8_ui 91, test_sbflip 62, test_ft2 71; test_ft8, test_streams_glue and test_modeset_glue pass. The ARM syntax check has 0 errors (plain, `rx`, `dev`). The full host suite and a firmware build were not run. Defaults: 160 candidates a pass, 4 passes, 20 BP iterations, ordered statistics on, 1,920,000 cycles of steps a main-loop pass. No dependency and no permission changed.

## What the radio must show
1. Install a linked build (its bank 1 flash against the +10,240 B limit), tune to a busy FT8 frequency, and leave it for 10 slots.
2. Read `slice_max` over the probe: 10 ms or less (4,000,000 cycles at 400 MHz). If it's more, lower `FT8_SLICE`.
3. Read the engine's `lost_slots`: 0 after the 10 slots, FT8 and then FT4. Time a slot's first lines: by about 2 s after its end; it depends on how long the main loop's other work is.
4. Turn the knob and open menus while a decode runs: no worse than before. Pick a line in the SNR order as a slot ends: the row stays on it.
5. Call CQ on a test band only under the owner's transmit rules: the answer to a station heard in the first pass starts on time.
Next: that linked build, then these steps.
