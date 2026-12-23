/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Host tests for boot-rescue: the start count's rules (startcount.h), the rescue screen's words
 * (fwrescue.c) against the writer's own glyphs, and the writer opened with no update: it waits, erases
 * nothing until an image passes BEGIN's checks, then writes as any update. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "fwprog.h"
#include "fwrescue.h"
#include "startcount.h"

static int fails, checks;
#define CHECK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); } } while (0)

/* ---- the count ---- */
static uint32_t v;
static int start(int power_on) { int open = 9; v = sc_start(v, power_on, &open); return open; }

static void t_count(void)
{
    v = 0;                                              /* three starts that don't finish, the fourth opens */
    CHECK(start(1) == 0 && v == 1u);
    CHECK(start(0) == 0 && v == 2u);
    CHECK(start(0) == 0 && v == 3u);
    CHECK(start(0) == 1);
    /* out of the writer: one normal start, off and on with the RAM kept or by a reset */
    for (int power_on = 0; power_on < 2; power_on++) {
        v = SC_RETRY;
        CHECK(start(power_on) == 0);
        CHECK(start(0) == 1 && v == SC_RETRY);          /* it crashed too: the writer again */
    }
    v = SC_RETRY; (void)start(1); v = 0;                /* it ran: the count starts over */
    CHECK(start(0) == 0 && v == 1u);
    /* a power cut in the middle of a start is no crash, however often */
    v = 0;
    for (int i = 0; i < 20; i++) CHECK(start(1) == 0 && v == 1u);
    v = 3u; CHECK(start(1) == 0 && v == 1u);
    /* never two openings with no normal start between them */
    v = 0;
    for (int i = 0, last = 0; i < 40; i++) { int o = start(0); CHECK(!(o && last)); last = o; }
}

static void t_unreadable(void)
{
    CHECK(sc_value(SC_MAGIC, 3u, ~3u) == 3u && sc_value(SC_MAGIC, SC_RETRY, ~SC_RETRY) == SC_RETRY);
    CHECK(sc_value(0, 3u, ~3u) == 0 && sc_value(SC_MAGIC, 3u, 3u) == 0 && sc_value(SC_MAGIC, 3u, ~2u) == 0);
    CHECK(sc_value(SC_MAGIC, 5u, ~5u) == 0 && sc_value(SC_MAGIC, 0xFFFFFFFFu, 0u) == 0);
    CHECK(sc_value(0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu) == 0 && sc_value(0, 0, 0) == 0);
    srand(3);
    for (int i = 0; i < 1000000; i++) {
        uint32_t r[3];
        for (int k = 0; k < 3; k++) r[k] = (uint32_t)rand() << 17 ^ (uint32_t)rand();
        if (i & 1) r[0] = SC_MAGIC;
        if (sc_value(r[0], r[1], r[2]) != 0) { CHECK(!"random words read as a count"); break; }
    }
    CHECK(SC_ADDR >= SC_FAULT_ADDR + 16u && SC_ADDR + 12u <= 0x20020000u);
}

/* ---- the words: each fits the row and every character has a glyph ---- */
static void t_rows(void)
{
    static char src[16384];
    FILE *f = fopen(LCD_SRC, "r");
    CHECK(f != NULL);
    if (!f) return;
    src[fread(src, 1, sizeof src - 1, f)] = 0;
    fclose(f);
    char *g = strstr(src, "glyph_chars[] = \"");
    CHECK(g != NULL);
    if (!g) return;
    g += strlen("glyph_chars[] = \"");
    *strchr(g, '"') = 0;
    char all[512] = "", buf[FWR_COLS + 1u];
    for (int pc = 0; pc < 2; pc++)
        for (unsigned r = 0; r < FWR_ROWS; r++) {
            const char *s = fwr_row(r, pc ? 0x0802ABCDu : 0, buf);
            CHECK(strlen(s) > 0 && strlen(s) <= FWR_COLS);
            for (const char *p = s; *p; p++) if (!strchr(g, *p)) { printf("no glyph for '%c'\n", *p); fails++; }
            strcat(all, s); strcat(all, "\n");
        }
    CHECK(strstr(all, "3 STARTS DID NOT FINISH") && strstr(all, "THE APP") && strstr(all, "PMR171 FW UPDATE"));
    CHECK(strstr(all, "NORMAL START") && strstr(all, "HOLD POWER 3 S") && strstr(all, "TX IS OFF\n"));
    CHECK(strstr(all, "TX IS OFF. FAULT 0802ABCD\n") != NULL && SC_LIMIT == 3u);
    CHECK(fwr_row(FWR_ROWS, 0, buf)[0] == 0);
}

static void t_supply(void)
{
    CHECK(fwr_supply_mv(0) == 0 && fwr_supply_mv(4096u) == 0 && fwr_supply_mv(0xFFFFFFFFu) == 0);
    CHECK(fwr_supply_mv(858u) == 10997u && fwr_supply_mv(859u) == 11010u);   /* either side of the 11 V floor */
    CHECK(fwr_supply_mv(4095u) == 52487u);
}

/* ---- the writer with no update handed over ---- */
static uint8_t flash[16 * FW_SECTOR_SIZE], was[16 * FW_SECTOR_SIZE];
static uint32_t now;
static int writes;
static int f_erase(void *c, uint32_t s) { (void)c; writes++; CHECK(s >= 1 && s <= 9); memset(flash + s * FW_SECTOR_SIZE, 0xFF, FW_SECTOR_SIZE); return 0; }
static int f_prog(void *c, uint32_t a, const uint8_t *w) { (void)c; writes++; memcpy(flash + (a - FW_FLASH_BASE), w, FW_WORD); return 0; }
static int f_read(void *c, uint32_t a, uint8_t *d, uint32_t n) { (void)c; memcpy(d, flash + (a - FW_FLASH_BASE), n); return 0; }
static uint32_t f_now(void *c) { (void)c; return now; }
static fwp_t P;
static struct oproto_msg last[256];
static int got[256];
static struct oproto_dec rx;
static void on_reply(void *ctx, uint8_t type, uint8_t seq, const uint8_t *pl, uint16_t len)
{
    (void)ctx; (void)seq;
    CHECK(oproto_msg_decode(type, pl, len, &last[type]) == OPE_OK);
    got[type]++;
}
static void f_send(void *ctx, uint8_t link, const uint8_t *p, size_t n)
{
    (void)ctx; (void)link;
    for (size_t i = 0; i < n; i++) oproto_dec_feed(&rx, p[i], now, on_reply, NULL);
}
static uint8_t frame[OPROTO_FRAME_MAX];
static void tell(const struct oproto_msg *m)
{
    size_t n = oproto_frame_msg(m, 9, frame, sizeof frame);
    CHECK(n > 0);
    fwp_rx(&P, FW_LINK_USB, frame, n, ++now);
    fw_poll(&P.fw);
}

#define IMG 70000u
static uint8_t img[IMG + 32];

static struct oproto_msg begin_msg(uint32_t padded)
{
    struct oproto_msg m;
    fw_sha256_t s;
    memset(&m, 0, sizeof m);
    m.type = OP_UPDATE_BEGIN;
    m.u.upd_begin.size = IMG;
    m.u.upd_begin.model = m.u.upd_begin.variant = FW_NOT_STATED;
    m.u.upd_begin.chunk = 992;
    memcpy(m.u.upd_begin.first, img, 32);
    fw_sha256_init(&s); fw_sha256_update(&s, img, padded); fw_sha256_final(&s, m.u.upd_begin.sha256);
    return m;
}

static void t_writer(void)
{
    fw_ops_t ops = { f_erase, f_prog, f_read, f_now, NULL, NULL, NULL };
    fw_config_t cfg;
    struct oproto_msg m, b;
    const uint32_t padded = (IMG + 31u) & ~31u;
    for (uint32_t i = 0; i < IMG; i++) img[i] = (uint8_t)rand();
    memset(img + IMG, 0xFF, 32);
    memcpy(img, "\x00\x00\x08\x24\x01\x02\x02\x08", 8);              /* SP 0x24080000, reset 0x08020201 */
    for (uint32_t i = 0; i < sizeof flash; i++) flash[i] = (uint8_t)(i * 7u);   /* the image that crashes */
    memcpy(was, flash, sizeof flash);
    oproto_dec_init(&rx);
    fw_config_default(&cfg, 0, 0);
    cfg.floor_mv = 11000;
    fwp_init(&P, &ops, &cfg, 0, f_send, NULL);

    memset(&m, 0, sizeof m); m.type = OP_HELLO; m.u.hello.major = 1; m.u.hello.minor = 5; m.u.hello.max_payload = 1024;
    tell(&m);
    CHECK(got[OP_HELLO_ACK] == 1 && last[OP_HELLO_ACK].u.hello_ack.access == OPA_CONTROL && last[OP_HELLO_ACK].u.hello_ack.caps == OPROTO_CAP_UPDATE);
    CHECK(last[OP_UPDATE_STATE].u.upd_state.state == FW_S_IDLE && fwr_may_switch_off(P.fw.state));
    for (int i = 0; i < 100; i++) { now += 60000u; fw_poll(&P.fw); }                 /* it waits, for hours */
    CHECK(P.fw.state == FW_S_IDLE && !fwp_done(&P));
    b = begin_msg(padded);
    tell(&b);                                                                          /* no supply reading: 0 mV */
    CHECK(last[OP_UPDATE_STATE].u.upd_state.state == FW_S_REFUSED && last[OP_UPDATE_STATE].u.upd_state.reason == FW_R_FLOOR);
    P.battery_mv = 12600;
    m = b; m.u.upd_begin.first[3] = 0x20;                                             /* not an image */
    tell(&m);
    CHECK(last[OP_UPDATE_STATE].u.upd_state.state == FW_S_REFUSED && last[OP_UPDATE_STATE].u.upd_state.reason == FW_R_IMAGE);
    m = b; m.u.upd_begin.first[7] = 0x09; tell(&m);                                /* its reset vector past sector 9 */
    CHECK(last[OP_UPDATE_STATE].u.upd_state.reason == FW_R_IMAGE);
    m = b; m.u.upd_begin.model = 9; tell(&m);
    CHECK(last[OP_UPDATE_STATE].u.upd_state.reason == FW_R_MODEL);
    memset(&m, 0, sizeof m); m.type = OP_UPDATE_CHUNK; m.u.upd_chunk.len = 992; m.u.upd_chunk.data = img;
    m.u.upd_chunk.crc = fw_crc32(0, img, 992); tell(&m);                             /* a chunk with nothing begun */
    memset(&m, 0, sizeof m); m.type = OP_UPDATE_END; tell(&m);
    CHECK(got[OP_ERROR] == 2 && writes == 0 && memcmp(flash, was, sizeof flash) == 0 && P.fw.state == FW_S_IDLE);

    tell(&b);                                                                          /* a valid image */
    CHECK(last[OP_UPDATE_STATE].u.upd_state.state == FW_S_ERASING && !fwr_may_switch_off(P.fw.state));
    for (int i = 0; i < 20; i++) fw_poll(&P.fw);
    CHECK(P.fw.state == FW_S_RECEIVING && !fwr_may_switch_off(P.fw.state));
    for (uint32_t off = 0; off < padded; off += 992u) {
        uint32_t n = padded - off < 992u ? padded - off : 992u;
        memset(&m, 0, sizeof m); m.type = OP_UPDATE_CHUNK; m.u.upd_chunk.offset = off; m.u.upd_chunk.len = (uint16_t)n;
        m.u.upd_chunk.data = img + off; m.u.upd_chunk.crc = fw_crc32(0, img + off, n);
        tell(&m);
        CHECK(last[OP_UPDATE_ACK].u.upd_ack.status == FW_A_OK);
    }
    memset(&m, 0, sizeof m); m.type = OP_UPDATE_END; tell(&m);
    CHECK(fwp_done(&P) && memcmp(flash + FW_SECTOR_SIZE, img, padded) == 0);
    CHECK(memcmp(flash, was, FW_SECTOR_SIZE) == 0 &&                                  /* 0 and 10-15 untouched */
          memcmp(flash + 10 * FW_SECTOR_SIZE, was + 10 * FW_SECTOR_SIZE, 6 * FW_SECTOR_SIZE) == 0);
}

int main(void)
{
    t_count();
    t_unreadable();
    t_rows();
    t_supply();
    t_writer();
    printf("fwrescue: %d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
