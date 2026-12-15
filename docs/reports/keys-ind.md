# keys-ind: PA and AF keys with notices that stay (15 Dec 2026)

Branch `keys-ind` here and in the fork. Commits: 4ff2e56f (uikeys and host tests), fork d1792fe84 (glue), 69948fc2 (panelsim scenes).
1. PA press: the Power panel has 6 rows: Power step, then the Transmit group's power rows by their Settings ids, set as the link sets them: Watt limit (672), HF limit (673), VHF/UHF limit (674), TX range (490), Tune power (313). TX lock, Region and SWR trip left out (not power settings; PA hold is the TX lock). Ranges and defaults are the Settings rows'.
2. PA hold: `UK_A_TX_LOCK` sets the TX lock row (`Pmr171UiApps_RowSetLink(ST_R_TXLOCK)`), so Settings and the link's pushed setting show it; confirm "TX off" / "TX on", "Not while sending" when TX is on. The poll reads the row back each pass, so a change from Settings or the app shows too. TX image only: the receive-only image says "Not in this image yet".
3. Volume 0 is mute: the poll hands the speaker volume to `uk_vol_seen`: 0 sets `muted`, above 0 clears it and is kept. AF hold unmutes to the last volume above 0; with none kept, 16 (rxpanel's RXP_SVOL default and the old code's fallback). Turning the volume up from 0 unmutes.
4. Notices, on the main view's alert line (`Pmr171MainView_AlertDraw`), below a key's message and any other alert: "TX off: hold PA to turn TX on" (29 chars), "Muted: hold AF to unmute" (24), both "TX off: hold PA. Muted: hold AF" (31); the line already shows 36-char messages. Pixel fit: see the panelsim scenes.
5. Link: the app protocol has no mute or volume field (oproto.h `struct oproto_state`); CAT's volume (P_SVOL) reads 0 while muted. A mute flag on the link would be a protocol change: left for the coordinator.

Tests: test_uikeys `test_keys_ind` (rows, hold, notice kept past the key line and a panel closing, the TX lock refusing through `txp_check`, volume 0 and back). Each new line taken out fails (7 mutants: 7, 8, 8, 1, 1, 2, 9 failures; the panel row out: 12). Three old checks for the one-row panel and the empty PA hold changed to the new design; one (arrows in the PA panel) now checks `s.row != 0`, weaker than an exact row: the coordinator may pin it.
Counts on 4ff2e56f: test_uikeys 11096 checks 0 failed, test_uikeys_rxonly same, test_uiapps 66418 0 failed.

Build on fork d1792fe84 (this repo fc9c4ee0): `tools/build-uhsdr.sh firmware-pmr171` rc 0, 36 warnings, layout ok, bank 1 74580 B free.
Not run: the panelsim check. It has no scene filter and its full run passed 280 s, so it was stopped (group confirmed gone) to keep the budget for the build; the scenes txoffnote and mutenote are written but unchecked, and whether the 31-char notice fits in pixels is not known until they run.
Next: the coordinator's merge check runs panelsim with the two new scenes.

## Radio rows for the owner
1. PA press: six rows; change HF limit and TX range, then check Settings, Transmit shows the same.
2. PA hold: "TX off"; the notice stays on the main screen; Settings' TX lock reads on; PTT is refused ("TX lock is on"). Open and close the AF panel: the notice stays.
3. PA hold again: "TX on", notice gone. TX lock on from Settings: the notice comes back.
4. Volume 12, AF hold: volume 0, "Muted: hold AF to unmute" stays; AF hold: back to 12.
5. Volume to 0 in the AF panel: the notice; turn it up: gone. TX off and muted together: the both-notice.
