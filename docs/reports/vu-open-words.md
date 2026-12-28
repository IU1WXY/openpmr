# vu-open-words: what the texts say once 2 m and 70 cm transmit

28 Dec 2026. The other half of [vu-open.md](vu-open.md): each text that is true today and wrong after a step of `PMR171_VU_OPEN`, with the one to put in its place. Nothing below is in the texts yet, but for the row marked done. The watts are the numbers of today: check them against `vu_bench.h` on the day.

## 1. The build picks these by itself (`firmware/txrefuse/txrefuse.c`)
| Reason | Until | After |
|---|---|---|
| 70 | "TX off: FM only on this band", steps 0 to 2 | step 3: "TX off: this mode not on this band". What is left of it then is another mode just beside the two bands |
| 76 | "TX off: stray signals, 10/6/2 m", step 0 | step 1: "TX off: stray signals, 10 and 6 m" |
| 80, 81 | "TX off: 70 cm needs mic audio", "TX off: 70 cm: narrow FM only": true at steps 0 to 2 | step 3: neither can come up, as nothing on 70 cm is the microphone's alone |
| 57 | "TX off: V/UHF drive not known": also what narrow FM at 430 to 432 MHz says at step 2 | the same: from step 3 only beside the two bands |

`firmware/test/test_txrefuse.c` lines 157 and 168 hold 70's and 76's words as they ship.

## 2. The app (`web/oproto.js`, and `web/test/oproto.test.js` with it)
The app talks to radios of any version, so its words must fit both.

| Line | Now | On the day |
|---|---|---|
| 190, 70 | this band keys in FM only for now | step 1: this mode doesn't key on this band in the radio's version: try FM |
| 194, 76 | ... a row for 10 m and 6 m, 2 m stays off for now | step 1: ... a row for 10 m and 6 m. If you are on 2 m, a newer version of the firmware sends there |
| 180, 57 | VHF/UHF drive values not confirmed yet | step 2: the radio has no measured drive for this frequency. On 70 cm, narrow FM starts at 432 MHz |

## 3. The settings' help
"VHF/UHF: 6 W at most." (Watt protection: `firmware/settings/settings.c:179`, `web/settings-table.js:65`) stays true through all three steps. It changes with the higher limits alone: "2 m: 15 W at most, 70 cm: 8 W."

## 4. The manual
| Place | At step 1 | At step 2 | At step 3 |
|---|---|---|---|
| `05-transmitting.md`, line 5 | The radio transmits on HF, on 2 m in FM, and on 6 m once you allow it. It doesn't transmit on 70 cm yet. | ... on HF, on 2 m and 70 cm in FM, and on 6 m once you allow it. | ... on HF, 2 m and 70 cm, and on 6 m once you allow it. |
| `05-transmitting.md`, the mark under "2 m and 70 cm" | text A | text B | text C |
| `05-transmitting.md`, line 186 (repeaters) | FM on 2 m, and on 10 m and 6 m once you allow it, and not yet on 70 cm | FM on 2 m and 70 cm, and on 10 m and 6 m once you allow it | the same |
| `06-protections.md`, 70, 80 and 81's row | 70 cm doesn't transmit yet, and 2 m transmits in FM only. | On 2 m use FM. On 70 cm use FM from the microphone with the 2.5 kHz deviation (Settings › Transmit). | only "this mode not on this band": Go to 144 to 148 or 430 to 450 MHz, or use FM. |
| `06-protections.md`, 67's row | done, on this branch: it names 30 MHz, 432 MHz and the bands | - | - |
| `06-protections.md`, line 55 (57) | - | add: Narrow FM on 70 cm starts at 432 MHz. | take that out |
| `10-what-it-doesnt-do-yet.md`, the section, its mark and line 35 | 70 cm is receive only, and 2 m sends FM alone. | 2 m and 70 cm send FM alone; on 70 cm from the microphone, from 432 MHz up. | out, with its row |
| `12-specifications.md`, line 13, with its mark | 2 m: FM, about 2 to 3.5 W. 70 cm: receive only for now | 2 m: FM, about 2 to 3.5 W. 70 cm: narrow FM, 3 to 5 W, 432 to 450 MHz | 2 m: 2 to 3.5 W. 70 cm: about 3 to 5 W |

**Text A (step 1).** 2 m transmits in FM, narrow or wide, from the microphone or the computer. The power runs from about 2 W to 3.5 W: the radio needs 2 W to see a bad antenna. If your watt protection is set under 2 W, it says "TX off: watt limit 1W, needs 2W". The first second of a key-up starts low and climbs. The other modes say "FM only on this band". 70 cm is receive only for now.

**Text B (step 2).** Text A without its last sentence, then: 70 cm transmits in FM from the microphone with the 2.5 kHz deviation, from 432 to 450 MHz, at 3 to 5 W. From 430 to 432 MHz it says "V/UHF drive not known", since the least the radio can send there is over its limit. Sound from the computer says "70 cm needs mic audio" and the 5 kHz deviation "70 cm: narrow FM only".

**Text C (step 3).** 2 m (144 to 148 MHz) and 70 cm (430 to 450 MHz) transmit in every mode the radio sends, from the microphone or the computer. The power runs from about 2 W on 2 m and 3 W on 70 cm to 3.5 W, and to 5 W in narrow FM on 70 cm. If the antenna or the supply is short of what a band needs, the key-up ends with "too little power here". Moving the dial from 2 m to 70 cm, or across 432 MHz in FM, ends a key-up. The SWR sweep is for HF and 6 m only.

## 5. The rest
| Place | On the day |
|---|---|
| `docs/known-issues.md`, 10 | step 1: **10. 70 cm doesn't transmit, and 2 m sends FM only.** Receive works on both. Step 2: **10. 2 m and 70 cm send FM only.** On 70 cm from the microphone, with the 2.5 kHz deviation, from 432 MHz up. Step 3: out, unless a row of the bench fails |
| `docs/coverage.md`, repeaters (line 70) | after the second radio's row passes: "keyed on 2 m and 70 cm FM", with the step |
| `README.md`, lines 93, 121, 140 and 203 | VHF and UHF out of each "refused". Lines 129 and 130 tell of older versions and stay |
| `CHANGELOG.md`, step 1 | 2 m transmits in FM, at about 2 to 3.5 W. A key-up ends over your SWR trip or your watt protection, and at 6 W whatever the settings. Tried on (which radios). |
| Step 2 | 70 cm transmits in FM from the microphone with the 2.5 kHz deviation, from 432 to 450 MHz, at 3 to 5 W. From 430 to 432 MHz it stays off: the least the radio can send there is over its limit. |
| Step 3 | CW, SSB, AM and data on 2 m and 70 cm, and FM on 70 cm from the computer, with the 5 kHz deviation and from 430 MHz. |
