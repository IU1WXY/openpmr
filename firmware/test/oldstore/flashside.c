/* SPDX-License-Identifier: GPL-3.0-or-later
 * oldstore: a build's own uhsdr_flash.c in that build's own test harness (test_flash_store.c's flash), with its own channel
 * glue (glueside.c). Built once from each older commit (OS_NEW not set): writes states of the flash with that build's code,
 * and what that build reads from them, to stdout. Built from this tree (OS_NEW): reads those and opens each. Every start
 * is a process of its own, so nothing but the flash comes from one to the next. */
#define main harness_main
#include HARNESS
#undef main
#undef Pmr171Store_Open
#include "oldstore.h"

struct shared {
    uint8_t prog[OS_WORDS], snap[OS_BYTES], snapprog[OS_WORDS];
    struct os_dump d;
    int cut, rc, done;
    long refused, programs, n;
};
static struct shared *sh;
static uint8_t *const F = (uint8_t *)(uintptr_t)WIN_BASE;
static long g_k = -1;                       /* flash steps before the power goes, -1 it doesn't */
static int g_torn;

_Static_assert(OS_WORDS == NFW && OS_SETS == NB_OF_VAR, "the mock's sizes");

/* fn in a process of its own: a power-up. Returns 0, or 1 when it died. */
static int child(void (*fn)(void))
{
    sh->cut = 0; sh->done = 0;
    fflush(stdout);
    const pid_t pid = fork();
    if (pid == 0)
    {
        alarm(120);
        memcpy(programmed, sh->prog, NFW);
        torn = g_torn;
        if (setjmp(cut) == 0) fn();
        else sh->cut = 1;
        budget = -1;
        dc_reset();
        memcpy(sh->prog, programmed, NFW);
        sh->refused = refused; sh->programs = programs + erases[10] + erases[11] + erases[12] + erases[13];
        sh->done = 1;
        _exit(0);
    }
    int st = 0;
    waitpid(pid, &st, 0);
    if (!sh->done) fprintf(stderr, "  a start died, status 0x%x\n", st);
    return !sh->done;
}

static int start(void)
{
    const uint16_t r = Flash_Init();
    sh->rc = r;
    if (gs_start() != 0) sh->rc |= 0x10000;
#ifdef OS_NEW
    if (r == HAL_OK && Pmr171Flash_StartFull()) (void)Pmr171Flash_StartTurn();   /* uhsdr_main.c, Main_SettingsStore */
#endif
    return sh->rc;
}

static void f_dump(void)
{
    budget = g_k;
    (void)start();
    budget = -1;
    struct os_dump *d = &sh->d;
    memset(d, 0, sizeof *d);
    d->rc = sh->rc & 0xFFFF;
    for (uint32_t i = 0; i < OS_SETS; i++)
    {
        uint16_t v = 0;
        d->has[i] = Flash_ReadVariable((uint16_t)i, &v) == 0;
        d->val[i] = d->has[i] ? v : 0;
    }
    for (int s = 0; s < 4; s++)
    {
        d->keyst[s] = Pmr171Flash_KeyGet((uint8_t)s, d->key[s]);
        if (d->keyst[s] != 1) memset(d->key[s], 0, 48);
    }
    gs_dump(d);
}

#ifndef OS_NEW
/* ---- an older build: the states ---- */
static struct os_rec rec;
static uint8_t base_flash[OS_BYTES], base_prog[OS_WORDS];
static uint32_t g_salt;

static void to_base(void) { memcpy(base_flash, F, OS_BYTES); memcpy(base_prog, sh->prog, NFW); }
static void from_base(void) { memcpy(F, base_flash, OS_BYTES); memcpy(sh->prog, base_prog, NFW); }

/* the flash as it is now, and what this build reads from it at the next start */
static void emit(const char *name, int base, uint32_t set, uint32_t chan)
{
    memset(&rec, 0, sizeof rec);
    rec.magic = OS_MAGIC; rec.base = (uint32_t)base; rec.set = set; rec.chan = chan;
    snprintf(rec.name, sizeof rec.name, "%s %s", OS_TAG, name);
    memcpy(rec.flash, F, OS_BYTES); memcpy(rec.prog, sh->prog, NFW);
    g_k = -1;
    if (child(f_dump)) exit(1);
    memcpy(&rec.d, &sh->d, sizeof rec.d);
    memcpy(F, rec.flash, OS_BYTES); memcpy(sh->prog, rec.prog, NFW);
    if (fwrite(&rec, sizeof rec, 1, stdout) != 1) exit(1);
}

static void need(int ok, const char *what) { if (!ok) { fprintf(stderr, "%s: %s failed\n", OS_TAG, what); _exit(3); } }
static uint16_t sval(uint32_t id) { return (uint16_t)(id * 61u + 17u + g_salt); }
static void w_key(uint8_t s, uint8_t v) { uint8_t k[48]; for (int i = 0; i < 48; i++) k[i] = (uint8_t)(v + i * 5); k[0] = 1; need(Pmr171Flash_KeyPut(s, k) == 0, "KeyPut"); }

static void f_few(void)
{
    need(start() == 0, "start");
    for (uint32_t i = 3; i < OS_SETS; i += 25) need(Flash_UpdateVariable((uint16_t)i, sval(i)) == HAL_OK, "a setting");
    w_key(2, 40);
    need(gs_put(0, 1, 0) == 0 && gs_put(17, 1, 1) == 0 && gs_put(999, 1, 2) == 0, "a channel");
}
static void f_all(void)
{
    need(start() == 0, "start");
    for (uint32_t i = 0; i < OS_SETS; i++) need(Flash_UpdateVariable((uint16_t)i, sval(i)) == HAL_OK, "a setting");
    for (uint32_t i = 0; i < OS_SETS; i += 4) need(Flash_UpdateVariable((uint16_t)i, (uint16_t)(sval(i) ^ 0x4321u)) == HAL_OK, "a setting");
    for (uint8_t s = 0; s < 4; s++) w_key(s, (uint8_t)(s * 50 + 1));
    w_key(1, 99);
    need(Pmr171Flash_KeyPut(3, NULL) == 0, "clearing a key");
    for (uint32_t c = 0; c < OS_CHANS; c++) need(gs_put(c, 1, c % 50u == 1 ? 2 : c % 3u == 0) == 0, "a channel");
    for (uint32_t c = 0; c < OS_CHANS; c += 20) need(gs_put(c, 2, c % 40u == 0) == 0, "a channel");
}
static long er(void) { return erases[10] + erases[11] + erases[12] + erases[13]; }
static void keep(void) { dc_reset(); memcpy(sh->snap, F, OS_BYTES); memcpy(sh->snapprog, programmed, NFW); }
/* writes one setting (or channel) until a write needs a copy; the state just before that write is left in snap */
static void f_fill_set(void)
{
    need(start() == 0, "start");
    for (long n = 0; ; n++)
    {
        need(n < 5000, "filling the page");
        keep();
        const long p = programs, e = er();
        need(Flash_UpdateVariable(11, (uint16_t)(n + 1000)) == HAL_OK, "a setting");
        if (er() != e || programs - p > 8) { sh->n = n; return; }
    }
}
static void f_fill_chan(void)
{
    need(start() == 0, "start");
    for (long n = 0; ; n++)
    {
        need(n < 5000, "filling the channel store");
        keep();
        const long p = programs, e = er();
        need(gs_put(7, (uint32_t)n + 10u, 0) == 0, "a channel");
        if (er() != e || programs - p > 16) { sh->n = n; return; }
    }
}
static void unsnap(void) { memcpy(F, sh->snap, OS_BYTES); memcpy(sh->prog, sh->snapprog, NFW); }
static void f_set(void) { need(start() == 0, "start"); budget = g_k; (void)Flash_UpdateVariable(5, 0x5555); }
static void f_chan(void) { need(start() == 0, "start"); budget = g_k; (void)gs_put(7, 77777u, 0); }
static void f_start(void) { budget = g_k; (void)start(); }

/* op cut before (t 0) or in the middle of (t 1 and up: this build's harness' ways an erase can stop) each of its steps */
static long steps_of(void (*op)(void)) { from_base(); g_k = -1; g_torn = 0; if (child(op)) exit(1); return sh->programs; }
static void cuts(const char *what, void (*op)(void), uint32_t set, uint32_t chan, long skip)
{
    char nm[48];
    const long all = steps_of(op);
    for (int t = 0; t < 7; t++)
        for (long k = 0; k < all; k += (t > 1 || k < 40 || k > all - 40 ? 1 : skip))
        {
            if (t > 1 && k < all - 8) k = all - 8 > 0 ? all - 8 : 0;    /* the other ways are an erase's: the last steps */
            from_base(); g_k = k; g_torn = t;
            if (child(op)) exit(1);
            g_torn = 0;
            if (!sh->cut) break;
            snprintf(nm, sizeof nm, "%s cut %d/%ld", what, t, k);
            emit(nm, 0, set, chan);
        }
}
/* the start after a cut cut too */
static void twice(const char *what, void (*op)(void), uint32_t set, uint32_t chan)
{
    static uint8_t mid[OS_BYTES], midprog[OS_WORDS];
    char nm[80];
    const long all = steps_of(op);
    for (int t = 0; t < 7; t++)
        for (long k = t > 1 ? all - 8 : 0; k < all; k += (k >= all - 8 ? 1 : k + 300 < all - 8 ? 300 : all - 8 - k))
        {
            if (k < 0) k = 0;
            from_base(); g_k = k; g_torn = t;
            if (child(op)) exit(1);
            if (!sh->cut) break;
            memcpy(mid, F, OS_BYTES); memcpy(midprog, sh->prog, NFW);
            for (int t2 = 0; t2 < 2; t2++)
                for (long j = 0; ; j += j < 12 ? 1 : 171)
                {
                    memcpy(F, mid, OS_BYTES); memcpy(sh->prog, midprog, NFW);
                    g_k = j; g_torn = t2;
                    if (child(f_start)) exit(1);
                    if (!sh->cut) break;
                    g_torn = 0;
                    snprintf(nm, sizeof nm, "%s twice %d/%ld %d/%ld", what, t, k, t2, j);
                    emit(nm, 0, set, chan);
                }
            g_torn = 0;
        }
}
/* every pair of marks on the two pages: each of a page's two mark words blank, the mark, a torn mark or other data */
static void mark(int page, int word, int kind)
{
    uint8_t *p = F + page * SECT + word * FW;
    memset(p, 0xFF, FW);
    if (kind) memcpy(p, word ? pmr171_mark_valid : pmr171_mark_receive, FW);
    if (kind == 2) memset(p + FW / 2, 0xFF, FW / 2);
    if (kind == 3) memset(p, 0x42, FW);
    sh->prog[(page * SECT + word * FW) / FW] = kind != 0;
}
static void marks(void)
{
    static const char kc[] = "-MTX";
    char nm[48];
    const long all = steps_of(f_set);
    const long at[3] = { all / 2, all - 3, all };    /* the copy half done, nearly done, done (the page left is erased) */
    for (int a = 0; a < 3; a++)
        for (int m = 0; m < 256; m++)
        {
            from_base(); g_k = at[a]; g_torn = 0;
            if (child(f_set)) exit(1);
            for (int i = 0; i < 4; i++) mark(i >> 1, i & 1, m >> (2 * i) & 3);
            snprintf(nm, sizeof nm, "marks %d %c%c %c%c", a, kc[m & 3], kc[m >> 2 & 3], kc[m >> 4 & 3], kc[m >> 6 & 3]);
            emit(nm, 0, OS_NONE, OS_NONE);
        }
}

static void f_nothing(void) { }
static int run(const char *sc)
{
    memset(F, 0xFF, OS_BYTES); memset(sh->prog, 0, NFW);
    if (strcmp(sc, "blank") == 0) { if (child(f_nothing)) return 1; emit("blank", 1, OS_NONE, OS_NONE); return 0; }
    if (strcmp(sc, "few") == 0) { if (child(f_few)) return 1; emit("few", 1, OS_NONE, OS_NONE); return 0; }
    if (child(f_all)) return 1;
    if (strcmp(sc, "all") == 0) { emit("all", 1, OS_NONE, OS_NONE); return 0; }
    const bool ch = strstr(sc, "chan") != NULL;
    if (child(ch ? f_fill_chan : f_fill_set)) return 1;
    unsnap(); to_base();
    emit(ch ? "channel store full" : "page full", 1, OS_NONE, OS_NONE);
    if (strcmp(sc, "full") == 0 || strcmp(sc, "chanfull") == 0) return 0;
    if (strcmp(sc, "marks") == 0) { marks(); return 0; }
    if (strcmp(sc, "setcuts") == 0) cuts("turn", f_set, 5, OS_NONE, 1);
    else if (strcmp(sc, "chancuts") == 0) cuts("chancopy", f_chan, OS_NONE, 7, 11);
    else if (strcmp(sc, "settwice") == 0) twice("turn", f_set, 5, OS_NONE);
    else if (strcmp(sc, "chantwice") == 0) twice("chancopy", f_chan, OS_NONE, 7);
    else return 2;
    return 0;
}
int main(int argc, char **argv)
#else
/* ---- this build: open each ---- */
static struct os_rec rec, base;
static int shown;
static long bad, bad_base, nrec, ncut, checked, stopped, reset_whole;

/* 0 the same; else says the first differences. set, chan: what may differ (being written at the cut) */
static int differs(const struct os_dump *a, const struct os_dump *b, uint32_t set, uint32_t chan, const char *what)
{
    int s = 0, k = 0, c = 0, e = 0;
    long first = -1;
    for (uint32_t i = 0; i < OS_SETS; i++) if (i != set && (a->has[i] != b->has[i] || a->val[i] != b->val[i])) { if (!s++) first = (long)i; }
    for (int i = 0; i < 4; i++) if (a->keyst[i] != b->keyst[i] || memcmp(a->key[i], b->key[i], 48)) k++;
    for (uint32_t i = 0; i < OS_CHANS; i++)
    {
        if (i == chan) continue;
        if (a->chas[i] != b->chas[i] || memcmp(a->chan[i], b->chan[i], 116)) c++;
        if (a->ehas[i] != b->ehas[i] || memcmp(a->ext[i], b->ext[i], 16)) e++;
    }
    checked++;
    if (!s && !k && !c && !e) return 0;
    if (shown++ < 40)
    {
        int ns = 0, os = 0;
        for (uint32_t i = 0; i < OS_SETS; i++) { ns += b->has[i]; os += a->has[i]; }
        printf("  %s (%s): %d settings, %d keys, %d channels, %d exts differ", rec.name, what, s, k, c, e);
        if (first >= 0) printf("; setting %ld: %d/%u, here %d/%u", first, a->has[first], a->val[first], b->has[first], b->val[first]);
        printf("; settings there %d, here %d; note \"%s\"\n", os, ns, b->note);
    }
    return 1;
}
static void put_rec(void) { memcpy(F, rec.flash, OS_BYTES); memcpy(sh->prog, rec.prog, NFW); }
/* sectors 10, 11 and 14 as they were */
static int old_kept(void)
{
    return memcmp(F, rec.flash, 2u * SECT) == 0 && memcmp(F + 4u * SECT, rec.flash + 4u * SECT, SECT) == 0;
}
static void say(const char *what) { bad++; if (shown++ < 40) printf("  %s: %s\n", rec.name, what); }

static void f_reset(void) { (void)start(); sh->n = gs_reset(); }
static void f_cutstart(void) { budget = g_k; (void)start(); }
static void moves(long from, long step)
{
    for (int t = 0; t < 2; t++)
        for (long k = from; ; k += step)
        {
            put_rec();
            g_k = k; g_torn = t;
            if (child(f_cutstart)) { say("a cut start died"); return; }
            if (!sh->cut) break;
            if (k % 41 == 0) { g_k = (k * 7) % 900; if (child(f_cutstart)) { say("a second cut start died"); return; } }   /* and the next start cut */
            g_k = -1; g_torn = 0;
            if (sh->refused || !old_kept()) say("the old sectors changed in a cut move");
            if (child(f_dump)) { say("the start after a cut move died"); return; }
            if (!old_kept()) say("the old sectors changed after a cut move");
            char w[40]; snprintf(w, sizeof w, "move cut %d/%ld", t, k);
            bad += differs(&rec.d, &sh->d, OS_NONE, OS_NONE, w);
            ncut++;
        }
    g_torn = 0;
}

int main(int argc, char **argv)
#endif
{
    flash = mmap((void *)(uintptr_t)WIN_BASE, OS_BYTES, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
    sh = mmap(NULL, sizeof *sh, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (flash != F || sh == MAP_FAILED) { fprintf(stderr, "oldstore: can't map the flash\n"); return 2; }
#ifndef OS_NEW
    if (argc != 2) return 2;
    return run(argv[1]);
#else
    const long step = argc > 1 ? atol(argv[1]) : 0, from = argc > 2 ? atol(argv[2]) : 0;   /* step: cut the move at every step-th write */
    while (fread(&rec, sizeof rec, 1, stdin) == 1)
    {
        if (rec.magic != OS_MAGIC) { printf("oldstore: not a record\n"); return 2; }
        nrec++;
        put_rec();
        g_k = -1; g_torn = 0;
        if (child(f_dump)) { say("the start died"); continue; }
        static struct os_dump first;
        memcpy(&first, &sh->d, sizeof first);
        if (strncmp(first.note, "STORE DAMAGED", 13) == 0)    /* a stop: what Reset store then brings back */
        {
            stopped++;
            put_rec();
            if (child(f_reset) || sh->n != 1 || child(f_dump)) { say("Reset store failed"); continue; }
            if (!old_kept()) say("Reset store changed the old sectors");
            if (differs(&rec.d, &sh->d, OS_NONE, OS_NONE, "after Reset store")) bad++;
            else reset_whole++;
            continue;
        }
        bad += differs(&rec.d, &first, OS_NONE, OS_NONE, "against the older build");
        if (rec.base) base = rec;
        else if ((rec.set != OS_NONE || rec.chan != OS_NONE) && differs(&base.d, &first, rec.set, rec.chan, "against before the cut")) bad_base++;
        if (first.rc) say("the store did not open");
        if (sh->refused || !old_kept()) say("the old sectors changed");
        if (child(f_dump)) { say("the second start died"); continue; }
        if (sh->programs) say("the second start wrote");
        if (memcmp(&first, &sh->d, offsetof(struct os_dump, note))) say("the second start reads otherwise");
        if (step) moves(from, step);
    }
    if (!feof(stdin) || !nrec) bad++;
    if (stopped) printf("%ld states stopped at STORE DAMAGED, TX OFF; %ld of them whole after Reset store\n", stopped, reset_whole);
    int ns = 0, nk = 0, nc = 0, ne = 0;                  /* so that nothing compared with nothing shows */
    for (uint32_t i = 0; i < OS_SETS; i++) ns += rec.d.has[i];
    for (int i = 0; i < 4; i++) nk += rec.d.keyst[i] == 1;
    for (uint32_t i = 0; i < OS_CHANS; i++) { nc += rec.d.chas[i]; ne += rec.d.ehas[i]; }
    printf("the last: %d settings, %d keys, %d channels, %d exts\n", ns, nk, nc, ne);
    printf("oldstore: %ld states of %s, %ld cut moves, %ld comparisons: %ld bad, %ld lost something against before the cut\n",
           nrec, nrec ? strtok(rec.name, " ") : "nothing", ncut, checked, bad, bad_base);
    return bad || bad_base || stopped ? 1 : 0;
#endif
}
