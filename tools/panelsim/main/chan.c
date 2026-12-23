/* menus: the chan* scenes: the real chanui over three made-up channels in RAM; the line drawn as the glue's draw() does */
#include <string.h>
#include "uhsdr_board.h"
#include "ui_lcd_hy28.h"
#include "chanui.h"
#include "channel_manager.h"
#include "keys.h"
static struct chanui sim_cui;
static int sim_cui_up;
static chan_record_t sim_rom[8];
static void sim_ld(uint16_t i, chan_record_t *r) { if (i < 8u) *r = sim_rom[i]; else memset(r, 0, sizeof *r); }
static int sim_st(uint16_t i, const chan_record_t *r) { if (i >= 8u) return -1; sim_rom[i] = *r; return 0; }
static uint8_t sim_bd(uint32_t hz) { return hz >= 100000000u ? 2 : 1; }
static const struct chan_backend sim_be = { sim_ld, sim_st, sim_bd, NULL, NULL, NULL };
#include "pmr171_mainview_glue.h"
#include "pmr171_chanui_glue.h"
#include "scan.h"
static void sim_chan_draw(void)
{
    char lab[9], line[CHANUI_LINE + 1];
    int cur;
    const uint8_t c = chanui_text(&sim_cui, lab, line, &cur);
    if (!chanui_in_list(&sim_cui)) Pmr171MainView_Alert(line, c == CUI_C_SCAN ? Yellow : c == CUI_C_PICK ? Red : White, cur);
}
void sim_chan_key(uint8_t code, int is_long)
{
    if (!sim_cui_up) {
        static const struct { uint32_t hz; const char *name; } ch[3] = { { 145500000u, "SIMPLEX" }, { 146520000u, "CALL" }, { 446000000u, "UHF" } };
        sim_cui_up = 1;
        for (int i = 0; i < 3; i++) { sim_rom[i].rx_hz = sim_rom[i].tx_hz = ch[i].hz; sim_rom[i].rx_mode = sim_rom[i].tx_mode = 5; strcpy(sim_rom[i].name, ch[i].name); }
        chan_init(&sim_be);
        chanui_init(&sim_cui, CHAN_COUNT);
    }
    (void)chanui_key(&sim_cui, chanui_key_of(code, is_long != 0));
    sim_chan_draw();
}
void sim_chan_turn(int d) { (void)chanui_turn(&sim_cui, d); sim_chan_draw(); }
void sim_chan_scan(uint32_t hz) { chanui_scan_state(&sim_cui, true, SCAN_STOP_NONE, SCAN_NO_MEM); chanui_scan_hz(&sim_cui, hz); sim_chan_draw(); }
const char *const *Pmr171ChanUi_Bar(unsigned *n) { *n = 0; return sim_cui_up ? chanui_bar(&sim_cui, n) : NULL; }
