# board-photos, part cam: the owner's phone photos (C001-C127)

Brief `docs/briefs/board-photos.md`, 15 Dec 2026. Read: 7 sheets, 32 crops (16 pairs). Crop notes are `WxH+X+Y` on the full photo. Files are `Camera/PXL_<date>_<time>.jpg`, from C001 `PXL_20260224_065959798` to C127 `PXL_20260324_012524648`. Taken 24-25 Feb 2026 and 24 Mar 2026. No serial number or board version for the main board was read, so whether this is the test radio is not known. The MC25 label (C095) shows an IMEI and a serial number, which this report does not copy.

## Groups (sheet order; ranges come from the sheets, not from each photo)
- C001-C004 (`..._065959798` and on): main board top side in the case, overviews.
- C005-C040 (to `PXL_20260224_083542489`): main board top side close-ups: DSP and MCU (C005, C030), LO (C006, C011, C014, C015), TX_BASE (C007, C040-C043), RX (C008, C019, C034-C038), DMR module (C009, C010, C027-C029), TX_FILTER (C012, C013, C017, C018), expanders (C022-C024), coin cell and U23 (C025, C026), WFM and LDO (C032), ADDAC (C039).
- C044-C045: the case's back panel and fan. C046-C052: TX_FILTER, TX_BASE and LDO again. C053-C060: the main board in the case, with hands and a probe.
- C061-C067, C079-C085: the case turned over, the lower side (PA, relay board, speakers). C068-C070: main board out of the case, top side. C071-C078: the bare back sides of two boards; which boards they are was not checked.
- C086-C092: HF output transformer, PA area, the relay/low-pass board's toroids. C093-C100 (to `PXL_20260225_033447753`): a small board by the speakers holding a Quectel module. C101-C115: PA side, the DC input lead and ferrite (C106-C107), low-pass toroids (C112-C115). C116-C121: main board top side in the case.
- C122-C127 (to `PXL_20260324_012524648`): front panel and keypad board.

## Rows: settled, narrowed or contradicted (proposed text, one line each)
- 58 (narrowed). C025 [1100x900+1000+1550]: the 8-pin SOIC near the coin cell reads "BL24C512A / 23819P", a 24C512-family serial EEPROM marking, not a NOR. C025 [2000x1300+400+2600]: U23 is empty: 4 tinned pads a side and a large centre pad, no part. Proposed: "Photos (Feb 2026 set, unit not known): U23 empty, the 8-pin part a BL24C512A EEPROM; no NOR fitted on that unit; U23's link to PG3/PI2 not known."
- 13 (settled: which part). C019 [1000x900+450+1300]: a QFN in RX reads "MSi001"; lines 2-3 partly read: "K9159.1", "1048". Proposed: "the RX section has an MSi001 (owner's photo C019); register map as narrowed".
- 16 (narrowed). C014 [1400x1000+850+1600]: a Beken QFN in LO reads "BK4819" (line 2 partly read: "CS2494X?") by a "26MHZ" silk label. Beside it, an SOIC-14 reads "LCX74" (line 2 "FP19SH" under an "f" logo). C011 [1300x1300+900+1300]: the silk labels "199.8MHZ" (on the trace into the LCX74) and "22MHZ" are printed on the board. My crops of the DMR module (C009, C027, C028) show no BK4819; the module was not searched in full. Proposed: "one BK4819 on the main board (C014); the module's one is not shown in this set; the 199.8 MHz input is on the silk".
- 15 (settled: which part, for this set). C039 [1000x1000+1150+1100]: a QFN in ADDAC, partly read "WM8731?S", with the maker's "W" logo. Proposed: "a WM8731-family codec in ADDAC (owner's photo C039)".
- 10, 28 (consistent). C009 [1100x1100+950+1580]: "SCT3258TD / 20231215 / 23023", all read. C027 [1000x1000+750+2000]: a QFN partly read "AIC? / ?204 / TI 58? / A575 G4". No change to either row's text.
- 39 (consistent). C019 [1100x800+100+2900]: "NCA 9555 X332B7", read in full. Proposed: add "NCA9555, read on photo C019".
- 5 (contradicts the package). C013 [900x900+1000+1100]: the 8-pin switch in TX_FILTER has gull-wing leads (a leaded small-outline package, not a QFN), partly read "LC8? / N27? / 9?3". The count of four was not re-checked. Proposed: "the bank's 8-pin switches are leaded (C013), marking partly read; type not known".
- 49 (narrowed). C018 [800x800+1230+1190]: an SOT-89 by TX_FILTER on the main board, partly read "?H482 / ?UC95", fits the teardown's HMC482ST89 on the main board. C086 [1800x1400+600+1700]: the two HF finals sit under the output transformer with their bodies hidden; the parts nearby are unread. The VHF/UHF section is under a shield (C088). Proposed: add "an H482 SOT-89 on the main board (C018); the finals are hidden in this set".
- 53, 21, 24: not shown. No shunt or sense part was seen at the DC input (C106-C107 show only the lead and ferrite), and no motion-sensor module or LoRa part was seen on any sheet (sheets only, not every photo).
- 36 (consistent). The coin cell is in DSP beside U23 and the BL24C512A (C025, C026).
- HWR "Analog switches by the codec" (narrowed). C015 [1400x1200+300+2100]: TSSOPs read "CBT3251" and, twice, "LW066A" (TI logo). Whether "LW066A" is the SN74LV4066A marking was not checked.
- HWR line 68 (contradicted for this unit): "cellular modem ... not fitted here". C095 [1300x1100+2400+800]: a Quectel module reads "MC25" (line 2 partly read "MC25MB-04-STD"), on a small board with two u.FL leads, by the speakers. Proposed: "a Quectel MC25 is fitted on the Feb 2026 unit (C095); on the test radio, not known".

## New unknowns (proposed rows)
- Keypad board "PMR-171-KEY-V4.?" (C123): a TSSOP partly read "?D5165A" (C124 [1800x1100+3800+2200]), a crystal, and a meander trace shaped like a printed antenna (C125 [3600x3000+3200+3000]). Function not known. Settle: a microscope read of the marking, then the maker's datasheet.
- TX_BASE TSSOP-16 by "LO 49.95M" (C040 [1200x1200+900+1200]): line 1 reads "TLV3253", the others partly ("0R415?.6 / TXD22 / 17A"). Settle: the maker's part list, then trace its pins.
- Quectel MC25 (above): whether the test radio has one, its UART, and how the stock drives it. Settle: open-case photo of the test radio, then trace the stock's Quectel AT path.
- Can't read: the MSOP-10 below the LCX74 (C011 [600x500+1050+2250]) and the MSOP-10 by "WFM" (C032 [1600x1400+900+500], partly "…60?M / …1787", with a crystal partly read "32GUC…").

## Worth it?
Yes. The set names the 8-pin part by U23, shows U23 empty, and names parts for rows 13, 15, 16 and 39. It also turns up an MC25 modem, a keypad-board chip and a TX_BASE chip the docs don't name. Worth keeping: C009, C011, C013-C015, C018, C019, C025, C027, C039, C040, C086, C095, C123-C125.
