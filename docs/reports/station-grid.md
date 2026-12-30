# station-grid: one Station row for every mode, and an APRS position from the grid without GPS

Branch `station-grid`, 30 Dec 2026, from `origin/master` 562f33bfe. No radio used. Ids 640 to 643 taken.

## What it does
1. **The row** (id 525) is "Station call, grid", not "Station (call and grid)": a row's label has 180 px, 18 characters of its font (`test_settings` holds it), and that name has 23. The texts of JS8, A-CALL, WSPR and APRS name Station.
2. **The grid** takes 4, 6 or 8 characters, either case, shown as FN44aa. Ids 525-532 are as they were; 640 and 641 hold characters 5 to 8, 643 a CRC-16 over call and grid. An older firmware or backup that changes the call or the square leaves 640 and 641 not matching, and the grid is the 4 characters again. FT8, FT4, WSPR, JS8, A-CALL and the start-up screen read the same 4 as before (`Pmr171Ft8_StationText` is unchanged).
3. **The link.** FT8_STATION still answers 4 characters. The station the radio holds, sent back that way, keeps its longer grid, so an older app's Save doesn't cut it. 6 or 8 go by SET_TEXT on the row.
4. **A beacon without a fix** (`my_place`, `pmr171_aprs_glue.c`): a fix always wins; else, with "Position from" (642, default "GPS, else grid"), the middle of a grid of 6 or 8. The way to the TX check is unchanged: only the "there is a position" test ahead of `bcn_tick` differs.
5. **Ambiguity** (`pmr171_station.h`): 10 minutes for 6 characters (a square of 2.5 by 5 minutes), 1 minute for 8. It is the nearest step by area (8 times the square; 1 minute is a 12th of it) and the smallest that holds the whole square. A map can so place the user up to about 9 km off in latitude. The other choice, 1 minute, is nearer in plain minutes but claims more than the grid says: `STN_AMB_6` alone changes it.
6. **Nobody's beacon starts by the update.** An older firmware stored 4 characters at most, and 4 send nothing, so a beacon on and waiting goes on waiting until the user enters 6 in the Station row (or the app does for them). No flag is needed. "Position from" alone starts nothing with 4 characters.
7. **The APRS page** has a second head line: "N0CALL-9, FN44aa (GPS)" or "(grid)", "6-character grid or GPS needed", "N0CALL-9: no GPS fix", "No call: Settings, Modes, Station" or "APRS call: 6 letters and digits". With a beacon on, the line above it says where: "Set Station in Modes:" or "Beacon waits for GPS". The page has room for 34 characters, so the call is left out where a grid is missing. Distances and bearings in the list and the detail follow the beacon's "Position from" (`aa_fix_of`): the fix; else the middle of the grid, 4 characters too, as "about 12 km"; with neither, "set your grid"; on "GPS only", "no GPS fix". Five stations still fit: rows are 35 px, not 37.
8. **The app** finds the row by id, then the new label, then the old. Its FT8 and WSPR pages take 6 or 8 characters; a radio from before this answers "takes a grid of 4 characters". Messages use the first 4.

## The released app with this firmware
Read from the code of the app before this change, not run against test.16's own files: it finds the row by id 525. With 4 characters nothing changes. With 6 it doesn't know the text as a station and leaves its FT8, WSPR and JS8 fields as they were (empty on a first connection); its Settings page shows and sets the row, and sending works from the radio's own station.

## For the owner to know
- A radio that had a fix since power-on and lost it sends nothing until the fix is back: its grid says where it was, home perhaps (`stn_gps_waits`, `pmr171_station.h`; first built the other way and changed on 30 December 2026). One that hears its GPS part gives it 10 minutes from power-on for the first fix, then uses the grid. The page says the same as the beacon.
- What is left: a radio turned off away from home and on again where GPS finds no fix within those 10 minutes sends the grid. "GPS only" stops it; the manual says so.
- `aprs_pos_parse` reads another station's blanked digits as 0, so its place is a corner of its square, not the middle. As before; not changed here.

## Tests
Counts on f1d0633b2 (code), all passed, on a computer; no radio.
- New `test_station` (388,870 checks): every field, square, subsquare and tenth each way against `gps_grid` and the page's grid, both sides of each edge, either case, 25 bad grids; the store functions cut out of the FT8 glue: an old station, ids never written, a square or call changed by an older firmware or backup, the link's 4 characters, refused texts change nothing.
- `test_beacon`: ambiguity 0 to 4 for 49 03.50 N 072 01.75 W, the position used in APRS 1.0.1's chapter on it. Read again on 30 December 2026 in the APRS reference 1.2 (chapter 6, page 24): the four rough forms of the latitude are the document's own. It asks for the spaces in the latitude only and allows them in the longitude; we send both.
- `test_aprs_glue` (321) and its receive-only build (7): a fix, a lost fix, grids of 0, 4, 6 and 8, a bad one, "GPS only", the beacon off, a beacon left on over a restart with a grid of 4. "Restart" there is the glue's state made fresh; a restored backup is covered by the store cases of `test_station`, not by a run of the app's restore.
- `test_aprsapp` (258): the line's texts, all within 34 characters; distances by a fix, a grid, neither, and "GPS only". One old check changed: with neither fix nor grid the row now says "set your grid", not "no GPS fix" (asked for by the coordinator).
- `test_settings`, `test_menuwalk`, `test_uiapps`, `test_usbkbd`: the row's top is 20 characters, not 16. `test_acall`, `test_js8_ui`: the new texts. `test_send_glue`, `test_startcall`, `test_js8run`, `test_oproto` and 11 tests that cut the page's glue also pass.
- App: 1,110 node tests, no failure. `settings-rows-check.py`: 0 failing.
- Page check: `aprsnone`, `aprs`, `aprsdetail`, `aprsmsgs`, the new `aprsgrid`, `settext`, `set`, `js8` and `main` pass; the first drawing failed (two lines overlapped by 3 pixels) and was mended. The other scenes were not run.
- ARM syntax: 54 files, 0 errors, for the release, development and receive-only images.
- Broken copies: 17 of 17 caught, one of them as a hang (the fix not winning leaves the older beacon test waiting for ever).
- Not run: a linked firmware (queued), so the flash room is not known; the app's Rust tests (`hub_tests.rs` has a new line for id 17026).


## Next
The merge check, and the queued build's flash room. At the radio, receive only, TX lock on:
1. After the update, check Settings › Modes, Station call, grid still shows the call and 4 characters.
2. Enter a 6-character grid, restart, and check it is still there.
3. With GPS off, open the APRS tile: the call, the grid and "(grid)", and "about" distances for stations heard.
4. With a GPS fix: "(GPS)" and plain distances.
A beacon on the air from a grid keys TX: it needs the owner's word.
