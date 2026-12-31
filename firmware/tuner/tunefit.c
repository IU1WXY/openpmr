/* SPDX-License-Identifier: GPL-3.0-or-later
 * tunefit: see tunefit.h. Everything is over 50 ohm: impedances divided by it, admittances times it. */
#include <math.h>
#include <string.h>
#include "tunefit.h"

enum { P_L = 0, P_C = TFIT_BANK, P_LALL = 2 * TFIT_BANK, P_CALL, P_NH, P_PF, P_LOSS };   /* tfit_load_t.part */

/* how far a part may be from its figure, as one standard deviation (chosen; the values of the one radio read so far come out 15
 * to 25 % over the marked ones) */
#define SD_PART   0.07f     /* each coil and capacitor */
#define SD_BANK   0.12f     /* all coils, or all capacitors, together */
#define SD_STRAY  0.6f      /* the strays, of the layout's figure */
#define SD_LOSS   0.5f      /* the loss, of the layout's */
#define SD_READ   0.015f    /* a reading's reflection at best: the meter's curve, the lines between the relays */
#define SD_COUNT  0.007f    /* and over the root of the forward watts: some 3 counts of the reflected sensor */
#define ODD       4.0f      /* a reading further off than about this many deviations counts for less and less */
#define ODD_BACK  2.0f      /* the same where a coil may be open */
#define EDGE      0.98f     /* a load reflects no more */
#define ANGLES    48u
#define RADII     6u
#define ROUNDS    6u
#define LIKELY    0.08f     /* a load this much less likely than the first is no longer asked after */

typedef struct { float re, im; } cx_t;
static inline cx_t mul(cx_t a, cx_t b) { return (cx_t){ a.re * b.re - a.im * b.im, a.re * b.im + a.im * b.re }; }
static inline float size2(float re, float im) { return re * re + im * im; }

/* The reflection with l (H x w / 50) in series and c (F x w x 50) across, for the load whose reflection is (u, v). The load is
 * kept as (1 + g) over (1 - g), so an open one is no special case. */
static float reflect(float u, float v, uint8_t c_at, float x, float loss, float b)
{
    const cx_t n = { 1.0f + u, v }, d = { 1.0f - u, -v }, z = { x * loss, x };
    cx_t a, e;
    if (c_at == TFIT_C_ANTENNA) {
        e = (cx_t){ d.re - b * n.im, d.im + b * n.re };
        a = mul(z, e); a.re += n.re; a.im += n.im;
    } else {
        a = mul(z, d); a.re += n.re; a.im += n.im;
        e = (cx_t){ d.re - b * a.im, d.im + b * a.re };
    }
    const float over = size2(a.re + e.re, a.im + e.im);
    return over > 1e-12f ? sqrtf(size2(a.re - e.re, a.im - e.im) / over) : 1.0f;
}

/* a load's own parts, ready for the sums: each bank's value for four relays at a time */
typedef struct { float l[2][16], c[2][16], x0, b0, loss, kx, kb; } parts_t;
static void parts_of(parts_t *p, const tfit_t *f, const tfit_bank_t *b, const float *part)
{
    p->kx = f->w * 1e-9f / 50.0f; p->kb = f->w * 1e-12f * 50.0f;
    for (unsigned h = 0; h < 2; h++) for (unsigned m = 0; m < 16; m++) {
        float l = 0, c = 0;
        for (unsigned i = 0; i < 4; i++) if (m & (1u << i)) {
            const unsigned k = 4u * h + i;
            if (k < b->n_l) l += (float)b->l_nh[k] * (1.0f + part[P_L + k] + part[P_LALL]);
            if (k < b->n_c) c += (float)b->c_pf[k] * (1.0f + part[P_C + k] + part[P_CALL]);
        }
        p->l[h][m] = l * p->kx; p->c[h][m] = c * p->kb;
    }
    p->x0 = (float)b->net->stray_nh * (1.0f + part[P_NH]) * p->kx;
    p->b0 = (float)b->net->stray_pf * (1.0f + part[P_PF]) * p->kb;
    p->loss = (1.0f + part[P_LOSS]) / (float)b->net->q;
}
static inline float x_of(const parts_t *p, uint8_t m) { return p->l[0][m & 15u] + p->l[1][m >> 4]; }
static inline float b_of(const parts_t *p, uint8_t m) { return p->c[0][m & 15u] + p->c[1][m >> 4]; }
static float foresee(const parts_t *p, const tfit_bank_t *b, float u, float v, uint8_t side, uint8_t lm, uint8_t cm)
{
    if (side >= TFIT_SIDES) return sqrtf(size2(u, v));
    return reflect(u, v, b->net->c_at[side], x_of(p, lm) + p->x0, p->loss, b_of(p, cm) + p->b0);
}

void tfit_start(tfit_t *f, uint32_t hz)
{
    memset(f, 0, sizeof *f);
    f->w = 6.2831853f * (float)hz;
}

void tfit_add(tfit_t *f, uint8_t side, uint8_t lm, uint8_t cm, uint16_t swr_x100, _Bool under, float fwd_w, _Bool fin)
{
    unsigned i = 0;
    while (i < f->n && (f->r[i].side != side || f->r[i].lm != lm || f->r[i].cm != cm)) i++;
    if (i >= TFIT_READS) return;
    const float s = swr_x100 < 100u ? 1.0f : (float)swr_x100 / 100.0f, g = (s - 1.0f) / (s + 1.0f);
    tfit_read_t *r = &f->r[i];
    *r = (tfit_read_t){ side, lm, cm, under ? TFIT_UNDER : g >= TFIT_ALL_BACK ? TFIT_BACK : TFIT_SWR, fin, swr_x100, g < TFIT_ALL_BACK ? g : TFIT_ALL_BACK, 0 };
    r->sd = sqrtf(SD_READ * SD_READ + SD_COUNT * SD_COUNT / (fwd_w > 0.05f ? fwd_w : 0.05f));
    if (i == f->n) f->n++;
    if (side < TFIT_SIDES && r->kind != TFIT_BACK) { f->good |= lm; f->well = 1; }
}

static _Bool was_read(const tfit_t *f, uint8_t side, uint8_t lm, uint8_t cm)
{
    if (!lm && !cm) return 1;       /* nothing in: the bypass */
    for (unsigned i = 0; i < f->n; i++) if (f->r[i].side == side && f->r[i].lm == lm && f->r[i].cm == cm) return 1;
    return 0;
}

void tfit_none(tfit_t *f, uint8_t side, uint8_t lm, uint8_t cm)
{
    if (f->n < TFIT_READS && !was_read(f, side, lm, cm)) f->r[f->n++] = (tfit_read_t){ side, lm, cm, TFIT_NONE, 0, 0, 1.0f, 1.0f };
}

void tfit_drop(tfit_t *f, uint8_t coils)
{
    unsigned n = 0;
    for (unsigned i = 0; i < f->n; i++) if (f->r[i].side >= TFIT_SIDES || !(f->r[i].lm & coils)) f->r[n++] = f->r[i];
    f->n = (uint8_t)n;
}

/* a reading against what is foreseen, in reflection: 0 where the reading allows it */
static float miss(const tfit_read_t *r, float g)
{
    if (r->kind == TFIT_NONE) return 0.0f;
    if (r->kind == TFIT_UNDER) return g > r->g ? g - r->g : 0.0f;
    if (r->kind == TFIT_BACK) return g < r->g ? g - r->g : 0.0f;
    return g - r->g;
}
/* the square of a miss in deviations, never over ODD's */
static inline float weigh(float e2, float odd) { return e2 / (1.0f + e2 / (odd * odd)); }
static inline float odd_of(const tfit_t *f, const tfit_read_t *r) { return r->kind == TFIT_BACK && (r->lm & ~f->good) ? ODD_BACK : ODD; }

static float part_sd(unsigned k) { return k < P_LALL ? SD_PART : k < P_NH ? SD_BANK : k < P_LOSS ? SD_STRAY : SD_LOSS; }

static float cost_of(const tfit_t *f, const tfit_bank_t *b, const tfit_load_t *q, const parts_t *p)
{
    float sum = 0;
    for (unsigned i = 0; i < f->n; i++) {
        const tfit_read_t *r = &f->r[i];
        const float e = miss(r, foresee(p, b, q->u, q->v, r->side, r->lm, r->cm)) / r->sd;
        sum += weigh(e * e, odd_of(f, r));
    }
    for (unsigned k = 0; k < TFIT_PARTS; k++) { const float e = q->part[k] / part_sd(k); sum += e * e; }
    return sum;
}

/* The load and the parts, by least squares from where q is (Levenberg and Marquardt's steps). h: the lower half, row by row */
#define AT(i, j) h[(i) * ((i) + 1u) / 2u + (j)]
static void settle(const tfit_t *f, const tfit_bank_t *b, tfit_load_t *q)
{
    float h[TFIT_UNKNOWNS * (TFIT_UNKNOWNS + 1u) / 2u], y[TFIT_UNKNOWNS], j[TFIT_UNKNOWNS], damp = 0.03f;
    parts_t p;
    parts_of(&p, f, b, q->part);
    q->cost = cost_of(f, b, q, &p);
    for (unsigned round = 0; round < ROUNDS; round++) {
        memset(h, 0, sizeof h); memset(y, 0, sizeof y);
        for (unsigned i = 0; i < f->n; i++) {
            const tfit_read_t *r = &f->r[i];
            const float g = foresee(&p, b, q->u, q->v, r->side, r->lm, r->cm), e = miss(r, g) / r->sd, d = 1e-3f;
            if (e == 0.0f) continue;
            const float odd = odd_of(f, r);
            float wt = 1.0f / (1.0f + e * e / (odd * odd));
            wt *= wt;
            memset(j, 0, sizeof j);
            const float per = 1.0f / (d * r->sd);
            j[TFIT_PARTS] = (foresee(&p, b, q->u + d, q->v, r->side, r->lm, r->cm) - g) * per;
            j[TFIT_PARTS + 1u] = (foresee(&p, b, q->u, q->v + d, r->side, r->lm, r->cm) - g) * per;
            if (r->side < TFIT_SIDES) {
                const uint8_t at = b->net->c_at[r->side];
                const float x = x_of(&p, r->lm) + p.x0, c = b_of(&p, r->cm) + p.b0;
                const float dx = (reflect(q->u, q->v, at, x + d, p.loss, c) - g) * per, dc = (reflect(q->u, q->v, at, x, p.loss, c + d) - g) * per;
                for (unsigned k = 0; k < b->n_l; k++) if (r->lm & (1u << k)) { j[P_L + k] = dx * (float)b->l_nh[k] * p.kx; j[P_LALL] += j[P_L + k]; }
                for (unsigned k = 0; k < b->n_c; k++) if (r->cm & (1u << k)) { j[P_C + k] = dc * (float)b->c_pf[k] * p.kb; j[P_CALL] += j[P_C + k]; }
                j[P_NH] = dx * (float)b->net->stray_nh * p.kx;
                j[P_PF] = dc * (float)b->net->stray_pf * p.kb;
                j[P_LOSS] = (reflect(q->u, q->v, at, x, p.loss + d, c) - g) * per / (float)b->net->q;
            }
            for (unsigned a = 0; a < TFIT_UNKNOWNS; a++) if (j[a] != 0.0f) {
                y[a] -= wt * j[a] * e;
                for (unsigned c = 0; c <= a; c++) AT(a, c) += wt * j[a] * j[c];
            }
        }
        for (unsigned k = 0; k < TFIT_PARTS; k++) { const float s = 1.0f / (part_sd(k) * part_sd(k)); AT(k, k) += s; y[k] -= s * q->part[k]; }
        for (unsigned k = 0; k < TFIT_UNKNOWNS; k++) AT(k, k) += damp * AT(k, k) + (k >= TFIT_PARTS ? 1.0f : 0.0f);
        /* h = its root times the root turned over; then y */
        for (unsigned a = 0; a < TFIT_UNKNOWNS; a++) {
            for (unsigned c = 0; c <= a; c++) {
                float s = AT(a, c);
                for (unsigned k = 0; k < c; k++) s -= AT(a, k) * AT(c, k);
                AT(a, c) = a == c ? sqrtf(s > 1e-9f ? s : 1e-9f) : s / AT(c, c);
            }
            for (unsigned k = 0; k < a; k++) y[a] -= AT(a, k) * y[k];
            y[a] /= AT(a, a);
        }
        for (unsigned a = TFIT_UNKNOWNS; a-- > 0; ) {
            for (unsigned k = a + 1u; k < TFIT_UNKNOWNS; k++) y[a] -= AT(k, a) * y[k];
            y[a] /= AT(a, a);
        }
        tfit_load_t t = *q;
        for (unsigned k = 0; k < TFIT_PARTS; k++) {
            const float most = 4.0f * part_sd(k);        /* a loss, a stray or a part under nothing is none */
            t.part[k] += y[k];
            if (t.part[k] > most) t.part[k] = most;
            if (t.part[k] < -most) t.part[k] = -most;
            if (t.part[k] < -0.9f) t.part[k] = -0.9f;
        }
        const float move = sqrtf(size2(y[TFIT_PARTS], y[TFIT_PARTS + 1u])), by = move > 0.3f ? 0.3f / move : 1.0f;
        t.u += by * y[TFIT_PARTS]; t.v += by * y[TFIT_PARTS + 1u];
        const float g = sqrtf(size2(t.u, t.v));
        if (g > EDGE) { t.u *= EDGE / g; t.v *= EDGE / g; }
        parts_of(&p, f, b, t.part);
        t.cost = cost_of(f, b, &t, &p);
        if (t.cost < q->cost) {
            const float less = q->cost - t.cost;
            *q = t; damp *= 0.2f;
            if (less < 0.02f) break;
        } else { damp *= 10.0f; parts_of(&p, f, b, q->part); if (move < 1e-3f) break; }
    }
}

/* the coils that may be open, and the ones that must be */
static void find_open(tfit_t *f, const tfit_bank_t *b)
{
    f->avoid = f->open = 0;
    for (unsigned i = 0; i < f->n; i++) {
        const tfit_read_t *r = &f->r[i];
        const uint8_t may = r->lm & (uint8_t)~f->good;
        if (r->side >= TFIT_SIDES || r->kind != TFIT_BACK || !may) continue;
        _Bool first = 0, all = 1;
        for (unsigned k = 0; k < f->n_load; k++) {
            if (k && f->load[k].cost > f->load[0].cost + 5.0f) continue;
            parts_t p;
            parts_of(&p, f, b, f->load[k].part);
            const _Bool cant = foresee(&p, b, f->load[k].u, f->load[k].v, r->side, r->lm, r->cm) < 0.85f;
            if (!k) first = cant;
            all &= cant;
        }
        if (first) f->avoid |= may;
        if (all && !(may & (may - 1u)) && f->n > 3u && f->well) f->open |= may;
    }
}

void tfit_solve(tfit_t *f, const tfit_bank_t *b)
{
    float grid[RADII][ANGLES], rad[RADII];
    parts_t p;
    const tfit_load_t was = f->load[0];
    const _Bool had = f->n_load != 0;
    const float none[TFIT_PARTS] = { 0 };
    unsigned nr = 0;
    /* the size of the load's own reflection: the bypass's reading, or all that it allows */
    float lo = 0.1f, hi = EDGE - 0.03f;
    for (unsigned i = 0; i < f->n; i++) if (f->r[i].side >= TFIT_SIDES) {
        if (f->r[i].kind == TFIT_NONE) continue;
        if (f->r[i].kind == TFIT_UNDER) hi = f->r[i].g; else if (f->r[i].kind == TFIT_BACK) lo = f->r[i].g; else lo = hi = f->r[i].g;
        if (lo > hi) lo = hi;
    }
    if (hi - lo < 0.02f) rad[nr++] = hi;
    else for (; nr < RADII; nr++) rad[nr] = lo + (hi - lo) * (float)nr / (float)(RADII - 1u);
    parts_of(&p, f, b, none);
    for (unsigned k = 0; k < ANGLES; k++) {
        const float a = 6.2831853f * (float)k / (float)ANGLES, cs = cosf(a), sn = sinf(a);
        for (unsigned i = 0; i < nr; i++) {
            float sum = 0;
            for (unsigned n = 0; n < f->n; n++) {
                const tfit_read_t *r = &f->r[n];
                const float e = miss(r, foresee(&p, b, rad[i] * cs, rad[i] * sn, r->side, r->lm, r->cm));
                sum += weigh(e * e / (r->sd * r->sd + 0.05f * 0.05f), odd_of(f, r));   /* the parts' spread and the grid's own steps */
            }
            grid[i][k] = sum;
        }
    }
    f->n_load = 0;
    for (unsigned n = 0; n < TFIT_LOADS; n++) {
        tfit_load_t q = { 0 };
        if (n == TFIT_LOADS - 1u && had) q = was;       /* where it stood, too */
        else {
            unsigned bi = 0, bk = 0;
            for (unsigned i = 0; i < nr; i++) for (unsigned k = 0; k < ANGLES; k++) if (grid[i][k] < grid[bi][bk]) { bi = i; bk = k; }
            if (grid[bi][bk] >= 1e8f) continue;
            const float a = 6.2831853f / (float)ANGLES;
            q.u = rad[bi] * cosf(a * (float)bk); q.v = rad[bi] * sinf(a * (float)bk);
            for (unsigned i = 0; i < nr; i++) for (unsigned k = 0; k < ANGLES; k++)
                if (size2(rad[i] * cosf(a * (float)k) - q.u, rad[i] * sinf(a * (float)k) - q.v) < 0.09f) grid[i][k] = 1e9f;
        }
        settle(f, b, &q);
        unsigned at = 0;
        _Bool same = 0;
        for (unsigned i = 0; i < f->n_load; i++) if (size2(f->load[i].u - q.u, f->load[i].v - q.v) < 0.0025f) {
            same = 1;
            if (q.cost < f->load[i].cost) f->load[i] = q;
        }
        if (same) continue;
        while (at < f->n_load && f->load[at].cost <= q.cost) at++;
        for (unsigned i = f->n_load; i > at; i--) f->load[i] = f->load[i - 1u];
        f->load[at] = q; f->n_load++;
    }
    for (unsigned i = 1; i < f->n_load; i++) for (unsigned k = i; k > 0 && f->load[k].cost < f->load[k - 1u].cost; k--) {
        const tfit_load_t t = f->load[k]; f->load[k] = f->load[k - 1u]; f->load[k - 1u] = t;
    }
    find_open(f, b);
}

_Bool tfit_fits(const tfit_t *f)
{
    return f->n_load && f->load[0].cost < 6.0f + 2.0f * (float)f->n;
}

float tfit_foresee(const tfit_t *f, const tfit_bank_t *b, uint8_t side, uint8_t lm, uint8_t cm)
{
    parts_t p;
    if (!f->n_load) return 1.0f;
    parts_of(&p, f, b, f->load[0].part);
    return foresee(&p, b, f->load[0].u, f->load[0].v, side, lm, cm);
}

int tfit_pick(const tfit_t *f, const tfit_bank_t *b, float *g)
{
    int at = -1;
    *g = 1.0f;
    for (unsigned i = 0; i < f->n; i++) {
        const tfit_read_t *r = &f->r[i];
        if (r->side >= TFIT_SIDES || r->kind == TFIT_NONE) continue;
        const float v = r->kind == TFIT_UNDER ? fminf(r->g, tfit_foresee(f, b, r->side, r->lm, r->cm)) : r->g;
        if (v < *g) { *g = v; at = (int)i; }
    }
    return at;
}

/* The set for one load. For each coil set the capacitance that cancels what is left, and on the other side for each capacitor
 * set the inductance: then the sets nearest to that. A set that stores more than it needs loses more and is touchier: of two
 * about as good, the smaller. step: every how many of the first bank's sets, for a rough answer */
static _Bool best_for(const tfit_t *f, const tfit_bank_t *b, const tfit_load_t *q, uint8_t avoid, unsigned step, tfit_set_t *s)
{
    parts_t p;
    float low = 1e9f;
    parts_of(&p, f, b, q->part);
    const cx_t n = { 1.0f + q->u, q->v }, d = { 1.0f - q->u, -q->v };
    for (uint8_t side = b->first; side < b->n_sides; side++) {
        const _Bool ant = b->net->c_at[side] == TFIT_C_ANTENNA;
        const unsigned n_out = ant ? b->n_cs : b->n_ls, n_in = ant ? b->n_ls : b->n_cs;
        const uint8_t *out = ant ? b->c_sort : b->l_sort, *in = ant ? b->l_sort : b->c_sort;
        if (b->net->c_at[side] == TFIT_C_UNKNOWN) continue;
        for (unsigned i = 0; i < n_out; i += step) {
            const uint8_t m = out[i];
            float want;
            if (ant) {          /* what is left to cancel: the reactance of the load with the capacitors across */
                const float c = b_of(&p, m) + p.b0;
                const cx_t e = { d.re - c * n.im, d.im + c * n.re };
                want = -(n.im * e.re - n.re * e.im) / (size2(e.re, e.im) + 1e-9f) - p.x0;
            } else {            /* the susceptance of the load with the coils before it */
                if (m & avoid) continue;
                const float x = x_of(&p, m) + p.x0;
                cx_t a = mul((cx_t){ x * p.loss, x }, d);
                a.re += n.re; a.im += n.im;
                want = -(d.im * a.re - d.re * a.im) / (size2(a.re, a.im) + 1e-9f) - p.b0;
            }
            unsigned lo = 0, hi = n_in;
            while (lo < hi) { const unsigned k = (lo + hi) / 2u; if ((ant ? x_of(&p, in[k]) : b_of(&p, in[k])) < want) lo = k + 1u; else hi = k; }
            for (unsigned k = lo ? lo - 1u : 0u; k <= lo && k < n_in; k++) {
                const uint8_t lm = ant ? in[k] : m, cm = ant ? m : in[k];
                if (lm & avoid) continue;
                const float x = x_of(&p, lm) + p.x0, c = b_of(&p, cm) + p.b0;
                const float g = reflect(q->u, q->v, b->net->c_at[side], x, p.loss, c), as = g + 0.01f * (x + c);
                if (as < low && !was_read(f, side, lm, cm)) { low = as; *s = (tfit_set_t){ side, lm, cm, g }; }
            }
        }
    }
    return low < 1e8f;
}

_Bool tfit_best(const tfit_t *f, const tfit_bank_t *b, tfit_set_t *s)
{
    if (!f->n_load || !best_for(f, b, &f->load[0], f->avoid, 1, s)) return 0;
    /* nothing good without the coils that may be open: with one of them in, which also tells whether it is that one */
    if (s->g > 0.3f) for (uint8_t left = f->avoid & (uint8_t)~f->open; left; left &= (uint8_t)(left - 1u)) {
        tfit_set_t one;
        if (best_for(f, b, &f->load[0], f->avoid & (uint8_t)~(left & (~left + 1u)), 3, &one) && one.g < s->g - 0.05f) *s = one;
    }
    return 1;
}

typedef struct { parts_t p[TFIT_LOADS]; float like[TFIT_LOADS]; unsigned n; } likely_t;
static void likely_of(likely_t *k, const tfit_t *f, const tfit_bank_t *b, float least)
{
    for (k->n = 0; k->n < f->n_load; k->n++) {
        k->like[k->n] = expf(0.5f * (f->load[0].cost - f->load[k->n].cost));
        if (k->like[k->n] < least) break;
        parts_of(&k->p[k->n], f, b, f->load[k->n].part);
    }
}

/* Which set tells the loads apart: one relay of each bank at most, or a load's own best set. The meter shows nothing under about
 * 0.4 at the power of the search, and little over 0.85, where the SWR trip counts too. A coil not read well yet may be open, and
 * then its set tells little; ask: that is what is wanted */
static float tell_of(const tfit_t *f, const tfit_bank_t *b, const likely_t *k, _Bool ask, tfit_set_t *s)
{
    const unsigned one = (b->n_l + 1u) * (b->n_c + 1u);
    float most = 0;
    for (uint8_t side = b->first; side < b->n_sides; side++) if (b->net->c_at[side] != TFIT_C_UNKNOWN)
        for (unsigned i = 0; i < one + (side == b->first ? k->n : 0u); i++) {
            tfit_set_t c = { side, (uint8_t)(1u << i / (b->n_c + 1u) >> 1), (uint8_t)(1u << i % (b->n_c + 1u) >> 1), 0 };
            if (i >= one && !best_for(f, b, &f->load[i - one], f->avoid, 3, &c)) continue;
            const uint8_t odd = c.lm & f->avoid;
            if ((odd && !ask) || (c.lm & f->open) || was_read(f, c.side, c.lm, c.cm)) continue;
            _Bool there = 0;
            for (unsigned n = 0; n < b->n_ls && !there; n++) there = b->l_sort[n] == c.lm;
            if (!there) continue;
            float g[TFIT_LOADS], tell = 0;
            for (unsigned n = 0; n < k->n; n++) {
                const float v = foresee(&k->p[n], b, f->load[n].u, f->load[n].v, c.side, c.lm, c.cm);
                g[n] = v < 0.38f ? 0.38f : v > 0.88f ? 0.88f : v;
                for (unsigned m = 0; m < n; m++) {
                    const float e = fabsf(g[n] - g[m]);
                    tell += k->like[n] * k->like[m] * (e > 0.25f ? 0.25f : e);
                }
            }
            if (odd && g[0] < 0.8f) tell += 0.05f + 0.1f * (0.8f - g[0]);
            for (uint8_t n = c.lm & (uint8_t)~f->good; n; n &= (uint8_t)(n - 1u)) tell *= 0.93f;
            if (i >= one) tell *= 1.3f;
            if (tell > most) { most = tell; *s = c; }
        }
    if (most > 0.0f) s->g = foresee(&k->p[0], b, f->load[0].u, f->load[0].v, s->side, s->lm, s->cm);
    return most;
}

_Bool tfit_next(const tfit_t *f, const tfit_bank_t *b, tfit_set_t *s, _Bool *sure)
{
    likely_t k;
    float other = 0, sum = 0;
    *sure = 1;
    if (!tfit_best(f, b, s)) return 0;
    likely_of(&k, f, b, LIKELY);
    for (unsigned n = 0; n < k.n; n++) {
        sum += k.like[n];
        if (foresee(&k.p[n], b, f->load[n].u, f->load[n].v, s->side, s->lm, s->cm) > s->g + 0.12f) other += k.like[n];
    }
    if (other < 0.2f * sum) return 1;
    *sure = tell_of(f, b, &k, 0, s) <= 0.0f;
    return 1;
}

_Bool tfit_hone(const tfit_t *f, const tfit_bank_t *b, tfit_set_t *s)
{
    parts_t p;
    float most = 0;
    if (!f->n_load) return 0;
    parts_of(&p, f, b, f->load[0].part);
    const float u = f->load[0].u, v = f->load[0].v, d = 0.03f;
    for (uint8_t side = b->first; side < b->n_sides; side++) if (b->net->c_at[side] != TFIT_C_UNKNOWN)
        for (unsigned i = 0; i < b->n_ls; i++) {
            const uint8_t lm = b->l_sort[i];
            if ((lm & (lm - 1u)) || (lm & (f->avoid | f->open))) continue;
            for (unsigned c = 0; c <= b->n_c; c++) {
                const uint8_t cm = (uint8_t)(1u << c >> 1);
                const float g = foresee(&p, b, u, v, side, lm, cm);
                if (g < 0.45f || g > 0.8f || was_read(f, side, lm, cm)) continue;
                const float a = foresee(&p, b, u + d, v, side, lm, cm) - g, e = foresee(&p, b, u, v + d, side, lm, cm) - g, m = a * a + e * e;
                if (m > most) { most = m; *s = (tfit_set_t){ side, lm, cm, g }; }
            }
        }
    return most > 0.0f;
}

_Bool tfit_tell(const tfit_t *f, const tfit_bank_t *b, tfit_set_t *s)
{
    likely_t k;
    likely_of(&k, f, b, 0.001f);
    return tell_of(f, b, &k, 1, s) > 0.004f;
}
