# app-nav: the app's navigation and layout, designed (14 Dec 2026)

- Design: `docs/app-nav-design.md`; mock-ups `docs/design/app-nav/` (`c59cba9c`, token line fixed in the design commit). Docs only: no code, build or device. The mock-ups come from a generator kept in the job's scratch folder, not committed.
- Decided: six groups (Operate, Digital, Channels and memories, Log, Settings, Radio) on keys 1-6, each view with an address. Laptop: one-row strip on top (73 px in the mock-up, 158 today), side list, view, scope beside it. Phone: top line, scope on Operate and Digital only, view with group tabs, three-row strip (157 px, 241 today), five-tab bar, sheets that open above the strip. While keyed the transmit button becomes the stop. Sizes in rem so large text works.
- Found in today's app (design §1): on the laptop Settings starts at y=9229 of a 10437 px page; the phone page is 6 px too wide; at 24 px default text the phone's Hold to transmit sits at y=1107-1163 on an 844 px screen, and `tools/page-load.js` checks only the default text size; your own call or grid is asked in six places.
- Checks: 24 mock-up shots (3 pages, 1366x768 and 390x844, light and dark, 16 and 24 px text): none scrolls sideways, and the transmit button is in view in all 24. Today's app shot in the demo at the same sizes (10 shots).
- Build jobs in order (design §6), each Opus high, 40-60 calls: nav-shell (with `tools/layout-check.js`), nav-strip, nav-scope, nav-keys, nav-stop, nav-station, nav-text. Review job 5 (phone fit) after nav-strip.
- Owner questions:
  1. The phone's fifth tab holds Settings and Radio together, named Radio. Recommend yes; if nothing is said, build it.
  2. One stop button in the strip for every kind of sending (PTT, FT8, JS8, CW queue, SSTV). Recommend yes; if nothing is said, build it as nav-stop.
  3. Scope beside the view on a laptop, above it only when the window is narrow. Recommend beside; if nothing is said, build it.
- Not checked: whether the six call and grid fields share one stored value (nav-station checks first); which element makes the phone page 6 px too wide; how often each section is used (no data; judged from the task).
- Docs made out of date: none. `docs/app-review.md` job 4 can point to the design; left to the coordinator.
- Next: the owner's word on the three questions, then nav-shell.
