/* SPDX-License-Identifier: GPL-3.0-or-later
 * The slot engine, the feed and the decode list: see fx.h. The audio of the
 * last 19 s is kept by the decoder (fx_dec.h), so a slot is decoded while the
 * next one comes in. */
#include "fx.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "ft8/message.h"
#include "fx_msg.h"
#include "fx_dec.h"

#define FIR_MAX 49
#define HASH_N  64
#define KEPT_LATE 23                        /* the kept audio runs 23 of its samples behind the feed: the filter's middle */
/* a decode starts here in its slot: every frame up to 0.5 s late (FT4 0.4 s) is in; the second pass waits for the rest */
#define EARLY_FT8 13700u
#define EARLY_FT4 6000u

uint32_t fx_period_ms(enum fx_mode m) { return m == FX_FT4 ? 7500u : 15000u; }

int64_t fx_slot_of(enum fx_mode m, int64_t utc_ms)
{
    int64_t p = fx_period_ms(m);
    return utc_ms >= 0 ? utc_ms / p : -((-utc_ms + p - 1) / p);
}

int32_t fx_ms_into(enum fx_mode m, int64_t utc_ms)
{
    return (int32_t)(utc_ms - fx_slot_of(m, utc_ms) * (int64_t)fx_period_ms(m));
}

void fx_cfg_default(struct fx_cfg *c, enum fx_mode m, uint32_t in_rate)
{
    memset(c, 0, sizeof *c);
    c->mode = m;
    c->in_rate = in_rate;
    c->f_min = 200;
    c->f_max = 3000;
    c->max_candidates = 160;
    c->ldpc_iters = 20;
    c->min_score = 17;
    c->osd = 1;
    c->passes = 4;
}

struct fx_hash { char call[12]; uint32_t n22; };

struct fx {
    struct arena *a;
    struct fx_cfg cfg;
    uint8_t owner;
    int32_t period, early;       /* samples a slot; the ones its decode starts with */
    /* the feed to 12 kHz */
    int dec, ntaps, hpos, phase;
    float taps[FIR_MAX], hist[FIR_MAX];
    /* the stream */
    bool synced;
    int64_t cur_slot;
    int32_t pos, first;          /* 12 kHz samples into cur_slot; where its audio began */
    int64_t done_slot;           /* the last slot whose audio was taken */
    /* the decoder */
    struct fxd *d;
    bool ready, started, hold, part, hurry;
    int64_t dec_slot;            /* the slot being decoded, and the list's */
    struct fx_decode *list;
    ftx_message_t *seen;         /* payloads of the list, to drop duplicates */
    int nlist, gone;             /* gone: the place of the line this step dropped, or -1 */
    char keep_call[FX_CALL_LEN], keep_text[FX_TEXT_LEN];
    uint32_t keep_n22;               /* our own call's hash: a crowded band can't push it out of the table */
    struct fx_hash their;            /* nor the station's being worked */
    bool cut;                    /* TX cut cut_slot: what is left of it is dropped */
    int64_t cut_slot;
    struct fx_hash *hash;
    int hash_next;
    /* the poll */
    int64_t poll_slot;
    bool poll_started;
    struct fx_stats st;
    struct fx_tx *tx;
};

/* ft8_lib's hash callbacks carry no context: the open engine's table */
static struct fx *g_open;

static bool hash_lookup(ftx_callsign_hash_type_t type, uint32_t h, char *call)
{
    if (!g_open) return false;
    int shift = type == FTX_CALLSIGN_HASH_22_BITS ? 0 : type == FTX_CALLSIGN_HASH_12_BITS ? 10 : 12;
    if (g_open->keep_call[0] && (g_open->keep_n22 >> shift) == h) { memcpy(call, g_open->keep_call, sizeof g_open->hash[0].call); return true; }
    for (int i = -1; i < HASH_N; i++) {
        const struct fx_hash *x = i < 0 ? &g_open->their : &g_open->hash[i];
        if (x->call[0] && (x->n22 >> shift) == h) { memcpy(call, x->call, sizeof x->call); return true; }
    }
    return false;
}

static void hash_save(const char *call, uint32_t n22)
{
    if (!g_open) return;
    for (int i = 0; i < HASH_N; i++)
        if (g_open->hash[i].n22 == n22 && strcmp(g_open->hash[i].call, call) == 0) return;
    struct fx_hash *x = &g_open->hash[g_open->hash_next];
    g_open->hash_next = (g_open->hash_next + 1) % HASH_N;
    snprintf(x->call, sizeof x->call, "%s", call);
    x->n22 = n22;
}

static ftx_callsign_hash_interface_t hash_if = { hash_lookup, hash_save };

#define TAKE(p, n, al) do { (p) = arena_take(a, owner, (n), (al)); if (!(p)) goto full; } while (0)

struct fx *fx_open(struct arena *a, const struct fx_cfg *c, enum arena_rc *rc)
{
    uint8_t owner = c->mode == FX_FT4 ? ARENA_FT4 : ARENA_FT8;
    uint32_t d = c->in_rate / FX_RATE;
    if (c->in_rate % FX_RATE || !(d == 1 || d == 2 || d == 4) || c->f_max <= c->f_min || c->f_max > 5000) {
        *rc = ARENA_TOO_SMALL; return NULL;
    }
    *rc = arena_claim(a, owner);
    if (*rc != ARENA_OK) return NULL;
    struct fx *e;
    TAKE(e, sizeof *e, 8);
    memset(e, 0, sizeof *e);
    e->a = a; e->cfg = *c; e->owner = owner;
    e->period = (int32_t)(fx_period_ms(c->mode) * (FX_RATE / 1000u));
    e->early = (int32_t)((c->mode == FX_FT4 ? EARLY_FT4 : EARLY_FT8) * (FX_RATE / 1000u));

    /* the feed: a low pass at 5 kHz, down by 8 kHz (3 kHz is all the decoder keeps), then every d-th sample */
    e->dec = (int)d;
    e->ntaps = d == 1 ? 1 : 12 * (int)d + 1;
    if (d == 1) e->taps[0] = 1.0f;
    else fxd_lowpass(e->taps, e->ntaps, 5000.0f / (float)c->in_rate);

    const struct fxd_cfg dc = { .ft4 = c->mode == FX_FT4, .f_min = c->f_min, .f_max = c->f_max, .cands = c->max_candidates,
                                .min_score = 0.1f * (float)c->min_score, .iters = c->ldpc_iters, .osd = c->osd,
                                .passes = c->passes };
    TAKE(e->list, sizeof(struct fx_decode) * FX_MAX_DECODES, 8);
    TAKE(e->seen, sizeof(ftx_message_t) * FX_MAX_DECODES, 4);
    TAKE(e->hash, sizeof(struct fx_hash) * HASH_N, 4);
    memset(e->hash, 0, sizeof(struct fx_hash) * HASH_N);
    TAKE(e->tx, sizeof(struct fx_tx), 4);
    e->d = fxd_open(a, owner, &dc);
    if (!e->d) goto full;
    e->done_slot = e->dec_slot = INT64_MIN;
    e->gone = -1;
    g_open = e;
    return e;
full:
    arena_release(a, owner);
    *rc = ARENA_TOO_SMALL;
    return NULL;
}

enum arena_rc fx_close(struct fx *e)
{
    if (g_open == e) g_open = NULL;
    return arena_release(e->a, e->owner);
}

void fx_set_offset(struct fx *e, int64_t offset_ms) { e->cfg.offset_ms = offset_ms; }

/* A cut drops the slot TX keyed in, and the one before it when the audio is still a little behind the clock. It
 * doesn't reach further back: when the clock is put back the slots start again below a cut from before it, and those
 * must decode. Midnight UTC is no such step: the offset's days are added back and the slots count on. */
#define CUT_BACK 2
static bool cut_covers(const struct fx *e, int64_t slot)
{
    return e->cut && slot <= e->cut_slot && e->cut_slot - slot < CUT_BACK;
}

/* cur_slot's audio is in as far as a decode needs to start */
static void slot_in(struct fx *e)
{
    if (cut_covers(e, e->cur_slot)) return;                  /* TX cut this slot: not decoded late */
    e->done_slot = e->cur_slot;
    e->st.slots++;
    if ((int64_t)e->first * 1000 / FX_RATE > FX_LATE_MS) { e->st.late_slots++; return; }
    if (e->ready) e->st.lost_slots++;                        /* a whole slot long nobody ran the last one's decode to its end */
    e->ready = true;
    e->started = e->hold = e->part = e->hurry = false;
    e->dec_slot = e->cur_slot;
    fxd_start(e->d, e->pos / 4 - KEPT_LATE);
}

static void push12(struct fx *e, float y)
{
    fxd_put(e->d, y);
    e->pos++;
    if (e->pos >= e->early && e->done_slot != e->cur_slot) slot_in(e);
    if (e->pos >= e->period) { e->pos = 0; e->first = 0; e->cur_slot++; }
}

void fx_feed(struct fx *e, const float *x, uint32_t n, int64_t t_ms)
{
    int64_t utc = t_ms + e->cfg.offset_ms;
    int64_t slot = fx_slot_of(e->cfg.mode, utc);
    int32_t tpos = fx_ms_into(e->cfg.mode, utc) * (int32_t)(FX_RATE / 1000u);
    int64_t got = slot * e->period + tpos, want = e->cur_slot * e->period + e->pos;
    if (!e->synced || got - want > FX_RATE / 50 || want - got > FX_RATE / 50) {   /* off by 20 ms: follow the clock */
        if (e->synced) e->st.resyncs++;
        if (e->synced && got > want) fxd_gap(e->d, got - want > (1 << 22) ? 1 << 20 : (int)(got - want) / 4);              /* what was missed is silence */
        if (!e->synced || slot != e->cur_slot || (got > want && e->pos - e->first < (int32_t)FX_RATE)) e->first = tpos;   /* no audio of this slot to speak of yet */
        e->synced = true; e->cur_slot = slot; e->pos = tpos;
    }
    for (uint32_t i = 0; i < n; i++) {
        if (e->dec == 1) { push12(e, x[i]); continue; }
        e->hist[e->hpos] = x[i];
        e->hpos = (e->hpos + 1) % e->ntaps;
        if (++e->phase < e->dec) continue;
        e->phase = 0;
        float acc = 0.0f;
        for (int k = 0, h = e->hpos; k < e->ntaps; k++, h = (h + 1) % e->ntaps) acc += e->taps[k] * e->hist[h];
        push12(e, acc);
    }
}

void fx_cut(struct fx *e, int64_t t_ms)
{
    const int64_t s = fx_slot_of(e->cfg.mode, t_ms + e->cfg.offset_ms);
    if (e->synced && e->pos > e->first && e->done_slot != e->cur_slot && !cut_covers(e, e->cur_slot)) e->st.cut_slots++;
    if (e->ready && e->started) e->hurry = true;             /* its list as far as it got */
    if (!cut_covers(e, s)) { e->cut = true; e->cut_slot = s; }
}

/* between passes: the slot's end is still to come */
static bool waits(const struct fx *e) { return e->cur_slot == e->dec_slot && e->pos < e->period; }

int fx_poll(struct fx *e, int64_t t_ms, int64_t *slot)
{
    int ev = 0;
    int64_t s = fx_slot_of(e->cfg.mode, t_ms + e->cfg.offset_ms);
    if (!e->poll_started || s != e->poll_slot) { e->poll_started = true; e->poll_slot = s; ev |= FX_EV_SLOT; }
    if (slot) *slot = s;
    if (e->hold && !waits(e)) e->hold = false;
    if (e->ready && (!e->hold || e->hurry)) ev |= FX_EV_DECODE;
    return ev;
}

static bool is_grid(const char *s)
{
    return strlen(s) == 4 && s[0] >= 'A' && s[0] <= 'R' && s[1] >= 'A' && s[1] <= 'R'
        && s[2] >= '0' && s[2] <= '9' && s[3] >= '0' && s[3] <= '9' && strcmp(s, "RR73") != 0;
}

static bool is_report(const char *s, int8_t *r)
{
    if ((s[0] != '+' && s[0] != '-') || s[1] < '0' || s[1] > '9' || s[2] < '0' || s[2] > '9' || s[3]) return false;
    int v = (s[1] - '0') * 10 + (s[2] - '0');
    *r = (int8_t)(s[0] == '-' ? -v : v);
    return true;
}

static void classify(struct fx_decode *d)
{
    char x[FX_EXTRA_LEN];
    int j = 0;
    for (int i = 0; d->extra[i] && j < FX_EXTRA_LEN - 1; i++) if (d->extra[i] != ' ') x[j++] = d->extra[i];
    x[j] = 0;
    d->kind = FX_K_OTHER;
    if (!d->call_de[0]) return;
    if (strncmp(d->call_to, "CQ", 2) == 0) {
        d->kind = FX_K_CQ;
        if (is_grid(x)) memcpy(d->grid, x, 5);
    } else if (!x[0]) d->kind = FX_K_CALL;
    else if (!strcmp(x, "RRR")) d->kind = FX_K_RRR;
    else if (!strcmp(x, "RR73")) d->kind = FX_K_RR73;
    else if (!strcmp(x, "73")) d->kind = FX_K_73;
    else if (is_grid(x)) { d->kind = FX_K_GRID; memcpy(d->grid, x, 5); }
    else if (x[0] == 'R' && is_grid(x + 1)) { d->kind = FX_K_GRID; memcpy(d->grid, x + 1, 5); }
    else if (is_report(x, &d->report)) d->kind = FX_K_REPORT;
    else if (x[0] == 'R' && is_report(x + 1, &d->report)) d->kind = FX_K_RREPORT;
}

/* the list line's fields from a message */
static int fill_fields(const ftx_message_t *m, struct fx_decode *d)
{
    memset(d, 0, sizeof *d);
    ftx_message_offsets_t offs;
    ftx_field_t types[FTX_MAX_MESSAGE_FIELDS];
    if (ftx_message_decode(m, &hash_if, d->text, &offs) != FTX_MESSAGE_RC_OK) return -1;
    char to[20] = "", de[20] = "", ex[20] = "";
    ftx_message_type_t ty = ftx_message_get_type(m);
    if ((ty == FTX_MESSAGE_TYPE_STANDARD && ftx_message_decode_std(m, &hash_if, to, de, ex, types) == FTX_MESSAGE_RC_OK)
        || (ty == FTX_MESSAGE_TYPE_NONSTD_CALL && ftx_message_decode_nonstd(m, &hash_if, to, de, ex, types) == FTX_MESSAGE_RC_OK)) {
        snprintf(d->call_to, FX_CALL_LEN, "%.13s", to);
        snprintf(d->call_de, FX_CALL_LEN, "%.13s", de);
        snprintf(d->extra, FX_EXTRA_LEN, "%.19s", ex);
    }
    classify(d);
    return 0;
}

int fx_parse(const char *text, struct fx_decode *d)
{
    ftx_message_t m;
    if (fx_msg_encode(&m, &hash_if, text) != FTX_MESSAGE_RC_OK) return -1;
    return fill_fields(&m, d);
}

/* a line a full list keeps: sent to our call (a hashed one is shown in brackets), or the picked one */
static bool kept(const struct fx *e, const struct fx_decode *d)
{
    const size_t n = strlen(e->keep_call);
    const char *const to = d->call_to + (d->call_to[0] == '<');
    return (n && !strncmp(to, e->keep_call, n) && (!to[n] || to[n] == '>')) || (e->keep_text[0] && !strcmp(d->text, e->keep_text));
}

/* a decode from the audio: into the list unless it's there. True when it is to be taken out of the audio */
static bool list_hit(struct fx *e, const struct fxd_hit *h)
{
    for (int j = 0; j < e->nlist; j++) if (!memcmp(e->seen[j].payload, h->payload, sizeof h->payload)) return false;
    ftx_message_t m;
    ftx_message_init(&m);
    memcpy(m.payload, h->payload, sizeof h->payload);
    struct fx_decode x, *const d = &x;
    if (fill_fields(&m, d)) return false;
    d->hz = (uint16_t)(h->hz < 0.0f ? 0.0f : h->hz + 0.5f);
    d->dt_cs = (int16_t)lrintf((h->t - 0.5f) * 100.0f);
    d->snr = (int8_t)(h->snr < -30.0f ? -30 : h->snr > 49.0f ? 49 : lrintf(h->snr));
    d->slot = e->dec_slot;
    if (e->nlist == FX_MAX_DECODES) {                        /* full: the weakest goes, if this one is stronger or must be in */
        int w = -1;
        for (int i = 0; i < e->nlist; i++) if (!kept(e, &e->list[i]) && (w < 0 || e->list[i].snr <= e->list[w].snr)) w = i;
        if (w < 0 || (!kept(e, d) && d->snr <= e->list[w].snr)) return true;
        e->nlist--;
        memmove(&e->list[w], &e->list[w + 1], sizeof e->list[0] * (size_t)(e->nlist - w));
        memmove(&e->seen[w], &e->seen[w + 1], sizeof e->seen[0] * (size_t)(e->nlist - w));
        e->gone = w;
    }
    e->list[e->nlist] = *d;
    e->seen[e->nlist++] = m;
    return true;
}

static int decode_steps(struct fx *e, int steps, bool whole)
{
    e->gone = -1;
    if (!e->ready) return -1;
    g_open = e;
    if (!e->started) { e->started = true; e->nlist = 0; }
    if (e->hold && !whole && !e->hurry && waits(e)) return FX_DECODE_MORE;
    e->hold = false;
    for (; steps > 0 && !e->hurry; steps--) {
        /* a reply waits for the list period / 20 into the slot, no longer: 30 ms before that, what there is, the strongest first */
        if (e->cfg.parts && !e->part && !waits(e) && e->pos >= e->period / 20 - (int32_t)(FX_RATE / 1000u) * 30) { e->part = true; return FX_DECODE_PART; }
        const enum fxd_rc r = fxd_step(e->d);
        if (r == FXD_HIT) fxd_take(e->d, list_hit(e, fxd_hit(e->d)));
        else if (r == FXD_PASS) {
            e->hold = true;
            if (e->cfg.parts && !e->part) { e->part = true; return FX_DECODE_PART; }
            if (!whole && waits(e)) return FX_DECODE_MORE;
        } else if (r == FXD_DONE) break;
    }
    if (steps == 0) return FX_DECODE_MORE;
    e->ready = false;
    e->hurry = false;
    e->st.decoded_slots++;
    return e->nlist;
}

int fx_decode_step(struct fx *e, int steps) { return decode_steps(e, steps, false); }

int fx_decode(struct fx *e)
{
    int r;
    while ((r = decode_steps(e, 1 << 30, true)) == FX_DECODE_MORE || r == FX_DECODE_PART) {}
    return r;
}

void fx_keep(struct fx *e, const char *call, const char *picked)
{
    if (strcmp(e->keep_call, call ? call : "") != 0) {
        snprintf(e->keep_call, sizeof e->keep_call, "%.11s", call ? call : "");
        e->keep_n22 = fx_msg_hash22(e->keep_call);
    }
    snprintf(e->keep_text, sizeof e->keep_text, "%s", picked ? picked : "");
}

void fx_keep_their(struct fx *e, const char *call)
{
    if (!strcmp(e->their.call, call)) return;
    snprintf(e->their.call, sizeof e->their.call, "%.11s", call);
    e->their.n22 = fx_msg_hash22(e->their.call);
}

int fx_list_gone(const struct fx *e) { return e->gone; }

int64_t fx_list_slot(const struct fx *e) { return e->dec_slot; }

const struct fx_decode *fx_list(const struct fx *e, int *n) { *n = e->nlist; return e->list; }
struct fx_tx *fx_txbuf(struct fx *e) { return e->tx; }

void fx_stats(const struct fx *e, struct fx_stats *s)
{
    *s = e->st;
    s->arena_used = e->a->used;
    struct fxd_count c;
    fxd_counts(e->d, &c);
    s->cands = c.cands; s->synced = c.synced; s->bp = c.bp; s->osd = c.osd; s->subtracted = c.subtracted;
}
