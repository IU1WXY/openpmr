/* SPDX-License-Identifier: GPL-3.0-or-later
 * stock-chan-gps: which GPS part the radio has, and a cellular module with GNSS asked for its sentences. The real gps.c and
 * the glue's port_start, port_stop, send_text and Pmr171Gps_Tick (pmr171_gps_glue.c), cut out by the Makefile, over made-up
 * parts at the port, a millisecond at a time. */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "gps.h"

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d %s: ", __FILE__, __LINE__, #c); printf(__VA_ARGS__); printf("\n"); } } while (0)

/* the registers and calls the glue uses */
struct uart { uint32_t CR1, CR2, CR3, BRR, ICR; };
static struct uart u2, u4;
static struct { uint32_t D2CCIP2R; } rcc;
#define USART2 (&u2)
#define UART4 (&u4)
#define RCC (&rcc)
#define RCC_D2CCIP2R_USART28SEL_Msk 7u
#define USART_CR3_OVRDIS 0x1000u
#define USART_CR1_UE 1u
#define USART_CR1_RE 4u
#define USART_CR1_TE 8u
#define USART_CR1_RXNEIE 0x20u
#define USART_CR1_TXEIE 0x80u
#define USART_CR1_FIFOEN 0x20000000u
#define GPS_ERR_ICR 15u
#define PCLK1 100000000u
#define GPS_RX_SIZE 512u
#define GPS_TX_SIZE 64u
#define GPS_SLICE 128u
enum { USART2_IRQn, UART4_IRQn };
static uint32_t ms;
static uint32_t HAL_GetTick(void) { return ms; }
static uint32_t HAL_RCC_GetPCLK1Freq(void) { return PCLK1; }
static void HAL_NVIC_DisableIRQ(int n) { (void)n; }
static void HAL_NVIC_EnableIRQ(int n) { (void)n; }
static void HAL_NVIC_SetPriority(int n, int a, int b) { (void)n; (void)a; (void)b; }
#define __HAL_RCC_USART2_CLK_ENABLE() ((void)0)
#define __HAL_RCC_UART4_CLK_ENABLE() ((void)0)
static void pins_init(void) { }
#define __DMB() ((void)0)
static uint32_t __get_PRIMASK(void) { return 0; }
static void __disable_irq(void) { }
static void __set_PRIMASK(uint32_t v) { (void)v; }
static void clock_tick(uint32_t now) { (void)now; }

static uint8_t pmr171_gps_en, pmr171_gps_out;
static volatile uint8_t rx_buf[GPS_RX_SIZE], tx_buf[GPS_TX_SIZE];
static volatile uint32_t rx_head, rx_tail, tx_head, tx_tail;
static struct gps G;
static struct gps_mod mod;
static struct gps_out out_line;
static uint8_t running, line_off, out_ok, have_line, had_fix;
static uint32_t line_ms;
static unsigned out_rmc, out_gga, out_vtg, out_other;
static int Pmr171Cat_GpsLine(const uint8_t *line, uint32_t n)
{
    CHECK(n > 10u && line[n - 1u] == '\n', "a whole sentence");
    if (!memcmp(line + 3, "RMC", 3)) out_rmc++;
    else if (!memcmp(line + 3, "GGA", 3)) out_gga++;
    else if (!memcmp(line + 3, "VTG", 3)) out_vtg++;
    else out_other++;
    return 1;
}
static int Pmr171Expander_GpsLine(int off);
void Pmr171Gps_Tick(void);
#include GPS_FNS

/* ---- the parts ---- */
enum part { NONE, PLAIN, MODULE };
static enum part part;
static uint32_t from_ms;         /* a part says and answers nothing before this */
static uint32_t boot;            /* how long it takes to start, again after each time its line was off */
static uint32_t own_speed;       /* the module's: that of the first bytes it hears once it is up, until its line has been off; 0 none yet */
static bool cut, sending;        /* the enable line at its off level; a transmission, when it can't be written */
static uint32_t cut_ms, cut_least;
static unsigned n_cuts;
static uint32_t dead_from, dead_to;
static bool nofix;
static unsigned n_pcas, n_at, n_cmd, n_bad, n_speeds;
static bool powered;
static uint32_t was_brr;
static char wire[512];           /* what the part is sending, the time each answer starts at */
static uint32_t wire_n, wire_at, wire_done;
static uint32_t speed(void) { return u2.BRR ? (PCLK1 + u2.BRR / 2u) / u2.BRR : 0u; }
static bool at_speed(uint32_t want) { const uint32_t s = speed(); return s > want - want / 50u && s < want + want / 50u; }

static int Pmr171Expander_GpsLine(int off)
{
    if (sending) return 0;
    CHECK(cut != (off != 0), "written twice");
    cut = off != 0;
    if (cut) { n_cuts++; cut_ms = ms; own_speed = 0; powered = false; wire_n = wire_done = 0; }
    else { from_ms = ms + boot; if (ms - cut_ms < cut_least) cut_least = ms - cut_ms; }
    return 1;
}

/* the true time: 12:00:00 at ms 0; a new second's sentences are ready 60 ms into it */
static uint32_t shift;           /* where in a second the run starts */
static uint32_t true_utc(void) { return 43200000u + shift + ms; }
static void say(const char *s) { if (wire_n == 0) { wire_at = ms; wire_done = 0; } wire_n += (uint32_t)snprintf(wire + wire_n, sizeof wire - wire_n, "%s", s); }
static void sentence(const char *kind, const char *before)
{
    char b[110], w[160];
    const uint32_t t = (true_utc() - 60u) / 1000u;
    char hms[12];
    snprintf(hms, sizeof hms, "%02u%02u%02u.000", (unsigned)(t / 3600u % 24u), (unsigned)(t / 60u % 60u), (unsigned)(t % 60u));
    if (!strcmp(kind, "RMC")) snprintf(b, sizeof b, nofix ? "GNRMC,,V,,,,,,,,,,N" : "GNRMC,%s,A,4807.0380,N,01131.0000,E,0.10,31.79,301226,,,A", hms);
    else if (!strcmp(kind, "GGA")) snprintf(b, sizeof b, nofix ? "GNGGA,,,,,,0,,,,,,,," : "GNGGA,%s,4807.0380,N,01131.0000,E,1,08,0.9,50.0,M,-20.0,M,,", hms);
    else snprintf(b, sizeof b, nofix ? "GNVTG,,T,,M,,N,,K,N" : "GNVTG,31.79,T,,M,0.10,N,0.19,K,A");
    snprintf(w, sizeof w, "%s$%s*%02X\r\n", before, b, gps_sum(b, strlen(b)));
    say(w);
}
/* the port's 16-byte buffer: on, and not gone round (OVRDIS: RM0433, USART_CR3 bit 12) */
static bool buffered(void) { return (u2.CR1 & USART_CR1_FIFOEN) && !(u2.CR3 & USART_CR3_OVRDIS); }
static void part_command(const char *c)
{
    static const char *const known[] = { "AT\r\n", "ATI\r\n", "AT+QGNSSC?\r\n", "AT+QGNSSC=1\r\n", "AT+QGNSSRD=\"NMEA/RMC\"\r\n",
                                         "AT+QGNSSRD=\"NMEA/GGA\"\r\n", "AT+QGNSSRD=\"NMEA/VTG\"\r\n" };
    const bool up = !cut && ms >= from_ms && !(ms >= dead_from && ms < dead_to);
    if (part == MODULE && up && !own_speed) own_speed = at_speed(115200) ? 115200u : 9600u;
    if (!strncmp(c, "$PCAS03,", 8)) { n_pcas++; CHECK(at_speed(9600), "PCAS03 at %u", speed()); return; }
    n_cmd++;
    unsigned k = 0;
    while (k < sizeof known / sizeof known[0] && strcmp(c, known[k])) k++;
    CHECK(k < sizeof known / sizeof known[0], "a command that is not the receiver's: %s", c);   /* no SIM, no network, no data */
    CHECK(at_speed(115200) ? buffered() : at_speed(9600), "%s at %u", c, speed());
    if (k == 0) n_at++;
    if (part != MODULE || !up || !at_speed(own_speed)) return;
    say(c);                      /* the module's echo is on */
    if (k == 1) say("\r\nMaker_Ltd\r\nMC00\r\nRevision: MC00XXR01A02\r\n");
    if (k == 2) say(powered ? "\r\n+QGNSSC: 1\r\n" : "\r\n+QGNSSC: 0\r\n");
    if (k == 3) powered = true;
    if (k >= 4) {
        if (!powered) { say("\r\n+CME ERROR: 7103\r\n"); return; }
        sentence(k == 4 ? "RMC" : k == 5 ? "GGA" : "VTG", "\r\n+QGNSSRD: ");
    }
    say("\r\nOK\r\n");
}
static void deliver(void)
{
    /* 0.96 bytes a millisecond at 9600, 11.5 at 115200; an answer starts 15 ms after its command */
    if (!wire_n || ms < wire_at + 15u) return;
    const uint32_t due = (uint32_t)((uint64_t)(ms - wire_at - 15u) * speed() / 10000u);
    /* the audio's interrupts hold this one off for the whole millisecond: the port keeps its buffer's 16 bytes, or without
     * one the last byte, and the others are lost */
    const uint32_t end = due < wire_n ? due : wire_n;
    for (uint32_t kept = 0; wire_done < end; wire_done++) {
        if (buffered() ? kept >= 16u : wire_done + 1u < end) continue;
        const uint32_t h = (rx_head + 1u) % GPS_RX_SIZE;
        CHECK(h != rx_tail, "the ring overran");
        rx_buf[rx_head] = (uint8_t)wire[wire_done];
        rx_head = h;
        kept++;
    }
    if (wire_done == wire_n) wire_n = wire_done = 0;
}
static uint32_t worst;           /* the clock's error, worst seen, once it runs */
static uint32_t n_time, n_none, first_ms;   /* passes with a fix and the time, with a fix and none; the first one with both */
static void run(uint32_t until)
{
    for (; ms < until; ms++) {
        if (part == PLAIN && !cut && ms >= from_ms && true_utc() % 1000u == 60u && at_speed(9600)) { sentence("GGA", ""); sentence("RMC", ""); sentence("VTG", ""); }
        deliver();
        if (ms % 7u == 0u) Pmr171Gps_Tick();   /* the main loop's pass */
        if (u2.BRR != was_brr) { was_brr = u2.BRR; n_speeds++; if (part != PLAIN) wire_n = wire_done = 0; }
        if (u4.CR1 & USART_CR1_TXEIE) {
            char c[GPS_TX_SIZE + 1u] = "";
            uint32_t n = 0;
            while (tx_tail != tx_head) { c[n++] = (char)tx_buf[tx_tail]; tx_tail = (tx_tail + 1u) % GPS_TX_SIZE; }
            u4.CR1 &= ~USART_CR1_TXEIE;
            part_command(c);
        }
        struct gps_fix f;
        gps_now(&G, ms, &f);
        if (f.fix && !(f.flags & GPS_F_TIME)) n_none++;
        if (f.fix && (f.flags & GPS_F_TIME)) {
            if (!n_time++) first_ms = ms;
            const int32_t e = (int32_t)(true_utc() - (f.utc_ms + (ms - G.time_ms)));
            const uint32_t a = (uint32_t)(e < 0 ? -e : e);
            if (a > worst) worst = a;
        }
    }
}
static void start(enum part p, uint32_t from)
{
    memset(&u2, 0, sizeof u2); memset(&u4, 0, sizeof u4); memset(&mod, 0, sizeof mod); memset(&out_line, 0, sizeof out_line);
    gps_init(&G);
    ms = 0; running = line_off = have_line = had_fix = out_ok = 0; line_ms = 0;
    part = p; from_ms = boot = from; own_speed = 0; cut = sending = false; n_cuts = 0; cut_least = 0xFFFFFFFFu; dead_from = dead_to = 0; nofix = powered = false;
    n_pcas = n_at = n_cmd = n_bad = n_speeds = 0; was_brr = 0; wire_n = wire_done = 0;
    out_rmc = out_gga = out_vtg = out_other = 0; worst = n_time = n_none = first_ms = 0;
    pmr171_gps_en = 1; pmr171_gps_out = 1;
}
static bool here(void)
{
    struct gps_fix f;
    gps_now(&G, ms, &f);
    return f.fix == 1 && f.sats == 8 && (f.flags & GPS_F_POS) && f.lat_e7 == 481173000 && f.lon_e7 == 115166667 && (f.flags & GPS_F_DATE)
           && f.day == 30 && f.month == 12 && f.year == 2026;
}

int main(void)
{
    /* the plain part: as before this part was known, whatever the hour: 9600, its one set-up line, nothing else sent */
    start(PLAIN, 300);
    run(4000); CHECK(here(), "a fix from the plain part");
    run(900000);
    CHECK(here() && n_pcas == 1 && n_cmd == 0 && n_speeds == 1 && mod.st == GPS_MOD_PLAIN, "%u set-ups, %u commands, %u speeds", n_pcas, n_cmd, n_speeds);
    CHECK(n_cuts == 0 && mod.heard[0].kinds == 3 && !strcmp(mod.heard[0].kind[0], "GNGGA") && !strcmp(mod.heard[0].kind[1], "GNRMC")
          && !strcmp(mod.heard[0].kind[2], "GNVTG") && !mod.heard[1].bytes, "never cut off; what was heard, by its kinds");
    CHECK(!(u2.CR1 & USART_CR1_FIFOEN) && !G.polled, "the port as it was");
    CHECK(out_rmc >= 898u && out_rmc == out_gga && out_rmc - out_vtg <= 1u, "every sentence to the computer: %u %u %u", out_rmc, out_gga, out_vtg);
    /* silent for a while mid-way, as with its antenna or supply off: still never left */
    from_ms = 1000000u; run(1100000u);
    CHECK(here() && n_cmd == 0 && n_speeds == 1 && n_cuts == 0, "a plain part is never given up");
    /* one that is slow to start is found all the same, and set up */
    for (uint32_t s = 0; s <= 12000u; s += 250u) {
        start(PLAIN, s);
        run(45000); CHECK(here() && n_pcas >= 1 && mod.st == GPS_MOD_PLAIN && !cut && (s > 8000u || n_cuts == 0), "a plain part %u ms slow, cut off %u times", s, n_cuts);
    }

    /* no part: a few tries, then 9600 for good */
    start(NONE, 0);
    run(2400); CHECK(at_speed(9600) && n_cmd == 0 && n_pcas == 0, "it listens first, and sends nothing");
    run(4600); CHECK(n_at == 3 && n_pcas == 0, "then AT, before anything at 9600");
    run(400000);
    CHECK(at_speed(9600) && n_at == 6u * GPS_MOD_TRIES && n_cmd == n_at && n_pcas == GPS_MOD_TRIES && n_speeds == 1u + 2u * GPS_MOD_TRIES, "%u AT, %u speeds", n_at, n_speeds);
    CHECK(n_cuts == GPS_MOD_TRIES - 1u && !cut && cut_least >= GPS_MOD_OFF_MS, "off %u times, %u ms at least", n_cuts, cut_least);
    run(900000); CHECK(n_at == 6u * GPS_MOD_TRIES && n_cuts == GPS_MOD_TRIES - 1u, "no more after that");
    /* a part that comes alive after all that is heard */
    part = PLAIN; from_ms = 900000u; run(905000); CHECK(here(), "it still listens");
    /* a transmission: the line isn't written, and a part that was off for it has its whole time after it */
    start(NONE, 0); run(9500); CHECK(cut && n_cuts == 1u, "off after the first round");
    sending = true; run(200000); CHECK(cut && n_cuts == 1u && n_at == 6u, "nothing is asked of a part that is off: %u", n_at);
    sending = false; part = MODULE; boot = 4000; run(208000); CHECK(here() && own_speed == 115200u, "and then it is found");
    start(NONE, 0); sending = true; run(100000); CHECK(!cut && n_cuts == 0 && n_at >= 18u, "the search goes on without it: %u", n_at);

    /* the module, its receiver off: found, switched on, polled */
    start(MODULE, 0);
    run(6000);
    CHECK(here() && powered && at_speed(115200) && G.polled && n_pcas == 0 && n_cuts == 0, "a fix from the module");
    CHECK(own_speed == 115200u && !strcmp(mod.name, "MC00XXR01A02"), "the first it heard was at 115200; its name %s", mod.name);
    CHECK(!mod.heard[0].bytes && !memcmp(mod.heard[1].raw, "AT....OK", 8), "what was heard");
    out_rmc = out_gga = out_vtg = out_other = 0; worst = 0;
    run(66000);
    CHECK(here() && have_line && ms - line_ms < 400u, "it goes on");
    CHECK(worst <= 400u, "the time is %u ms out at worst", worst);
    CHECK(out_rmc >= 59u && out_rmc <= 61u && out_gga >= 59u && out_gga <= 61u && out_vtg >= 59u && out_vtg <= 61u && !out_other,
          "each sentence once a second to the computer: %u %u %u %u", out_rmc, out_gga, out_vtg, out_other);
    /* it goes quiet and comes back, its receiver off again */
    dead_from = 69000; dead_to = 90000; run(86000);
    { struct gps_fix f; gps_now(&G, ms, &f); CHECK(!f.fix, "no fix while it is away"); }
    powered = false; run(140000);
    CHECK(here() && powered, "found again");
    /* it starts late: found all the same, and at whichever speed the first word it heard had */
    for (uint32_t s = 0; s <= 15000u; s += 250u) {
        start(MODULE, s); run(75000);
        CHECK(here() && at_speed(own_speed), "a module %u ms slow", s);
    }
    /* gps-find: it took 9600 before, from a firmware that spoke first at that speed, and its supply stayed on: found there, its time a little later */
    start(MODULE, 0); own_speed = 9600u; run(9000);
    CHECK(here() && powered && at_speed(9600) && G.polled && n_cuts == 0, "a module at 9600: state %u, fix %u, powered %u, %u baud", mod.st, here(), powered, speed());
    out_rmc = out_gga = out_vtg = out_other = 0; worst = 0; run(69000);
    CHECK(here() && worst <= 700u && out_rmc >= 59u && out_rmc <= 61u && out_gga >= 59u && out_gga <= 61u && out_vtg >= 59u && out_vtg <= 61u && !out_other,
          "at 9600: %u ms out at worst, %u %u %u", worst, out_rmc, out_gga, out_vtg);
    /* no fix and no time: the satellites' line is read all the same */
    start(MODULE, 0); nofix = true; run(20000);
    CHECK(have_line && ms - line_ms < 400u && G.have_gga && ms - G.gga_ms < 2000u && G.f.fix == 0 && !had_fix, "no fix yet");
    nofix = false; run(24000); CHECK(here() && had_fix, "then one");
    /* GPS off and on */
    pmr171_gps_en = 0; run(25000); CHECK(!running && u2.CR1 == 0 && had_fix, "off; a fix was had all the same");
    pmr171_gps_en = 1; run(26000); CHECK(at_speed(9600), "it listens at 9600 first");
    run(35000); CHECK(here(), "and finds the module again");

    /* the first time, the module already on with a fix, at 40 parts of a second: right from the first one given, and given
     * soon; then always there. After a silence, and where answers are lost for a while, the same */
    for (unsigned i = 0; i < 40u; i++) {
        start(MODULE, 0); shift = i * 25u; powered = true;
        run(20000);
        CHECK(n_time && worst <= 400u, "shift %u: %u ms out at worst", shift, worst);
        CHECK(first_ms && first_ms < 6500u, "shift %u: no time until %u ms", shift, first_ms);
        worst = n_none = 0; run(30000);
        CHECK(n_none == 0 && worst <= 400u, "shift %u: %u passes with no time, %u ms", shift, n_none, worst);
        dead_from = 30000u + i * 37u; dead_to = dead_from + 900u;       /* under the 3 s a fix is held */
        run(40000); CHECK(worst <= 400u, "shift %u: %u ms out after a gap", shift, worst);
        dead_from = 40000; dead_to = 48000; run(75000);
        CHECK(here() && worst <= 400u, "shift %u: %u ms out after a silence", shift, worst);
    }
    shift = 0;
    /* the plain part says each second as it begins: its first one counts */
    start(PLAIN, 0); run(3000); CHECK(n_time && worst <= 400u && first_ms < 1500u, "the plain part's first time: %u ms, %u", first_ms, worst);

    printf("gpsmod: %d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
