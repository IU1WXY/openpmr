/* SPDX-License-Identifier: GPL-3.0-or-later
 * sbflip: the sideband mirror (sbflip.h). */
#include "sbflip.h"
#include <math.h>
#include <string.h>

#define SBF_PI 3.14159265358979f

bool sbflip_init(struct sbflip *s, uint32_t rate)
{
    memset(s, 0, sizeof *s);
    if (rate != 12000u && rate != 24000u) return false;
    s->rate = rate;
    s->n = (uint16_t)(rate / 100u + 1u);
    s->per = (uint16_t)(rate / SBF_SPAN_HZ);
    for (uint16_t k = 0; k < s->per; k++) s->mix[k] = 2.0f * cosf(2.0f * SBF_PI * (float)k / (float)s->per);
    const float fc = (float)SBF_SPAN_HZ / (float)rate;   /* cycles a sample */
    const int m = (int)s->n - 1;
    float sum = 0.0f;
    for (int i = 0; i <= m; i++) {
        const float t = (float)i - 0.5f * (float)m;
        const float sinc = t == 0.0f ? 2.0f * fc : sinf(2.0f * SBF_PI * fc * t) / (SBF_PI * t);
        const float w = 0.42f - 0.5f * cosf(2.0f * SBF_PI * (float)i / (float)m) + 0.08f * cosf(4.0f * SBF_PI * (float)i / (float)m);
        s->h[i] = sinc * w;
        sum += s->h[i];
    }
    for (int i = 0; i <= m; i++) s->h[i] /= sum;
    return true;
}

void sbflip_reset(struct sbflip *s)
{
    memset(s->d1, 0, sizeof s->d1);
    memset(s->d2, 0, sizeof s->d2);
    s->pos = 0;
    s->ph = 0;
}

/* the newest sample at d[pos] and d[pos + n]; d[pos .. pos + n - 1] newest first */
static float fir(const float *h, float *d, uint16_t n, uint16_t pos, float x)
{
    d[pos] = d[pos + n] = x;
    const float *p = d + pos;
    float acc = 0.0f;
    for (uint16_t i = 0; i < n / 2u; i++) acc += h[i] * (p[i] + p[n - 1u - i]);   /* symmetric taps */
    return acc + h[n / 2u] * p[n / 2u];
}

void sbflip_run(struct sbflip *s, float *x, uint32_t n)
{
    if (!s->n) return;
    for (uint32_t i = 0; i < n; i++) {
        s->pos = s->pos ? (uint16_t)(s->pos - 1u) : (uint16_t)(s->n - 1u);
        const float a = fir(s->h, s->d1, s->n, s->pos, x[i]) * s->mix[s->ph];
        s->ph = (uint16_t)(s->ph + 1u == s->per ? 0u : s->ph + 1u);
        x[i] = fir(s->h, s->d2, s->n, s->pos, a);
    }
}
