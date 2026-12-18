# cat-cal-fields: which field each stock calibration id (CAT 0x55-0x64) holds (static)

Independent static RE of a stock image (UHSDR ForQ900-H7-V6-171, **V3.7.6**), contributed from outside the project. No device run for this report; described in words, no stock listings. Addresses are from that V3.7.6 image (`ts` = `0x2403e784`) and do not map to the SWD backup (V3.7.2). What carries over is the wire behaviour and the field each id names: the opcode-to-id map and the 0x60/0x61 offset match `bw-cat-trace.md` § 4, and id 1 lands on the same `ts+0x16d` / `+0x17f` there, so the settings layout matches. Confidence: static, V3.7.6: read in the code, not checked on a radio, except where id 6 says so.

## The ids

`bw-cat-trace.md` § 4 has ids 2-10 as "per-band or per-mode words (unknown)". The getter (`0x08029604`) and setter (`0x08029804`) switch on the id; read by id:

| Id | Cmd | Field | Setter clamp | Already in our docs as |
|---|---|---|---|---|
| 2 | 0x58 | per-band forward meter trim, store `+0x264` + 2 x band | - | setup-trace rows 499-531 |
| 3 | 0x60 | `+0x5dc` | -1499..1499 | setup-trace id 546; BK4819 frequency calibration (hardware-reference) |
| 4 | 0x59 | per-band reflected coupling byte of the SWR meter | - | the meter's coupling |
| 5 | 0x62 | `ts.dbm_constant` | -100..100 | DBM_CALIBRATE 379 (calib-format) |
| 6 | 0x63 | `ts.voltmeter_calibrate` | 0..200 | VOLTMETER 178 (calib-format) |
| 7 | 0x61 | `ts.freq_cal` | -1499..1499 | FREQ_CAL 75 (calib-format) |
| 9 | 0x57 | store `+0x2b9` + band | - | setup-trace rows 547-562 |
| 8 | 0x55 | store `+0x2a8` or `+0x2ca`, chosen by mode | - | not traced further |
| 10 | 0x64 | variant A (`ts+0x5cf`) above 2: hf-power's table A (store `+0x404`), row = band, column = power step - 1 (store `+0x2e2`); the new cell is sent at once, as the cell value x 0.5 dB, to a serial step attenuator on PF0 data, PF1 clock, PF2 latch (meaning inferred). Variant A 0-2: store `+0x2dc` (s16; its role is not traced) | A above 2: 0..64; else -128..128 | hf-power (table A, role not stated); pin-map PF0-PF2 |

## Why ids 5, 6 and 7 are those fields

- **Id 7.** The setter stores the value, then calls the third entry of the oscillator object (UHSDR's `init`, `isPresent`, `setPPM`) with the value / 10.0: UHSDR's frequency calibration menu, `osc->setPPM(ts.freq_cal / 10.0)`. A setup menu item also steps the same word by one, clamps it to ±1499 and resets it to 0, which are `MIN_FREQ_CAL`, `MAX_FREQ_CAL` and the default.
- **Id 5.** The receive dBm routine takes the word, subtracts 225, and 3 more when the FFT length is 1024: UHSDR's `ts.dbm_constant - 225 - (sd.fft_iq_len == 1024 ? 3 : 0)` in `ui_spectrum.c`.
- **Id 6.** The supply-voltage routine scales the ADC reading by the word + 900, UHSDR's voltmeter formula (`ui_driver.c`). On one unit (the contributor's), a value set with 0x63 changed the voltage shown.

## Wire details the current dispatcher gets wrong

- **0x62 has the offset too.** The shared handler subtracts 100 from d1 before the setter for 0x62, and the getter adds 100 for id 5, so 0x62 reads and writes value + 100, like 0x60 and 0x61. `cat_cal_offset` had 0 for it.
- **A set replies with the byte sent.** After the setter, both handlers put d1 back in the reply, not the stored value. When the setter clamps, the reply still shows what was sent.

## What changes in ours

- `cat_cal_offset`: 0x62 joins 0x60 and 0x61 (100).
- The dispatcher's set reply is the sent byte (`test_cat.c` checks it with a hook that clamps).
- `pmr171_cat_glue.c`: ids 5, 6 and 7 read and set the SET page's System rows (dBm calibration, Voltmeter cal., Freq. calibration) through `Pmr171UiApps_RowGet` / `_RowSet`. Those rows already clamp as the stock (±100, 0-200, ±1499), and Freq. calibration retunes as UHSDR's menu and is refused in TX, a TX row. One wire byte only reaches -100..155 for ids 5 and 7, as on the stock. Saving is unchanged: these fields are saved with UHSDR's other settings, from its own save path only, as id 1 is.
- Ids 2, 3, 4, 8, 9 and 10 stay in the RAM array: their fields are stock-only or not traced, and writing the meter or BK4819 calibration from the link is left for a separate change.
