/* SPDX-License-Identifier: GPL-3.0-or-later
 * JS8's screen (pmr171_js8_ui.c, included whole): when it reads the decodes' texts. Each word of one is a search of the
 * word list, so none is read while the radio transmits or is about to; the list waits for RX. */
#include UI_SRC
#include <stdlib.h>

struct stub_ts ts;
struct stub_df df = { 7078000u };
uint8_t pmr171_ft8_mode = JS8_MODE_FIRST;
static struct js8_rx dec[2];
static int ndec, reads;
static uint32_t gen;
static mv_colours_t colours;
static mv_layout_t layout;
static char drawn[4000];

const struct js8_rx *Pmr171Js8_Decodes(int *n, uint32_t *g) { *n = ndec; *g = gen; return ndec ? dec : NULL; }
int Pmr171Js8_Line(int i, char *out, size_t n) { reads++; snprintf(out, n, "LINE %d OF %u", i, (unsigned)gen); return 0; }
const struct js8_station *Pmr171Js8_Station(uint32_t *m) { (void)m; return NULL; }
bool Pmr171Js8_TxView(uint8_t *run, uint8_t *frame, uint8_t *frames, const char **text_, bool *ar) { (void)run; (void)frame; (void)frames; (void)text_; (void)ar; return false; }
uint8_t Pmr171Ft8_State(uint8_t *clk, uint32_t *utc, uint32_t *cyc) { *clk = 0; *utc = 0; *cyc = 0; return pmr171_ft8_mode; }
static const char *auto_stop;   /* why the automatic replies went off (pmr171_js8_glue.c), or NULL */
const char *Pmr171Js8_AutoStop(void) { return auto_stop; }
int Pmr171UiModes_StripRight(int end, uint16_t bg) { (void)bg; return end; }
void Pmr171UiModes_StripSig(char *b, size_t n) { if (n) b[0] = 0; }
const mv_layout_t *Pmr171MainView_Layout(void) { layout.col = &colours; return &layout; }
bool Pmr171MainView_ClockText(char *out, size_t n) { (void)n; out[0] = 0; return false; }
void UiLcdHy28_DrawFullRect(uint16_t x, uint16_t y, uint16_t h, uint16_t w, uint16_t c) { (void)x; (void)y; (void)h; (void)w; (void)c; }

static int checks, fails;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
#define SEEN(s) (strstr(drawn, s) != NULL)
static void clear(void) { drawn[0] = 0; reads = 0; }

uint16_t Pmr171Font_Width(const char *s, uint8_t f) { (void)f; return (uint16_t)(6u * strlen(s)); }
uint8_t Pmr171Font_Ascent(uint8_t f) { (void)f; return 11; }
uint16_t Pmr171Font_Print(uint16_t x, uint16_t y, const char *s, uint16_t fg, uint16_t bg, uint8_t f)
{
    (void)y; (void)fg; (void)bg; (void)f;
    strncat(drawn, s, sizeof drawn - strlen(drawn) - 2);
    strcat(drawn, "|");
    return x;
}
uint16_t pmr171_text_lost;

int main(void)
{
    clear();
    Pmr171Js8Ui_Draw(0, 0);
    CHECK(reads == 0 && SEEN("No decodes yet"), "nothing heard");
    ndec = 2; gen = 1;
    clear();
    CHECK(Pmr171Js8Ui_Tick(0, 0) == 2 && reads == 2 && SEEN("LINE 1 OF 1"), "a list in RX: read and drawn");
    clear();
    Pmr171Js8Ui_Draw(0, 0);
    CHECK(reads == 0 && SEEN("LINE 1 OF 1"), "a redraw reads nothing");

    /* the automatic replies turned off by a trip: said in the hint's place, the list still there */
    auto_stop = "SWR HIGH";
    clear();
    Pmr171Js8Ui_Draw(0, 0);
    CHECK(SEEN("Auto reply off: SWR HIGH") && SEEN("LINE 1 OF 1"), "why the replies went off: '%s'", drawn);
    auto_stop = NULL;
    clear();
    Pmr171Js8Ui_Draw(0, 0);
    CHECK(!SEEN("Auto reply off"), "and gone once they are on again");

    /* a list finished in RX, first drawn while keyed or on the way there */
    for (int k = 0; k < 2; k++) {
        gen++;
        ts.txrx_mode = k ? TRX_MODE_TX : TRX_MODE_RX;
        ts.ptt_req = !k;
        clear();
        CHECK(Pmr171Js8Ui_Tick(0, (uint8_t)k) == 2 && reads == 0 && drawn[0] == 0, "keyed: the tick reads nothing and redraws nothing: %d, '%s'", reads, drawn);
        Pmr171Js8Ui_Draw(0, 1);
        CHECK(reads == 0 && SEEN("LINE 1 OF 1") == (k == 0), "keyed: the view opened reads nothing: %d", reads);
        ts.txrx_mode = TRX_MODE_RX;
        ts.ptt_req = false;
        clear();
        char want[24];
        snprintf(want, sizeof want, "LINE 1 OF %u", (unsigned)gen);
        CHECK(Pmr171Js8Ui_Tick(0, 1) == 2 && reads == 2 && SEEN(want), "back in RX: the first tick reads it");
    }

    /* JS8 closed and opened again, keyed with a list never read: no old row, and not "No decodes yet" */
    ndec = 0; gen++;
    (void)Pmr171Js8Ui_Tick(0, 0);
    ndec = 2; gen++;
    ts.txrx_mode = TRX_MODE_TX;
    clear();
    Pmr171Js8Ui_Draw(0, 0);
    CHECK(reads == 0 && !SEEN("LINE") && !SEEN("No decodes yet"), "keyed, nothing read yet: '%s'", drawn);
    ts.txrx_mode = TRX_MODE_RX;
    clear();
    CHECK(Pmr171Js8Ui_Tick(0, 0) == 2 && reads == 2, "then in RX");
    ndec = 0; gen++;
    ts.txrx_mode = TRX_MODE_TX;
    clear();
    CHECK(Pmr171Js8Ui_Tick(0, 0) == 0 && SEEN("No decodes yet"), "an emptied list clears while keyed: nothing to read");
    printf("test_js8_ui: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
