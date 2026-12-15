# cw-drive: CW 10 W against FM 23-25 W (40 m, step 25)

Read 15 Dec 2026 at base `516ee7dc`, fork `1efd59747`. No code change: the cause is not in the software drive, and changing CW's level blind would be a guess.

- Same at a step in both modes: the factor comes from the step and the TX frequency only (`radio_management.c:518`, `Pmr171EepromCal_HfFactor`); DAC1 from the band's calibration only (`pmr171_txswitch_glue.c:125-128`, `txsw_drive_cal`); the bias writer ignores mode (`uhsdr_board.c:764-776`); below 28 MHz FM and CW get the same BK4819 writes (`txcarrier.c:204-245`, `fm_hi` only from `TXC_FM_HI_HZ` 28 MHz, `txcarrier.h:31`).
- The IQ level: every mode is scaled by `tx_power_factor` (`tx_processor.c:323-324`). FM's DDS output (full scale) gets 0.875 (`:531`, `:1065`); CW keeps 1.0 (`:965`, `:1029`), its DDS at full scale (`cw_gen.c:727`) and the edge table ending at 0.99991 (`cw_gen.c:398`), held through the key-down (key_timer 2). So in software CW is 1/0.875 = 1.14 times FM's amplitude, 1.31 times its power: about 31 W where FM gives 24 W if the chain were linear, FM's 24 W at most if the PA saturates. 10 W is 5 dB under the linear figure; nothing in the drive accounts for it.
- The IQ gain trims: CW uses the trans-off pair, FM trans-on (`tx_processor.c:311-324`, `audio_management.c:227-238`); each is a value -128..127 over 2731 (`audio_driver.h:86`), at most about 0.4 dB. Not the cause.
- What does differ, each not known as a cause: (a) CW is sent at zero IF, the tone at the pitch (default 750 Hz) in the baseband, FM at the translate frequency with the Si5351 offset (`radio_management.c:857-860`, `txcarrier.c:278-281`): the baseband and IF response at each is not measured. (b) The HF strobe (exp 5 bit 14) is held low the whole CW key-up, the stock's own step (`txswitch.c:206-209`, stock 0x0805cc2e); what the strobe drives is not known. (c) CW's sideband is set by `tx_processor.c:901-902` alone, with no `txc_invert_sb` as SSB has (`:1037`): if CW lands on the wrong side, it is both off frequency and down the filter's skirt. Not known whether it does.
- Whether the stock sets CW lower on purpose: not known (stock CW watts never measured, its CW drive not traced). Rows 3-4 settle most of it.
- Tests and checks: none added or run, no build: there is no change to test.

## Radio rows (coordinator and owner; TX needs the owner)
1. CW straight key-down 3 s at 7.030 MHz into the ATU, steps 5, 15, 25: the tuner's watts and `run.py diag`'s last key-up record (step, DAC1, factor) each time. Then FM 3 s at the same steps: DAC1 and factor must match CW's.
2. Each CW key-down at step 25: a receiver (or the spectrum on a second radio) reads where the carrier lands: on 7.030 MHz, or 2 x pitch away (sideband, item c).
3. CW at step 25 with the pitch at 400, 750 and 1500 Hz: if the watts follow the pitch, the baseband or IF response is the cause (item a).
4. TUNE on 40 m (CW mode, same DDS) at step 25: watts against CW's. Then, if the owner agrees, the stock backup: CW and FM at its full power, 3 s each, to see whether the stock has the same gap.
