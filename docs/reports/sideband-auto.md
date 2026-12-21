# sideband-auto: the recommended sideband for each band and mode by default

Branch `sideband-auto` from master 642cfbdf. The owner, 21 Dec 2026: "Set the side band automatically for the default or recommended side band for each band and mode." Code: 9df84075.

## 1. What the firmware did (master 642cfbdf)
- SSB voice: a band with nothing in its band memory starts in `uk_band_mode` (`firmware/uikeys/uikeys.c:347`; rows at 330-340, comment `uikeys.h:121`): LSB below 10 MHz, USB above, USB on 60 m (5.25-5.45 MHz), FM on 2 m and 70 cm, AM on the air band. Used by `pmr171_uikeys_glue.c:202` (comment at `pmr171_uikeys_glue.h:55`). After that, UHSDR's band memory keeps the mode last used on each band.
- UHSDR's LSB/USB auto select (`ui_menu.c:607`, `AUTO_LSB_USB_ON`; default `AUTO_LSB_USB_60M`, `ui_configuration.h:115`): `RadioManagement_SSB_AutoSideBand` and the DIGI enable (`radio_management.c:2166`) set the side by frequency. The PMR-171 glue undoes it for DIGI: the CAT mode set (`pmr171_cat_glue.c:228`) and the channel list (`pmr171_chanui_glue.c:64`) put back the side they found ("sideband-free" rounds 6 and 7).
- Digital modes: RTTY, PSK, plain DIGI and FreeDV keep their side in `ts.digi_lsb`; FT8, FT4, JS8, WSPR, Olivia, NavTex, DSC on HF, Feld Hell, SSTV and WeFax keep it in the demod (`uk_sb_kind`). Each started on USB until the user's first pick (`sb_start`, `pmr171_modekey_glue.c:115`), except SSTV, which started on LSB at the 3845, 3735 and 7171 kHz dials (#72, the owner, 17 Dec 2026) and USB elsewhere.
- Decoder rows (`firmware/uimodes/uimodes.c:425-449`): each digital mode's start dial per band, with a side column (USB everywhere but SSTV on 80 and 40 m, FM for APRS and DSC on VHF).
- The user's pick: `sb_mem`, a byte per mode (RAM), kept over power off in settings 992-994 (`uk_sb_keep`). Any side seen by `Pmr171ModeKey_Now` that differs from SSTV's start side was noted as the pick, so a mode's USB start was noted as a USB "pick" the first time it was looked at. A pick wins on every band.
- CW: no side (round 5). AM, FM, APRS: none.
- The brief gives `pmr171_uikeys_glue.h:55` under `firmware/uikeys/`; it is under `uhsdr/mchf-eclipse/drivers/pmr171/`.

## 2. The recommended side
| Mode | Side | Source |
|---|---|---|
| SSB voice | LSB below 10 MHz, USB from 10 MHz up; USB on 60 m | IARU Region 1 HF band plan (2021/06 PDF, Notes, "Sideband usage": "Below 10 MHz lower sideband (LSB) is recommended, and above 10 MHz use upper sideband (USB). The exception to this is on the 5 MHz band where USB is recommended."); Wikipedia "60-meter band": channelized USB is mandatory in the US |
| SSTV | as SSB voice | The R1 plan puts the image centres (3735, 7165, 14230, 21340, 28680 kHz) in the all-mode voice segments; no source names SSTV's side. Matches #72's LSB dials |
| FT8, FT4, JS8, WSPR, Olivia | USB on every band | WSJT-X 2.7 user guide: "WSJT-X uses upper sideband mode for both transmitting and receiving" (JS8 and Olivia: no source fetched; USB as before, as their dial rows) |
| PSK31 | USB on every band | Wikipedia "PSK31": "operators generally use upper sideband (USB), even on frequencies below 10 MHz" |
| FreeDV | USB on every band | freedv-gui user manual: "FreeDV has standardized on upper sideband for RADE, regardless of the location in the band" |
| RTTY | USB, as before | No source I could fetch names RTTY's side (the fldigi help page refused; ARRL's RTTY page and Wikipedia don't say). Question 1 |
| Plain DIGI, NavTex, DSC on HF, Feld Hell, WeFax | USB | No band plan source; kept as before (receive-only utility modes, and DIGI is the sound card's own mode) |
| CW, AM, FM, APRS | none | |
- Region: the R1 plan is the only band plan fetched. The 10 MHz split and 60 m USB don't depend on the radio's region setting as far as the sources go; Region 2 and 3 plans weren't fetched (not known whether any differs). So the table has no region key.

## 3. What changed (9df84075)
- One table, `uk_sb_rows` in `firmware/uikeys/uikeys.c`: rows of (modes as a bit per `uk_mode`, band lo-hi, side), first match wins. `uk_sb_rec(mode, hz)` gives the table's side (-1 for none); `uk_sb_side(mem, mode, hz)` gives the user's pick where there is one, else the table's.
- `uk_band_mode` takes SSB's side from the table; its three SSB rows went (same results).
- A mode change (`Pmr171ModeKey_Set`): FT8 and the other demod-side modes start on `uk_sb_side` at the start dial; RTTY, PSK, DIGI and FreeDV (`sb_start`, also from `Pmr171ModeKey_DigiStart` on a band change, the A/B swap, CAT and the channel list) the same at the dial. The table's start side is not noted as a pick (#72's `sb_auto`, now for every mode), so it never ends up saved as one.
- A band change (`UiDriver_SelectBandMemory`, new `Pmr171ModeKey_BandDemod`): in a demod-side mode (FT8, SSTV, ...) the new band's side is the mode's (pick, else table), not the SSB side the band memory holds. Before, the band memory's side was used and then noted as the user's pick. Plain SSB still takes the band memory's mode.
- Behaviour that moves: SSTV now starts on LSB anywhere below 10 MHz but 60 m (was USB away from #72's three dials); a band change in FT8 and the like keeps their side; a start side is no longer saved as a pick. Everything else starts where it did, because the table's data rows are USB.

## 4. Tests (on 9df84075, host binaries this change touches)
- test_modekey_glue ok (0 failed), test_modeset_glue ok (0 failed), test_uikeys 11124/0, test_uikeys_rxonly 11124/0.
- New: the table pinned (SSB and SSTV on each side of 10 MHz and the 60 m edges, each data mode on every band, the modes with no side, every mode with a side has a row, `uk_band_mode` agrees); `uk_sb_side` with and without a pick; the start not noted, a later pick kept on another band; `BandDemod` for SSTV, FT8, AM and plain SSB.
- With the two `sb_auto` lines cut from the glue: test_modekey_glue 2 fail, test_modeset_glue 5 fail.
- Four old checks held the old rule (a USB start noted as the user's pick: `sb_mem == 1`): changed to "no pick" (`test_modekey_glue.c:207`, `test_modeset_glue.c:160, 163, 203`). The side they check is unchanged.
- Firmware build: not run. Another job's merge check (`tools/merge-check.sh`) ran from before 14:18 UTC to at least 14:26 UTC, past this job's call budget, so `tools/build-uhsdr.sh firmware-pmr171` on 9df84075 is left to the coordinator: text, data and bss are not known.

## Next
- Build `firmware-pmr171` on 9df84075 (rc, warnings, layout, text/data/bss), then the radio rows above, then the owner's answer to question 1.

## Not done, out of date
- `pmr171_uikeys_glue.h:55`'s comment still says "LSB below 10 MHz, USB above" (60 m left out); the decoder rows' side column duplicates the table for their dials (`d.sb` is now used only for FM and the 3 kHz LSB shift).
- `CLAUDE.md`'s "USB is their default" line (the coordinator's next docs merge, per the brief); `sideband-free.md`'s round 2 "Default" line.
- No radio rows run (no radio in this job). Rows for the coordinator: (1) SSTV from the Modes list on 3.7 MHz starts on LSB, on 14.1 MHz on USB; (2) FT8 on 14.074, band key to 40 m: FT8 on USB; (3) pick LSB in FT8 on 20 m, band to 40 m: LSB, and still after a restart.

## Questions for the owner
1. Should RTTY start on LSB on every band? Recommend no (USB stays) until you name the side you use: no source I could fetch settles it. In this firmware mark is the higher RF tone on either side (sideband-free round 4), so only where the signal sits against the dial changes. With no answer, RTTY stays on USB; a yes is one row in `uk_sb_rows`.
