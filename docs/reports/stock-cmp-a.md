# stock-cmp-a: the stock's transmit code against ours

Brief `stock-cmp`, area A, 29 Dec 2026. Read only: no radio, no key-up, no build, no code changed. The stock is V3.7.2 (the radio's own backup), read routine by routine with `tools/stock-ana.sh`; ours is master `911b0d812`. `ts` = `0x2405d3a0`, `store` = `0x24017014`. The wait at a keyed move (µs read as ms) is `sweep-fix`'s and is taken as known.

## Mistakes, most harmful first
1. **The CW tail is shown in the wrong unit (high).** "TX to RX delay" is shown as 10 ms a step (`firmware/settings/settings.c:311`, factor 10, " ms"; manual 4 "0-500 ms", manual 7 "80 ms to start"). It runs at `value x 50 + 1` ticks (`cw_gen.c:491`), and a tick is 1/1500 s: the keyer's dit is 1800 ticks / WPM in the same timers. So a step is 33 ms, "80 ms" is 0.27 s, and "500 ms" is 1.67 s. The stock's tail is `value x 60 + 1` of the same ticks (`0x08037120`): 40 ms a step, 15 to start (id 89), 0.6 s.
   - User: the radio stays in transmit over three times as long as the setting says.
   - Smallest mend: count 60 a step as the stock does and show 40 ms a step (0 to 2000 ms), in `settings.c`, `web/settings-table.js`, the two manual lines and their tests. The default is the owner's choice: 8 stays near today's (0.32 s), 15 is the stock's. CAT carries the bare number, 0 to 50 (`pmr171_cat_glue.c:921`), so only its meaning changes. How the stock's own menu names the step: not known.
2. **The stock's SWR trip can be much faster than the 1.5 s we took it for (count high, real time not known).** The main loop's gate `0x08059c44` is only closed after the eighth pass of its state counter (`0x24033ffb`, rewound at `0x0805a0c4`), and every pass takes a sample (`0x08059b48` to `0x08046638`). So there are up to 8 samples in a 10 ms tick, not one. 25 results of 6 passes are 150 passes: 0.19 s at the fastest, 1.5 s only if a pass took 10 ms. `protect-trace-3.md` section 1 is wrong there, and our 1250 ms (`txprotect.c`, the PMR-171 row) rests on it.
   - User: just over the threshold ours holds the carrier up to 1.25 s. At SWR 8.5 and up ours trips in 4 results, about 0.2 s.
   - Mend: none before a reading. Time `0x24016f82` (it counts 0 to 25) on a stock key-up over the threshold; then set the time. An outside tuner needs its search time, so shorter is not simply better.
3. **The stock's trim of the transmit I/Q balance is left out (high that it is in the stock; its effect not known).** After each transmit frequency set, `0x080349e0` sets the I and Q gains of the translated path (`ts+0x34`) to 1 + v and 1 - v, v = id 583 x 5 / 2731 (`store+0x2dc`, the CAT 0x64 value, -128 to 128; the default and -128 are no trim). Ours never reads id 583. `cat-cal-fields.md` has its role as not traced: this is it.
   - User: at most a stronger image 24 kHz away, which the 45 MHz filter should cut; not measured. The value in this radio is not known (our saved copy doesn't give that id).
   - Mend: read id 583 with the other transmit calibration and put it in `ts.tx_adj_gain_var` for the translated path. Small. Worth a look by whoever works on stray signals.
4. **Reports and comments that are wrong (high), no harm to users.**
   - `pa-safety.md` and `stock-meter.md` put the switch of the stock's HF watt cut at `ts+0x1af`. It is `store+0x1af`, id 38, on by default: a stock radio on the 20 W range does cut back above 30 W (12 W on band index 10).
   - `pmr171_meters_glue.c:265` says the SWR trim's gate `ts+0x143` isn't traced. It is 1 with a tuner match in, 2 when none was found, 0 with the tuner out (`0x0805cf36`, `0x0805d29c`). Ours already trims only when matched, so the code is right.

## The PTT output on the ACC socket
- **No pin or expander bit of its own was found in the stock.** What moves with transmit in its key-up and unkey: PB1 (HF) or PA9 (V/UHF), expander 6 bits 0-3 with the strobe on expander 5 bit 14, expander 1 bits 8-10 (the sound source), expander 2 bits 3-4 (the V/UHF side), expander 0 bit 3 (speaker amplifier), PB12 and PB9 (the red and green LED), and the DACs. **Ours drives every one of these**, in the same order. No plain text about a PTT output is in the image either, and no setting for one was found.
- So the socket's line is most likely taken in hardware from PB1/PA9 or from the relay code. Bit 0 of that code is 1 in both transmit codes (5, 7) and 0 in both receive codes (6, 4). Then it works in ours already, and manual 11 ("OpenPMR doesn't drive it yet") and `function-record.md` say more than anybody checked. Which line it is: not known. My search covers pins and bits written with fixed numbers; one written through a table could be missed (medium).
- **Order against the RF, in the stock:** relay code, 11 ms, PB1 or PA9, the Si5351 (100 µs), the BK4819's carrier (150 µs), the codec, then the DACs: only then RF. Voice is muted 40 ms more, CW isn't. After PB1 no wait is in ms, so an amplifier relay on PB1 gets a few bus writes of lead (time not measured), and one on the relay code 11 ms more. At unkey the DACs go to 0 first, PB1 or PA9 low after the codec, then the relay code: RF is off before the line drops.
- **Ours is the same, with 150 ms more lead at key-up** (200 ms in FM by the chip) from the wait in the wrong unit. When `key-up-wait` cuts that to µs, an amplifier loses the lead. That job should know it, and an "amplifier delay" setting (0 by default) would belong there.
- One difference: V3.7.2 raises PA9 on the mic's PTT press on any band (`0x0809529c`); V3.7.7 no longer does. Ours follows V3.7.7 on purpose (`txswitch.c`, `hf_vu_pin`).
- **What settles it:** a meter on the ACC socket's PTT pin against ground, in receive and through one short key-up at the lowest power on ours, then on the stock (HF, and V/UHF if wanted). It needs a key-up, so the owner's OK; Aram has the bench for it. Without a key-up: radio off, a continuity check from that pin back to the board.
- **Size of the mend:** the same reading on both: two lines of text (manual 11, the function record). Ours silent where the stock moves: one field in the board's row in `txswitch.c`, a write before PB1 and one after it, as the speaker amplifier has, and a test.

## What to learn from the stock
- It works out the drive again for the dial's band after every SWR result while keyed (`0x08046070`), so a missed change heals itself. Whether ours does: not checked.
- It samples forward and reflected on every pass of the loop, so its meter and trip are as quick as the loop.
- CW starts with no mute at key-up (`0x0804774c`).

## Table
Files: rm = `uhsdr/mchf-eclipse/drivers/ui/radio_management.c`, sw = `firmware/txswitch/txswitch.c`, tc = `firmware/txcarrier/txcarrier.c`, tp = `firmware/txprotect/txprotect.c`, cw = `drivers/audio/cw/cw_gen.c`.

| Item | Ours | Stock | Verdict |
|---|---|---|---|
| Order of the switch, DACs to 0 first | rm:1726 | `0x080473e8` | same |
| Relay code, strobe, 11 ms; held low on HF in CW | sw `txsw_key_path_x` | `0x0805cc00` | same; TUNE too, its flag is set after the key-up (`0x08050d86`) |
| PB1 / PA9 | sw `txsw_key_path_x` | `0x0806d1a0` | same |
| PA9 at the mic press on HF | sw, `hf_vu_pin` 0 | `0x0809529c` | different on purpose (V3.7.7's way) |
| Expander 1 bits 8-10 by source | sw `exp1_src` | `0x0806d524` | same |
| BK4819 transmit-on: registers, values, order | tc `txc_key` | `0x0805f4ec` | same (0x36 written each time, the stock only on a change) |
| Its wait at key-up | `txcarrier.h`, 150 / 200 ms | 150 µs | mistake, known (brief `key-up-wait`) |
| BK4819 receive-on | tc `txc_unkey` | `0x0805f5e8` | same |
| Expander 0 bit 2, 7 bits 15, 11, 12 | tc `txc_key` | `0x0806cd60`, `0x080473ac` | same |
| FM by the chip from | sw `fm_hi_hz`, 30 MHz | 17 MHz (V3.7.7: 28) | different on purpose (#15) |
| Filters: before the carrier, or after it | rm, `bpf_keyup_refused` | `0x080472fe` | different on purpose (bandpath-fix) |
| I/Q trim, id 583 | none | `0x080349e0` | mistake 3 |
| HF drive cap 0.55 | `EEPROMCAL_HFP_CAP` | `0x08045978` | same |
| FM chip power loop: start | `TXC_FMPL_START` 10 | 100, `0x08048558` | different on purpose (txc-fm-digi-2) |
| SWR trip: 25 results; the time | tp, 25 / 1250 ms | `0x080469de` | mistake 2 |
| SWR trip: after it | unkeys | `0x080469ee`: DACs 0 and PB1 low, stays in transmit | different on purpose (tx-protect) |
| SWR threshold to start | 3, never off | 1 = off, id 426 | different on purpose (`txprotect.h:52`) |
| SWR trim only with a match in | `pmr171_meters_glue.c:266` | `0x08046866` | same |
| Heat 70 / 64 °C | tp row; unkeys | `0x080567b8`; a message only | different on purpose (tx-protect), the figures the same |
| Supply 5.50 V, 17.5 and 18.0 V | tp row | `0x08056912`, unit 0.1 mV proven | same |
| HF over-watts | trips at its limit | cuts the drive above 30 W, `0x080483c0` | different on purpose (pa-safety) |
| Keyer element, space and weight | cw:475 | `0x08037360` | same |
| CW tail | cw:491 | `0x08037120` | mistake 1 |
| PTT let go to unkey, 30 ms | rm:2804 | `0x08047920` | same |
| Mute at key-up: voice 40 ms | rm, end of the switch | `0x08047750` | same |
| Mute at key-up in CW | 10 ms (id 297, to 250) | none | not known if the first element is cut: CW key memory not read |
| ACC PTT output | see above | see above | not known |

## Not reached (for a next job)
- Transmit sound: microphone, compressor, ALC, filters, pre-emphasis, sub-tone level, VOX.
- The keyer's state machine (`0x08037260` to `0x08037a7c`); CAT's transmit on and off (`0x08094318`, `0x08094370`); DMR transmit.
- The HF drive table and the DAC values number by number (only the form and the cap were compared); V/UHF's drive; the Si5351's 100 µs in ours; the codec's 10 ms wait (`0x080361c2`); how often the TX timer `0x080578f4` runs.
- The same reading on V3.7.6 and V3.7.7, apart from what older reports give.

## Next
- Start at the keyer's state machine, then CAT's transmit paths, then the sound.


## A2 running record (29 Dec 2026, being worked on)
- Keyer: same machine; one difference: the stock reads the paddles on every pass of the gap (`0x08037794`), ours only at its end (`cw_gen.c`, CW_PAUSE; upstream's own newer way).
- The stock holds the CW tail while typed text is left (`0x080375ca`); ours holds it by `CW_TEXT_HOLD`.
- TX timer: one count a second (gate of 100 ticks at `0x08059d30`), ends at setting + 1 counts, not counted while a menu is open (`ts+0x5d`, `ts+0x146`), HF only at range 0.
- TX sound: ALC, compressor table, pre-emphasis, sub-tone, burst, source gains, mic gain and boost, 10 ms codec wait (HAL delay, ms): same as ours but for our own additions.
- DACs: HF and V/UHF formulas the same (`txswitch.c:335`); V/UHF drive factor: ours is one unit's readings, the stock's is ids 486/487 x `ts+0x5d6` x S/20.
- Next: filter tables, drive again after a reading, VOX, CAT, DMR, V3.7.6/7.
