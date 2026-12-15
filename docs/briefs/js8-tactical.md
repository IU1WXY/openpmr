# js8-tactical: our own tactical JS8 features, a design to show the owner

Agent: general-purpose, Opus xhigh (design). Call budget 35, hard: 20 for reading (our docs, JS8-Tactical's repository and README), 15 for the design and push. Never guess (a hard rule since 8 Dec 2026): every claim with its source; what you can't settle is "not known". No device, no code. Send outside services nothing but searches for the projects' names. Never post, star, fork or sign in anywhere. Written 15 Dec 2026 by the coordinator.

## Why
The owner, 15 Dec 2026, on JS8-Tactical: "I'd like to see what you come up with yourself, with maybe including a js8 tactical switch. But I'm not too sure yet." Also: "I'd like us to build them ourselves if possible. Commsat is low priority but js8spotter features are of a high priority to us." CommStat's internet backbone: "Allow it to be turned on with a warning." Auto-replies and scheduled sends: settings, off by default. The app's aim, the owner's words: "I want our app to be world class, to compete with $1000's of dollar professional software" and "completely control the radio and settings 100% from either a phone or laptop's extension application".

## Start
Worktree `/home/user/Work/pmr171-wt/js8-tactical` (branch `js8-tactical`, based on `js8-formats`). Read `docs/js8-tools.md` (what each tool does, what our JS8 should carry), `docs/js8-formats.md` (each on-air format), `docs/app-nav-design.md` (on branch `nav-merge`: `git show origin/nav-merge:docs/app-nav-design.md`, the app's layout), then JS8-Tactical's README and feature list (github.com/s2underground/JS8-Tactical) for what a tactical operator needs.

## What to do
1. Our tactical set: what an operator in the field needs from JS8 on this radio and a phone (reports, alerts, check-ins, position, forms, a net roster, message queues, store-and-forward, the map), drawn from all four tools and our own ideas, each feature one line with which screen it lives on (radio or app) and what it sends on air.
2. Our own formats where none exists, and where JS8-Tactical's or CommStat's exists, theirs, so stations running those tools read ours.
3. The "JS8-Tactical switch": what it would change (formats only, or screens too), what it costs to keep current (the pin and `tools/upstream-check.sh` in `docs/js8-tools.md`), and your recommendation for or against.
4. The order of jobs, JS8Spotter's features first (keyword watches, profiles, MCForms, the roster and map), CommStat's last, each with model and call budget; what runs on the radio alone (no phone) and what needs the app.
5. Safety settings: every transmit with nobody at the radio (auto-replies, scheduled sends, relays) off by default with a warning when turned on; the backbone off by default with a warning.
6. Questions only the owner can answer, one line each with your recommendation.

## Leave alone
Everything but `docs/design/js8-tactical.md` and this brief. `STATUS.md`, `README.md`, `docs/public/`, `vendor/`, `swd/`. Never run a script of the main checkout.

## Report
`docs/design/js8-tactical.md`, at most 90 lines, plain words the owner can read in five minutes. Commit identity trashphyer <trashphyer@pm.me> (`git config` first); plain one-line commit messages with no trailer lines of any kind; commit and push (`git push -u origin js8-tactical`). Hand back at most 3 lines.
