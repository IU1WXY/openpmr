/* SPDX-License-Identifier: GPL-3.0-or-later
 * fix-364c (review-364-2, medium 2): the key line's drawing, keybar_draw, cut out of the fork's pmr171_mainview_glue.c
 * (KEYBAR_FN) over the real layouts: with a panel open a note takes the key hints' place, whole when it fits, else cut
 * at a word; with none open the hints stay, as the alert line has the note then. */
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "mainview.h"

static int failures, checks;
#define CHECK(c) do { checks++; if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

enum { Black = 0, MV_F_KEY = 1, MV_F_STRIP = 2 };
#define C(x) COL_##x
enum { COL_strip = 10, COL_amb, COL_dim, COL_fg };
static bool hidden, popup, keybar_on = true;
static const mv_layout_t *Pmr171MainView_Layout(void) { return mv_layout_for(6, 0); }
static char text[200];
static unsigned end_x, rects;
static int last_col;
static void UiLcdHy28_DrawFullRect(uint16_t x, uint16_t y, uint16_t h, uint16_t w, uint16_t c) { (void)x; (void)y; (void)h; (void)w; (void)c; rects++; }
static uint16_t Pmr171Font_Width(const char *s, uint8_t f) { (void)f; return (uint16_t)(strlen(s) * 7u); }
static uint16_t Pmr171Font_Print(uint16_t x, uint16_t y, const char *s, uint16_t fg, uint16_t bg, uint8_t f)
{
    (void)y; (void)bg;
    strcat(text, s);
    strcat(text, "|");
    last_col = fg;
    end_x = x + Pmr171Font_Width(s, f);
    return (uint16_t)end_x;
}
static uint16_t text_top(uint16_t y, uint16_t h, uint16_t base, uint8_t f) { (void)h; (void)base; (void)f; return y; }
static const char *msg;
#pragma weak Pmr171UiKeys_Message
#pragma weak Pmr171UiKeys_Bar
const char *Pmr171UiKeys_Message(void);
const mv_key_t *Pmr171UiKeys_Bar(size_t *n);
const char *Pmr171UiKeys_Message(void) { return msg; }
const mv_key_t *Pmr171UiKeys_Bar(size_t *n)
{
    static const mv_key_t k[] = { { "knob", "value" }, { "MENU", "close" } };
    *n = 2;
    return k;
}
#pragma GCC diagnostic ignored "-Waddress"   /* the glue asks whether the weak key map is there */
#include KEYBAR_FN

static void draw(bool pop, const char *m)
{
    hidden = popup = pop;
    msg = m;
    text[0] = 0;
    end_x = rects = 0;
    keybar_draw();
}

int main(void)
{
    const char hints[] = "knob|value|MENU|close|";
    draw(true, NULL);
    CHECK(strcmp(text, hints) == 0 && rects == 1);
    draw(true, "Low power: no SWR, no auto tune");
    CHECK(strcmp(text, "Low power: no SWR, no auto tune|") == 0 && last_col == COL_fg && rects == 1);
    draw(true, "Tune needs 5 W: see Watt protection");
    CHECK(strcmp(text, "Tune needs 5 W: see Watt protection|") == 0);
    draw(true, "A note that runs on past the right edge of the panel");
    CHECK(strcmp(text, "A note that runs on past the right edge of|") == 0 && end_x <= 320u);
    draw(true, NULL);   /* the note over: the hints again */
    CHECK(strcmp(text, hints) == 0);
    draw(false, "Low power: no SWR, no auto tune");   /* no panel: the alert line has it */
    CHECK(strcmp(text, hints) == 0);
    popup = false; hidden = true; text[0] = 0; rects = 0;   /* an apps screen: nothing drawn */
    keybar_draw();
    CHECK(text[0] == 0 && rects == 0);
    keybar_on = false;
    draw(true, "Low power: no SWR, no auto tune");
    CHECK(text[0] == 0);
    printf("keybar glue: %d checks, %d failed\n", checks, failures);
    return failures != 0;
}
