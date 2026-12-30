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
- A radio that travels and loses its fix sends the grid square, perhaps home, until the fix is back: the default asked for. "GPS only" stops it; the manual says so.
- `aprs_pos_parse` reads another station's blanked digits as 0, so its place is a corner of its square, not the middle. As before; not changed here.

## Tests
@@TESTS@@

## Next
@@NEXT@@
