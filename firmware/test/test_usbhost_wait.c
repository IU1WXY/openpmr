/* usb-a-wait: nothing plugged into the USB-A port holds the main loop up. The main loop's call (UiDriver_UsbHost, cut out of
 * ui_driver.c by the Makefile) runs over ST's own host core and keyboard class as the radio builds them. Made up here: the
 * clock, the port and the devices. The clock moves between passes; inside one, only a wait moves it, so what a pass takes on
 * it is what the pass waited. Each case runs in a process of its own: a pass that never comes back, or a crash, is that
 * case's result and not the test's end. Compiled over an older host core (USBH_LL_ResetPort waits), it measures that one. */
#include <malloc.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>
#include "usbh_core.h"
#include "usbh_hid.h"
#include "usbh_hid_keybd.h"

static int checks, fails;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; \
    printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

USBH_HandleTypeDef hUsbHostHS;
static struct { bool tx_stop_req; } ts;
static int keyed;
int Pmr171TxRefuse_Keyed(void);
int Pmr171TxSwitch_Keyed(void);
int Pmr171TxRefuse_Keyed(void) { return keyed; }
int Pmr171TxSwitch_Keyed(void) { return 0; }

/* ---- the clock, in microseconds, and the waits */
#define PASS_US 250u                                  /* one main-loop pass without the port's part */
static uint64_t us;
uint32_t HAL_GetTick(void);
uint32_t USBH_LL_GetTick(void);
uint32_t HAL_GetTick(void) { return (uint32_t)(us / 1000u); }
uint32_t USBH_LL_GetTick(void) { return HAL_GetTick(); }
static void port_ms(void);
static void wait_ms(uint32_t n) { for (uint32_t i = 0; i < n; i++) { us += 1000u; port_ms(); } }
void USBH_Delay(uint32_t n) { wait_ms(n); }

/* ---- the devices */
enum { KEYBOARD, STICK, HUB, GAMEPAD, MOUSE, SILENT, BUSY, NO_NAMES, ZERO_LEN, LONG_CFG, BAD_NAME, BIG_REPORT, DEVICES };
static const char *const dev_name[DEVICES] = {
    "a keyboard", "a stick", "a hub", "a game pad", "a mouse", "one that answers nothing", "one that is always busy",
    "one that refuses its name", "one with a part 0 bytes long", "one with 2,000 bytes of description", "one whose name is 0 bytes long",
    "a keyboard with a 60,000-byte report list" };
static int dev = -1;                                  /* in the port, or -1 */
static bool enabled, enable_due, in_reset;
static uint32_t resets, stops, urbs, urbs_keyed;
static uint8_t key_now, key_told;

static struct { uint8_t *buf; uint16_t len; uint8_t dir, type, token; USBH_URBStateTypeDef st, next; uint64_t due; } urb[16];
static uint8_t setup[8];

static uint16_t cfg_of(uint8_t *b)                    /* a configuration: its head, one interface, HID's part, one endpoint */
{
    static const uint8_t kb[34] = { 9, 2, 34, 0, 1, 1, 0, 0xA0, 50,  9, 4, 0, 0, 1, 3, 1, 1, 0,  9, 0x21, 0x11, 1, 0, 1, 0x22, 63, 0,
                                    7, 5, 0x81, 3, 8, 0, 10 };
    uint16_t n = sizeof kb;
    memcpy(b, kb, sizeof kb);
    if (dev == STICK) { b[14] = 8; b[15] = 6; b[16] = 0x50; }
    if (dev == HUB) { b[14] = 9; b[15] = 0; b[16] = 0; }
    if (dev == GAMEPAD) { b[15] = 0; b[16] = 0; }
    if (dev == MOUSE) b[16] = 2;
    if (dev == BIG_REPORT) { b[25] = 0x60; b[26] = 0xEA; }
    if (dev == ZERO_LEN) { b[13] = 2; b[18] = 0; }
    if (dev == LONG_CFG)
    {
        n = 2000;
        for (uint16_t i = sizeof kb; i + 9u <= n; i += 9u) { memset(b + i, 0xFF, 9); b[i] = 9; b[i + 1] = 0x24; }
        b[2] = 2000 & 0xFF; b[3] = 2000 >> 8;
    }
    return n;
}

static uint16_t answer(uint8_t *b)                    /* what the device sends for the last request */
{
    static uint8_t full[65536];
    uint16_t n = 0;
    memset(full, 0, 64);
    const unsigned what = setup[3];
    if (setup[1] == 1) return 0;                      /* the class's own report: nothing pressed */
    if (setup[1] == 6 && what == 1)
    {
        static const uint8_t d[18] = { 18, 1, 0x10, 1, 0, 0, 0, 8, 0x5E, 4, 0x50, 7, 0, 1, 1, 2, 0, 1 };
        memcpy(full, d, n = 18);
    }
    else if (setup[1] == 6 && what == 2) n = cfg_of(full);
    else if (setup[1] == 6 && what == 3)
    {
        static const uint8_t s[8] = { 8, 3, 'K', 0, 'B', 0, 'D', 0 };
        memcpy(full, s, n = 8);
        if (dev == BAD_NAME) full[0] = 0;
    }
    else if (setup[1] == 6 && what == 0x21) { static const uint8_t h[9] = { 9, 0x21, 0x11, 1, 0, 1, 0x22, 63, 0 }; memcpy(full, h, n = 9);
        if (dev == BIG_REPORT) { full[7] = 0x60; full[8] = 0xEA; } }
    else if (setup[1] == 6 && what == 0x22) { n = dev == BIG_REPORT ? 60000 : 63; memset(full, 0x55, n); }
    const uint16_t ask = (uint16_t)(setup[6] | setup[7] << 8);
    if (n > ask) n = ask;
    if (b != NULL) memcpy(b, full, n);
    return n;
}

/* ---- the port */
static void reset_over(void) { in_reset = false; if (dev >= 0) enable_due = true; }
USBH_StatusTypeDef USBH_LL_ResetPort(USBH_HandleTypeDef *p);
USBH_StatusTypeDef USBH_LL_ResetPortStart(USBH_HandleTypeDef *p);
USBH_StatusTypeDef USBH_LL_ResetPortEnd(USBH_HandleTypeDef *p);
static uint64_t plug_from, reset_from, reset_longest, reset_shortest = ~0ull;
USBH_StatusTypeDef USBH_LL_ResetPortStart(USBH_HandleTypeDef *p)
{ (void)p; CHECK(!in_reset, "a reset in a reset"); CHECK(!keyed, "a reset begun while keyed");
  CHECK(us - plug_from >= 200000u, "reset %u ms after the plug", (unsigned)((us - plug_from) / 1000u)); in_reset = true; enabled = false; resets++; reset_from = us; return USBH_OK; }
USBH_StatusTypeDef USBH_LL_ResetPortEnd(USBH_HandleTypeDef *p)
{
    (void)p;
    const uint64_t t = us - reset_from;
    CHECK(in_reset, "a reset ended that never began");
    if (t > reset_longest) reset_longest = t;
    if (t < reset_shortest && dev >= 0) reset_shortest = t;
    reset_over();
    return USBH_OK;
}
USBH_StatusTypeDef USBH_LL_ResetPort(USBH_HandleTypeDef *p) { USBH_LL_ResetPortStart(p); wait_ms(100); return USBH_LL_ResetPortEnd(p); }
USBH_StatusTypeDef USBH_LL_Init(USBH_HandleTypeDef *p) { (void)p; return USBH_OK; }
USBH_StatusTypeDef USBH_LL_Start(USBH_HandleTypeDef *p) { (void)p; return USBH_OK; }
USBH_StatusTypeDef USBH_LL_Stop(USBH_HandleTypeDef *p) { (void)p; stops++; memset(urb, 0, sizeof urb); return USBH_OK; }
USBH_StatusTypeDef USBH_LL_DriverVBUS(USBH_HandleTypeDef *p, uint8_t on) { (void)p; (void)on; wait_ms(200); return USBH_OK; }
USBH_SpeedTypeDef USBH_LL_GetSpeed(USBH_HandleTypeDef *p) { (void)p; return USBH_SPEED_LOW; }
uint32_t USBH_LL_GetLastXferSize(USBH_HandleTypeDef *p, uint8_t n) { (void)p; (void)n; return 0; }
USBH_StatusTypeDef USBH_LL_OpenPipe(USBH_HandleTypeDef *p, uint8_t a, uint8_t b, uint8_t c, uint8_t d, uint8_t e, uint16_t f)
{ (void)p; (void)b; (void)c; (void)d; (void)e; (void)f; CHECK(a < 16, "pipe %u opened", a); return USBH_OK; }
USBH_StatusTypeDef USBH_LL_ClosePipe(USBH_HandleTypeDef *p, uint8_t n) { (void)p; CHECK(n < 16, "pipe %u closed", n); return USBH_OK; }
USBH_StatusTypeDef USBH_LL_SetToggle(USBH_HandleTypeDef *p, uint8_t n, uint8_t t) { (void)p; (void)n; (void)t; return USBH_OK; }
uint8_t USBH_LL_GetToggle(USBH_HandleTypeDef *p, uint8_t n) { (void)p; (void)n; return 0; }
USBH_StatusTypeDef USBH_LL_SubmitURB(USBH_HandleTypeDef *p, uint8_t n, uint8_t dir, uint8_t type, uint8_t token, uint8_t *b, uint16_t len, uint8_t ping)
{
    (void)p; (void)ping;
    urbs++;
    if (keyed) urbs_keyed++;
    n &= 15u;
    urb[n].buf = b; urb[n].len = len; urb[n].dir = dir; urb[n].type = type; urb[n].token = token;
    urb[n].st = USBH_URB_IDLE;
    urb[n].next = USBH_URB_DONE;
    urb[n].due = us + 1000u;
    if (token == 0) memcpy(setup, b, 8);              /* a SETUP */
    if (dev < 0 || !enabled || dev == SILENT) urb[n].next = USBH_URB_ERROR;
    else if (dev == BUSY && type == USB_EP_TYPE_CTRL && dir == 1) urb[n].due = ~0ull;
    else if (dev == NO_NAMES && setup[1] == 6 && setup[3] == 3 && dir == 1) urb[n].next = USBH_URB_STALL;
    return USBH_OK;
}
USBH_URBStateTypeDef USBH_LL_GetURBState(USBH_HandleTypeDef *p, uint8_t n)
{
    (void)p;
    n &= 15u;
    if (urb[n].st == USBH_URB_IDLE && urb[n].due != 0 && us >= urb[n].due)
    {
        if (urb[n].type == USB_EP_TYPE_INTR && urb[n].next == USBH_URB_DONE)   /* the keys: an answer only when they changed */
        {
            if (key_now == key_told) return USBH_URB_IDLE;
            memset(urb[n].buf, 0, 8);
            urb[n].buf[2] = key_told = key_now;
        }
        else if (urb[n].next == USBH_URB_DONE && urb[n].dir == 1 && urb[n].len != 0) (void)answer(urb[n].buf);
        urb[n].st = urb[n].next;
        urb[n].due = 0;
    }
    return urb[n].st;
}

static void port_ms(void)                             /* the port's interrupt, once a millisecond */
{
    if (enable_due) { enable_due = false; enabled = true; USBH_LL_Connect(&hUsbHostHS); }
    if (enabled) USBH_LL_IncTimer(&hUsbHostHS);
}
static void plug(int d) { dev = d; plug_from = us; key_now = key_told = 0; USBH_LL_Connect(&hUsbHostHS); }
static void pull(void) { dev = -1; enabled = enable_due = false; USBH_LL_Disconnect(&hUsbHostHS); }

static void user(USBH_HandleTypeDef *p, uint8_t id) { (void)p; (void)id; }
static void MX_USB_HOST_Process(void) { USBH_Process(&hUsbHostHS); }

#include USBHK_C

/* ---- the main loop */
static uint64_t longest;
static void pass(void)
{
    const uint64_t ms = us / 1000u, t = us + PASS_US;
    us = t;
    if (us / 1000u != ms) port_ms();
    const uint64_t t0 = us;
    UiDriver_UsbHost();
    if (us - t0 > longest) longest = us - t0;
}
static void run(uint32_t ms) { const uint64_t end = us + ms * 1000ull; while (us < end) pass(); }
static bool keyboard(void) { return USBH_HID_GetDeviceType(&hUsbHostHS) == HID_KEYBOARD; }
static void begin(void)
{
    USBH_Init(&hUsbHostHS, user, HOST_HS);
    USBH_RegisterClass(&hUsbHostHS, USBH_HID_CLASS);
#ifdef USBHW_OLD
    static USBH_ClassTypeDef none = { .Name = "none", .ClassCode = 0xFE };   /* the old search reads all five: on the radio, address 4 */
    for (int i = 0; i < 4; i++) USBH_RegisterClass(&hUsbHostHS, &none);
#endif
    us = 5000000u;
    run(20);
}
/* the key goes down, and the class says so within a tenth of a second */
static void press(uint8_t k, const char *when)
{
    key_now = k;
    for (int i = 0; i < 400; i++)
    {
        pass();
        HID_KEYBD_Info_TypeDef *r = USBH_HID_GetKeybdInfo(&hUsbHostHS);
        if (r != NULL && r->keys[0] == k) { checks++; return; }
    }
    CHECK(0, "%s: the key isn't read", when);
}

/* ---- the cases */
static void device(int d)
{
    begin();
    const uint64_t t = us;
    plug(d);
    uint32_t ready = 0;
    for (int i = 0; i < 12000; i++) { pass(); if (ready == 0 && keyboard()) ready = (uint32_t)((us - t) / 1000u); }
    const bool kbd = d == KEYBOARD || d == BAD_NAME || d == BIG_REPORT || d == LONG_CFG || d == ZERO_LEN;
    CHECK((ready != 0) == kbd, "%s: ready after %u ms", dev_name[d], (unsigned)ready);
    if (kbd)
    {
        CHECK(ready > 400u && ready < 600u, "%s: ready after %u ms", dev_name[d], (unsigned)ready);
        if (d == KEYBOARD) press(0x2B, dev_name[d]);
    }
    else if (d == STICK || d == HUB || d == GAMEPAD) CHECK(hUsbHostHS.gState == HOST_ABORT_STATE, "%s: refused", dev_name[d]);
#ifdef USBHW_OLD
    return;                                           /* the pull of a game pad after a keyboard crashes the old code */
#endif
    pull();
    run(50);
    CHECK(hUsbHostHS.gState == HOST_IDLE && !keyboard(), "%s: pulled out", dev_name[d]);
    plug(KEYBOARD);                                   /* and the port is as good as new */
    run(1000);
    CHECK(keyboard(), "a keyboard after %s", dev_name[d]);
    press(0x04, "a keyboard after it");
    pull();
    run(50);
    plug(GAMEPAD);                                    /* the class's memory was given back once already */
    run(1000);
    pull();
    run(50);
}

/* pulled out at every millisecond of its first 600 */
static void pulled(void)
{
    begin();
    for (uint32_t at = 0; at < 600u; at++)
    {
        plug(at & 1 ? KEYBOARD : STICK);
        run(at);
        pull();
        run(3);
        CHECK(hUsbHostHS.gState == HOST_IDLE && !in_reset, "pulled out at %u ms: state %d", (unsigned)at, (int)hUsbHostHS.gState);
    }
    plug(KEYBOARD);
    run(1000);
    CHECK(keyboard(), "a keyboard after 600 pulls");
}

/* keyed at every millisecond of a keyboard's first 600, for 400 ms: nothing new begins, and it is read after */
static void keyed_at(void)
{
    begin();
    for (uint32_t at = 0; at < 600u; at++)
    {
        plug(KEYBOARD);
        run(at);
        const bool there = keyboard();
        keyed = 1;
        const uint32_t u = urbs, r = resets;
        run(400);
        CHECK(!in_reset, "keyed at %u ms: the reset is still on", (unsigned)at);
        CHECK(resets == r && (there || urbs == u), "keyed at %u ms: %u resets, %u transfers", (unsigned)at, (unsigned)(resets - r), (unsigned)(urbs - u));
        keyed = 0;
        run(700);
        CHECK(keyboard(), "keyed at %u ms: not read after", (unsigned)at);
        pull();
        run(3);
    }
}

/* a keyboard in use while keyed: read, and pulled out with its key down it is gone at once, as before */
static void kbd_over(void)
{
    begin();
    plug(KEYBOARD);
    run(1000);
    press(0x2B, "TAB in receive");
    keyed = 1;
    press(0x04, "a key while keyed");
    press(0x2B, "TAB while keyed");
    pull();
    CHECK(!keyboard(), "pulled out with its key down: gone before the next pass");
    pass();
    CHECK(hUsbHostHS.gState == HOST_IDLE, "and the pull is taken while keyed");
    keyed = 0;
}

/* plugged and pulled at random, keyed at random */
static void at_random(void)
{
    uint32_t x = 1;
#define RND(n) ((x = x * 1103515245u + 12345u, (x >> 16) % (n)))
    begin();
    for (int i = 0; i < 4000; i++)
    {
        if (dev < 0) plug((int)RND(DEVICES)); else pull();
        pass();
        keyed = RND(3) == 0;
        run(RND(4) == 0 ? RND(700) : RND(12));
    }
    keyed = 0;
    if (dev >= 0) { pull(); pass(); }
    plug(KEYBOARD);
    run(1000);
    CHECK(keyboard(), "a keyboard after 4,000 plugs and pulls");
}

#ifndef USBHW_OLD
/* ---- the host's stop (USB_StopHost, stm32h7xx_ll_usb.c), which runs at each pull and after each failed request: its looks at
 * a flag that never comes, over made-up registers. Every look here costs LOOK processor cycles, the radio's 400 MHz ones */
#define LOOK 50u
typedef enum { HAL_OK } HAL_StatusTypeDef;
typedef struct { uint32_t GINTSTS; } USB_OTG_GlobalTypeDef;
static struct { uint32_t CYCCNT; } dwt;
static uint32_t cycles, looks, hc_looks, stuck;
static uint32_t SystemCoreClock = 400000000u;
static struct { uint32_t HCCHAR; } hc[16];
static struct { uint32_t HAINT; } host_regs;
static uint32_t grstctl;
static uint32_t *grst(void) { looks++; cycles += LOOK; dwt.CYCCNT = cycles; if (!stuck && looks % 5u == 0u) grstctl = 0; return &grstctl; }
#define GRSTCTL GINTSTS, *grst()
#define DWT (&dwt)
#define USBx_HC(i) (hc_looks++, cycles += LOOK, &hc[i])
#define USBx_HOST (&host_regs)
#define USB_OTG_GRSTCTL_TXFFLSH 0x20u
#define USB_OTG_GRSTCTL_RXFFLSH 0x10u
#define USB_OTG_HCCHAR_CHDIS 0x40000000u
#define USB_OTG_HCCHAR_CHENA 0x80000000u
#define USB_OTG_HCCHAR_EPDIR 0x8000u
static void USB_DisableGlobalInt(USB_OTG_GlobalTypeDef *x) { (void)x; }
static void USB_EnableGlobalInt(USB_OTG_GlobalTypeDef *x) { (void)x; }
static HAL_StatusTypeDef USB_StopHost(USB_OTG_GlobalTypeDef *USBx);
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-value"
#include USBSTOP_C
#pragma GCC diagnostic pop
static void stop(void)
{
    USB_OTG_GlobalTypeDef x = { 0 };
    for (stuck = 0; stuck < 2u; stuck++)
    {
        cycles = looks = hc_looks = 0;
        (void)USB_StopHost(&x);
        printf("the host's stop, %s: %u cycles, %u looks at the flushes, %u at the channels\n", stuck ? "no flag ever comes" : "in order",
               (unsigned)cycles, (unsigned)looks, (unsigned)hc_looks);
        CHECK(cycles <= 2u * 200000u + 1200u * LOOK, "the host's stop: %u cycles", (unsigned)cycles);
        if (!stuck) CHECK(looks < 20u, "a flush that is done is looked at %u times", (unsigned)looks);
    }
}
#endif

static int one(int n, const char *name)               /* a case in a process of its own */
{
    int fd[2];
    if (pipe(fd) != 0) return 1;
    fflush(stdout);
    const pid_t p = fork();
    if (p == 0)
    {
        alarm(20);
        (void)mallopt(M_PERTURB, 0xA5);               /* memory comes with something in it, as the radio's does */
        if (n < DEVICES) device(n);
        else if (n == DEVICES) pulled();
        else if (n == DEVICES + 1) keyed_at();
        else if (n == DEVICES + 2) kbd_over();
        else at_random();
        CHECK(longest == 0u, "%s: a pass waited %u ms", name, (unsigned)(longest / 1000u));
#ifndef USBHW_OLD
        if (reset_shortest != ~0ull && n < DEVICES)
            CHECK(reset_shortest >= 100000u && reset_longest <= 102000u, "%s: a reset of %u to %u ms", name,
                  (unsigned)(reset_shortest / 1000u), (unsigned)(reset_longest / 1000u));
#endif
        const uint32_t out[4] = { (uint32_t)(longest / 1000u), (uint32_t)checks, (uint32_t)fails, stops };
        fflush(stdout);
        _exit(write(fd[1], out, sizeof out) == (ssize_t)sizeof out ? 0 : 1);
    }
    close(fd[1]);
    uint32_t in[4] = { 0, 0, 0, 0 };
    const bool got = read(fd[0], in, sizeof in) == (ssize_t)sizeof in;
    int st = 0;
    close(fd[0]);
    waitpid(p, &st, 0);
    if (!got)
    {
        const int sig = WIFSIGNALED(st) ? WTERMSIG(st) : 0;
        printf("%-42s %s\n", name, sig == SIGALRM ? "a pass NEVER came back" : "CRASHED");
        checks++;
        fails++;
        return 1;
    }
    printf("%-42s longest pass's wait %3u ms\n", name, (unsigned)in[0]);
    checks += (int)in[1];
    fails += (int)in[2];
    return 0;
}

int main(void)
{
    static const char *const more[4] = { "pulled out at each of its first 600 ms", "keyed at each of its first 600 ms",
                                         "a keyboard's TAB while keyed, and its pull", "plugged and pulled at random" };
    for (int n = 0; n < DEVICES + 4; n++) (void)one(n, n < DEVICES ? dev_name[n] : more[n - DEVICES]);
#ifndef USBHW_OLD
    stop();
#endif
    printf("test_usbhost_wait: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
