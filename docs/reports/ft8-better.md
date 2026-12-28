# FT8 and FT4 receive: a decoder of our own, as near WSJT-X as the radio can take

23 Dec 2026, after two reviews 24 Dec 2026. Branch `ft8-better`, `master` at `f2f74356c` merged in; code at `dc405c443`. Measured on a PC with made-up signals and the radio's own code (level stage, 256 KiB arena), and on sound this radio recorded; nothing here has been on a radio yet. The first table is from `8c4549fb6` and `57f028cf7`; the later changes gave the same or within a frame in the cells run again.

## Against WSJT-X: the whole decode
All four passes, as the list shows them while we listen. **In a contact only the first pass counts** (next section). Of the wanted frames, decoded. WSJT-X 3 is `jt9 -d 3` as shipped, without a priori decoding. SNR in 2500 Hz. The same audio went to all three; false decodes are shown as +n.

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

Ahead of WSJT-X by 0.5 to 1.4 dB at the 50 % point in steady and slow fading signals, a few frames ahead in crowded bands, and level in faster fading. Behind it by a few frames in one case, a weak FT4 signal beside one 30 dB stronger, where the first version found only 29/39/41: its later passes looked again no further than 60 Hz from a subtraction, and FT4 now looks 250 Hz off. FT4 steady at -16 dB is 124 against 129. With the clock 100 ppm off, FT8 at -20 dB: 125 of 128 (ours only).

Sound recorded over USB, 30 slots each: the lines each found. WSJT-X 1 and 3 are its depths. The radio's own list is `master`'s decoder, at the time. "Only ours" may hold false lines; most have a call heard elsewhere too (FT8 40 m 112 of 118, FT4 54 of 55).

| Recording, 24 Dec UTC | Radio then | Now | WSJT-X 1 / 3 | Ours of 3's | Only ours |
|---|---|---|---|---|---|
| FT8 20 m 00:16; 40 m 00:32 | 90; 515 | 134; 1105 | 134 / 152; 891 / 1126 | 128; 987 | 6; 118 |
| FT4 00:47 | 68 | 130 | 66 / 78 | 75 | 55 |

## In a contact: the first pass
The later passes wait for the slot's end, and our key-up comes then and ends the decode, so a partner must be in the first pass. That pass used to leave out a station overlapping a line it had just taken out. Now it reads it when 8 or more of its Costas tones stood out in the map, and the strongest 16 others, less one for each line taken out (`c8fd1ff6a`). Contacts finished of 16 through the radio's glue, another station beside the partner (the review's 8 and 8 more):

| Beside | FT8 `master` | FT8 now | FT4 `master` | FT4 now |
|---|---|---|---|---|
| 10 Hz, 0 dB | 14 | 16 | 6 | 15 |
| 20 Hz, 0 dB | 14 | 16 | 5 | 15 |
| -30 Hz, 0 dB | 16 | 16 | 10 | 16 |
| 30 Hz, +3 dB | 5 | 16 | 0 | 14 |
| 40, 60, 120 Hz, 0 dB; 30 Hz, -3 dB (64) | 64 | 64 | 64 | 64 |
| All 128 | 113 | 128 | 85 | 124 |

On the review's own 64 a mode: 64 and 63, as with the skip taken out, against 58 and 46 on `master`. A partner under one 6 or 10 dB stronger 20 to 30 Hz off is still often missing from the first pass (FT8 6 and 13 of 18, FT4 9 and 13), with the skip taken out too: the first search shows no trace of it.

First pass, 12 random slots a row, instructions on a PC, lines of those the whole decode finds:

| Stations | FT8 before | FT8 now | FT4 before | FT4 now |
|---|---|---|---|---|
| 1 | 98 M, 12 of 12 | 115 M, 12 of 12 | 244 M, 12 of 12 | 252 M, 12 of 12 |
| 25 | 258 M, 196 of 298 | 304 M, 242 of 300 | 123 M, 161 of 282 | 170 M, 213 of 278 |
| 50 | 339 M, 286 of 585 | 419 M, 367 of 589 | 130 M, 194 of 485 | 187 M, 287 of 495 |

- Taking the skip out would double it (four slots: FT8 236 to 467 M at 25 stations, 344 to 592 M at 50): it reads 160 candidates, most of them what a line taken out left behind. The form taken still adds over 10 % (FT8 15 to 24 %, FT4 3 to 44 %, never above a quiet FT4 slot's 252 M): nearly all of it in crowded slots is the lines found more. Tones alone, without the 16 others, cost less and lost 3 of 36 partners 10 or 20 Hz off in FT8.
- False decodes, before and after: 0 and 0 in the 120 FT8 and 240 FT4 noise slots, the three crowded cells and the random slots. Right lines there: FT8 20 stations 150 and 150 of 160, 40 stations 217 and 216 of 240, FT4 172 and 173 of 200.
- In time: a reply waits until 0.75 s into our slot (FT4 0.375 s). A first pass not done 30 ms before that now gives what it has, the strongest first (`21b29093d`, `d1678d6bf`). With 24 stations and 2 steps each 10 ms, 16 contacts took 50 sends against 96, with 3 repeats against 48, but one of them didn't finish (the partner came too late in the list); at 3 steps, all 16 with no repeat, before and now.

## Step by step
FT8 steady at -21 dB, of 128 (early versions and older audio: they compare with each other only). Fine time and frequency for each candidate with belief propagation: 8 to 9, the old decoder 0. Ordered statistics (order 2, 800 pairs): 26 to 27. Bits read again against the carrier the likely tones show, 6 rounds: 57 to 62. The frame placed again from all its symbols: the 50 % point from -20.98 to -22.3 dB. Subtraction in a crowded band, of 240: 2 passes 189, 3: 210, 4: 216. All in `0d55733be` and before. Three or four symbols read together gave nothing more and went (`c8b0c4fda`). The slot's audio is kept (3000 S/s complex, 8 bits, 19.5 s), so a decode can run into the next slot; before, one that ran late cost that slot's start.

## What it costs
- RAM: nothing outside the mode arena but a few bytes in the glue, and 90 B for the panel's last two lines. High water 249,688 B for FT8 and 228,624 B for FT4, of 262,128 (before: 246,068 and 115,516).
- Flash, bank 1: +9,814 B by the ARM compiler, file by file, not linked (17,265 B against 7,451 B linked before). The review's changes add 547 B to the decoder, engine, send controller and glue and 198 B to the panel, counted the same way (`-flto` off): **about 120 B over the 10,240 B limit** without the panel's. A linked build gives the real figure; none was made. The second review's changes add 54 B more.
- Time, counted on a PC: a slot takes 971 M instructions (FT8, 50 stations), 183 M (FT8, 1) and 702 M (FT4, 25); the old decoder took 255 M. The decode starts at 13.7 s into an FT8 slot (FT4: 6.0 s); later passes add lines at the end of the same list. Transmit timing and what is drawn while keyed were not changed. The longest step is 1.51 M (a candidate's place; 1.55 M seen once, the soft bits); the old one's was 2.08 M.
- Time, estimated from one radio reading (8.5 ms for that 2.08 M; whether it was worked out at 400 or 480 MHz is not known, so 4.1 to 4.9 ms a million): a pass of the main loop is 2 ms of steps (`FT8_SLICE`, was 4.8) and the step under way, 8.2 to 9.6 ms at most, was 11 to 12.4. The shorter slice was taken over split steps: no code, and with about 60 us of other work a pass (17,000 passes a second, `cpu-idle.md`) it costs about 1 % of the decode's time; five kinds of step are over 1.25 M and would each need a split. The first pass has 2.0 s (FT4 1.8 s) and takes 1.2 to 1.5 s with 25 FT8 stations, 1.7 to 2.1 s with 50: there it can be cut short as above.

## Left out, and why
- A priori decoding for the calls in a contact (goal 6): not written. Nothing of the flash limit is left, and the receiver is level with or ahead of WSJT-X without it in nearly all the rows above. It can follow if the linked size leaves room.
- The candidates of a crowded slot that a slow radio doesn't reach before the kept audio runs out (19.5 s) are dropped; the slot after is not touched.

## After the reviews
Each with a test that failed first. First review: no write before the kept audio when a mode opens inside a slot (`0f6b137e5`); a slot heard once by the sequencer, late lines only adding to it until our key-up (`32367642a`); the picked row stays on its text (`a8967ca04`); a slot given up leaves nothing behind, FT4's range held to 288 columns (`69873d64b`); the tables out of the uncached part (`ff0c23b7b`); a full list drops its weakest line, never one to us or the picked one (`c669f4d73`).
Second review: the first pass (`c8fd1ff6a`); the slice and the first list in time (`21b29093d`, `d1678d6bf`); a list a slow link hadn't had when the next decode started sent an empty last frame under the new slot's number, and the app, by reading its code, listed that slot twice, once empty: the old list now ends there (`68d016737`); 400 cycles a microsecond in the protocol (`04fdc9647`). Also: `weak_gen.c` shaped its pulse sqrt 2 too wide against WSJT-X, so older comparison tables' FT8 and FT4 rows don't compare with these. `lost_subblocks` is now `lost_slots`.

## Tests
On `dc405c443`, 0 failed: test_fxdec 969 checks (and under the sanitizers), test_send_glue 2319, its receive-only build 706 and FreeDV build 2337, test_fxrun 170, test_uimodes 603 (twice), test_js8_ui 91; test_ft8, test_streams_glue and test_modeset_glue pass. The engine at random under the sanitizers (clock steps, gaps, TX cuts, slots given up; on `04fdc9647`): 600 cases, no write outside, no error. The ARM syntax check has 0 errors (plain and `rx`, `04fdc9647`). Not run: the full host suite and a firmware build. No dependency and no permission changed.

## What the radio must show
1. Install a linked build (its bank 1 flash against the +10,240 B limit), tune to a busy FT8 frequency, and leave it for 10 slots.
2. Read `slice_max` over the probe: 10 ms or less (4,000,000 cycles at 400 MHz). If it's more, split the longest step. On branch `decoders` a first pass that is behind gets longer slices (`slice_len` in the glue, 16 ms and the step under way at most), so there more than 10 ms means that the main loop's other work took over a quarter of the first pass's time.
3. Read the engine's `lost_slots`: 0 after the 10 slots, FT8 and then FT4. Time a slot's first lines: by about 2 s after its end; it depends on how long the main loop's other work is.
4. Turn the knob and open menus while a decode runs: no worse than before. Pick a line in the SNR order as a slot ends: the row stays on it.
5. Call CQ on a test band only under the owner's transmit rules: the answer to a station heard in the first pass starts on time.
