# js8-places (29 Dec 2026): no JS8 speed pushes another out of the places all four share

Branch `js8-places`, from 2fa71e661. Audit item B12. Receive only; no radio in this job. Every callsign in the tests is made up.

## Which places are shared (read in the code of 2fa71e661)
| Where | Places | Shared by the speeds? |
|---|---|---|
| Frames of one slot, in the engine (`js8.h`, `JS8_MAX_DECODES`) | 30 | No: each slot is one speed's and has its own 30 |
| Messages being put together (`js8_msg.h`, `JS8_JOINS`) | 30 | Yes. With all taken, the one silent for longest by the clock went, whatever its speed. A Slow one waits 30 s between frames, so it looked the most silent |
| The list on the screen (`pmr171_js8_glue.c`, `view`) | 30 for the chosen speed, 30 for the others together | Those 30, yes: a slot was cut to the room left, to nothing when another speed had filled them |
| JS8_LIST to the app | taken from the screen's list | Yes, the same cut |
| The app's joiner (`web/js8.js`) | 30 | Yes, the radio's rule |
| Whole messages waiting for a link | 4 | Yes, in turn; each pass sends one. Not changed |
| Stations heard and heartbeats, inbox | 40 and 20, 16 | Yes, by age; a station comes back with its next message. Not changed |

## Next
Numbers on master, the tests on the mend, three guards undone, then the draft pull request.
