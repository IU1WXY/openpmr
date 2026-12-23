# js8-words-step1: better words and every listed grid in the radio's JS8 list
Branch `js8-words-step1`, from #352 (51433cca) with #354's report and tool merged in. Tested on a computer only: no radio run, and the firmware image isn't built yet (queued).

| | #352 | Now | js8-words-2 expected |
|---|---|---|---|
| Lines with a "?" (332) | 176, 53.0% | 82, 24.7% | 20.5% |
| Words with a "?" (2,666) | 9.6% | 97, 3.6% | 2.9% |
| Grids with a "?" | 96.6% | 0% | 0% |
| Words kept | 10,800 (624 of them grids) | 14,100, and 17,868 grids by rule | 13,900 |
| The list, bytes | 65,464 | 64,413 + 104 (grid fields, character table) | 63,853 + 252 |
| `js8_msg.c`, bytes at -Os (compiled alone) | 7,670 + 27 RAM | 8,452, no RAM | not known |
| The corpus sent, frames and bits | 951, 53,376 | 920, 51,195 | not given |

1. **Grids:** the rule is in C both ways. The test checks all 262,144 entries and all 32,400 grids against JS8Call's own table, RR73 and the 32 accented entries too. The generator stops the build if the list ever breaks the rule.
2. **Word choice:** Tatoeba's English sentences (CC BY 2.0 FR) and Google Books 1-grams, American English, 1990 to 2019 (CC BY 3.0), half each; first names (US Census 1990: I found no licence line on its pages, it is a US government work), made-up callsigns, JS8Call's order. Weights as in js8-words-2. Only the kept index numbers are committed (`tools/js8/radio_words.txt`, sources in its header). `word_counts.py` and `js8_pick.py --write` make it again.
   **Cost of the clear licence:** 4.2 points of lines and 0.7 of words against the report's unlicensed web counts. Names lose most (14.7% with a "?", 7.7% there).
3. **Reads, counted:** a received word takes at most 881 steps of 16 indices and 91 letters: about 35,000 instructions from the compiled loops, 0.09 ms at one a cycle and 400 MHz. Flash waits aren't in that; the time on the radio is not known. Well under 2 ms, so no flash was traded for speed.
   A message: 83 typical characters read 4,148 letters (#352's own 84-character text: 50,225). The worst 159 characters a search found read 81,399 (#352: 878,602), about 11 ms by the same reckoning. That is not a proven maximum.
4. **While keyed:** a received word costs more than in #352, and the JS8 screen read every row again at each redraw. It now keeps the texts until new decodes come (`pmr171_js8_ui.c`, 4 bytes of RAM), so a redraw reads no words. New decodes that arrive while keyed are still read, as in #352, at the higher cost.
5. **Sending:** JS8Call's own code (`test/js8_hb_ref.sh`) reads all 332 lines as the radio sends them, in Normal and Fast, the same as its own sending.
6. **review-352-2:** a character JS8 has no code for is refused with ERROR 3 before anything is touched, keyed or not (ac0cd064; 3 js8run and 5 send_glue checks failed before it). A text over 16 frames still stops with 2. `docs/protocol.md` says both, and that a send during another source's TX stops with 4 (57d5ed58).

**Tests changed, with why:** two "doesn't build" cases used a bad character, which is now refused earlier; they use a text over 16 frames. `test_js8_words` pins the new list and figures.
**Not done:** README's word list line describes test.11, so it stays until the next build. `tools/merge-check.sh` doesn't run `tools/js8`'s pytest.
**Next:** the queued firmware build and its layout check; then on the radio, receive only: time a word lookup and a list of decodes.
