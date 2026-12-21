/* SPDX-License-Identifier: GPL-3.0-or-later
 * Host tests for the USB queue (oproto/usbq.c, bye-simple): the first CAT frame after a link
 * session's BYE. The interrupt is Pmr171Cat_UsbReceive's gate around usbq_put, the main loop
 * usbq_pass and usbq_settle, with the real decoder and KISS port; the CAT side records stock
 * A5 frames and FT-817 commands. Built with -DUSBQ_AS_MASTER the decoder never calls usbq_bye,
 * which is master's routing: the checks marked "new" then fail. */
#include <stdio.h>
#include <string.h>
#include "usbq.h"
#include "kissport.h"
#include "kiss.h"
#include "oproto.h"

static int checks, fails;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL: " __VA_ARGS__); printf("\n"); } } while (0)

static struct usbq Q;
static struct kiss_port K;
static struct oproto_dec D;
static bool claimed, pmr_open, hold_on;
static uint32_t rx_ms;
static int byes, hellos, kiss_n, link_bytes;
static uint8_t stock[256], ft[256], ft_ops[64];
static size_t stock_n, ft_n, ft_op_n;

static uint32_t lock(void) { return 0; }
static void unlock(uint32_t pm) { (void)pm; }
static const struct usbq_io IO;
static void got_op(void *c, uint8_t type, uint8_t seq, const uint8_t *p, uint16_t n)
{
    (void)c; (void)seq; (void)p; (void)n;
    if (type == OP_BYE) {
        byes++;
#ifndef USBQ_AS_MASTER
        usbq_bye(&Q, &IO);
#endif
    } else if (type == OP_HELLO) {
        hellos++;
        claimed = true;                     /* rtsrule_hello */
        usbq_hello(&Q, &IO);
    }
}
static void got_kiss(void *c, const uint8_t *f, size_t n) { (void)c; (void)f; (void)n; kiss_n++; }
static bool wants(void *c, const uint8_t *p, size_t n, uint32_t now)
{
    (void)c;
    const bool ours = oproto_dec_busy(&D, now) || (n && p[0] == OPROTO_SYNC0 && (n == 1 || p[1] == OPROTO_SYNC1));
    return !pmr_open && (ours || kiss_port_wants(&K, p, n, now));
}
static void link_b(void *c, uint8_t b, bool gap, uint32_t t)
{
    (void)c;
    link_bytes++;
    if (gap) kiss_port_cut(&K);
    if (kiss_port_take(&K, oproto_dec_busy(&D, t), b, t, got_kiss, NULL) < 0)
        oproto_dec_feed(&D, b, t, got_op, NULL);
}
/* the glue's cat_take: A5 A5 (or a stock frame open) to the stock ring, else the FT-817 driver */
static void cat_take(const uint8_t *p, size_t n)
{
    if (pmr_open || (n >= 2 && p[0] == 0xA5 && p[1] == 0xA5)) {
        memcpy(stock + stock_n, p, n); stock_n += n;
        pmr_open = true;
    } else {
        for (size_t i = 0; i < n; i++) {
            ft[ft_n++] = p[i];
            if (ft_n % 5 == 0) ft_ops[ft_op_n++] = p[i];   /* an FT-817 command's opcode */
        }
    }
}
static size_t ft_room = sizeof ft;          /* the FT-817 buffer's room, as Ft817Cat_Room */
static int cat_losts;
/* the glue's Pmr171Cat_UsbHandOff: the FT-817 buffer takes the whole packet or none of it */
static bool cat(void *c, const uint8_t *p, size_t n)
{
    (void)c;
    if (!pmr_open && !(n >= 2 && p[0] == 0xA5 && p[1] == 0xA5) && ft_n + n > ft_room)
        return false;
    cat_take(p, n);
    return true;
}
static void cat_lost(void *c) { (void)c; cat_losts++; }
static bool hold(void *c) { (void)c; return hold_on; }
static const struct usbq_io IO = { NULL, lock, unlock, wants, link_b, cat, hold, cat_lost };

/* Pmr171Cat_UsbReceive: 1 when the packet was queued */
static int usb(const uint8_t *p, size_t n, uint32_t now)
{
    if ((Q.open || !pmr_open) && usbq_put(&Q, &IO, p, (uint32_t)n, claimed, now)) {
        rx_ms = now;
        return 1;
    }
    cat_take(p, n);
    return 0;
}
static void pass(uint32_t now)
{
    (void)usbq_pass(&Q, &IO, &rx_ms);
    usbq_settle(&Q, &IO, oproto_dec_busy(&D, now) || kiss_port_busy(&K, now));
}
static void fresh(void)
{
    usbq_init(&Q); kiss_port_init(&K); oproto_dec_init(&D);
    claimed = pmr_open = hold_on = false;
    byes = hellos = kiss_n = link_bytes = 0;
    stock_n = ft_n = ft_op_n = 0;
    ft_room = sizeof ft;
    cat_losts = 0;
}

static uint8_t hello[OPROTO_FRAME_MAX], bye[OPROTO_FRAME_MAX], pk[512];
static size_t hn, bn;
static const uint8_t cat_get[] = { 0xA5, 0xA5, 0xA5, 0xA5, 0x03, 0x2E, 0x12, 0x34 };   /* a stock 0x2E read */
static const uint8_t ptt_on[] = { 0, 0, 0, 0, 0x08 }, ptt_off[] = { 0, 0, 0, 0, 0x88 };

/* a session: HELLO through the queue, claimed */
static void session(uint32_t t)
{
    fresh();
    (void)usb(hello, hn, t);
    pass(t);
}

static void scenarios(uint32_t t0, const char *at)
{
    uint32_t t = t0;
    /* 1. BYE then a CAT frame in one packet, before the main loop's pass */
    session(t);
    CHECK(hellos == 1 && claimed, "%s 1: HELLO claims", at);
    memcpy(pk, bye, bn); memcpy(pk + bn, cat_get, sizeof cat_get);
    CHECK(usb(pk, bn + sizeof cat_get, t += 3) == 1, "%s 1: BYE+CAT queued (master's gate)", at);
    pass(t);
    CHECK(byes == 1, "%s 1: the BYE decoded", at);
    CHECK(stock_n == sizeof cat_get && memcmp(stock, cat_get, sizeof cat_get) == 0, "new: %s 1: the CAT frame behind the BYE reaches the CAT (%zu bytes)", at, stock_n);
    pmr_open = false;
    CHECK(usb(cat_get, sizeof cat_get, t += 3) == 0 && stock_n == 2 * sizeof cat_get, "new: %s 1: the next CAT packet routes directly", at);

    /* 2. BYE, then the CAT frame in the next packet, 3 ms later, before the pass */
    session(t += 10);
    CHECK(usb(bye, bn, t += 1) == 1, "%s 2: BYE queued", at);
    CHECK(usb(cat_get, sizeof cat_get, t += 3) == 1, "%s 2: the CAT packet queues behind it", at);
    pass(t);
    CHECK(stock_n == sizeof cat_get && !Q.open, "new: %s 2: the CAT frame acts, the queue closes (%zu)", at, stock_n);

    /* 3. BYE then FT-817 PTT ON then OFF: both, in order; the OFF while ON waits at the cap */
    session(t += 10);
    (void)usb(bye, bn, t += 1);
    (void)usb(ptt_on, 5, t += 2);
    hold_on = true;                         /* the pass's cap: nothing taken yet */
    pass(t);
    CHECK(usb(ptt_off, 5, t += 2) == 1, "%s 3: PTT OFF queues behind the held bytes", at);
    hold_on = false;
    pass(t);
    CHECK(ft_op_n == 2 && ft_ops[0] == 0x08 && ft_ops[1] == 0x88, "new: %s 3: PTT ON then OFF, in order (%zu)", at, ft_op_n);
    CHECK(usb(ptt_on, 5, t += 2) == 0 && usb(ptt_off, 5, t += 2) == 0 && ft_op_n == 4 && ft_ops[3] == 0x88,
          "new: %s 3: then direct, still in order", at);

    /* 4. KISS data holding C3 5A and a whole BYE frame, after a session's BYE: never a BYE, never FT-817 */
    session(t += 10);
    (void)usb(bye, bn, t += 1);
    uint8_t kd[OPROTO_FRAME_MAX + 8];
    memcpy(kd, bye, bn); kd[bn] = 0x08;
    uint8_t kf[KISS_ENC_MAX(sizeof kd)];
    const size_t kn = kiss_encode(0, KISS_DATA, kd, bn + 1, kf, sizeof kf);
    CHECK(kn > 10, "%s 4: KISS frame built", at);
    (void)usb(kf, 2, t += 1);               /* split: C0 00, then the data from C3 5A, then a 5-byte tail */
    (void)usb(kf + 2, kn - 7, t += 1);
    (void)usb(kf + kn - 5, 5, t += 1);
    pass(t);
    CHECK(kiss_n == 1 && byes == 1 && ft_n == 0 && stock_n == 0, "%s 4: KISS frame whole, one BYE, nothing to the CAT (kiss %d byes %d ft %zu)", at, kiss_n, byes, ft_n);
    (void)usb(kf, 2, t += 1);               /* again after the drain, the interrupt routing directly */
    (void)usb(kf + 2, kn - 7, t += 1);
    pass(t);
    (void)usb(kf + kn - 5, 5, t += 1);
    pass(t);
    CHECK(kiss_n == 2 && byes == 1 && ft_n == 0 && stock_n == 0, "%s 4: KISS data with a BYE inside ends nothing (kiss %d byes %d)", at, kiss_n, byes);

    /* 5. a BYE then a HELLO at once: claimed again, the CAT-looking packet behind is the link's (as master) */
    session(t += 10);
    memcpy(pk, bye, bn); memcpy(pk + bn, hello, hn);
    (void)usb(pk, bn + hn, t += 1);
    (void)usb(cat_get, sizeof cat_get, t += 1);
    pass(t);
    CHECK(byes == 1 && hellos == 2 && claimed && stock_n == 0, "%s 5: BYE+HELLO: a new session, the claim holds (stock %zu)", at, stock_n);
    CHECK(usb(cat_get, sizeof cat_get, t += 1) == 1, "%s 5: still claimed", at);

    /* 6. a claimed session with no BYE: every packet the link's, as master */
    session(t += 10);
    CHECK(usb(cat_get, sizeof cat_get, t += 1) == 1, "%s 6: claimed: the CAT packet is ours", at);
    pass(t);
    CHECK(stock_n == 0 && ft_n == 0, "%s 6: and never the CAT's", at);

    /* 7. the runner's case: BYE, the port closed (DTR falls) and opened, a CAT frame 3 ms later */
    session(t += 10);
    (void)usb(bye, bn, t += 1);
    claimed = false;                        /* rtsrule_lines: DTR fell */
    CHECK(usb(cat_get, sizeof cat_get, t += 3) == 1, "%s 7: the CAT packet queues (open)", at);
    pass(t);
    CHECK(stock_n == sizeof cat_get, "new: %s 7: it reaches the CAT (%zu)", at, stock_n);

    /* 8. a session BYE, the drain done, then a new HELLO: claimed again */
    session(t += 10);
    (void)usb(bye, bn, t += 1);
    pass(t);
    CHECK(!Q.open && usb(hello, hn, t += 1) == 1, "%s 8: a HELLO after the drain is ours", at);
    pass(t);
    CHECK(hellos == 2 && usb(cat_get, sizeof cat_get, t += 1) == 1, "%s 8: claimed again", at);
}

/* review-264 R1: each queued packet is judged at its own arrival, not the newest packet's. A KISS
 * frame split across two packets behind a BYE, the main loop stalled 700 ms between its parts. */
static void r1_stall(uint32_t t0, const char *at)
{
    static const uint8_t a[] = { 0xC0, 0x00, 0x01, 0x02 }, b[] = { 0x08, 0x08, 0x08, 0x08, 0x08, 0xC0 };
    uint32_t t = t0;
    session(t);
    (void)usb(bye, bn, t += 1);
    (void)usb(a, sizeof a, t += 1);
    pass(t);
    CHECK(byes == 1 && kiss_n == 0 && ft_n == 0 && Q.open, "%s R1: the BYE decoded, the frame's start to KISS", at);
    (void)usb(b, sizeof b, t += 10);        /* the frame's tail, 10 ms on */
    (void)usb(ptt_off, 5, t += 700);        /* an FT-817 command 700 ms later, before the stalled pass */
    pass(t += 1);
    CHECK(kiss_n == 1, "new: %s R1: the tail judged at its own time, KISS took the frame (%d)", at, kiss_n);
    CHECK(ft_n == 5 && ft_ops[0] == 0x88, "new: %s R1: only the FT-817 command reached the CAT (%zu bytes)", at, ft_n);
}

/* review-264 R3a, R3b: behind a BYE, an FT-817 packet the CAT has no room for is dropped whole
 * and the CAT side told; bytes lost at a full ring behind a CAT packet are told too */
static void r3_cat(uint32_t t0, const char *at)
{
    uint32_t t = t0;
    session(t);
    ft_room = 7;                            /* room for one 5-byte command, not two */
    (void)usb(bye, bn, t += 1);
    (void)usb(ptt_on, 5, t += 1);
    (void)usb(ptt_off, 5, t += 1);
    pass(t);
    CHECK(ft_n == 5 && Q.cat_drops == 1 && cat_losts == 1, "new: %s R3a: no room, the command dropped whole and the CAT side told (%zu, %d)", at, ft_n, cat_losts);
    session(t += 10);
    (void)usb(bye, bn, t += 1);
    (void)usb(ptt_off, 5, t += 1);
    Q.gap[Q.head >> 3] |= (uint8_t)(1u << (Q.head & 7u));   /* the interrupt's mark: bytes lost at a full ring */
    (void)usb(ptt_off, 5, t += 1);
    pass(t);
    CHECK(ft_n == 10 && cat_losts == 1, "new: %s R3b: bytes lost behind a CAT packet, the CAT side told (%zu, %d)", at, ft_n, cat_losts);
}

int main(void)
{
    struct oproto_msg m = { .type = OP_HELLO };
    m.u.hello.major = 1; m.u.hello.max_payload = 256;
    hn = oproto_frame_msg(&m, 1, hello, sizeof hello);
    m = (struct oproto_msg){ .type = OP_BYE };
    bn = oproto_frame_msg(&m, 2, bye, sizeof bye);
    CHECK(hn > 0 && bn > 0, "frames built");
    scenarios(1000u, "t=1000");
    scenarios(0x7FFFFF00u, "t~2^31");       /* a long-running connection: tick values across 2^31 */
    scenarios(0xFFFFFF00u, "t~2^32");       /* and across the wrap */
    r1_stall(1000u, "t=1000");
    r1_stall(0xFFFFFFF0u, "t~2^32");
    r3_cat(1000u, "t=1000");
    /* the ring's indices wrap too: many sessions through one queue, ending at a BYE and a CAT frame */
    fresh();
    uint32_t t = 5000;
    int reached = 0;
    for (int i = 0; i < 400; i++) {         /* 400 x (HELLO + BYE + CAT) bytes: several times round the ring */
        claimed = false;
        stock_n = 0;
        (void)usb(hello, hn, t += 1);
        memcpy(pk, bye, bn); memcpy(pk + bn, cat_get, sizeof cat_get);
        (void)usb(pk, bn + sizeof cat_get, t += 1);
        pass(t);
        reached += stock_n == sizeof cat_get && memcmp(stock, cat_get, sizeof cat_get) == 0;
        pmr_open = false;
    }
    CHECK(Q.overflows == 0 && byes == 400 && hellos == 400 && Q.tail != 0, "ring wrap: 400 sessions (byes %d)", byes);
    CHECK(reached == 400, "new: ring wrap: each CAT frame behind its BYE reached the CAT (%d)", reached);
    printf("usbq: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
