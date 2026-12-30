/* SPDX-License-Identifier: GPL-3.0-or-later
 * PMR-171: the station's Maidenhead grid (Settings, Modes, Station). Pure; firmware/test/test_station.c.
 * A grid is 4, 6 or 8 characters: a field and a square (1 degree of latitude by 2 of longitude), a subsquare
 * (2.5 by 5 minutes), and a tenth of that each way (0.25 by 0.5 minute). Case does not count when read.
 *
 * The store: ids 525-532 hold the call (12 bytes) and the grid's first 4 characters, as they always did, so an
 * older firmware reads them. Characters 5 to 8 are ids 640 and 641, and 643 a check over all 20 characters: with
 * a check that doesn't match (an older firmware or an older backup changed the call or the square) the last ones
 * are not used, and the grid is the 4 characters again.
 * No <stdbool.h> here: UHSDR has its own bool.
 */
#ifndef PMR171_STATION_H
#define PMR171_STATION_H
#include <stdint.h>
#include <string.h>

#define STN_GRID_MAX   8u
#define STN_TEXT_MAX   20u      /* a call of 11, a space, a grid of 8 */
/* APRS's position ambiguity (1.0.1, chapter 6), the digits left blank. A 6-character square is 2.5 by 5 minutes:
 * 10 minutes is the step nearest it (8 of them by area; a 1-minute step is a 12th of it), and the smallest
 * that holds the whole square, so the frame never claims more than the grid says. An 8-character one: 1 minute, alike. */
#define STN_AMB_6      3u
#define STN_AMB_8      2u

static inline char stn_up(char c) { return c >= 'a' && c <= 'z' ? (char)(c - 'a' + 'A') : c; }

/* 4, 6 or 8: a grid of that many characters. 0: not one */
static inline unsigned stn_grid_len(const char *g)
{
    static const char lo[8] = { 'A', 'A', '0', '0', 'A', 'A', '0', '0' }, hi[8] = { 'R', 'R', '9', '9', 'X', 'X', '9', '9' };
    unsigned n = 0;
    for (; g[n]; n++) {
        if (n >= STN_GRID_MAX || stn_up(g[n]) < lo[n] || stn_up(g[n]) > hi[n]) return 0;
    }
    return n == 4u || n == 6u || n == 8u ? n : 0u;
}

/* as it is written: FN44aa */
static inline void stn_grid_norm(char *g)
{
    for (unsigned i = 0; g[i] && i < STN_GRID_MAX; i++) {
        g[i] = stn_up(g[i]);
        if ((i == 4u || i == 5u) && g[i] >= 'A' && g[i] <= 'Z') g[i] = (char)(g[i] - 'A' + 'a');
    }
}

/* the middle of the square, 1e-7 degrees; the grid's length, or 0 and nothing set */
static inline unsigned stn_grid_mid(const char *g, int32_t *lat_e7, int32_t *lon_e7)
{
    const unsigned n = stn_grid_len(g);
    if (!n) return 0;
    uint32_t v[2];                                  /* longitude in 1/240 degree, latitude in 1/480: half an 8-character square */
    for (unsigned k = 0; k < 2u; k++) {
        v[k] = (uint32_t)(stn_up(g[k]) - 'A') * 4800u + (uint32_t)(g[2u + k] - '0') * 480u;
        if (n >= 6u) v[k] += (uint32_t)(stn_up(g[4u + k]) - 'A') * 20u;
        if (n == 8u) v[k] += (uint32_t)(g[6u + k] - '0') * 2u;
        v[k] += n == 4u ? 240u : n == 6u ? 10u : 1u;
    }
    *lon_e7 = (int32_t)((int64_t)(((uint64_t)v[0] * 10000000u + 120u) / 240u) - 1800000000);
    *lat_e7 = (int32_t)((int64_t)(((uint64_t)v[1] * 10000000u + 240u) / 480u) - 900000000);
    return n;
}

/* what a beacon sends when there is no fix: 0 when the grid has no 6 characters */
static inline unsigned stn_beacon_amb(unsigned len) { return len == 8u ? STN_AMB_8 : len == 6u ? STN_AMB_6 : 0u; }

/* the check of id 643: CRC-16 (0x1021) over the station's 16 bytes and the grid's last 4; never 0, a store with none */
static inline uint16_t stn_check(const uint8_t st[16], const uint8_t ext[4])
{
    uint16_t c = 0xFFFFu;
    for (unsigned i = 0; i < 20u; i++) {
        c = (uint16_t)(c ^ (uint16_t)((i < 16u ? (unsigned)st[i] : (unsigned)ext[i - 16u]) << 8));
        for (unsigned b = 0; b < 8u; b++) c = (uint16_t)(((uint32_t)c << 1) ^ ((c & 0x8000u) ? 0x1021u : 0u));
    }
    return c ? c : 1u;
}
/* Whether a missing fix is waited for, and the grid not used in its place.  A radio that has had one since it was turned on may be on the
 * move: its grid says where it was, home perhaps.  One that hears its GPS part has STN_GPS_FIRST_MS from the start to find the first.
 * running: GPS on in Settings; had: a fix since the start; heard: a sentence in the last seconds */
#define STN_GPS_FIRST_MS 600000u
static inline int stn_gps_waits(int running, int had, int heard, uint32_t up_ms)
{
    return running && (had || (heard && up_ms < STN_GPS_FIRST_MS));
}

#endif
