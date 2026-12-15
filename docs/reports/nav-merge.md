# nav-merge report

- Merge of master df1c5c91 into nav-merge (base 77c15804, from nav-polish 5e3528c9): 1 merge commit, 2 conflicts (`web/strip.js`, `web/app.js`), commit 40407854. Kept: mode-row-push's pushed-row handling (`rowSaid`, `readRow`, `shown`) and the Mode row, inside the new strip, its sheets and `S.refresh`.
- Sideband never locked: `sidebands()` gives LSB and USB on every row with a sideband again; mode-row-push's `USB_ONLY` is now `USB_FIRST` (FT8, JS8, WSPR, FT4, Olivia). Picking one of those rows sends USB after the row's answer unless the user picked LSB on that row before (`sideFor`, `sideMode`, `keep`); a sideband pick on such a row is kept per row in the page's storage under `sideband-kept`, the way the CW settings are kept (a default I chose: the other strip choices live on the radio, not in the page).
- Test changed on purpose: mode-row-push's case asserting the lock (a single fixed USB choice on those rows) is replaced by "the sideband is never locked", which checks both choices and that the list stays on the row as STATE flips the side; new case "picking a USB-first row sets USB once; the user's pick after that holds, per row". Its other assertions are kept.
- The radio still moves FT8 on LSB to the LSB row until job `sideband-free` lands; the app shows whatever row the radio reports.
- Checks on 40407854: `node --test web/test/` 302 of 302 pass; `node tools/page-load.js` pass, 2 cases; layout-check: see below.

Next: layout-check result and screenshots.
