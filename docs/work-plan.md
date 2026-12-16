# Work plan from 14 Dec 2026: fix what broke, finish what was asked, then TX with the owner

Written 14 Dec 2026 by the coordinator, after the owner's photo showed the radio worse than test.10. Items point at `docs/roadmap.md` (R-n), `docs/coverage.md`, `docs/legacy-purge-plan.md` (P-n) and `docs/app-review.md` (A-n). Order is the order of work. No phase starts before the one above it is done, except where marked "beside". TX debugging with the owner is phase 3 (the owner, 14 Dec 2026: "Move phase 5 to phase 3").

## Rules for every step (new or now enforced)
- No new features until phase 1 is done. Every job's tests include each way into the state it changes (keys, knob, app, CAT, memories, scan) and every dependent change (filters, band path, mode filter, TX checks).
- Every radio check compares every value it reads with what it should be (the band path's frequency against the dial, the filter against the mode, the store, the volume) and reports any mismatch, even outside its rows; `diag` flags those mismatches itself.
- Every test build is compared on the radio with the last release before it is called done: the owner looks at the screen at fixed points (below) until the screen can be read back by SWD.
- Work never stops while something needs nothing from the owner. Several agents at once (the owner, 14 Dec 2026 22:38 UTC: "do everything you can do by yourself now. Run multiple agents. And when I say I am ready for tests you and I will do them"): a job from a later phase may run beside when it doesn't touch an earlier phase's files; merges still go in phase order. Radio tests wait for the owner's "ready" and are done together.

## Phase 0: where we stand (today, the owner watching the screen)
1. test.10 (the last release) on the radio, then today's build, each at 3.503 MHz LSB, 14.074 MHz USB and 146.520 MHz FM: the owner reports the scope trace, waterfall, S-meter, audio (AF up by the owner), and the keys; SWD reads the band path, filter, mode and S-meter at each.
2. A list of every difference, each with its cause or "not known", in `docs/reports/baseline-14dec.md`.
3. The test radio's settings put back to defaults where my checks left odd values (300 Hz on LSB, VFO B 0.875750 MHz, band memories), recorded.

## Phase 1: fix what broke and every loose end found (no new features)
1. The start-up band path: the filters set for the loaded frequency at boot (14 Dec: last applied for 7.003 MHz while tuned to 3.503; a link jump does set them, tested). Then every way into frequency, band and mode (knob, keys, keypad, band list, memories, scan, VFO A/B, split, RIT/XIT, app, CAT, mode tiles, hop, satellite) checked to carry the band path, the mode's filter and the TX checks, one host test per way.
2. Every difference from phase 0, fixed in order of what a user meets first. Candidates already seen: the blank scope (filters, the scope tables moved to sectors 8-9 on 11 Dec, or the scope code), the voltage shown twice, the dial 12 kHz off the scope's centre (UHSDR's frequency shift).
3. `diag` gains the mismatch checks above; `tools/swd` gains a screen read if the panel can be read back (ST7789 memory read over its bus), else the owner's look stays in each check.
4. The open items: the Mode row not pushed on a MODE key (`mode-row-push`), the 95 to 53 ms redraw (`linked-off-2`), control ending during a link press, keypad entry and RIT/XIT by the link tried on the radio.
5. test.11: the release text redone from the reports, the A/B against test.10 passed, then published on the owner's word.

## Phase 2: finish removing the old UHSDR code (the owner, 9 Dec: "purge or rewrite every piece")
1. The plan's open jobs P-9 to P-14: `menu-mode-out`, `font-names`, `legacy-rows`, `eeprom-type`, `rx-only-out` (on the owner's word), `store-own` (design first).
2. The 14 parts the plan keeps, each rewritten as ours or kept by the owner's decision, one design job (Opus xhigh) first ranking them by the faults they cause: the spectrum FFT and bins (D6), the meter readings (M2), the dial (K2), the band table (B1), TX switching (T1), the DSP core (A1), the decoders (A2), FreeDV (A4), the settings store shell (E1), CAT entry (C1), USB keyboard (K6), the display bus (D3), board and boot (H4), the Si5351 (H5). The frequency shift goes with A1 and D6.
3. The guard list grows with each part, so nothing old comes back unseen.

## Phase 3: TX debugging, with the owner at the radio
1. Before the first key-up: the phase 1 path checks pass for TX (band path and filters for the TX frequency at every key-up), every protection's host tests, the lowest power step.
2. HF on 40 m at the lowest power: USB by CAT and by the mic, CW, FM with a tone, DIGI; the tuner strobe and PTT source bits; the store row 7 (once the store is on the radio, phase 4).
3. The HF power shortfall (our own forward reading of 1.2-1.3 W against the stock's 21 W on the owner's meter; the owner's meter then read 23-25 W at step 25, FM, 40 m, 15 Dec, and our forward reading is about 1 W at that power, `docs/reports/tx-meter.md`, so the gap was most likely the meter, not the output; rows 8-9 of the TX plan settle it): the stock sitting and ours, the owner's meter, the PA study.
4. The tuner's relays and tune, the SWR sweep, the watt limit, the SWR, temperature, supply and timer trips.
5. VHF and UHF: drive values, then TX.
6. On air: FT8 and JS8 sends, A-CALL, APRS beacons, DMR TX, then hopping and encryption (parked until a stable release).

## Phase 4: flash room (beside phases 2 and 3 whenever bank 1 nears its floor; needed before the image grows)
1. The combined store's radio run (branch `store-v3-fix-3`, its review's 7 rows; row 7 with the owner in phase 3), on the owner's OK.
2. Merge, then a test release carrying the store move (R1), on the owner's word.
3. `layout-11` (the image into sectors 10-11, the update tools, the app's rule), its review, and its radio run including a stick install with the owner.
4. The JS8 word list to 20,000 words (grids 97% to 12% "?"), then more if room allows.

## Phase 5: finish what the owner asked (each part that transmits tried on air with the owner as it is built)
1. The app, "world class" and 100% control (R-51 to R-56, A-4 to A-13): navigation, phone layout, receive and TX audio in the app, direct controls for volume, RF gain, squelch, VFO A/B, split, RIT/XIT, tuner, scan; every setting reachable; the front panel from a model table; Hamlib through the app (held by the owner until the radio's functions are back: after phase 1).
2. The radio's apps finished: APRS (messages, Mic-E, objects, weather, beacons), the PSK31, APRS and NAVTEX decodes that showed nothing, HFSS, A-CALL, GPS, RADIO, MUSIC, KEYS, VSWR, each seen working on the radio.
3. The coverage list's 29 planned and 7 in-progress rows, grouped: digital modes (FST4, JT65/JT9/Q65/MSK144, FT2, PSK63, Olivia and the MFSK family, FreeDV RADE), FreeDATA and file transfer, logging and QSL, spots and clusters, tones and DTMF, rotator and amplifier, keyboards and paddles, TCI, USB audio, Bluetooth audio and control, Ethernet, remote over the internet, update with rollback, backup, themes and languages, accessibility, the voice recorder and keyer, the compatibility tests with other programs.
4. DMR jobs 3 to 10 (`docs/dmr-design.md`); the module sitting and receive need the owner.
5. The hardware unknowns list (`docs/hardware-unknowns.md`), one job each; the stick update tried on the radio; the TBR-119 and Q900 tables.
6. The owner's open questions in Waiting on me (battery cut-off and colours, the calibration rows, the hardware dump wire), asked once each with a default.

## Each phase ends with
A test build compared with the last release on the radio, the owner's look at the screen, README and the post updated, and a release only on the owner's word.
