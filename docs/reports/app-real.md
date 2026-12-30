# The app's settings, channels and update, on its own page

30 Dec 2026, branch `app-real`. `tools/app-real/run.js` works the app's page in a headless browser, with its own buttons and file boxes, and a radio behind it over USB by the page's own app link. **Seen on the pretend radio only: the real radio hasn't been run yet.**

| What a user does | On the pretend radio | On the real radio |
|---|---|---|
| Save all settings to a file, change ten, restore | works, every value back | not run |
| Restore the same file again | sets nothing (mended: it set the clock back) | not run |
| Save all 1000 channels, write ten, read them back | works | not run |
| Edit, move, copy, delete, sort, filter | works | not run |
| Export and import our CSV and CHIRP's | works (mended: every channel counted as changed) | not run |
| Restore the channels | all 1000 as at first | not run |
| Add a ready channel list and take it out | works | not run |
| Cable out in the middle of a write | the page says how many arrived, and doing it again finishes it (mended) | not run |
| Update: backup, write, check, restart | works, settings and channels as before, backup in the list | the update itself was seen before; these checks not run |

## Mended, each with a test in `web/test/app-real.test.js` that fails without it
- Settings, Restore set the radio's clock to the hour, minute and second in the file (9eee27323).
- A lost link was told as "the radio refused 7". Now: how many were written, how many may not be, and what to press. Back on, the Channels page says how many changes are still to write; before, that line was written over (9eee27323).
- A CSV exported and imported unchanged counted as a change to all 80 channels, as the file has no word for the radio's own bytes. CHIRP's too, for its tuning step, which this radio doesn't keep (9eee27323, 928cd142a, 5ec676a51).
- The channel table filled about 60 choices in each of 1000 rows at every redraw. They are now filled when pressed. Edit, move, copy, delete and sort took 121 s before and 30 s after; other jobs ran beside both, so the ratio is rough. A redraw still took 2.8 to 3.4 s (928cd142a).

## The pretend radio
`firmware/memmap` and `channel_manager` compiled for the computer keep its channels (`build/chan_store`), so the answers are the firmware's own. Settings are `web/demo.js`'s, the update `web/test/fake-updater.js` (moved out of `serial-update.test.js`, unchanged). USB speed, the flash and the radio's own screen are not in it.

## What the script does to the real radio
- TX lock must read on before the first write, and is read again at the end; it is never written.
- A guard between page and radio lets through reads, ten named settings, Channel levels (with it on, also the volume, gain and squelch rows, back to their own values), 14 free places plus those of the ready list, and an update without the stock flag. Everything else is dropped and counted. The page's JS8_TABLE question is dropped each time, with no effect seen.
- It stops for good, exit 3, when the link goes by itself, the radio transmits, or its frequency or mode changes. It then puts nothing back and prints the `--put-back` command (tried on the pretend radio).
- The update is written only when the backup just read starts with the given image, byte for byte.
- All settings and all 1000 channels are compared at the end. The log has counts and hashes; backups and the page's words stay in `~/.local/state/openpmr/app-real/`, readable by the owner only.

## Words that are unclear for a user, left as they are
- "Set 10." after a restore: of what? Better "Set 10 settings." (`settings.test.js` checks the old words.)
- "This radio's firmware has no channel messages (protocol 1.1, capability bit 9)": better "The firmware on this radio is too old for this page: update it."
- "Set on the radio" for a restore, but "Write to the radio" for channels; "Clear" where a user looks for "Delete".
- CHIRP's export lists one line per channel ("the radio's own bytes") for something the user can't act on: 80 lines for 80 channels.
- "Tick the other TX settings too", with no word on why they aren't ticked.

## Not covered, or different from the brief
- A channel holds no category: only the ready lists have them. Left out.
- "Insert empty" moves every later channel by one, so it would rewrite the user's own: not pressed.
- The browser is Chromium, not the app's window. WebKitGTK, the window's engine on Linux, saved a page's file to Downloads in a small test of its own; the app itself was not tried. That test crashed once first (no OpenGL off the screen), which may have put a crash notice on the screen.
- In the first run the page did not come back within 40 s of the cut in the channel write. It has in every run since the mends. The cause of that first one is not known.

## Tests
- Pretend radio, every row: exit 0, all 30 steps right, on b9ec69015. A knob turned during a write: exit 3, nothing more sent (b9ec69015). TX lock off: exit 3 before any write (5ec676a51). `--put-back`: exit 0 (6be043081).
- `web/test`: 1115 of 1115, and `tools/page-load.js` passes (6be043081). The later commit changes only `run.js`.
- `port.py` passed 2 KB each way on a stand-in port. On the radio's own port it has not been opened.

## Next
1. The coordinator runs, with the radio free, on its battery or supply, USB control at Allow, TX lock on: `node tools/app-real/run.js --radio --image FILE.bin`, FILE being the image on the radio. It takes some minutes.
2. What only the real radio shows comes back as a new job, with the run's folder.
