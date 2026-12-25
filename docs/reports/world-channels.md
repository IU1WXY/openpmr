# World channel lists (25 Dec 2026)

Branch `world-channels`, from `docs-12a` (e9a40994d). The table is done; the app's part is not started (Next, below).

## Done: the table
- `tools/worldchan/lists.tsv` (one line a list: category, name, one-line description, regions, raster), `channels.tsv` (one line a channel), `sources.tsv`. `gen.py` checks them and makes `firmware/worldchan/wc_table.c` (in no image yet), `web/world-channels.js` and `docs/world-channels.md`. `make check` makes them again and fails on a difference.
- 1,693 channels in 77 lists, six categories: CB radio, Walkie-talkies, Marine, Weather and time, Ham radio, Aviation. Two pairs with the same frequencies are one list each: Brazil 41 to 80 with Russia's grid D fives, and 60 m for the US and Canada.
- A list is left out by a `#` in front of its line in `lists.tsv`.
- The firmware table counts 16,425 bytes by its own sizes; no image was built with it.
- Canada: 24A (157.200) and 2006 (160.900, AIS data) added. All 67 rows match the Coast Guard's 2026 table.

## Checked against the source pages
- Every source page was fetched again and searched for every row's frequencies. All rows of the world 40, marine Canada and international, FRS/GMRS, MURS, UHF CB, the 2 m and 70 cm calls and weather are printed there.
- Two pages refused the fetch (HTTP 403): the US Coast Guard's channel list and WSPRnet. The 51 US marine rows match Wikipedia's table, and 50 of them 47 CFR 80.871 (channel 70 isn't in it). Of the 18 WSPR rows, 16 are in WSJT-X's list (every FT8 and FT4 row is too); 5.287 and 5.365 are not, so they are now marked not sure.
- Given by their ends and step only, so checked that way: PMR446, Thailand, China, and most rows of the Polish and Russian lists.
- Marked sure now, with a second page: Italy 43 MHz (24), PSK31 (10), APRS (5), 60 m Canada (4 of 5, from ISED's RBR-4). With the merged pairs, 329 rows are still marked, down from 410.
- Looked for and not found: a second page for UK M and M2, LPD433, Taiwan, India, South Africa 29 MHz, Sweden 69 MHz, Norway hunting, EBC, VOLMET, 60 m in Ireland and Bahrain.

## Tests
- `make run-worldchan`: 13,930 checks, every run expanded in C equals the lists. `pytest tools/worldchan`: 33 pass.
- Each rule of `gen.py` and each field of the C table was broken once in a copy: 32 broken copies, all caught.
- `make check` passes. Web tests: 853 of 854 pass; the one that fails (the settings pages against the radio's table) fails on e9a40994d too.

## Choices
- A plan with no numbers of its own (ham, time, VOLMET, HF marine) is numbered 1, 2, 3. APRS places and satellite notes are in a `note` column.
- List names may be 35 characters: one line of the radio's screen beside the count.
- 88 data channels carry a flag (70, DSC, AIS, ASM, NAVTEX, MSI, UHF CB 22 and 23, digital centres).

## Next: the app (`world-app`)
1. `web/index.html`: load `world-channels.js` before `app.js`; a picker in `#channels`, above `#ch-plan`. New `web/world-ui.js` in the manner of `repeaters-ui.js`, through `window.pmrChannels` (`work`, `info`, `showPlan`, `write`, `say`).
2. Ticks for a category, a list or a channel; the free places beside the number the choice needs. The radio's region first inside a category: setting 16817, whose value is the bit number in `regions`. Rows with flag 2 say "not confirmed by a second source"; a list holding one is not ticked by default.
3. Writing fills empty places only, asked first through `showPlan`, and says so when they run out. The second frequency goes to `tx_hz` (else the first), the tone to `tx_tone`. Suggested: data rows get the skip flag.
4. Tests in `web/test/channels.test.js` or beside it: the picker, one, a list, a category, a full radio, a used place never written; each rule undone once. Then manual page 08, the changelog, and pictures at 390 and 1280 px.
