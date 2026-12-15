# App sizes: what each part of the firmware takes of the radio's flash and RAM

Merge 28's image (`build/flash/merge28-08566dd3.elf`: each `build/flash/merge*.elf` is a copy of that merge's `build/uhsdr/fw-i40h7-pmr171.elf`, the full image with TX, not the receive-only one), written by `tools/app-sizes.py --markdown --unplaced 12` on 15 Dec 2026 01:27 UTC. Names with no file in the debug info were looked up in the sources of main b651fc23 and the fork 69d256ed (the checkout then), not merge 28's own commits.

- Bank 1 is sectors 1-7 (code; the layout check wants 64 KB of it free), sectors 8-9 hold read-only tables and main-loop code, RAM is every allocated section outside flash (`.data` counts in bank 1 for its image and in RAM). The totals are the layout check's.
- Rows are biggest first by bank 1 plus sectors 8-9. A part is its source folder: `firmware/<app>`, joined with the fork's `pmr171_<app>_glue.c` when the names match (a glue row stands alone otherwise); UHSDR's parts by their `drivers/` folder.
- LTO: a function inlined into another counts in the caller's part. "Name defined in several parts" holds static names that more than one part defines (a row "a or b" when it is 1 KB or more).
- Refresh: `tools/app-sizes.py --markdown --unplaced 12 ELF > table` from the main checkout (it needs `uhsdr/` and `firmware/build/` for the name lookup), and replace the table below. Each merge check prints the top 10 and the change against the newest `build/flash/merge*.elf`. `nm -l` takes about 30 s per ELF.

| Part | Bank 1 | Sectors 8-9 | RAM |
|---|---:|---:|---:|
| UHSDR freedv | 113,916 | 0 | 36 |
| js8 | 17,121 | 94,735 | 1,891 |
| UHSDR ui | 54,244 | 20,114 | 84,585 |
| UHSDR audio | 71,739 | 0 | 37,805 |
| fonts | 1,974 | 53,683 | 2 |
| not attributed: no symbol (padding, fill) | 20,988 | 33,620 | 709 |
| C library (newlib) | 49,961 | 0 | 786 |
| uiapps | 47,161 | 773 | 2,416 |
| oproto | 38,748 | 0 | 5,358 |
| UHSDR basesw | 33,346 | 0 | 5,388 |
| uikeys | 22,388 | 7,735 | 37 |
| cat | 26,771 | 0 | 2,787 |
| fwupdate writer (fwprog blob) | 0 | 22,712 | 0 |
| CMSIS (DSP, core) | 21,986 | 0 | 0 |
| ft8 | 21,892 | 0 | 2,114 |
| settings | 2,082 | 14,940 | 0 |
| ST HAL | 16,654 | 0 | 24 |
| not attributed: symbol with no source | 12,150 | 599 | 126,689 |
| chanui | 12,530 | 187 | 204 |
| pmr171 drivers (fork) | 12,274 | 0 | 3,783 |
| wspr | 11,454 | 0 | 5,961 |
| dec glue | 11,380 | 0 | 5,074 |
| decrx | 11,060 | 0 | 0 |
| mainview | 10,607 | 0 | 312 |
| sat | 10,359 | 0 | 431 |
| tuner | 10,294 | 0 | 837 |
| UHSDR freedv or codec2 (third party) | 10,286 | 0 | 811 |
| uimodes | 8,841 | 992 | 2,781 |
| UHSDR usb | 8,612 | 492 | 5,296 |
| ft8_lib (third party) | 6,724 | 2,227 | 0 |
| UHSDR misc | 7,065 | 0 | 4,263 |
| gps | 6,709 | 0 | 14 |
| scope | 5,476 | 0 | 1,481 |
| packet | 5,458 | 0 | 0 |
| eepromcal | 5,202 | 0 | 2,329 |
| keys | 4,769 | 0 | 221 |
| hop | 4,722 | 0 | 2,158 |
| UHSDR hardware | 4,528 | 0 | 1,340 |
| acall | 4,490 | 0 | 983 |
| aprsapp | 4,130 | 264 | 0 |
| monocypher (third party) | 4,374 | 0 | 4 |
| cwtext | 3,922 | 0 | 460 |
| wefax | 3,680 | 0 | 0 |
| crypt | 3,627 | 0 | 14 |
| btmod | 2,704 | 700 | 0 |
| chanstore | 3,374 | 0 | 0 |
| memmap | 3,122 | 0 | 0 |
| olivia | 3,069 | 0 | 447 |
| libgcc | 3,014 | 0 | 0 |
| txprotect glue | 2,881 | 0 | 128 |
| t9 | 1,773 | 1,073 | 0 |
| compass | 477 | 2,348 | 60 |
| aprs glue | 2,684 | 0 | 3,998 |
| not attributed: name defined in several parts | 2,008 | 480 | 4,145 |
| txcarrier | 2,428 | 0 | 298 |
| rfpath | 2,171 | 0 | 18 |
| txpolicy | 2,074 | 0 | 3 |
| menu glue | 1,972 | 0 | 15 |
| fwupdate glue | 1,968 | 0 | 89 |
| softi2c | 1,892 | 0 | 0 |
| cryptdata | 1,818 | 0 | 0 |
| meters | 1,816 | 0 | 1 |
| dsc | 1,788 | 0 | 0 |
| chansets | 1,316 | 461 | 0 |
| fm glue | 1,767 | 0 | 40 |
| keyscreen | 1,554 | 176 | 0 |
| si5351 | 1,692 | 0 | 0 |
| txswitch | 1,663 | 0 | 2 |
| expander | 1,472 | 0 | 120 |
| chan glue | 1,374 | 0 | 9 |
| sstv | 1,360 | 0 | 0 |
| bt glue | 1,283 | 0 | 160 |
| fmchip | 1,197 | 0 | 0 |
| bk4819 | 1,176 | 0 | 2 |
| keyslot | 1,132 | 0 | 0 |
| fsk | 1,120 | 0 | 0 |
| fmapp | 1,056 | 28 | 0 |
| pll glue | 1,000 | 0 | 137 |
| ST USB library | 974 | 0 | 0 |
| modekey glue | 925 | 0 | 482 |
| cryptlink | 880 | 0 | 256 |
| vox glue | 837 | 0 | 12 |
| rxpanel | 326 | 428 | 0 |
| rsmp | 708 | 0 | 0 |
| channel | 690 | 0 | 142 |
| UHSDR cat | 662 | 0 | 309 |
| pttpin glue | 624 | 0 | 0 |
| nor glue | 564 | 0 | 4,564 |
| musicapp | 476 | 40 | 0 |
| fwwriter | 484 | 0 | 0 |
| opctl | 466 | 0 | 0 |
| arena | 460 | 0 | 0 |
| lights glue | 432 | 0 | 14 |
| txrefuse glue | 396 | 0 | 10 |
| uart glue | 340 | 0 | 4 |
| menuwalk | 328 | 0 | 0 |
| codec | 303 | 0 | 0 |
| rng | 296 | 0 | 0 |
| scan | 268 | 0 | 4 |
| swrsweep | 264 | 0 | 587 |
| spidma | 220 | 0 | 0 |
| fwupdate | 208 | 0 | 0 |
| audiofx | 120 | 0 | 0 |
| usbid | 108 | 0 | 0 |
| spipll | 96 | 0 | 0 |
| navtex | 61 | 0 | 0 |
| norflash | 38 | 0 | 0 |
| opctl or oproto or pttpin glue | 36 | 0 | 5,200 |
| codec2 (third party) | 24 | 0 | 4 |
| pmr171 drivers (fork) or uiapps or uimodes | 20 | 0 | 3,792 |
| ft8 or js8 | 8 | 0 | 1,439 |
| js8call (third party) | 3 | 0 | 128 |
| koch glue | 2 | 0 | 414 |
| shared app arena (.fxarena) | 0 | 0 | 262,144 |
| chan glue or pmr171 drivers (fork) | 0 | 0 | 4,028 |
| UHSDR ui or hop | 0 | 0 | 4,016 |
| UHSDR audio or UHSDR usb | 0 | 0 | 3,076 |
| keys or pmr171 drivers (fork) or scope | 0 | 0 | 2,880 |
| bt glue or cat or gps | 0 | 0 | 1,536 |
| dec glue or ft8 | 0 | 0 | 1,354 |
| dec glue or oproto or pttpin glue | 0 | 0 | 1,280 |
| UHSDR audio or UHSDR ui or scope | 0 | 0 | 1,024 |
| kbdrx glue | 0 | 0 | 173 |
| power glue | 0 | 0 | 88 |
| total | 841,536 | 258,807 | 618,016 |
not attributed: 69,845 B of 1,100,343 B of flash (6.3%)
biggest symbols not attributed: R.lto_priv.0 32,788, R 32,780, bp.lto_priv.0 6,668, NR 5,648, st.lto_priv.2 5,136, fc 3,200, h.0 2,244, blk.lto_priv.0 2,244, slots.lto_priv.0 2,176, txt.lto_priv.0 2,084, in.lto_priv.0 1,542, h 1,248
