# The world's channel lists

<!-- Made by tools/worldchan/gen.py from the lists in tools/worldchan/: never edited by hand. -->

Every known channel plan, ready to tune: 1,693 channels in 77 lists. The plans come from the public pages named at the end; only frequencies, numbers and tones were taken from them.

A list marked "?" has channels not confirmed by a second source (329 channels in all): each rests on one page that isn't a regulator's own. To correct or add a channel, edit `tools/worldchan/channels.tsv`, name its source in `sources.tsv` and run `python3 -I tools/worldchan/gen.py`.

Left out on purpose: the whole airband, broadcast bands, repeaters, and trunked, police and company channels.

## CB radio

| List | What it is | Channels | Sources |
|---|---|---:|---|
| The world 40 | Canada, US, Europe, Australia, New Zealand. AM here; most of Europe uses FM on the same channels | 40 | 1, 2, 3, 4 |
| UK 40 | The UK's own FM channels | 40 | 5, 6 |
| Germany and Czechia 41 to 80 | Forty more below the world 40 | 40 | 6, 7 |
| New Zealand lower 40 | New Zealand's second set, 26 MHz | 40 | 8 |
| Poland and Russia, the "zeros" | The world 40, each 5 kHz lower | 40 | 6, 9 |
| Russia grid B, fives ? | One grid below the world 40 | 40 | 6 |
| Russia grid B, zeros ? | The same, 5 kHz lower | 40 | 6 |
| Russia grid D, zeros ? | The same, 5 kHz lower | 40 | 6 |
| Brazil 41 to 80 | Forty more above the world 40; also Russia's grid D, fives | 40 | 6, 10 |
| Japan 8 | Japan's CB, eight channels | 8 | 6, 11 |
| Italy, nine extra | 26.875 to 26.955 MHz | 9 | 6, 12 |
| South Africa 29 MHz ? | South Africa's own set | 23 | 13 |
| Italy 43 MHz | Italy's 43 MHz set | 24 | 12, 13 |
| Thailand 78 MHz | Eighty FM channels | 80 | 13, 14 |
| Thailand 245 MHz | 160 FM channels; Bangladesh uses the first 80 | 160 | 13, 14 |

## Walkie-talkies

| List | What it is | Channels | Sources |
|---|---|---:|---|
| FRS and GMRS 1 to 22 | Canada and US | 22 | 22, 23, 24 |
| GMRS repeaters | US only | 8 | 23 |
| MURS | US, five channels | 5 | 25 |
| PMR446 | Europe; also Malaysia, India and South Africa | 16 | 13, 21 |
| PMR446 digital | The digital radios' channels | 32 | 13, 21 |
| UHF CB | Australia and New Zealand, 477 MHz | 77 | 4, 8, 15 |
| UHF CB repeaters | Australia and New Zealand | 16 | 4, 8, 15 |
| LPD433 ? | Europe's low-power 433 MHz | 69 | 26 |
| Germany Freenet | 149 MHz | 6 | 13, 27 |
| Sweden 155 MHz | Seven channels | 7 | 13, 28 |
| Sweden 31 MHz | Forty channels | 40 | 13, 28 |
| Sweden 69 MHz, 25 W ? |  | 8 | 28 |
| Sweden 69 MHz, 5 W ? |  | 10 | 28 |
| Sweden and Norway KDR444 | Norway has six of the eight | 8 | 28, 29, 30 |
| Norway hunting ? |  | 6 | 13 |
| Finland RHA68 | 67 to 72 MHz | 26 | 13, 31 |
| Japan, radio to radio | 422 MHz | 20 | 13, 32 |
| Japan, through a repeater | 421 and 440 MHz | 27 | 13, 32 |
| Korea, analogue | Ended in 2023; still in the list | 27 | 33 |
| Korea, digital | The digital radios' channels | 27 | 33 |
| China, Hong Kong and Macau | 409 MHz | 20 | 34, 35 |
| Taiwan FRS ? | 467 MHz | 14 | 13 |
| Philippines | 325 MHz | 40 | 36 |
| India ? | 350 MHz | 13 | 13 |
| South Africa | 464 MHz | 5 | 37 |

## Marine

| List | What it is | Channels | Sources |
|---|---|---:|---|
| Canada, VHF | Canada's ship and shore channels | 67 | 18, 61 |
| United States, VHF | The US Coast Guard's list | 51 | 17, 19 |
| International, VHF | The worldwide plan | 69 | 16 |
| UK marinas, VHF ? | M and M2 | 2 | 19 |
| Australia, 27 MHz | Small boats near shore | 10 | 20 |
| Distress and calling, long range | 2 to 16 MHz voice | 6 | 16 |
| Distress, digital calls | Data only: a tone burst, not voice | 6 | 16 |
| NAVTEX | Weather and warnings as text; listen only | 3 | 16 |
| Safety broadcasts, long range | Text for ships far out; listen only | 8 | 16 |

## Weather and time

| List | What it is | Channels | Sources |
|---|---|---:|---|
| Weather radio WX1 to WX7 | US stations; Canada's Weatheradio closed in March 2026, the Coast Guard still uses some | 7 | 17, 38, 61 |
| Airport weather by voice (VOLMET) ? (51 of them) | Short wave, around the world; listen only | 55 | 42, 43 |
| Time signals: US and China | WWV, WWVH and BPM; listen only | 6 | 39, 40 |
| Time signals: Russia | RWM; listen only | 3 | 39, 41 |
| Time signals: Spain ? | EBC; listen only | 2 | 39 |

## Ham radio

| List | What it is | Channels | Sources |
|---|---|---:|---|
| Calling channels, North America | 6 m to 23 cm | 10 | 52 |
| Calling channels, Europe and Africa | 6 m to 23 cm | 17 | 51 |
| Calling channel, Asia and Pacific | 2 m | 1 | 50 |
| 10 m FM call | 29.600 MHz | 1 | 49, 50 |
| FM satellites and the space station | Listen and talk on different bands | 16 | 57, 58 |
| APRS position reports | One or two channels a region | 10 | 50, 51, 56, 63 |
| FT8 | The dial for each band | 13 | 44 |
| FT4 | The dial for each band | 11 | 44 |
| JS8 | The dial for each band | 11 | 45 |
| WSPR beacons ? (2 of them) | The dial for each band | 18 | 44, 46 |
| PSK31 | The dial for each band | 10 | 47, 62 |
| RTTY, long distance | 80 and 40 m | 2 | 52 |
| SSTV pictures | The centre for each band | 5 | 48, 49 |
| Emergency, Europe and Africa |  | 5 | 48 |
| Emergency, the Americas |  | 8 | 49 |
| Emergency, Asia and Pacific |  | 5 | 50 |
| Low power, Morse | The centre for each band | 9 | 48 |
| Low power, voice | The centre for each band | 7 | 48 |
| World beacons | Shows which bands are open | 5 | 48, 53 |
| 60 m, United States and Canada ? (1 of them) | Five channels; the US has four of them | 5 | 54, 55, 64 |
| 60 m, Ireland ? |  | 6 | 55 |
| 60 m, Bahrain ? |  | 2 | 55 |

## Aviation

| List | What it is | Channels | Sources |
|---|---|---:|---|
| Distress and common channels | 121.5 and 243 MHz, search and rescue, air to air | 8 | 16, 59, 60 |

## Sources

| No. | Page | Read |
|---:|---|---|
| 1 | [47 CFR 95.963, CB channels (FCC)](<https://www.law.cornell.edu/cfr/text/47/95.963>) | 2026-12-25 |
| 2 | [ECC Decision (11)03, CB in CEPT](<https://docdb.cept.org/document/430>) | 2026-12-25 |
| 3 | [RSS-236, General Radio Service (ISED Canada)](<https://ised-isde.canada.ca/site/spectrum-management-telecommunications/en/devices-and-equipment/radio-equipment-standards/radio-standards-specifications-rss/rss-236-general-radio-service-equipment-operating-band-26960-27410-mhz-citizens-band>) | 2026-12-25 |
| 4 | [CB class licence 2025 (ACMA)](<https://www.legislation.gov.au/F2025L01088/asmade/2025-09-15/text/original/pdf>) | 2026-12-25 |
| 5 | [CB radio in the United Kingdom (Wikipedia, citing Ofcom)](<https://en.wikipedia.org/wiki/CB_radio_in_the_United_Kingdom>) | 2026-12-25 |
| 6 | [Citizens band radio (Wikipedia)](<https://en.wikipedia.org/wiki/Citizens_band_radio>) | 2026-12-25 |
| 7 | [CB-Funk (German Wikipedia)](<https://de.wikipedia.org/wiki/CB-Funk>) | 2026-12-25 |
| 8 | [CB radio general licence notice 2011 (RSM New Zealand)](<https://www.rsm.govt.nz/assets/Uploads/pdfs/gazette/43ec454362/radiocommunications-regulations-general-licence-for-cb-radio-notice-2011.pdf>) | 2026-12-25 |
| 9 | [CB radio (Polish Wikipedia, citing the regulator)](<https://pl.wikipedia.org/wiki/CB_radio>) | 2026-12-25 |
| 10 | [Resolucao 444/2006, CB channel table (Anatel; revoked, table repeated by later rules not read)](<https://informacoes.anatel.gov.br/legislacao/resolucoes/21-2006/325-resolucao-444>) | 2026-12-25 |
| 11 | [Citizen radio (Japanese Wikipedia, quoting the MIC ordinance)](<https://ja.wikipedia.org/wiki/%E5%B8%82%E6%B0%91%E3%83%A9%E3%82%B8%E3%82%AA>) | 2026-12-25 |
| 12 | [Banda cittadina (Italian Wikipedia)](<https://it.wikipedia.org/wiki/Banda_cittadina>) | 2026-12-25 |
| 13 | [Personal radio service (Wikipedia)](<https://en.wikipedia.org/wiki/Personal_radio_service>) | 2026-12-25 |
| 14 | [Thailand CB radio system (LoPRA Lab, citing the NBTC band plan)](<https://note.com/lopra_lab/n/n4adfc4c128cd?hl=en>) | 2026-12-25 |
| 15 | [UHF CB (Wikipedia)](<https://en.wikipedia.org/wiki/UHF_CB>) | 2026-12-25 |
| 16 | [ITU Radio Regulations 2024, Volume 2, Appendices 15 and 18](<https://search.itu.int/history/HistoryDigitalCollectionDocLibrary/1.49.48.en.102.pdf>) | 2026-12-25 |
| 17 | [US VHF channel information (USCG Navigation Center)](<https://www.navcen.uscg.gov/us-vhf-channel-information>) | 2026-12-25 |
| 18 | [RBR-2, maritime mobile stations (ISED Canada, 2007 issue)](<https://ised-isde.canada.ca/site/spectrum-management-telecommunications/en/official-publications/information/regulations-reference-rbr/rbr-2-technical-requirements-operation-mobile-stations-maritime-service>) | 2026-12-25 |
| 19 | [Marine VHF radio (Wikipedia)](<https://en.wikipedia.org/wiki/Marine_VHF_radio>) | 2026-12-25 |
| 20 | [Maritime ship station class licence 2025 (ACMA)](<https://www.legislation.gov.au/F2025L01131/asmade/2025-09-22/text/original/pdf>) | 2026-12-25 |
| 21 | [PMR446 (Wikipedia, citing ECC/DEC/(15)05)](<https://en.wikipedia.org/wiki/PMR446>) | 2026-12-25 |
| 22 | [47 CFR 95.563, FRS channels](<https://www.law.cornell.edu/cfr/text/47/95.563>) | 2026-12-25 |
| 23 | [47 CFR 95.1763, GMRS channels](<https://www.law.cornell.edu/cfr/text/47/95.1763>) | 2026-12-25 |
| 24 | [RSS-210 Annex E (ISED Canada)](<https://ised-isde.canada.ca/site/spectrum-management-telecommunications/en/devices-and-equipment/radio-equipment-standards/radio-standards-specifications-rss/rss-210-licence-exempt-radio-apparatus-category-i-equipment>) | 2026-12-25 |
| 25 | [47 CFR 95.2763, MURS channels](<https://www.law.cornell.edu/cfr/text/47/95.2763>) | 2026-12-25 |
| 26 | [LPD433 (Wikipedia)](<https://en.wikipedia.org/wiki/LPD433>) | 2026-12-25 |
| 27 | [Freenet (German Wikipedia, citing the BNetzA order 60/2019)](<https://de.wikipedia.org/wiki/Freenet_(Funkanwendung)>) | 2026-12-25 |
| 28 | [Jaktradio (Swedish Wikipedia, citing the PTS rules)](<https://sv.wikipedia.org/wiki/Jaktradio>) | 2026-12-25 |
| 29 | [KDR 444 (Wikipedia)](<https://en.wikipedia.org/wiki/KDR_444>) | 2026-12-25 |
| 30 | [Fribruksforskriften (Norwegian licence exemption, Lovdata)](<https://lovdata.no/dokument/SF/forskrift/2012-01-19-77>) | 2026-12-25 |
| 31 | [RHA68 (Finnish Wikipedia)](<https://fi.wikipedia.org/wiki/RHA68>) | 2026-12-25 |
| 32 | [Specified low power channel table by maker (Exseli)](<https://www.exseli.com/transceiver/type/specified-low-power/channel-chart/>) | 2026-12-25 |
| 33 | [Annex 2, 400 MHz daily-life radio channels (Korea, law.go.kr)](<https://www.law.go.kr/LSW//flDownload.do?flSeq=129461073>) | 2026-12-25 |
| 34 | [Public Radio Service (Wikipedia)](<https://en.wikipedia.org/wiki/Public_Radio_Service>) | 2026-12-25 |
| 35 | [Indonesia radio services (LoPRA Lab)](<https://note.com/lopra_lab/n/nb20683052323?hl=en>) | 2026-12-25 |
| 36 | [NTC Memorandum Circular 01-01-98 (Philippines)](<https://region7.ntc.gov.ph/wp-content/uploads/2024/01/MC_01-01-98.pdf>) | 2026-12-25 |
| 37 | [Annexure B amendment 2023 (ICASA)](<https://www.icasa.org.za/uploads/files/Notice-to-amend-Annexure-B-of-the-Radio-Frequency-Spectrum.pdf>) | 2026-12-25 |
| 38 | [NOAA Weather Radio (Wikipedia)](<https://en.wikipedia.org/wiki/NOAA_Weather_Radio>) | 2026-12-25 |
| 39 | [Time signal stations (DX Info Centre)](<https://www.dxinfocentre.com/time.htm>) | 2026-12-25 |
| 40 | [Radio station WWV (NIST)](<https://www.nist.gov/pml/time-and-frequency-division/time-distribution/radio-station-wwv>) | 2026-12-25 |
| 41 | [RWM (Wikipedia)](<https://en.wikipedia.org/wiki/RWM>) | 2026-12-25 |
| 42 | [VOLMET stations, 25 Jul 2025 (DX Info Centre)](<https://www.dxinfocentre.com/volmet.htm>) | 2026-12-25 |
| 43 | [VOLMET (Wikipedia)](<https://en.wikipedia.org/wiki/VOLMET>) | 2026-12-25 |
| 44 | [WSJT-X default frequency list (read in a copy of its source code)](<https://sourceforge.net/projects/wsjt/>) | 2026-12-25 |
| 45 | [JS8Call default frequency list (source code)](<https://raw.githubusercontent.com/js8call/js8call/master/FrequencyList.cpp>) | 2026-12-25 |
| 46 | [WSPRnet dial frequencies](<https://www.wsprnet.org/drupal/node/218>) | 2026-12-25 |
| 47 | [Phase shift keying (Signal Identification Wiki)](<https://www.sigidwiki.com/wiki/Phase_Shift_Keying_(PSK)>) | 2026-12-25 |
| 48 | [IARU Region 1 HF band plan](<https://www.iaru-r1.org/wp-content/uploads/2021/06/hf_r1_bandplan.pdf>) | 2026-12-25 |
| 49 | [IARU Region 2 band plan](<https://www.iaru-r2.org/wp-content/uploads/2020/02/IARU-Region-2-Band-plan.pdf>) | 2026-12-25 |
| 50 | [IARU Region 3 band plan](<https://www.iaru-r2.org/wp-content/uploads/2020/02/IARU-Region-3-Band-plan.pdf>) | 2026-12-25 |
| 51 | [IARU Region 1 VHF Managers Handbook 11.01](<https://www.iaru-r1.org/wp-content/uploads/2026/12/IARU-VHF-11.01.pdf>) | 2026-12-25 |
| 52 | [ARRL band plan](<https://www.arrl.org/band-plan>) | 2026-12-25 |
| 53 | [International Beacon Project (Wikipedia)](<https://en.wikipedia.org/wiki/International_Beacon_Project>) | 2026-12-25 |
| 54 | [47 CFR 97.303, 60 m centres](<https://www.law.cornell.edu/cfr/text/47/97.303>) | 2026-12-25 |
| 55 | [60-metre band (Wikipedia, citing the regulators)](<https://en.wikipedia.org/wiki/60-meter_band>) | 2026-12-25 |
| 56 | [Automatic Packet Reporting System (Wikipedia)](<https://en.wikipedia.org/wiki/Automatic_Packet_Reporting_System>) | 2026-12-25 |
| 57 | [FM satellite frequency summary (AMSAT)](<https://www.amsat.org/fm-satellite-frequency-summary/>) | 2026-12-25 |
| 58 | [Contact the ISS (ARISS)](<https://www.ariss.org/contact-the-iss.html>) | 2026-12-25 |
| 59 | [47 CFR 87.187, aeronautical frequencies](<https://www.law.cornell.edu/cfr/text/47/87.187>) | 2026-12-25 |
| 60 | [Aeronautical Information Manual 4-1 (FAA)](<https://www.faa.gov/air_traffic/publications/atpubs/aim_html/chap4_section_1.html>) | 2026-12-25 |
| 61 | [Radio Aids to Marine Navigation 2026 (Canadian Coast Guard)](<https://www.canada.ca/en/canadian-coast-guard/corporate/publications/radio-aids-marine-navigation.html>) | 2026-12-25 |
| 62 | [PSK31 (Wikipedia)](<https://en.wikipedia.org/wiki/PSK31>) | 2026-12-25 |
| 63 | [Automatic Packet Reporting System (Signal Identification Wiki)](<https://www.sigidwiki.com/wiki/Automatic_Packet_Reporting_System_(APRS)>) | 2026-12-25 |
| 64 | [RBR-4, amateur radio service (ISED Canada)](<https://ised-isde.canada.ca/site/spectrum-management-telecommunications/en/licences-and-certificates/regulations-reference-rbr/rbr-4-standards-operation-radio-stations-amateur-radio-service>) | 2026-12-25 |
