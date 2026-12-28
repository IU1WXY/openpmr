/* SPDX-License-Identifier: GPL-3.0-or-later
 * preamp-row: the Preamp row, the RF and IF panel's Preamp A/B and CAT 0x17 are one value, whichever sets it, and B
 * brings RF gain to 48 or less in all three. The glue's own text, cut out by the Makefile: pmr171_cat_glue.c (glue_rx_ctl's
 * two cases, glue_set_level, RxGet, RxSet), pmr171_uiapps_glue.c (the rows' get and set, rx_rows_poll) and
 * pmr171_uikeys_glue.c (rx_follow_poll). */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "rxpanel.h"
#include "settings.h"
#include "uikeys.h"

static int checks, fails;
#define CHECK(c) do { checks++; if (!(c)) { fails++; printf("FAIL preamp:%d %s\n", __LINE__, #c); } } while (0)

static uint8_t pmr171_rfg = 54, pmr171_ab;   /* the glue's defaults */
static int words;                            /* gain words sent to the PLL */
static void Pmr171Pll_SetGain(uint8_t g) { pmr171_rfg = g > 100 ? 100 : g; words++; }
static const rxp_row_t *rx_row(void) { return rxp_row(0, RXP_ANY); }

static void glue_rx_ctl(rxp_ctl_t c, int32_t f)
{
    switch (c) {
#include CTL_CASES
    default: break;
    }
}
static int32_t Pmr171Cat_RxGet(int c)
{
    switch (c) {
#include GET_CASES
    default: return 0;
    }
}
#include CAT_FNS   /* Pmr171Cat_RxSet, and glue_set_level up to its receive levels */

static int32_t row_get(void *ctx, unsigned row)
{
    (void)ctx;
    switch (row) {
#include ROW_GET
    default: return -1;
    }
}
static void row_set(unsigned row, int32_t v)
{
    v = st_clamp(row, v);
    switch (row) {
#include ROW_SET
    default: break;
    }
}

/* the open panel */
static uk_state_t st;
static int list_drawn;
static struct { bool menu_mode; } ts;
static int panel_drawn;   /* bit i: row i drawn */
static void draw_panel(int i) { panel_drawn |= 1 << i; }
#include FOLLOW_FN

/* the open Settings page, scrolled anywhere: sp_row draws only what is on the screen */
static unsigned sp_n;
static uint16_t sp_idx[ST_ROWS];
static int page_pre, page_rfg, page_other;
static void sp_row(unsigned i)
{
    if (sp_idx[i] == ST_R_PREAMP) page_pre++;
    else if (sp_idx[i] == ST_R_RF_GAIN) page_rfg++;
    else page_other++;
}
#include PAGE_FN

static int panel_row(int ctl)
{
    const uk_panel_t *p = uk_panel(UK_P_RF);
    for (int i = 0; i < p->nrows; i++)
        if (p->row[i].src == UK_SRC_RX && p->row[i].ctl == ctl)
            return i;
    return -1;
}

/* every reader agrees: the panel (open, after its poll), CAT's 0x2E byte and the row */
static void same(int32_t ab, int32_t rfg)
{
    rx_follow_poll();
    CHECK(row_get(NULL, ST_R_PREAMP) == ab && row_get(NULL, ST_R_RF_GAIN) == rfg);
    CHECK(st.val[UK_P_RF][panel_row(RXP_AMP)] == ab && st.val[UK_P_RF][panel_row(RXP_RFG)] == rfg);
    CHECK(rxp_param_byte(rx_row(), RXP_AMP, pmr171_ab, pmr171_ab) == ab);
    CHECK(rxp_param_byte(rx_row(), RXP_RFG, pmr171_ab, pmr171_rfg) == rfg);
}

int main(void)
{
    char a[ST_OPT_W + 1], b[8];
    st.panel = UK_P_RF;
    CHECK(panel_row(RXP_AMP) >= 0 && panel_row(RXP_RFG) >= 0);
    same(0, 54);

    /* set on the row: the gain word goes out once, and the panel draws both lines again */
    panel_drawn = 0; words = 0;
    row_set(ST_R_PREAMP, 1);
    CHECK(words == 1);
    same(1, 48);
    CHECK(panel_drawn == (1 << panel_row(RXP_AMP) | 1 << panel_row(RXP_RFG)));
    panel_drawn = 0;
    rx_follow_poll();
    CHECK(panel_drawn == 0);   /* drawn on a change only */

    row_set(ST_R_RF_GAIN, 90);
    same(1, 48);
    row_set(ST_R_PREAMP, 0);   /* back on A: RF gain stays where B left it, and goes past 48 again */
    same(0, 48);
    row_set(ST_R_RF_GAIN, 90);
    same(0, 90);

    /* set by CAT 0x17; anything over 1 is B, as the stock reads it */
    glue_set_level(0x17, 1);
    same(1, 48);
    glue_set_level(0x17, 0);
    same(0, 48);
    glue_set_level(0x17, 9);
    same(1, 48);

    /* set on the panel, and a value outside the row's range */
    Pmr171Cat_RxSet(RXP_AMP, 0);
    same(0, 48);
    row_set(ST_R_PREAMP, 7);
    same(1, 48);
    row_set(ST_R_PREAMP, -3);
    same(0, 48);

    /* the same two names in all three */
    for (int32_t v = 0; v < 2; v++) {
        const uk_row_t *r = &uk_panel(UK_P_RF)->row[panel_row(RXP_AMP)];
        st_text(ST_R_PREAMP, v, a, sizeof a);
        rxp_show(rx_row(), RXP_AMP, v, b, sizeof b);
        CHECK(strcmp(a, b) == 0 && strcmp(a, r->opt[v]) == 0);
    }

    /* an open Settings page follows both, whoever set them, and draws nothing while they stand */
    sp_n = st_rows(3, ST_M_PMR171, sp_idx, ST_ROWS);
    rx_rows_poll();
    page_pre = page_rfg = page_other = 0;
    rx_rows_poll();
    CHECK(page_pre == 0 && page_rfg == 0);
    glue_set_level(0x17, 1);
    rx_rows_poll();
    CHECK(page_pre == 1 && page_rfg == 1);
    Pmr171Cat_RxSet(RXP_RFG, 20);
    rx_rows_poll();
    CHECK(page_rfg == 2 && page_other == 0);

    printf("test_preamp_glue: %d checks, %d failures\n", checks, fails);
    return fails != 0;
}
