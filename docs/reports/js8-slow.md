# js8-slow (24 Dec 2026): JS8 Slow is about 1 dB ahead of JS8Call, where it was behind

Branch `js8-slow` from 4d5ba482d. Computer only: no radio, no firmware build. All submodes use the new engine, as none lost anything.
## What changed
- `firmware/js8/js8_modem.c`: the slot is kept as complex baseband (3 kHz, 8 bits each way, a scale per half symbol) in place of a spectrogram. The search scores the Costas tones on a grid of half a symbol by half a tone. Each candidate is mixed down, moved to the time and frequency its Costas tones fit best, and its symbols read there. The LDPC tries soft bits over 1, then 2, then 3 symbols (a steady frame's phase holds over them).
- Frames read are taken out of the slot and it is searched again, twice at most, while a search finds something.
- The next slot has more room while a decode runs: 3.8 s of Slow (2.5 before), three quarters of the others' slots (a twelfth before).
- `pmr171_js8_glue.c`: a message, and an automatic answer, goes on as soon as its frame is read; the later searches would else have held an answer back.
- `tools/js8/rx_ours.c gen`: a range of SNRs (`LO:HI`) and frames at random frequencies (a count below 0).
## Frames found of 50, one seed; decode slices every 8 ms of audio (before / now / JS8Call)
| dB in 2500 Hz | -24 | -23 | -22 | -21 | -20 | -19 |
|---|---|---|---|---|---|---|
| **Slow**, steady | 1/9/2 | 4/36/13 | 16/48/29 | 32/50/41 | 44/50/48 | 47/50/50 |
| Normal, steady | | | | 2/8/4 | 12/26/13 | 38/48/40 |

| | | | |
|---|---|---|---|
| Slow, fading 1 Hz | -21: 1/9/5 | -19: 17/34/24 | -17: 36/48/43 |
| Normal, steady and fading 1 Hz | -18: 49/50/50 | fading -17: 28/28/20 | fading -15: 44/47/44 |
| Fast, steady | -18: 10/30/3 | -17: 34/47/17 | -16: 50/50/40 |
| Turbo, steady | -16: 1/9/0 | -15: 14/30/8 | -14: 32/42/20 |
| Fast -15, Turbo -12, fading 1 Hz | Fast: 22/29/9 | Turbo: 22/27/13 | |

Half the frames, interpolated: Slow -21.4 before, -23.4 now, JS8Call -22.2; Normal -19.5, -20.0, -19.6. No false frame from any.
**Crowded band** (frames at random frequencies, evenly from weak to +5 dB; 4 slots): Normal, 25 a slot: 68 / 98 / 86 of 100. Slow, 20 a slot: 66 / 79 / 73 of 80. Fast, 15 a slot (-15 dB up): 39 / 60 / 49 of 60. With a slice every 14 ms Slow finds 69: the decode is cut short.
**Noise, 30 minutes of each submode:** 0 false frames, before and now; candidates 584 -> 335 in Slow, 1216 -> 327 in Normal.
## RAM and time
- Arena, of 262,128 B on the computer: Normal 261,840 -> 221,312, Fast 176,112 -> 166,240, Turbo 107,056 -> 127,352, Slow 260,224 -> 261,680 (448 left). A build that doesn't fit stops, as before. Code: 7,994 -> about 12,500 B (one file, -O2).
- Processor time, **not measured on the radio**: instructions in the inner loops as gcc builds them for the M7, times their turns, at one a cycle and the radio's 400 MHz (`ovi40-h7/Src/main.c`; first counted at 480); cache misses not counted, tanhf and atanhf taken as 90 and 110.

| ms | noise | 4 frames | 25 frames and 25 failed tries | time to the next slot's end |
|---|---|---|---|---|
| Slow | 320 | 780 | 2400 | 30,000 (cut at 3,800) |
| Normal | 120 | 310 | 1440 | 15,000 |
- Longest slice by the same count: 4.7 ms (the last LDPC passes with the soft bits over 3 symbols), 3.6 for a third of a Slow candidate's channel, 3.5 for 8 LDPC passes; an audio row in the same pass adds 1.6 in Slow. In instructions on the computer the longest is 2.7 million, 3.8 before (both from the review). `slice_max` in the radio's JS8 diagnostics settles it.
- Slices a slot (one a main-loop pass), before -> now: Slow 46 -> 120 on noise, 54 -> 235 with one frame, 78 -> 285 with four; Normal 47 -> 45, 36 -> 70, 54 -> 134. So the finished list comes later, though each message comes when it is read.
## Left
- Radio: `slice_max`, and Slow on the air beside JS8Call. The 23 Dec recordings are no longer on this computer, so the new engine has only heard made-up signals.
- The reported SNR in Normal is now that of the mix in 2500 Hz (-15 for -15, where it said -18); JS8Call's scale still differs.
- Firmware build: queued (`fw js8-slow`), result not known.
## Second job (js8-slow-2): the review's faults
Each test was seen failing first. `sec-fixes-1` is merged in (33a9b140f, no conflict), so its one reply a station in 5 minutes is on in every row.
- **One automatic reply a decode** (5bff89493): none from a slot that already started one, none when TX has been on since that slot ended (ours, the operator's, CAT's), and none more than a twelfth into the next slot, where the old engine's decode ended. So a query read later than that is heard but not answered. Before: 2 replies in 6 of the test's rows, the second a slot late.
- **Frames joined by offset and time** (d9e1cba46): a frame goes to a message only when that is the one message waiting within 5 Hz (Fast 6, Turbo 8) and 150 ms. When two wait, neither gets it: both are kept as they are and marked lost. The limits come from the engine's own error near its limit, measured on 680 made-up frames: 1.0 Hz at most in Normal and Slow, 1.4 in Fast, 2.2 in Turbo, 29 ms. The rest is room for a radio that drifts (2 Hz a slot) and for the sender's timing, which was not measured.
  - 2 and 3 stations 0 to 15 Hz apart, in step or 2 slots apart, drifting past each other, or one starting as the other ends: 0 messages with another's words (the old joiner: thousands), 0 unmarked, 0 gone. Whole from 8 Hz apart in Normal and 14 in Turbo, and at any distance with clocks 0.3 s apart.
  - **Left:** with a fifth of all frames lost, two stations within 7 Hz of each other and 150 ms, 3 to 5 messages in 100 still hold the other's words, about 1 in 100 unmarked. In every one the first frame of the other station was lost, and the frames after it carry no callsign. From 8 Hz, or with other clocks: 0.
  - New: a message whose last frame never came goes to the inbox and the links after 4 slots, marked lost, and is never answered. A frame without a name no longer pushes out a message that has one.
  - A message on the air over UTC midnight, or while the radio's clock steps over 150 ms, is cut there and marked lost.
- **Smaller ones** (f019acea4, c23d57ac4): a slice makes at most 8 read frames again (19 before, in a full band); no overflow in a row of digital silence; the list's rows keep their sender while the next slot decodes (188 wrong answers before, in one row of the test). RAM: 780 B more for those names, 72 B for the joiner.
- **The review's mutations:** the new `test_js8_state` looks inside the engine and fails on each of the three, in all four submodes. Its fourth, the glue's count, fails in `test_send_glue`.
- **Gain table again, on c23d57ac4** (the same audio through 7c68c4d0a and the final engine, 8 ms a slice, seeds 1 and 77): no cell changed. Slow, of 50: -24 dB 4 and 9, -23 dB 28 and 38, -22 dB 47 and 49, -21 dB and up 50. So Slow's half point is about -23.3 dB. Slow fading 1 Hz (seed 1): 7, 34 and 50 at -21, -19 and -17 dB. Crowded: Normal 96 and 96 of 100, Slow 79 and 76 of 80, Fast 59 and 60 of 60. 0 false.
## Third job (js8-slow-3): the second review's changes
Each test was seen failing on the old code first, but for the four the review found missing: there the code was right, and each fault put into a copy fails its test. `batch-9` (44e90ac34) is merged in at 706dca721, one conflict, in the changelog.
1. **30 messages at once** (b27e49c65), as many as a slot's list. Full: the one heard longest ago that isn't to us makes room, and is told as lost; one to us goes only when all 30 are. A message of one frame needs no place, and a frame without a name takes no named one's. 25 stations at random offsets, every frame read, 100 turns: 875 of 2,500 whole, 1,532 gone, 36 wrong or unmarked before; now none gone, none wrong, and all whole but some of those within 12 Hz of another. Ten given up on in one slot all reach the links (6 were lost at its queue of four before).
   - RAM: the joiner is 7,216 B, was 1,928 (240 B a place, ARM compiler), in `.bss`, the 512 KB AXI RAM at 0x24000000. The arena is untouched.
2. **No ACK for a message known to be incomplete** (58ba50443), nor for one longer than the 159 characters kept, whose end isn't here either.
3. **The inbox** (9d1dc53d9): one with a part missing takes the oldest such one's place, the same station's first; with 16 whole ones it isn't kept, but goes to the links. 16 endless ones on 16 whole ones: 0 whole left before, 16 now.
4. **The app's joiner** (887cd07c9) is the radio's rule ported whole. On 24 made-up crowds from the radio's joiner (`test_js8 --joins`) it finds every message's parts, those marked lost too.
   - Found on the way: this branch sends a message before its slot's frame list, so the app no longer found the parts and "?" stayed. It now asks again when the list comes.
5. **JS8Call does drop our MSG** (33311f1f5, app 887cd07c9). In its source (v2.3.1, `firmware/third_party/js8call`):
   - `varicode.cpp` 126: relay `>`, MSG, MSG TO:, QUERY, QUERY MSGS, QUERY CALL and CMD carry a 16-bit check; GRID is listed with none, and INFO, STATUS, HEARING and the rest have none. Lines 2158-2166: a space and 3 characters go after the text, when there is any. Line 479: CRC-16 Kermit over the text's bytes in the computer's own encoding, in base 41 (line 725).
   - `mainwindow.cpp` 8487-8516: it takes the last 3 off, and drops the message when they don't fit. 2.2.0 has the same in both files, and JS8Call-improved (24 Dec) in its Varicode.cpp.
   - Proof, with JS8Call's own code built with no window (`tools/js8/msg_ref.py`; the window's own lines are repeated in it): it dropped 16 of the 16 of our texts that need the check, and keeps all 25 now, which are frame for frame its own. Ours reads its 25 as it does. Not tried against the running program, nor on the air.
   - Wrong or missing: marked as damaged, text left as heard, no ACK, "(damaged)" after the name on the radio's pane. **A radio on an older OpenPMR sends none, so its MSG shows as damaged here.**
   - With a word the radio's list lacks ("?"), or a text over 159, the radio can't check: the 3 characters stay on and an ACK still goes for a "?". The app checks those with the full list.
   - Accented letters: we send the UTF-8 sum, JS8Call's on Linux and macOS. By reading, JS8Call on Windows sums its code page and would drop those; we accept both.
6. **The four tests**: the first three in items 1 and 3's commits, `echo_i` in da9adc3ea; 6 faults in copies, 6 caught.
**Left, not changed:** `VE1ABC>K2DEF HELLO` goes out as free text and `MSG TO:K2DEF` with no space as a plain MSG, where JS8Call relays and stores; so does `K2DEF > HELLO`, with a space before the `>`. Four messages wait for a link at most, so five whole ones read in one pass still lose one there.
## Fourth job (js8-slow-4): the third review's findings
Each test was seen failing, on the old code or with the review's fault put in. `origin/master` (996497c34, 34 commits past the f2f74356c the brief named) is merged in at f7081d063, no conflict.
1. **The app's joiner threw** (280f8d1d1): fixed, with the review's two frames as a test. 300 seeded crowds of 2 to 7 stations (77974c681): the app must read all as the radio does, and test_js8 fails if the radio's joiner makes anything else of them. 1,162 messages, 713 marked. In 1 more the radio's text stands, as a message without a callsign lies at the same place.
2. **No automatic reply of any kind** to a damaged or incomplete message (232bce16f).
3. **The inbox first**: a message given up on is in the inbox at once, and stays in its joiner place until a link takes it (`js8_join_kept`). When a new message needs that place, the waiting one goes (dce84a014). The joiner's RAM is 7,216 B as before.
4. **Check characters on an incomplete message: left as they are.** The check covers the whole text, so with a part missing nothing can prove the last three, and an OpenPMR from before this branch sends none: its last word would be cut off. A text over 159 characters now ends on "..."; the app still shows it whole (79f13a1a7).
5. **The five missing tests:** (a) to (d) in ad2942f0f, (e) in 2fd830726, each fault caught; so are five more, in the new code and the joiner's rules.
6. **Two stations 3 Hz apart, 4,000 times** (aa56330d7), the engine's own error, 40 and 10 frames in 100 not read: 2,696 ACKs, none for a text nobody sent. **10 went to the wrong one of the two:** only the first frame of one and all but the first of the other were read, and the check characters don't cover the callsign (JS8Call's neither).
7. **The longer frames are the price.** JS8Call's own code splits these texts as ours does: of 2,000, 1,581 are the same frame for frame, and the nine of the others looked at differ in the callsign and command frames (3DA0XX sent as a compound call, a `>` after a space), not in how text is packed. It keeps all 2,000 of ours. Of 1,537 with check characters 530 take a frame more; the fewest frames any packing could give wins back 45 of those, and would no longer be JS8Call's. Not done.
**Cells, 00c1d901c's joiner -> c890a38f1's, seeds 1 and 77:** weak and fading, 32 rows, the same whole messages in every row. Crowded, Normal: 25 at once 31 -> 89 and 28 -> 91 whole of 100, 14 at once 46 -> 79 and 46 -> 70 of 84; the other 8 rows the same. Nothing wrong and unmarked now (1 before). MSG with its check characters, seed 1: Normal -20/-19/-18 dB 6 -> 2, 33 -> 28, 42 -> 42 of 42; Fast -17 36 -> 26; Slow -23/-22 5 -> 3, 15 -> 18 of 24; Turbo -14 37 -> 44 of 48.
**Tests on f7081d063** (the merged tree)**:** test_js8 97,645 checks, test_js8_state 52, test_js8run 107, test_js8_ui 92, test_js8_compose 166,034, test_send_glue 1,270, test_send_glue_rx 15, test_js8_words, test_streams_glue, test_ft8 and test_oproto pass; the app's JS8 tests 31, its demo, protocol and FT8 tests 44: 0 failed. ARM compiler, syntax only: 0 errors in normal, dev and rx.
**Next:** a firmware build of the merged head, then the review of this job. No firmware build was made or queued.
