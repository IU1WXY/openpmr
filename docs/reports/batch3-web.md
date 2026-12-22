# batch3-web: the app batch's web checks (22 Dec 2026)

Branch `batch3-web` from `dash-all` 201c3cb7. Every fix is on this branch: the faults are in approved members (#274, #275) or in the tools, none in #273, #285 or #292.

## Failure kinds on dash-all, causes and fixes
1. "screen measure failed" (38 views per size). SCREEN's text held `box\'s` inside a template literal, so the page got a bare `'` and a SyntaxError on every view. Brought by #274 dash-screen (b2c9a2ab); the check never ran on any branch. Fix b02ee1fd (tool).
2. Once SCREEN parsed: "screen: scope not shown" on 17 of 19 views (1280x800). SCREEN expected the scope on every view; pages (#275 dash-menu, `body[data-page="on"]`) and the dashboards of their own (#278 on, e.g. `body[data-view="digital/ft8"]`) hide the strip and scope by design. Fix 5adaea80 (tool): a view with no strip has no screen to check; strip shown with no scope still fails.
3. "menu: 7 did not type into the dial". #275 dash-menu types a digit into `#freq` only when it shows; #274 dash-screen hides `#freq` off a phone until typing starts on the screen (`#strip .dial.typing`). Seen in the page: `#freq` had no client rects, focus stayed on the body. Fix 6b33585a (page): menu.js hands the digit to `PmrScreen.wired.typeIfShown(ch)`, which now takes the character (G still passes none).
4. "view wider inside (393 > 387)", operate/panel at 1280x800 only, both themes. Still there after the fixes at 1280x800; cause not traced (calls ran out). It does not show in #285's 05:38Z log, which changes the panel view; whether #285 is what clears it is not known.
5. web-smoke "the radio's menu reads into the Settings view" got 68. Not from the chain: an export of master (9dbee000) gives the same failure. The demo sends every table group (`SETTAB` in its caps), 68 settings; the smoke still expected 48 from 0e897e15. Fix e9f7257f (tool).

## #285 (dash-panel, coordinator's 05:38Z log), not worked on
- The 152 + 10 above are the same kinds; this branch's fixes cover them once merged with #285.
- 146 "target under 44 px: select.choice" with touch at 1280x800 and 820x1180, 100 of them in settings/radio: #285's regenerated settings table reads 313 settings, and the Settings view's choice selects are under 44 px with touch. Not fixed.
- web-smoke: 313 settings (this branch's 68 would fail there too; the count follows #285's table) and "a front panel key reaches the radio" got the panel's idle text, so the BW key press did not reach the demo radio. Causes not traced.

## Runs on 5adaea80
RESULTS

## Next
NEXT
