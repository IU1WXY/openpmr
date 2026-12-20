# keyer-ui: the KEYER app, a 5 s minimum loop gap, clip room

Branch `keyer-ui`, from `audio-rec` fc2b8172 (#171). Brief: keyer-ui (the owner's answers of 19 and 20 Dec 2026).

## Done
- Gap: `KEYER_LOOP_GAP_MS_MIN` 5000u (`firmware/keyer/keyer.h`). Before the change's test updates, `test_keyer` failed 3 checks (the refusal mid-loop and the TX timer in the gap, both timed on a 2 s or 1 s gap) and `test_keyer_glue` 4 (the loops timed on a 2 s gap); those now use `KEYER_LOOP_GAP_MS_MIN` and wait 3 s more per gap. Commit: see below.
- `firmware/keyerapp/`: the app's logic, portable: keys, `ka_step` (any key stops a send, a loop, a play or a recording; a received clip refused for SEND and LOOP as "Received audio: listen only"; an empty slot refused), the loop's rows (sends 1-99, gap 5-120 s in 5 s steps), the screen's rows and the last stop's reason. Test: `test_keyerapp`.
- The launcher: KEYER (code KYR) as the 15th app, `UA_V_KEYER`, `UA_K_KEYER`, `UA_A_KEYER`; its key bar. `test_uiapps` updated: the name tables, page 2 now holds apps 13-15, and KEYER's keys.
- The keyer glue: each slot's source (`Pmr171Keyer_Src`); `Pmr171Keyer_Send` refuses a slot recorded from received audio with `PMR171_KEYER_ELISTEN`, in the glue as well as the app; PLAY to the speaker (`Pmr171Keyer_Play`, `_PlayStop`, `_Playing`, `_SpkAudio`, a second keyer over the same clips whose key-up never keys, ended by TX, a send or a recording); `Pmr171Keyer_LoopSet`, `_Ms`, `_Sends`.
- `audio_driver.c`: after the recorder's tap, `Pmr171Keyer_SpkAudio` puts the clip on `a_buffer[1]` and unmutes while PLAY runs.
- `pmr171_uiapps_glue.c`: the KEYER screen (7 rows: slots 1-4 with length and source, LOOP SENDS, LOOP GAP, STATUS or LAST STOP), the refusal and stop texts, a refresh twice a second, and leaving the screen ends a play or a recording.
- Aram's note on `moved()`: in RX the dial may read the TX frequency (split) up to `PMR171_KEYER_SETTLE_MS` (500 ms, my choice, not measured) after TX ends, or while the unkey runs; that no longer ends a loop.

## Test changed on the owner's rule
- `test_keyer_glue.c` "after the stop the clip sends" sent a clip recorded from received audio. The owner's answer (received audio is never sent) makes that a refusal: the check now expects `PMR171_KEYER_ELISTEN` with no key-up, then plays the clip to the speaker, and sends a filled clip instead.

## Defaults I chose
- The gap's step on LEFT/RIGHT: 5 s. The loop settings live in RAM only (no store id), at keyer.h's defaults after a restart.
- KEYER has no use count for the "used first" apps order: ids 819-825 hold 14 counts and 826-873 are taken, so a 15th needs a new store id (a question for the owner). It counts 0.
- Keys: knob or UP/DOWN picks a row, LEFT/RIGHT sets the loop rows, 1 REC, 2 PLAY, 3 SEND, 4 LOOP, the knob press PLAY, MENU held back.

## Not done or not known
- RAM and longer clips (item 1): see RAM below.
- Panelsim scenes: see Next.
- Stereo: PLAY writes `a_buffer[1]` only; whether the speaker path reads `a_buffer[0]` in stereo is not checked.

## Next
- RAM figure from a build, then the clip area; panelsim scenes; firmware builds; the draft pull request.
