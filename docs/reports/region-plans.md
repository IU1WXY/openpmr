# region-plans: the region plans brought up to date (25 Dec 2026)

Branch `region-plans`, from `master` 3c8966423. Code: 4ca270ad6 (ham rows, help), 2ccbb9c8c (service rows, channel sets); manual and changelog: 8efb02de9. No radio, no firmware build, no pull request.

After the review of #427: `txp_narrow` refuses AM on 60 m in Regional with US or Canada: 2.8 kHz at most (97.303(h), RBR-4 C21). IARU regions 1 to 3 keep AM: the ITU table gives no width. The three IARU band plans give 2700 Hz at most from 5354 to 5366 kHz, but Regional holds allocations, not band plans. LSB fits a US or Canadian channel with the dial 3 kHz above its USB carrier, the whole signal inside the row (tested). Region 3's 40 m stays at the ITU's 7200 kHz; Australia (Amateur Stations Class Licence 2023, F2023L01648) and New Zealand (General User Radio Licence for Amateur Radio Operators, Notice 2025) both list 7200 to 7300 kHz too, and have no plan of their own here.

## Ham rows (`firmware/txpolicy/txpolicy_plans.c`)
1. Region 3, 40 m: 7000-7200 kHz. UHSDR's band list for Region 3 (`radio_management.c`) ended at 7300 and now ends at 7200 too, as Region 1's does. So with Region 3 set, 7200-7300 kHz counts as outside the 40 m band in the band list, as it already does in Region 1; the default TX range allows it as before.
2. US and Canada, 60 m: 5351.5-5366.5 kHz whole, in place of the channel 3 row.
3. Their other four channels: 5330.5, 5346.5, 5371.5 and 5403.5 kHz, each to 3.0 kHz above. USB voice fits with the dial on the carrier exactly, to the hertz. The source's channels are 2.8 kHz wide; the rows are 3.0 because the policy's USB width is.
4. Canada, 1.25 m: 219-220 and 222-225 MHz.
5. Comments: what comes from IARU, and what is in named countries only.

Data on the four channels: no. The policy counts data as 3 kHz either side of the dial, 6 kHz in all, and a channel's row is 3.0. It would take a data width by sideband (0 to +3 kHz for upper-side data), so `txp_check` would need the sideband; no width was changed. In 5351.5-5366.5 data fits with the dial from 5354.5 to 5363.5 kHz, FT8's 5357 among them.

## Service rows and channel sets (the coordinator's addition)
1. Canada, 467 MHz: channels 8-14, 467.5625-467.7125. The Canadian channel set no longer loads GMRS 15R-22R.
2. Region 3: UHF CB, 476.425-477.4125 MHz. It has no channel set.
3. US marine from 156.050 MHz. The US channel set no longer loads MARINE 60 (156.025), or it would hold a channel its own row refuses. Region 2 shared the US list and now has its own, unchanged.
4. Channels already on a radio stay as they are: sets load by themselves only at the first start, into free slots, and that load clears nothing (tested for both slots). Only Settings' "Load channel sets", which replaces 801-1000, clears them. A kept GMRS input (Canada) or MARINE 60 (US) is refused by the Regional range.
5. Not changed, to consider: a narrower FM width. The policy has one FM width, 8 kHz either side, so the CB, MURS 1-3 and PMR446 rows run 1.75 to 4 kHz past an edge; trimming the rows would refuse FM on the end channels.

## Other places
Region's help on the radio and in the app: "1 Europe, Africa, Mideast, Russia, Mongolia; 2 Americas, Greenland, Hawaii; 3 Asia, Iran, Pacific". It is the longest of those tried that fits three lines of 308 px; it replaces "Used by the regional TX range and the band list." The manual (chapter 5) has the longer list. Not changed, as they list every region's bands together: `web/spots.js`, the runner's `BAND_WIRE` and `HAM_HZ`, `uikeys`' bands, the dial table. The service changes are not in the changelog or the manual.

## Tests, on 2ccbb9c8c
Pass: test_txpolicy, test_chansets, test_txp_glue, test_settings, test_swrsweep, test_cat, test_hop, test_keyer_glue, test_txprotect; `make check`; `armsyn.sh since=3c8966423`: 4 files, 0 errors; `settings-table.test.js` 4 of 4 (on 8efb02de9's files). Each changed row, the band list, the help and both set changes undone once: every one caught. The filters range is pinned (`t_filters_pinned`): its nine rows, and the same answers with every region. Not run: panelsim (the help is on the Settings screen), the full host suite, a firmware build.

Bytes, from the three objects compiled alone for the Cortex-M7 at -Os: plans +93, settings +49, chansets +16, 158 in all. The image itself was not built.
