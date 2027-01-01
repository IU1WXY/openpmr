/* SPDX-License-Identifier: GPL-3.0-or-later
 * PMR-171 open firmware: the APRS app's lists, receive only. A fixed table of stations heard (call,
 * position, symbol, path, the last comment or status), the oldest replaced when full and each dropped
 * after AA_MAX_AGE_S unheard; a message store (messages to our call and bulletins), the oldest replaced,
 * repeats kept once, an unread count; distance and bearing from our position; the screen's texts.
 * aprsapp.c has no packet code (panelsim builds it); aprsapp_rx.c files a received AX.25 frame.
 * Positions are signed micro-degrees, north and east positive. Portable C11, no allocation.
 * No <stdbool.h> here: UHSDR's glue has its own bool. RAM: AA_STATIONS x 112 B + AA_MSGS x 100 B, about 3.3 KB.
 */
#ifndef AA_APRSAPP_H
#define AA_APRSAPP_H
#include <stddef.h>
#include <stdint.h>

#define AA_STATIONS   20u
#define AA_MSGS       10u
#define AA_CALL       10u     /* "N0CALL-15" and its NUL */
#define AA_COMMENT    44u     /* the comment or status, cut */
#define AA_PATH       40u     /* "WIDE1-1*,WIDE2-1", cut */
#define AA_TEXT       68u     /* a message's text: APRS allows 67 */
#define AA_ID          6u
#define AA_MAX_AGE_S  7200u   /* a station unheard for 2 hours leaves the list */

typedef struct aa_station {
    char call[AA_CALL];
    char comment[AA_COMMENT];
    char path[AA_PATH];
    int32_t lat, lon;          /* micro-degrees, when has_pos */
    uint32_t heard;            /* seconds, the caller's clock */
    char table, code;          /* the symbol */
    uint8_t used, has_pos;
} aa_station_t;

typedef struct aa_msg {
    char from[AA_CALL], to[AA_CALL];
    char text[AA_TEXT];
    char id[AA_ID];            /* empty: none */
    uint32_t heard;
    uint8_t used, unread;
} aa_msg_t;

typedef struct aa_store {
    aa_station_t st[AA_STATIONS];
    aa_msg_t msg[AA_MSGS];
    uint32_t changes;          /* counts every change: the screen redraws when it moves */
    uint32_t frames;           /* frames filed */
} aa_store_t;

void aa_init(aa_store_t *a);
/* a station heard: its row found or made (the oldest replaced when full); pos NULL keeps the last position,
 * comment NULL keeps the last comment; path NULL keeps it too */
aa_station_t *aa_heard(aa_store_t *a, const char *call, const int32_t *lat, const int32_t *lon, char table, char code,
                       const char *comment, const char *path, uint32_t now);
/* a message: kept when it's to mycall (the SSID counts; mycall empty: none) or a bulletin (to "BLN..."); a repeat
 * (the same sender and id, or with no id the same text) only refreshes its time. Returns 1 new, 0 repeat, -1 not ours. */
int  aa_message(aa_store_t *a, const char *from, const char *to, const char *text, const char *id, const char *mycall,
                uint32_t now);
void aa_expire(aa_store_t *a, uint32_t now);           /* stations unheard for AA_MAX_AGE_S dropped */
unsigned aa_stations(const aa_store_t *a, uint8_t *order);   /* newest first: the count, order[] the rows */
unsigned aa_messages(const aa_store_t *a, uint8_t *order);   /* newest first */
unsigned aa_unread(const aa_store_t *a);
void aa_seen(aa_store_t *a);                           /* every message read */
int  aa_bulletin(const char *to);

/* great-circle distance in metres and the bearing in whole degrees (0 north, 90 east) from 1 to 2 */
void aa_dist_brg(int32_t lat1, int32_t lon1, int32_t lat2, int32_t lon2, uint32_t *metres, uint16_t *deg);
const char *aa_compass(uint16_t deg);                  /* "N", "NNE" .. "NNW" */
void aa_dist_text(uint32_t metres, char *out, size_t n);   /* "850 m", "12.3 km", "412 km" */
void aa_age_text(uint32_t secs, char *out, size_t n);      /* "now", "45s", "12m", "1h05" */
void aa_pos_text(int32_t lat, int32_t lon, char *out, size_t n);   /* "44.6488 N 63.5752 W" */
int  aa_grid(int32_t lat, int32_t lon, char *out, size_t n);       /* 6-character Maidenhead: "FN84fp" */
void aa_symbol_text(char table, char code, char *out, size_t n);   /* "car (/>)", or the two characters */

/* the station list's row: the call, the distance and bearing (or "no position"/"no GPS fix"), the age, the comment */
/* fix, in all of these: where we are, by the beacon's own "Position from" (from: 0 GPS only). A grid's middle gives "about"
 * and whole km; NONE: neither a fix nor a grid, the user's to set; ONLY: no fix, and the grid is not to be used */
enum { AA_FIX_NONE = 0, AA_FIX_GPS, AA_FIX_GRID, AA_FIX_ONLY };
int aa_fix_of(int gps, int grid, unsigned from);
typedef struct aa_row { char call[AA_CALL]; char where[24]; char age[8]; char comment[AA_COMMENT]; } aa_row_t;
void aa_station_row(const aa_station_t *s, int fix, int32_t my_lat, int32_t my_lon, uint32_t now, aa_row_t *r);
/* the detail's rows: label and value */
#define AA_DETAIL_ROWS 8u
typedef struct aa_pair { const char *label; char value[AA_COMMENT + 4]; } aa_pair_t;
unsigned aa_detail_rows(const aa_station_t *s, int fix, int32_t my_lat, int32_t my_lon, uint32_t now, aa_pair_t *out);
/* the beacon's line: "Beacon off", "Beacon 10 min, last 3m ago", "Beacon 10 min, none sent yet" */
void aa_beacon_text(unsigned minutes, int sent, uint32_t ago_s, char *out, size_t n);

/* who and where: "N0CALL-9, FN44aa (GPS)" or "(grid)", or what a beacon still needs. call with its SSID ("-9" alone: none
 * set), grid the station's whole one, from "Position from" (0 GPS only). Returns what is missing */
enum { AA_WAIT_NONE = 0, AA_WAIT_STATION, AA_WAIT_FIX, AA_WAIT_FM /* the mode: a beacon goes out in FM alone; the glue's */ };
int aa_who_text(const char *call, int fix, int32_t lat, int32_t lon, const char *grid, unsigned from, char *out, size_t n);
/* the beacon's line while it is on and something is missing: where to set it, ahead of aa_who_text's line. AA_WHO_W and
 * AA_WAIT_W: the characters the page has room for */
#define AA_WHO_W  34u
#define AA_WAIT_W 22u
const char *aa_wait_text(int wait);
/* the frequency a beacon goes out on, for the who line's end: "144.800", "144.8125" */
#define AA_MHZ_W 8u
void aa_mhz_text(uint32_t hz, char *out, size_t n);
/* and the line in place of who, when nobody there gathers APRS: usual[] the region's own 2 m channel, or both regions' while none
 * is set; 0 not known. Returns 0 and writes nothing when hz is one of them, or none is known. AA_WHO_W at most */
int aa_off_text(uint32_t hz, const uint32_t usual[2], char *out, size_t n);

/* what the screen reads (the glue fills it): the store, aged; our position; the beacon; receive on or off */
typedef struct aa_screen {
    aa_store_t *st;
    int32_t lat, lon;          /* micro-degrees, when fix */
    uint32_t now, beacon_ago;  /* seconds */
    uint8_t fix, beacon_min, beacon_sent, rx_on, wait;   /* fix: AA_FIX_; wait: AA_WAIT_ */
    char who[48];              /* aa_who_text */
    uint32_t hz, usual[2];     /* where the beacon goes out, and the region's APRS channel (aa_off_text) */
    const char *beacon_stop;   /* why a trip or a refusal turned the beacon off, or NULL */
} aa_screen_t;
#endif
