/* SPDX-License-Identifier: GPL-3.0-or-later
 * The channel store behind tools/app-real's pretend radio: the firmware's own channel messages (firmware/memmap), on a
 * list in this program's memory. One order a line on stdin, one answer a line on stdout:
 *   I          CHAN_INFO's payload in hex
 *   G N        CHAN's payload for channel N, as CHAN_READ sends it
 *   S HEX      CHAN_SET with this payload: the CHAN payload as stored, or "E code" */
#include "memmap.h"
#include "chanui.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static chan_record_t rec[CHAN_COUNT];
static uint8_t ext[CHAN_COUNT][CHAN_EXT_SIZE];
static bool has_ext[CHAN_COUNT];
static void ld(uint16_t i, chan_record_t *r) { *r = rec[i]; }
static int st(uint16_t i, const chan_record_t *r) { rec[i] = *r; return 0; }
static uint8_t band(uint32_t hz) { return hz >= 100000000u ? 2 : 1; }
static bool ldx(uint16_t i, uint8_t e[CHAN_EXT_SIZE]) { if (has_ext[i]) memcpy(e, ext[i], CHAN_EXT_SIZE); return has_ext[i]; }
static int stx(uint16_t i, const uint8_t e[CHAN_EXT_SIZE]) { memcpy(ext[i], e, CHAN_EXT_SIZE); has_ext[i] = true; return 0; }
/* watts as the radio keeps them: a byte in whole watts, 1 to 20 (made up here: the radio's own table is finer) */
static uint8_t w_byte(uint16_t dw, uint8_t *lv) { if (dw < 10u || dw > 200u) return 0; *lv = dw < 50u ? 3u : 4u; return (uint8_t)(0x80u | dw / 10u); }
static uint16_t w_dw(uint8_t b) { return (uint16_t)((b & 0x7Fu) * 10u); }

static const struct memmap_chan_limits LIM = { 1, { { 100000u, 470000000u } } };   /* made up for the pretend radio */
static uint8_t buf[OPROTO_PAYLOAD_MAX], pay[OPROTO_PAYLOAD_MAX + 64];

static void say(const struct oproto_msg *m)
{
    const int n = oproto_msg_encode(m, pay, sizeof pay);
    for (int i = 0; i < n; i++) printf("%02x", pay[i]);
    printf("\n");
}

int main(void)
{
    static const struct chan_backend be = { ld, st, band, ldx, stx, NULL };
    static char line[2 * OPROTO_PAYLOAD_MAX + 64];
    chan_init(&be);
    chanui_power_steps(true);
    chanui_watts_set(w_byte, w_dw);
    while (fgets(line, sizeof line, stdin)) {
        struct oproto_msg m, a;
        memset(&m, 0, sizeof m); memset(&a, 0, sizeof a);
        if (line[0] == 'I') {
            a.type = OP_CHAN_INFO;
            memmap_chan_info(&LIM, &a.u.chan_info);
            say(&a);
        } else if (line[0] == 'G') {
            const int e = memmap_chan_get((uint16_t)atoi(line + 2), buf, OPROTO_PAYLOAD_MAX - 2u, &a);
            if (e) printf("E %d\n", e); else say(&a);
        } else if (line[0] == 'S') {
            size_t n = 0;
            for (const char *p = line + 2; p[0] > ' ' && p[1] > ' ' && n < OPROTO_PAYLOAD_MAX; p += 2) {
                const char two[3] = { p[0], p[1], 0 };
                pay[n++] = (uint8_t)strtoul(two, NULL, 16);
            }
            int e = oproto_msg_decode(OP_CHAN_SET, pay, n, &m);
            m.type = OP_CHAN_SET;
            if (!e) e = memmap_chan_set(&m, &LIM, buf, OPROTO_PAYLOAD_MAX - 2u, &a);
            if (e) printf("E %d\n", e); else say(&a);
        }
        fflush(stdout);
    }
    return 0;
}
