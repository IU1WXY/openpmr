/* window-guard: the drive windows on 17 and 12 m (wattset/drivewin.c), over the real drive rule and watts table. */
#include <stdio.h>
#include <string.h>
#include "drivewin.h"
#include "eepromcal.h"
#include "wattstab.h"

static int failures, checks;
#define CHECK(c) do { checks++; if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)
#define PMR EEPROMCAL_MODEL_PMR171

static int same(float a, float b) { return memcmp(&a, &b, sizeof a) == 0; }
static float step(unsigned s) { return 45.0f / 100.0f * 0.55f * (float)s / 25.0f; }     /* the radio read: 0.0099 a step on 17 and 12 m */

static void table(void)
{
    static const uint32_t in[] = { 18068000u, 18100000u, 18168000u, 24890000u, 24940000u, 24990000u };
    static const uint32_t out[] = { 1800000u, 3500000u, 5351500u, 7000000u, 10100000u, 14000000u, 18067999u, 18168001u,
                                    21000000u, 21200000u, 24889999u, 24990001u, 27185000u, 28000000u, 28500000u, 29700000u,
                                    50100000u, 145000000u, 433000000u };
    for (unsigned m = 0; m < 16u; m++)
        for (unsigned a = 0; a < 8u; a++)
            for (unsigned rg = 0; rg < 4u; rg++) {
                for (unsigned i = 0; i < sizeof in / sizeof in[0]; i++)
                    CHECK((dwin_row((uint8_t)m, (uint8_t)a, (uint8_t)rg, in[i]) != NULL) == (m == PMR && a == 2u && rg == 1u));
                for (unsigned i = 0; i < sizeof out / sizeof out[0]; i++)
                    CHECK(dwin_row((uint8_t)m, (uint8_t)a, (uint8_t)rg, out[i]) == NULL);
            }
    CHECK(dwin_row(PMR, 0xFFu, 1u, 18100000u) == NULL && dwin_row(PMR, 2u, 0xFFu, 18100000u) == NULL);  /* not known: no row */
    for (float d = -0.1f; d < 1.2f; d += 0.00037f)
        CHECK(same(dwin_drive(NULL, 0u, 0u, d), d));
}

static void steps(void)
{
    const dwin_row_t *r17 = dwin_row(PMR, 2u, 1u, 18100000u), *r12 = dwin_row(PMR, 2u, 1u, 24940000u);
    static const uint16_t v[] = { 0u, 900u, 1199u, 1200u, 1280u, 1320u };
    for (unsigned i = 0; i < sizeof v / sizeof v[0]; i++)
        for (unsigned s = 1; s <= 30u; s++) {
            const float d = step(s), a = dwin_drive(r17, 0u, v[i], d), b = dwin_drive(r12, 0u, v[i], d);
            CHECK(s == 9u || s == 10u ? same(a, 0.0792f) : same(a, d));     /* 17 m: 9 and 10 go to 8's drive */
            CHECK(s == 9u ? same(b, 0.0792f) : same(b, d));                 /* 12 m: 9 alone */
        }
    /* the supply: over the row's, never at it; the other band's row at 13.8 V */
    CHECK(same(dwin_drive(r17, 0u, 1321u, step(9)), step(9)) && !same(dwin_drive(r17, 0u, 1320u, step(9)), step(9)));
    CHECK(same(dwin_drive(r12, 0u, 1381u, step(9)), step(9)) && !same(dwin_drive(r12, 0u, 1380u, step(9)), step(9)));
    /* every drive: never up, never left inside, outside to the bit; the dead zone under 0.0792 as it is */
    for (unsigned k = 1; k < 30000u; k++) {
        const float d = (float)k / 100000.0f, a = dwin_drive(r17, 0u, 0u, d), b = dwin_drive(r12, 0u, 1200u, d);
        CHECK(a <= d && b <= d);
        CHECK(k <= 7920u || k >= 10886u ? same(a, d) : k >= 10884u || a <= 0.07925f);
        CHECK(k <= 7920u || k >= 9896u ? same(b, d) : k >= 9894u || b <= 0.07925f);
    }
    /* the lower edge gives real watts at the lowest supply read, by the bench table: 0.34 and 0.30 W, not the 10-20 mW */
    const wattstab_key_t k17 = { PMR, 2u, 1u, 6u }, k12 = { PMR, 2u, 1u, 8u };
    const float w17 = wattstab_watts(k17, PWRTAB_K_CW, 12.0f, 0.0792f / step(1)), w12 = wattstab_watts(k12, PWRTAB_K_CW, 12.0f, 0.0792f / step(1));
    CHECK(w17 > 0.32f && w17 < 0.36f && w12 > 0.28f && w12 < 0.32f);
}

static void bias(void)
{
    const dwin_row_t *r17 = dwin_row(PMR, 2u, 1u, 18100000u), *r12 = dwin_row(PMR, 2u, 1u, 24940000u);
    for (unsigned p = 0; p <= 100u; p++) {
        CHECK(same(dwin_drive(r17, (uint8_t)p, 1200u, step(9)), p == 100u ? step(9) : 0.0792f));    /* dropped at full, at 12.0 V or over */
        CHECK(same(dwin_drive(r17, (uint8_t)p, 0u, step(9)), 0.0792f));                             /* not from the first drive: supply not known */
        CHECK(same(dwin_drive(r17, (uint8_t)p, 1199u, step(9)), 0.0792f));                          /* never under 12.0 V, where nothing was read */
        CHECK(same(dwin_drive(r12, (uint8_t)p, 1200u, step(9)), 0.0792f));                          /* 12 m: not read with more bias */
    }
    /* a row moved by more bias: the moved window acts, the old one doesn't, each with its own supply */
    static const dwin_row_t mv = { PMR, 2u, 1u, 1u, 2u, { 792u, 1089u, 1320u }, 30u, { 600u, 810u, 1300u } };
    CHECK(same(dwin_drive(&mv, 30u, 1250u, step(8)), 0.06f) && same(dwin_drive(&mv, 30u, 1250u, step(9)), step(9)));
    CHECK(same(dwin_drive(&mv, 29u, 1250u, step(8)), step(8)) && same(dwin_drive(&mv, 29u, 1250u, step(9)), 0.0792f));
    CHECK(same(dwin_drive(&mv, 30u, 1301u, step(8)), step(8)));
}

/* one key-up on 17 m at step 9's drive, supply read by read; the factor after each */
static float run(dwin_key_t *k, float now, float set, uint32_t v)
{
    const dwin_row_t *r = dwin_row(PMR, 2u, 1u, 18100000u);
    dwin_read(k, v);
    return dwin_after(k, now, dwin_drive(r, 0u, dwin_supply(k), set));
}

static void key_up(void)
{
    dwin_key_t k;
    const float set = step(9), lo = 0.0792f;
    memset(&k, 0xFF, sizeof k);                 /* whatever the last key-up left */
    dwin_note(&k, 0, set, lo, 0.3f);
    CHECK(dwin_supply(&k) == 0u);
    float f = lo;
    for (unsigned i = 0; i < 3u; i++) { f = run(&k, f, set, 1380u); CHECK(same(f, lo)); }
    f = run(&k, f, set, 1380u); CHECK(same(f, set));        /* four reads over 13.2 V: what was set, no more */
    f = run(&k, f, set, 1320u); CHECK(same(f, lo));         /* one at 13.2 V: the edge at once */
    for (unsigned i = 0; i < 20u; i++) { f = run(&k, f, set, 1400u); CHECK(same(f, lo)); }   /* and to the unkey: no pumping */

    dwin_note(&k, 0, set, lo, lo);              /* the next key-up starts afresh */
    CHECK(dwin_supply(&k) == 0u && !k.fell && !k.lifted);
    f = lo;
    for (unsigned i = 0; i < 40u; i++) { f = run(&k, f, set, i % 4u == 3u ? 1319u : 1400u); CHECK(same(f, lo)); }     /* one low read in four */

    dwin_note(&k, 0, set, lo, lo);              /* a protection or a cap put less there: never given back */
    f = 0.05f;
    for (unsigned i = 0; i < 9u; i++) { f = run(&k, f, set, 1400u); CHECK(same(f, 0.05f)); }

    dwin_note(&k, 0, set, lo, lo);              /* keyed, a recall of more power may not raise it: nor does the supply */
    dwin_note(&k, 1, step(10), lo, lo);
    f = lo;
    for (unsigned i = 0; i < 4u; i++) f = run(&k, f, step(10), 1400u);
    CHECK(same(f, set));
    dwin_note(&k, 0, step(8), step(8), step(8));    /* set at the edge itself, then the same recall */
    dwin_note(&k, 1, step(10), lo, lo);
    f = lo;
    for (unsigned i = 0; i < 9u; i++) f = run(&k, f, step(10), 1400u);
    CHECK(same(f, lo));

    dwin_note(&k, 0, step(12), step(12), 0.0f);     /* outside the window: nothing taken, nothing given */
    f = step(12);
    for (unsigned i = 0; i < 9u; i++) { f = run(&k, f, step(12), 1400u); CHECK(same(f, step(12))); }
}

int main(void)
{
    table();
    steps();
    bias();
    key_up();
    printf("drivewin: %d checks, %d failures\n", checks, failures);
    return failures != 0;
}
