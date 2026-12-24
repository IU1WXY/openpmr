# FT8 and FT4 receive: a decoder of our own, as near WSJT-X as the radio can take

23 Dec 2026. Branch `ft8-better`, from `master` at `4d5ba482d`, with `dec-cmp-weak` merged in for its harness. Code at `57f028cf7` (the FT8 and FT4 rows were run on `8c4549fb6`; the last commit changes only FT4's later passes, and FT4's strong-neighbour, crowded and noise runs were done again on it, its steady and fading ones were not). Measured on a PC with made-up signals and the radio's own code (level stage, 256 KiB arena); nothing here has been on a radio yet.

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

FT4 has every step, with its own limits.

## False decodes
30 minutes of noise: 0 in FT8 (120 slots), 0 in FT4 (240 slots). In the crowded band and all signal runs with the final code: 0 (WSJT-X had 2 in the same runs). FT4 gave one false decode in 240 noise slots before ordered statistics were held to frames with 10 of 16 Costas tones right.

## What it costs
- RAM: nothing outside the mode arena but a few bytes in the glue. High water 249,632 B for FT8 and 228,568 B for FT4, of 262,128 (before: 246,068 and 115,516).
- Flash, bank 1: +9,814 B by the ARM compiler, file by file, not linked (17,265 B against 7,451 B linked before). The limit was 10,240 B, and the glue's own few lines are not in the count. The queued build gives the real figure.
- Time: instructions counted on a PC. A slot takes 791 M (FT8, 40 signals), about 307 M (FT8, 8 signals) and 651 M (FT4, 20 signals); the old decoder took 255 M. The longest step is 1.30 M; the old one's was 2.08 M, which the radio took 8.5 ms for. By that ratio a step is at most 5.3 ms and a main-loop pass at most 9.3 ms (steps start for 4 ms, then the last one ends). The real times on the radio are not known.
- The decode starts at 13.7 s into an FT8 slot (FT4: 6.0 s) and lists its first pass at once; later passes add lines at the end of the same list. The sequencer gets the new lines only while they are in time to answer. Transmit timing and what is drawn while keyed were not changed.

## Left out, and why
- A priori decoding for the calls in a contact (goal 6): not written. About 430 B of the flash limit are left, and the receiver is level with or ahead of WSJT-X without it in nearly all the rows above. It can follow if the linked size leaves room.
- The candidates of a crowded slot that a slow radio doesn't reach before the kept audio runs out (19.5 s) are dropped; the slot after is not touched.

## Found on the way
- `weak_gen.c` shaped its FT8 and FT4 pulse sqrt 2 too wide against WSJT-X and ft8_lib (`pi * sqrt(2 / ln 2)`). It is fixed here. The running comparison tables used the old pulse for every decoder, so their FT8 and FT4 rows are not directly comparable with these.
- The engine's count `lost_subblocks` is now `lost_slots`. `docs/protocol.md` has the list's two-part push.

## Tests
On `57f028cf7`: test_ft8 all pass. On `8c4549fb6`: test_send_glue 1178 checks, test_send_glue_rx 15, test_fxrun 133, test_sbflip 62, test_ft2 71, 0 failed. test_ft8 gained: the code alone (300 words, 0 wrong), frames between the grid's places, a frame 16 dB under another, and decode steps beside the next slot. Its `test_search` went with the unit it tested (`fx_search.h`). The ARM syntax check has 0 errors (plain and `rx` on the last commit, `dev` on the one before). The full host suite was not run.

Defaults: 160 candidates a pass, 4 passes, 20 BP iterations, ordered statistics on, 4 ms of steps a main-loop pass. No dependency and no permission changed.

## What the radio must show
1. Install the queued build, tune to a busy FT8 frequency, and leave it for 10 slots.
2. Read `slice_max` over the probe: 10 ms or less (4,800,000 cycles). If it's more, lower `FT8_SLICE`.
3. Read the engine's counts: `lost_slots` 0 after the 10 slots, FT8 and then FT4.
4. Time the first lines of a slot: by about 2 s after its end. Not known until then; it depends on how long the main loop's other work is.
5. Turn the knob and open menus while a decode runs: no worse than before.
6. Call CQ on a test band only under the owner's transmit rules: the answer to a station heard in the first pass starts on time.

## Next
1. Read the queued build's flash figure for bank 1; it must be under +10,240 B.
2. The radio steps above.
3. A priori decoding for a contact, if the room is there and it is still wanted.
