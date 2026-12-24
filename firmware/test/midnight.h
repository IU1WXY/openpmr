/* SPDX-License-Identifier: GPL-3.0-or-later
 * 00:00 UTC with the RTC as the only clock (pmr171_ft8_glue.c's clock_tick), part of test_send_glue.c: WSPR, FT8, FT4 and
 * JS8 through it. The offset is taken anew every 64 edges of the RTC's second; each night here has that edge 34 s after
 * midnight, inside WSPR's window, an FT8 and an FT4 slot and a send, so a day kept until then shows. Then the same by GPS,
 * whose time of day starts again at midnight itself. */
#include "wspr.h"
#include "pmr171_wspr_glue.h"

#define DAY_MS 86400000u
static uint32_t mid;                                    /* that midnight, by now_ms */
static void night(uint8_t mode)
{
    ts.rtc_present = false;
    pmr171_ft8_mode = 0; pass(50);
    uint32_t back = 64u - (rtc_n + 34u) % 64u;
    if (back < 35u) back += 64u;
    mid = (now_ms / DAY_MS + 1u) * DAY_MS;
    now_ms = mid - back * 1000u;
    ts.rtc_present = true;
    ts.dmod_mode = DEMOD_USB;
    ts.tx_audio_source = TX_AUDIO_DIG;
    air_script = NULL; air_slot = -1;
    Pmr171Ft8_AudioTap(air_x, 0, 12000);
    pmr171_ft8_mode = mode; pass(50);
}

static void night_wspr(void)
{
    static uint8_t sym[WSPR_SYMS];
    CHECK(wspr_encode("K1ABC", "FN42", 30, sym) == WSPR_OK, "WSPR encodes");
    night(7);
    CHECK(Pmr171Wspr_IsOpen(), "WSPR open");
    double ph = 0;
    while (now_ms < mid + 125000u) {
        float b[120];
        for (int i = 0; i < 120; i++) {
            const double t = ((double)now_ms - (double)mid) / 1000.0 + i / 12000.0 - 1.0;
            const int k = t < 0 ? -1 : (int)(t * 12000.0 / 8192.0);
            b[i] = (float)(0.01 * sqrt(-2.0 * log(air_uni())) * cos(6.283185307179586 * air_uni()));
            if (k < 0 || k >= WSPR_SYMS) continue;
            ph += 6.283185307179586 * (1500.0 + (sym[k] - 1.5) * 12000.0 / 8192.0) / 12000.0;
            b[i] += (float)(0.004 * cos(ph));
        }
        Pmr171Ft8_AudioTap(b, 120, 12000);
        pass(10);
    }
    int n;
    uint32_t gen;
    const struct wspr_hit *const h = Pmr171Wspr_Decodes(&n, &gen);
    CHECK(n == 1 && !strcmp(h[0].call, "K1ABC") && fabsf(h[0].dt) < 0.2f, "%s: WSPR's 00:00 slot is read: %d lines", gps_utc ? "GPS" : "RTC", n);
}

static int air_each(int64_t slot, int sends, struct air_sig *s)
{
    static char t[FX_TEXT_LEN];
    (void)sends;
    snprintf(t, sizeof t, "CQ K%dABC FN42", (int)(slot % 10));
    s[0] = (struct air_sig){ t, 1200.0f, 500, 0.02f };
    return 1;
}
static void night_ft8(int ft4)                          /* the two slots before midnight and a minute after it, one station in each */
{
    air_ft4 = ft4;
    night(ft4 ? 2 : 1);
    memset(air_told, 0, sizeof air_told);
    air_script = air_each;
    const int per_day = (int)(DAY_MS / air_per());
    const int64_t m = mid / air_per();
    for (int k = -2; k < 60000 / (int)air_per(); k++) {
        struct air_sig x[1];
        air_until(m + k + 1, 3000);
        (void)air_each(m + k, 0, x);
        CHECK(air_told_of((k + per_day) % per_day, x[0].text) == 1, "%s, %s: slot %d from midnight is told", gps_utc ? "GPS" : "RTC", ft4 ? "FT4" : "FT8", k);
    }
}

#ifndef PMR171_RX_ONLY
static void night_cq(int ft4)                           /* a CQ every other slot, over midnight and the 50 s after it */
{
    air_ft4 = ft4;
    night(ft4 ? 2 : 1);
    air_until(mid / air_per() - 2, 0);
    air_sends = air_gaps = air_lates = 0; air_sent[0] = 0; air_last = -1;
    CHECK(ft8_cq() == 0, "CQ taken");
    air_until(mid / air_per(), 50000);
    CHECK(!strcmp(air_sent, ft4 ? "CCCCC" : "CCC") && !air_gaps && !air_lates && ft8_run() != FXR_IDLE,
          "%s, %s: a CQ goes on over midnight: sent %s, %d gaps, %d late, run %d stop %d", gps_utc ? "GPS" : "RTC", ft4 ? "FT4" : "FT8", air_sent, air_gaps, air_lates, ft8_run(), ft8_stop());
}
static void night_js8(void)                             /* a message whose frames are on both sides of midnight */
{
    night(3);
    n_air = 1; during = NULL; cut_end = 0; stall = 1;
    on_air[0].from = "K1ABC"; on_air[0].text = "Q9ABC TESTING THREE FRAMES OF PLAIN TEXT HERE"; on_air[0].slot = 0; on_air[0].hz = 1500.0f; on_air[0].db = -5.0f;
    while (now_ms < mid - 15100u) pass(10);
    got_msg[0] = 0;
    hear(6);
    CHECK((int)msgs - n_msgs0 == 1 && strstr(got_msg, "TESTING THREE FRAMES OF PLAIN TEXT HERE"), "%s: a JS8 message over midnight: %d, '%s'", gps_utc ? "GPS" : "RTC", (int)msgs - n_msgs0, got_msg);
    n_air = 0;
}
static void night_js8_send(void)                        /* and one of ours */
{
    night(3);
    while (now_ms < mid - 20000u) pass(10);
    CHECK(js8_long() == 0, "JS8 taken");
    const int r0 = requests;
    while (now_ms < mid + 60000u) pass(10);
    CHECK(requests - r0 == 3 && RUN.n == 3 && RUN.run == JS8R_IDLE && RUN.stop == JS8R_S_DONE, "%s: a JS8 send over midnight: %d key-ups of %d, run %d stop %d",
          gps_utc ? "GPS" : "RTC", requests - r0, RUN.n, RUN.run, RUN.stop);
}
#endif

static void test_midnight(void)
{
#ifndef PMR171_RX_ONLY
    int in[2] = { in_ctl[0], in_ctl[1] };
    in_ctl[0] = in_ctl[1] = 1; pmr171_ft8_wd = 10;
    for (int g = 0; g < 2; g++) {
        gps_utc = g;
        night_cq(0);
        night_cq(1);
        night_js8();
        night_js8_send();
    }
    gps_utc = 0;
    in_ctl[0] = in[0]; in_ctl[1] = in[1];
#endif
    for (int g = 0; g < 2; g++) {
        gps_utc = g;
        night_ft8(0);
        night_ft8(1);
        night_wspr();
    }
    gps_utc = 0;
    pmr171_ft8_mode = 0; pass(50);
    ts.rtc_present = false;
}
