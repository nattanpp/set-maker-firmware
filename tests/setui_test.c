/* SPDX-License-Identifier: GPL-3.0-only */
/* Draws every screen of SET-MAKER (firmware/src/setui.h) on a computer, with the real font, and writes them as PPM files;
 * tests/setui_check.py turns them into PNG, a contact sheet, and checks that nothing runs past the edge of its line.
 * It does not run the app (dinghy.c) and needs no platform: only gfx.c's strips and a framebuffer.
 *
 *   cc -O2 -Wall -Ifirmware/src -Ifirmware/gen -o build/setui_test tests/setui_test.c
 *   build/setui_test build/ui
 *
 * Writes build/ui-NN-name.ppm and prints, for each screen, the widest line of text it drew in pixels (240 is the edge). */
#include <stdint.h>
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define APP_VER "dev"
#define BOARD_SMK37 0
static volatile uint32_t fm1_ms = 1000;
static uint8_t link_mode;

static uint16_t fb[240 * 240];
static void lcd_sync(void) {}
static void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c)
{
    uint32_t i, j;
    for (j = y; j < y + h && j < 240u; j++)
        for (i = x; i < x + w && i < 240u; i++) fb[j * 240u + i] = c;
}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *px)
{
    uint32_t i, j;
    for (j = 0; j < h; j++)
        for (i = 0; i < w; i++)
            if (x + i < 240u && y + j < 240u) {
                uint16_t c = px[j * w + i];
                fb[(y + j) * 240u + x + i] = (uint16_t)(c >> 8 | c << 8);
            }
}
#define CV_MAX (240u * 112u)
#include "gfx.c"
#include "ringsynth.h"
#include "setapp.h"
#include "settracks.h"
#define TRK_TAG_UI(w, r) TRK_TAG(w, r)
static volatile uint32_t trk_on;                /* (dinghy.c's: the loops run) */
static uint32_t ui_bpm(void) { return 120; }
static uint32_t latch[4];                     /* (dinghy.c's: the notes HOLD keeps) */
static uint32_t held_notes[4];                /* (and the keys that are down) */
static uint32_t play_vel_last = 87;             /* (dinghy.c's: the last key's velocity) */
#include "setui.h"

static unsigned shot_n;
static void shot(const char *base, const char *name)
{
    char fn[200];
    FILE *f;
    uint32_t i;
    snprintf(fn, sizeof fn, "%s-%02u-%s.ppm", base, shot_n++, name);
    f = fopen(fn, "wb");
    if (!f) { perror(fn); exit(1); }
    fprintf(f, "P6\n240 240\n255\n");
    for (i = 0; i < 240u * 240u; i++) {
        uint16_t c = fb[i];
        fputc((c >> 11 & 31u) * 255u / 31u, f); fputc((c >> 5 & 63u) * 255u / 63u, f); fputc((c & 31u) * 255u / 31u, f);
    }
    fclose(f);
}
static unsigned bad;
static uint32_t test_look;                       /* argv[2]: draw every page in this look (0 teal, 1 ink, 2 sand); 0 leaves the settings as each block has them */
static uint32_t shot_cpu = 37;                  /* (the CPU figure on the status line; 0 leaves it out: the site's screens carry no figure that was not measured) */
static void page(const char *base, const char *name, uint32_t pg)
{
    uint16_t head[240 * 24];
    uint32_t i;
    if (test_look) set.pool = (uint8_t)((set.pool & ~0x30u) | test_look << 4);
    ui_page = pg;
    palette_set(0);
    ui_head();
    memcpy(head, fb, sizeof head);
    ui_draw_page();
    if (memcmp(head, fb, sizeof head)) { printf("FAIL %s: the page drew over the header (y < 24)\n", name); bad++; }
    for (i = 222u * 240u; i < 240u * 240u; i++)
        if (fb[i] != C_BG) { printf("FAIL %s: the page drew into the status line (y >= 222)\n", name); bad++; break; }
    for (i = 24u * 240u; i < 222u * 240u; i++) {   /* a line of text that runs to the edge of the screen is cut off */
        uint32_t x = i % 240u;
        if ((x < 2u || x >= 238u) && fb[i] != C_BG) { printf("FAIL %s: something touches the screen's edge (x %u, y %u)\n", name, x, i / 240u); bad++; break; }
    }
    ui_status(shot_cpu);
    shot(base, name);
}

/* (3.2.1) where the bowl's left and right edge are on a row of its canvas (screen columns 6..133, rows from 48), -1 when the row is bare */
static uint32_t bw_nsl_on(void) { uint32_t i, n = 0; for (i = 0; i < BW_NS; i++) n += bw_sl[i].st == 1u; return n; }     /* bowls in the pool whose ring sounds */
static uint32_t bw_nsl_any(void) { uint32_t i, n = 0; for (i = 0; i < BW_NS; i++) n += bw_sl[i].st != 0u; return n; }       /* bowls in the pool at all (leaving too) */
static int32_t bw_edge_l(uint32_t row) { uint32_t x; for (x = 6; x < 134u; x++) if (fb[(48u + row) * 240u + x] != C_BG) return (int32_t)x; return -1; }
static int32_t bw_edge_r(uint32_t row) { uint32_t x; for (x = 133; x >= 6u; x--) if (fb[(48u + row) * 240u + x] != C_BG) return (int32_t)x; return -1; }

/* the widest the bowl is on the screen, in pixels (any row above the ground line) */
static int32_t bw_wmax(void) { uint32_t r; int32_t w = 0; for (r = 0; r < (uint32_t)ui_bw.yb + 1u; r++) { int32_t l = bw_edge_l(r), q = bw_edge_r(r); if (l >= 0 && q - l + 1 > w) w = q - l + 1; } return w; }

int main(int argc, char **argv)
{
    const char *base = argc > 1 ? argv[1] : "build/ui";
    uint32_t w, i;
    app_tables();
    set_defaults();
    recompute();
    ex_refresh();
    test_look = argc > 2 ? (uint32_t)atoi(argv[2]) % 3u : 0u;
    if (test_look == 0u) {                      /* THE LOOKS (3.7): every look is readable, and the looks are three different ones */
        static const char *const LNAME[3] = {"teal", "ink", "sand"};
        static const char *const CNAME[11] = {"BG", "INK", "TXT", "MID", "OFF", "ACC", "ACT", "BAR", "TINT", "RIM", "PLATE"};
        static const double MIN[11] = {0, 7.0, 7.0, 6.0, 4.0, 3.0, 4.5, 1.0, 1.0, 2.0, 1.0};      /* the least contrast each colour has on that look's paper */
        uint32_t l, c, n0 = bad;
        for (l = 0; l < 3u; l++) {
            double Lbg;
            for (c = 0; c < 11u; c++) {
                uint16_t q = UI_LOOK[l][c];
                double ch[3] = {(double)(q >> 11) * 255.0 / 31.0, (double)(q >> 5 & 63u) * 255.0 / 63.0, (double)(q & 31u) * 255.0 / 31.0}, Lc = 0, ratio;
                uint32_t k2;
                static const double W[3] = {0.2126, 0.7152, 0.0722};
                for (k2 = 0; k2 < 3u; k2++) { double s = ch[k2] / 255.0; s = s <= 0.03928 ? s / 12.92 : pow((s + 0.055) / 1.055, 2.4); Lc += W[k2] * s; }
                if (c == 0u) { Lbg = Lc; continue; }
                ratio = Lbg > Lc ? (Lbg + 0.05) / (Lc + 0.05) : (Lc + 0.05) / (Lbg + 0.05);
                if (ratio < MIN[c]) { printf("FAIL look %s: %s has contrast %.2f on the paper, %.1f wanted\n", LNAME[l], CNAME[c], ratio, MIN[c]); bad++; }
                if (c == 1u || c == 4u || c == 6u) printf("look %s %s %.1f  ", LNAME[l], CNAME[c], ratio);
            }
            printf("\n");
        }
        if (UI_LOOK[0][0] == UI_LOOK[2][0] || UI_LOOK[0][5] == UI_LOOK[1][5] || UI_LOOK[1][5] == UI_LOOK[2][5] || UI_LOOK[0][11] == UI_LOOK[2][11]) { printf("FAIL looks: two looks share a colour that tells them apart\n"); bad++; }
        if (bad == n0) printf("looks: teal, ink and sand are readable on their own paper\n");
    }

    for (w = 0; w < WAYS; w++) {                /* MAKE, each way */
        char n[24];
        way_pick(w);
        snprintf(n, sizeof n, "make-%u", w);
        mk_cursor = w == WAY_ORDERING ? 4u : 5u;
        page(base, n, PG_MAKE);
    }
    way_pick(WAY_ORDERING); mk_cursor = 0; page(base, "make-ord-row0", PG_MAKE);
    mk_cursor = 8; page(base, "make-ord-row8", PG_MAKE);
    way_pick(WAY_CORRECTION); mk_sel(); recompute(); page(base, "make-cor-cutall", PG_MAKE);
    way_pick(WAY_GATHERING);                    /* a boundary with every chip on and one with none */
    for (i = 0; i < GAT_CHIPS; i++) if (!chip_get(i)) chip_toggle(i);
    recompute(); page(base, "make-gat-all", PG_MAKE);
    for (i = 0; i < GAT_CHIPS; i++) if (chip_get(i)) chip_toggle(i);
    recompute(); page(base, "make-gat-none", PG_MAKE);
    way_pick(WAY_CONTROL); set.left_out = 1; recompute(); page(base, "make-left-out", PG_MAKE);
    set.left_out = 0; recompute();
    ui_msg = "COLLECTED"; ui_msg_until = fm1_ms + 1000; page(base, "make-note", PG_MAKE); ui_msg = 0;
    pb_on = 1; pb_kind = 3; pb_mv = 4; page(base, "make-playing", PG_MAKE); pb_on = 0; pb_mv = 0; pb_kind = 0;

    way_pick(WAY_CONTROL);
    for (i = 0; i < LAB_ITEMS; i++) {           /* LABEL: every item, first screen */
        char n[24];
        ui_lab_item = i; ui_lab_scroll = 0;
        snprintf(n, sizeof n, "label-%02u", i);
        page(base, n, PG_LABEL);
    }
    ui_lab_item = 10; ui_lab_scroll = 99; page(base, "label-10-end", PG_LABEL);
    ui_lab_item = 9; ui_lab_scroll = 99; page(base, "label-09-end", PG_LABEL);

    ui_tone_i = 3; page(base, "tone", PG_TONE);
    way_pick(WAY_CORRECTION); ui_tone_i = 0; page(base, "tone-cut", PG_TONE);
    way_pick(WAY_GATHERING); for (i = 0; i < GAT_CHIPS; i++) if (chip_get(i)) chip_toggle(i);
    recompute(); page(base, "tone-empty", PG_TONE);
    way_pick(WAY_CONTROL); recompute();

    {                                           /* TONE's other views: BOWL and FADE for three rings, SPECTRUM with a ring really sounding */
        static const uint32_t pick[3] = {0, 3, 7};
        int32_t mix[RS_BLOCK_MAX * 2];
        uint32_t k, b;
        for (k = 0; k < 3; k++) {
            char n[24];
            ui_tone_i = pick[k];
            ui_tone_view = 1; snprintf(n, sizeof n, "tone-bowl-%u", k); page(base, n, PG_TONE);
            ui_tone_view = 2; snprintf(n, sizeof n, "tone-fade-%u", k); page(base, n, PG_TONE);
        }
        ui_tone_i = 3; ui_tone_view = 3; page(base, "tone-spec-silent", PG_TONE);
        rs_post(1u, 1u, 100u, list.m[3].ring, 65536u, set.heard, set.dscale, 0u, 0u);
        for (b = 0; b < 4; b++) rs_audio(mix, RS_BLOCK_MAX);
        page(base, "tone-spec-struck", PG_TONE);
        for (b = 0; b < 200; b++) rs_audio(mix, RS_BLOCK_MAX);
        ui_tone_live(); ui_tone_live(); page(base, "tone-spec-later", PG_TONE);
        for (b = 0; b < RS_NV; b++) rs_v[b].live = 0;
        ui_tone_view = 4; ui_tone_i = 3; ui_sd.ready = 0;   /* SAND: at rest, then a ring struck and left to sound */
        page(base, "tone-sand-rest", PG_TONE);
        rs_post(1u, list.m[3].ring + 1u, 100u, list.m[3].ring, 65536u, set.heard, set.dscale, 0u, 0u);
        for (k = 1; k <= 60; k++) {
            for (b = 0; b < 9; b++) rs_audio(mix, RS_BLOCK_MAX);
            ui_tone_live();
            if (k == 2) page(base, "tone-sand-struck", PG_TONE);
            if (k == 20) page(base, "tone-sand-settling", PG_TONE);
            if (k == 60) page(base, "tone-sand-settled", PG_TONE);
        }
        for (b = 0; b < RS_NV; b++) rs_v[b].live = 0;
        ui_tone_live(); page(base, "tone-sand-silent", PG_TONE);
        ui_tone_view = 0;
    }

    sm_defaults(&set.cur); set.way = 0; recompute();     /* (the four ways as they start: each one's own set) */
    ui_ex_sel = 0; page(base, "exhib-none", PG_EXHIB);   /* EXHIBITION: nothing made, then one, then all four */
    ex_collect(); page(base, "exhib-one", PG_EXHIB);
    for (w = 1; w < WAYS; w++) { way_pick(w); ex_collect(); }
    ui_ex_sel = 1; page(base, "exhib-four", PG_EXHIB);
    ui_ex_sel = 3; set.listen = MODE_DIALOGUE; page(base, "exhib-four-sel3", PG_EXHIB);

    trk_reset();                                /* TRACKS: the four, then muted and soloed, looping, waiting, one not made */
    ui_mix_sel = 0; page(base, "mix-four", PG_MIX);
    set.slot[WAY_ORDERING].ord.max_idx = 2; ex_refresh();        /* Ordering thinned to 12: the rings none of the four kept are a fifth track */
    ui_mix_sel = 4; page(base, "mix-five", PG_MIX);
    set.trk_mute = 1u << TRK_LEFT; set.trk_lvl[TRK_LEFT] = 3; page(base, "mix-five-left-muted", PG_MIX);
    set.trk_mute = 0; trk_on = 1; trk_step_now = 17; ui_mix_sel = 0; page(base, "mix-five-looping", PG_MIX); trk_on = 0;
    trk_reset(); set.slot[WAY_ORDERING].ord.max_idx = 0; ex_refresh();
    ui_mix_sel = 2; set.trk_lvl[2] = 3; set.trk_mute = 1u << 1; set.trk_solo = 0; page(base, "mix-mute", PG_MIX);
    set.trk_mute = 0; set.trk_solo = 1u << 3; ui_mix_sel = 3; page(base, "mix-solo", PG_MIX);
    set.trk_solo = 0; trk_reset(); set.trk_keys = 1; set.bank = 2; ui_mix_sel = 1;
    page(base, "mix-keys-on-tracks", PG_MIX);
    trk_on = 1; trk_step_now = 17; set.trk_rate = 0; page(base, "mix-looping", PG_MIX);
    trk_wait = 1; set.trk_rate = 2; page(base, "mix-waiting", PG_MIX);
    trk_wait = 0; trk_on = 0; set.trk_rate = 1; set.bank = 0; set.trk_keys = 0;
    ex_clear(2); ui_mix_sel = 2; page(base, "mix-one-not-made", PG_MIX);
    set.trk_mute = 0xFu; page(base, "mix-all-muted", PG_MIX); set.trk_mute = 0;
    ex_clear(0); ex_clear(1); ex_clear(3); set.trk_keys = 1; ui_page = PG_MAKE; page(base, "make-keys-no-track", PG_MAKE); set.trk_keys = 0;
    way_pick(WAY_CONTROL); ex_collect(); way_pick(WAY_CORRECTION); ex_collect(); way_pick(WAY_GATHERING); ex_collect(); way_pick(WAY_ORDERING); ex_collect();
    set.trk_keys = 1; page(base, "make-keys-on-tracks", PG_MAKE); set.trk_keys = 0;
    trk_on = 1; trk_wait = 0; page(base, "make-looping", PG_MAKE); trk_on = 0;

    fx_defaults(&set.fx);                       /* FX: all off, then each effect on, then the cursor at each end, then bypassed */
    ui_fx_row = 0; page(base, "fx-off", PG_FX);
    set.fx.bnd_mode = 1; set.fx.bnd_step = 15; set.fx.drive = 3; set.fx.echo_mix = 5; set.fx.echo_time = 2; set.fx.echo_fb = 4; set.fx.room_mix = 4; set.fx.room_size = 6;
    ui_fx_row = 1; page(base, "fx-on", PG_FX);
    set.fx.bnd_mode = 2; set.fx.bnd_step = 3; ui_fx_row = 0; page(base, "fx-below", PG_FX);
    set.fx.bnd_step = 31; set.fx.drive = 7; set.fx.echo_mix = 8; set.fx.echo_fb = 8; set.fx.echo_time = 4; set.fx.room_mix = 8; set.fx.room_size = 8; ui_fx_row = 7; page(base, "fx-max", PG_FX);
    set.fx.bypass = 1; ui_fx_row = 3; page(base, "fx-bypass", PG_FX);
    set.fx.bypass = 0; set.fx.echo_mix = 0; set.fx.room_mix = 0; ui_fx_row = 4; page(base, "fx-echo-off", PG_FX);
    ui_msg = "ALL OFF"; ui_msg_until = fm1_ms + 1000; page(base, "fx-note", PG_FX); ui_msg = 0;
    fx_defaults(&set.fx);

    {                                           /* the screens the site's FM-1 page shows: all four ways made as they start, nothing muted */
        shot_cpu = 0; ui_ver = "";
        set_defaults(); recompute(); ex_refresh();
        for (w = 0; w < WAYS; w++) { way_pick(w); ex_collect(); }
        way_pick(WAY_CONTROL); mk_cursor = 5u;
        page(base, "site-make", PG_MAKE);
        ui_lab_item = 0; ui_lab_scroll = 0; page(base, "site-label", PG_LABEL);
        ui_tone_i = 3; ui_tone_view = 1; page(base, "site-bowl", PG_TONE); ui_tone_view = 0;
        ui_ex_sel = 1; page(base, "site-exhibition", PG_EXHIB);
        ui_mix_sel = 1; set.trk_keys = 1; trk_on = 1; trk_wait = 0; trk_step_now = 17; page(base, "site-tracks", PG_MIX); trk_on = 0; set.trk_keys = 0;
        set.fx.bnd_mode = 1; set.fx.bnd_step = 15; set.fx.drive = 3; set.fx.echo_mix = 5; set.fx.echo_time = 2; set.fx.echo_fb = 4; set.fx.room_mix = 4; set.fx.room_size = 6;
        ui_fx_row = 1; page(base, "site-fx", PG_FX);
        fx_defaults(&set.fx);
        shot_cpu = 37; ui_ver = "v" APP_VER;
    }

    set.ch = 0; page(base, "global", PG_GLOBAL);
    ui_help_scroll = 0; page(base, "help", PG_HELP);
    ui_help_scroll = 99; page(base, "help-end", PG_HELP);

    {                                           /* the tools (settools.h): pitch map, keyboard, lanes, scope and tuner */
        static int32_t mb[RS_BLOCK_MAX * 2];
        uint32_t k, b, n;
        const sp_mem *q;
#define SILENCE() do { for (k = 0; k < RS_NV; k++) rs_v[k].live = 0; memset(&ui_sc, 0, sizeof ui_sc); memset(sc_buf, 0, sizeof sc_buf); sc_wp = 0; } while (0)
#define STRIKE(mem) do { const sp_mem *m_ = (mem); rs_post(1u, m_->ring + 1u, 100u, m_->ring, sp_ratio(m_), set.heard, set.dscale, 0u, m_->cut); } while (0)
#define FEED(blocks) do { for (b = 0; b < (blocks); b++) { memset(mb, 0, sizeof mb); rs_audio(mb, RS_BLOCK_MAX); \
        for (n = 0; n < RS_BLOCK_MAX; n++) sc_push(mb[n] > 32767 ? 32767 : mb[n] < -32767 ? -32767 : mb[n]); } } while (0)
        set_defaults(); recompute(); ex_refresh();
        for (w = 0; w < WAYS; w++) { way_pick(w); ex_collect(); }
        way_pick(WAY_CONTROL); ui_tone_i = 3; ui_key_i = 7; set.bank = 0;
        SILENCE();
        page(base, "map-control", PG_MAP);
        way_pick(WAY_CORRECTION); ui_tone_i = 5;
        STRIKE(&list.m[5]); STRIKE(&list.m[9]); FEED(4);
        page(base, "map-correction-sounding", PG_MAP);
        SILENCE();
        way_pick(WAY_ORDERING); set.cur.ord.max_idx = 0; recompute(); set.bank = 1; ui_tone_i = 33;
        STRIKE(&list.m[33]); STRIKE(&list.m[40]); STRIKE(&list.m[52]); FEED(4);
        page(base, "map-ordering-bank2", PG_MAP);
        SILENCE();
        way_pick(WAY_GATHERING); for (k = 0; k < GAT_CHIPS; k++) if (chip_get(k)) chip_toggle(k);
        recompute(); set.bank = 0; page(base, "map-empty", PG_MAP);
        way_pick(WAY_CONTROL); set.left_out = 1; recompute(); ui_tone_i = 10; page(base, "map-left-out", PG_MAP);
        set.left_out = 0; recompute();

        way_pick(WAY_ORDERING); set.cur.ord.max_idx = 0; recompute(); set.bank = 0; ui_key_i = 0;
        SILENCE(); page(base, "keys-silent", PG_KEYS);
        ui_key_i = 7; set.bank = 1;
        STRIKE(lt_key_mem(2, 0)); STRIKE(lt_key_mem(7, 0)); STRIKE(lt_key_mem(14, 0)); STRIKE(lt_key_mem(21, 0)); FEED(4);
        page(base, "keys-sounding-bank2", PG_KEYS);
        SILENCE(); way_pick(WAY_CONTROL); recompute(); set.bank = 0; ui_key_i = 20;
        page(base, "keys-end-of-list", PG_KEYS);
        set.trk_keys = 1; set.bank = 0; ui_key_i = 4;
        for (w = 0; w < WAYS; w++) { q = lt_key_mem(4, w); if (q) rs_post(1u, TRK_TAG_UI(w, q->ring), 90u, q->ring, sp_ratio(q), set.heard, set.dscale, 0u, q->cut); }
        STRIKE(lt_key_mem(9, 3)); FEED(4);
        page(base, "keys-on-tracks", PG_KEYS);
        set.trk_keys = 0; SILENCE();

        trk_reset(); ui_mix_sel = 0; trk_on = 0; page(base, "lanes-four", PG_LANES);
        trk_on = 1; trk_step_now = 17; page(base, "lanes-looping", PG_LANES);
        trk_step_now = 120; set.trk_mute = 1u << 1; set.trk_solo = 0; ui_mix_sel = 2; page(base, "lanes-muted", PG_LANES);
        set.trk_mute = 0; trk_on = 0;
        set.slot[WAY_ORDERING].ord.max_idx = 2; ex_refresh();    /* the fifth lane: what none of the four kept */
        ui_mix_sel = 4; page(base, "lanes-five", PG_LANES);
        trk_on = 1; trk_step_now = 17; page(base, "lanes-five-looping", PG_LANES);
        trk_on = 0; set.slot[WAY_ORDERING].ord.max_idx = 0; ex_refresh();
        ex_clear(1); ex_clear(3); trk_on = 1; trk_step_now = 5; ui_mix_sel = 0; page(base, "lanes-two-made", PG_LANES);
        trk_on = 0;
        for (w = 0; w < WAYS; w++) { way_pick(w); ex_collect(); }
        way_pick(WAY_CONTROL);

        ui_tone_i = 3; ui_tone_view = 5; SILENCE();
        page(base, "scope-silent", PG_TONE);
        STRIKE(&list.m[3]); FEED(3);
        page(base, "scope-struck-control", PG_TONE);
        FEED(60); ui_tone_live(); page(base, "scope-later", PG_TONE);
        SILENCE(); way_pick(WAY_CORRECTION); ui_tone_i = 6;
        STRIKE(&list.m[6]); FEED(3);
        page(base, "scope-correction", PG_TONE);
        SILENCE(); way_pick(WAY_GATHERING); for (k = 0; k < GAT_CHIPS; k++) if (!chip_get(k)) chip_toggle(k);
        recompute(); ui_tone_i = 2; STRIKE(&list.m[2]); STRIKE(&list.m[8]); FEED(3);
        page(base, "scope-gathering-chord", PG_TONE);
        SILENCE(); ui_tone_view = 0; way_pick(WAY_CONTROL);

        /* WATERFALL and ORBIT (3.1.0): nothing sounding, a ring struck and left to ring, a chord, a frozen waterfall */
#define TICKS(n_) do { uint32_t t_; for (t_ = 0; t_ < (n_); t_++) { FEED(9); fm1_ms += 50u; mo_poll(fm1_ms); ui_tone_live(); } } while (0)
        way_pick(WAY_CONTROL); recompute(); ui_tone_i = 3; wf_ready = 0; ob_ready = 0; SILENCE();
        ui_tone_view = 6; fm1_ms += 1000u; page(base, "waterfall-silent", PG_TONE);
        STRIKE(&list.m[3]); TICKS(4); page(base, "waterfall-struck", PG_TONE);
        TICKS(36); page(base, "waterfall-ringing", PG_TONE);
        {   /* the newest row has partials in it, and an older row too */
            uint32_t x, seen0 = 0, seen30 = 0;
            for (x = 0; x < WF_W; x++) { seen0 += wf_at(0, x) != 0u; seen30 += wf_at(30, x) != 0u; }
            if (!seen0 || !seen30) { printf("FAIL waterfall: a ring is sounding but a row is empty (%u, %u)\n", seen0, seen30); bad++; }
        }
        ui_sc_hold = 1; TICKS(10); page(base, "waterfall-frozen", PG_TONE);
        {   /* frozen: the rows did not move */
            uint32_t h0 = wf_head;
            TICKS(3);
            if (wf_head != h0) { printf("FAIL waterfall: it moved while frozen\n"); bad++; }
        }
        ui_sc_hold = 0; SILENCE(); TICKS(90); page(base, "waterfall-quiet-again", PG_TONE);
        {   /* all rows have scrolled away: the picture is empty again */
            uint32_t x, y, n0 = 0;
            for (y = 0; y < WF_H; y++) for (x = 0; x < WF_W; x++) n0 += wf_at(y, x) != 0u;
            if (n0) { printf("FAIL waterfall: %u marks left 4.5 s after the sound stopped\n", n0); bad++; }
        }
        ui_tone_view = 7; ob_ready = 0; SILENCE(); TICKS(2); page(base, "orbit-silent", PG_TONE);
        STRIKE(&list.m[3]); TICKS(3); page(base, "orbit-struck", PG_TONE);
        if (!ob_s.parts || !ob_s.rings) { printf("FAIL orbit: a ring is sounding but the wheel shows none\n"); bad++; }
        TICKS(60); page(base, "orbit-later", PG_TONE);
        SILENCE(); TICKS(40); page(base, "orbit-faded", PG_TONE);
        {   /* the dots fade out after the sound */
            uint32_t o, b2, n0 = 0;
            for (o = 0; o < OB_O; o++) for (b2 = 0; b2 < OB_B; b2++) n0 += ob_s.c[o][b2] != 0u;
            if (n0 || ob_s.parts) { printf("FAIL orbit: %u dots left two seconds after the sound stopped\n", n0); bad++; }
        }
        way_pick(WAY_GATHERING); for (k = 0; k < GAT_CHIPS; k++) if (!chip_get(k)) chip_toggle(k);
        recompute(); ui_tone_i = 2; STRIKE(&list.m[2]); STRIKE(&list.m[8]); TICKS(4);
        page(base, "orbit-gathering-chord", PG_TONE);
        ui_tone_view = 6; TICKS(30); page(base, "waterfall-gathering-chord", PG_TONE);
        SILENCE(); ui_tone_view = 0; way_pick(WAY_CONTROL); recompute();

        /* MOTION (3.2.0): the ripple along the rule, the strike marks, the page wipe, the start-up rings, the standby shutter */
        {
            uint32_t x, y, n, n0, lit;
            uint16_t keep[240 * 240];
            for (k = 0; k < MO_RIP; k++) mo_ron[k] = 0;
            for (k = 0; k < MO_ORP; k++) mo_obon[k] = 0;
            mo_qr = rs_qw; mo_rfinal = 0; wf_next = 0; mo_rlast = 0;
            way_pick(WAY_CONTROL); recompute(); ui_tone_i = 3; ui_tone_view = 0; SILENCE();

            /* a strike: a ripple starts at where the ring sits on the pitch strip, runs, and leaves the rule as it was */
            STRIKE(&list.m[3]); mo_poll(fm1_ms);
            if (!mo_ron[0]) { printf("FAIL motion: a struck ring started no ripple\n"); bad++; }
            if (mo_rx[0] != 4u + (uint32_t)chart_x[list.m[3].ring]) { printf("FAIL motion: the ripple is not where the ring sits (%u)\n", mo_rx[0]); bad++; }
#define RIPPLE_SHOT(name_) do { ui_page = PG_TONE; palette_set(0); ui_head(); ui_draw_page(); mo_rlast = 0; (void)mo_ripple_tick(fm1_ms); ui_status(shot_cpu); shot(base, name_); } while (0)
            fm1_ms += 40u; RIPPLE_SHOT("motion-ripple-40ms");
            for (lit = 0, x = 4; x < 236u; x++) lit += fb[22u * 240u + x] != C_BAR;
            if (!lit) { printf("FAIL motion: the rule shows no ripple 40 ms after a strike\n"); bad++; }
            fm1_ms += 360u; RIPPLE_SHOT("motion-ripple-400ms");
            for (lit = 0, x = 4; x < 236u; x++) lit += fb[22u * 240u + x] != C_BAR;
            if (!lit) { printf("FAIL motion: the rule shows no ripple 400 ms after a strike\n"); bad++; }
            fm1_ms += 700u;
            ui_page = PG_TONE; palette_set(0); ui_head(); ui_draw_page(); mo_rlast = 0;
            if (!mo_ripple_tick(fm1_ms)) { printf("FAIL motion: the ripple's last plain frame was not drawn\n"); bad++; }
            for (lit = 0, x = 4; x < 236u; x++) lit += fb[22u * 240u + x] != C_BAR;
            for (n = 0, x = 0; x < 240u; x++) n += (fb[21u * 240u + x] != C_BG) + (fb[23u * 240u + x] != C_BG);
            if (lit || n) { printf("FAIL motion: the rule is not plain 1.1 s after a strike (%u, %u)\n", lit, n); bad++; }
            fm1_ms += 100u;
            if (mo_ripple_tick(fm1_ms)) { printf("FAIL motion: the ripple draws on after it has gone\n"); bad++; }
            for (k = 0; k < 6u; k++) { STRIKE(&list.m[3 + k]); mo_poll(fm1_ms); }        /* more than four at once: the oldest makes way */
            for (n = 0, k = 0; k < MO_RIP; k++) n += mo_ron[k] != 0u;
            if (n != MO_RIP) { printf("FAIL motion: %u of %u ripples in use after six strikes\n", n, MO_RIP); bad++; }
            fm1_ms += 2000u; (void)mo_ripple_tick(fm1_ms); (void)mo_ripple_tick(fm1_ms + 40u);
            SILENCE(); FEED(20);

            /* the waterfall marks a strike; the older rows are dimmer; the orbit ripples round the first partial */
            mo_qr = rs_qw; wf_ready = 0; ob_ready = 0; ui_tone_view = 6; fm1_ms += 1000u; TICKS(2);
            STRIKE(&list.m[3]); TICKS(6);
            for (n = 0, y = 0; y < WF_H; y++) n += wf_marked(y) != 0u;
            if (n != 1u) { printf("FAIL motion: %u waterfall rows are marked after one strike (1 wanted)\n", n); bad++; }
            if (wf_scale(0) != 256u || wf_scale(WF_H - 1u) < 130u || wf_scale(WF_H - 1u) > 200u) { printf("FAIL motion: the waterfall's fade is %u..%u\n", wf_scale(0), wf_scale(WF_H - 1u)); bad++; }
            page(base, "motion-waterfall-marked", PG_TONE);
            ui_tone_view = 7; TICKS(2);
            for (n = 0, k = 0; k < MO_ORP; k++) n += mo_obon[k] != 0u;
            if (!n) { printf("FAIL motion: no ripple on the orbit after a strike\n"); bad++; }
            page(base, "motion-orbit-ripple", PG_TONE);
            TICKS(20);
            for (n = 0, k = 0; k < MO_ORP; k++) n += mo_obon[k] != 0u;
            page(base, "motion-orbit-later", PG_TONE);
            if (n) { printf("FAIL motion: the orbit's ripple is still on one second later\n"); bad++; }
            SILENCE(); ui_tone_view = 6; TICKS(100);
            for (n = 0, y = 0; y < WF_H; y++) n += wf_marked(y) != 0u;
            if (n) { printf("FAIL motion: %u rows still marked after they scrolled away\n", n); bad++; }
            SILENCE(); ui_tone_view = 0;

            /* the page wipe: another page is rubbed out from the left in six steps, then the call lets the page be drawn */
            ui_page = PG_MAKE; palette_set(0); ui_head(); ui_draw_page(); mo_key = mo_page_key(); mo_wipe = 0;
            n = mo_wipe_run(fm1_ms, 1);
            if (n) { printf("FAIL motion: a wipe began for the page that is already shown\n"); bad++; }
            ui_page = PG_TONE;
            for (n = 0, y = 0; y < 8u; y++) {
                fm1_ms += 22u;
                if (!mo_wipe_run(fm1_ms, 1)) break;
                n++;
                if (y == 2u) shot(base, "motion-wipe-mid");
            }
            if (n < 6u || n > 7u) { printf("FAIL motion: the wipe ran %u calls (6 or 7 wanted)\n", n); bad++; }
            for (n = 0, y = 24; y < 222u; y++) for (x = 0; x < 240u; x++) n += fb[y * 240u + x] != C_BG;
            if (n) { printf("FAIL motion: %u marks of the old page left when the wipe ended\n", n); bad++; }
            if (mo_wipe_run(fm1_ms + 5u, 0)) { printf("FAIL motion: the wipe went on after it ended\n"); bad++; }
            mo_key = 0xFFFFFFFFu; ui_page = PG_FX;
            if (mo_wipe_run(fm1_ms, 1)) { printf("FAIL motion: the first page drawn after start-up began a wipe\n"); bad++; }
            mo_key = mo_page_key();

            /* the start-up: the rings go out from the bell, and are gone by the end */
            ui_splash(0);
            ui_splash_bell(5000);                                       /* (no ring: the bell alone) */
            for (n0 = 0, y = 40; y < 112u; y++) for (x = 0; x < 240u; x++) n0 += fb[y * 240u + x] != C_BG;
            ui_splash_bell(700); shot(base, "motion-startup-rings-700");
            for (n = 0, y = 40; y < 112u; y++) for (x = 0; x < 240u; x++) n += fb[y * 240u + x] != C_BG;
            if (n <= n0) { printf("FAIL motion: the bell shows no rings at 0.7 s (%u, %u)\n", n, n0); bad++; }
            ui_splash_bell(1300); shot(base, "motion-startup-rings-1300");
            ui_splash_bell(2700);
            for (n = 0, y = 40; y < 112u; y++) for (x = 0; x < 240u; x++) n += fb[y * 240u + x] != C_BG;
            if (n != n0) { printf("FAIL motion: the rings left marks on the bell screen after they had gone (%u, %u)\n", n, n0); bad++; }

            /* the standby: the shutter, step by step, ends as the standby page does */
            ui_standby(); memcpy(keep, fb, sizeof keep);
            ui_page = PG_MAKE; palette_set(0); ui_head(); ui_draw_page();
            for (k = 1; k <= SB_STEPS; k++) {
                ui_standby_step(k);
                if (k == 3u) shot(base, "motion-shutter-3");
                if (k == 8u) shot(base, "motion-shutter-8");
                if (k == 9u) shot(base, "motion-shutter-line");
            }
            if (memcmp(keep, fb, sizeof keep)) { printf("FAIL motion: the shutter does not end as the standby page does\n"); bad++; }
            shot(base, "motion-standby-after-shutter");
        }

        /* THE BOWL PAGE (3.6): a pool of water, still at rest, one body of water for all the rings that sound; and in it, along its lower edge, a bowl for
         * each ring that sounds: it grows there when its ring is struck, stands beside the others in the order they were struck, and shrinks out
         * when its ring has died away, so that only the rings that sound are shown */
        {
            static const uint32_t pickb[3] = {0, 3, 7};
            static uint16_t ab[240 * 240], rest[240 * 240];
            uint32_t q, x2, y2, f, i2, pk[3], npk = 0, ishort = 0, tshort = 99999u, ilong = 0, tlong = 0;
            mo_qr = rs_qw; bw_ring = 0xFFFFFFFFu; memset(bw_struck, 0, sizeof bw_struck); memset(bw_sl, 0, sizeof bw_sl); bw_wclear(); bw_scan = 0;
            way_pick(WAY_CONTROL); recompute(); ui_tone_view = 1; SILENCE();
            for (i2 = 0; i2 < list.n && i2 < 40u; i2++) {                     /* (three rings that ring long, and the one that rings the shortest: as they sound, 40 dB down) */
                uint32_t pk0, tk;
                SILENCE(); STRIKE(&list.m[i2]); FEED(1);
                pk0 = rs_ring_level(list.m[i2].ring);
                for (tk = 1; tk < 400u; tk++) { FEED(9); if (rs_ring_level(list.m[i2].ring) * 100u < pk0) break; }
                if (tk >= 40u && npk < 3u && (npk == 0u || list.m[i2].ring != list.m[pk[npk - 1u]].ring)) pk[npk++] = i2;
                if (tk * 50u < tshort) { tshort = tk * 50u; ishort = i2; }
                if (tk * 50u > tlong) { tlong = tk * 50u; ilong = i2; }
            }
            SILENCE(); mo_qr = rs_qw;
            if (npk < 3u) { printf("FAIL bowl: fewer than three rings that sound for 2 s or more\n"); bad++; pk[0] = 3; pk[1] = 8; pk[2] = 12; }
            for (q = 0; q < 3u; q++) {                                        /* the page at rest for three rings: the pool is flat and empty, the readout is for the ring under the cursor */
                char nm[24];
                uint32_t flat = 0, tot = 0, ledge = 0;
                ui_tone_i = pickb[q]; fm1_ms += 2000u; snprintf(nm, sizeof nm, "bowl-rest-%u", q);
                page(base, nm, PG_TONE);
                for (y2 = 178; y2 < 200u; y2++) for (x2 = 0; x2 < 240u; x2++) tot += fb[y2 * 240u + x2] != C_BG;
                for (y2 = 48; y2 < 156u; y2++) for (x2 = 12; x2 < 228u; x2++) { flat += fb[y2 * 240u + x2] != fb[80u * 240u + 120u]; ledge += fb[y2 * 240u + x2] == VZ_PACK(154, 152, 145); }
                if (flat != 0u || ledge != 0u) { printf("FAIL bowl: ring %u at rest: the pool is not one flat colour (%u pixels, %u of a ledge)\n", pickb[q], flat, ledge); bad++; }
                if (tot < 150u) { printf("FAIL bowl: ring %u: the readout under the pool is not drawn (%u pixels)\n", pickb[q], tot); bad++; }
            }
            {   /* the SIZE readout is the site's number, and the partials counted are the ones the plate drew */
                uint32_t i3, badn = 0;
                for (i3 = 0; i3 < RS_NRINGS; i3++) {
                    uint32_t amp[8], inc[8];
                    vz_vib v;
                    vz_vib_make(&v, &RS_RINGS[i3], set.heard, 96);
                    if ((uint32_t)v.n != bw_heard(&RS_RINGS[i3], amp, inc)) badn++;
                }
                if (badn) { printf("FAIL bowl: the partials counted differ from the plate's in %u rings\n", badn); bad++; }
            }
            {   /* the envelope: all of it at the strike, a quarter at half the time, nothing at the end, and then it stays off */
                uint32_t e0, e1, e2;
                bw_ring = 5u; bw_struck[5] = 10000u;
                e0 = bw_env(10000u, 4000u); e1 = bw_env(12000u, 4000u); e2 = bw_env(14000u, 4000u);
                if (e0 != 256u || e1 != 64u || e2 != 0u) { printf("FAIL bowl: the envelope is %u %u %u (256 64 0 wanted)\n", e0, e1, e2); bad++; }
                if (bw_env(14500u, 4000u) != 0u || bw_env(10000u, 4000u) != 256u) { printf("FAIL bowl: the envelope is on after its time or not at the strike\n"); bad++; }
                bw_ring = 6u;
                if (bw_env(10000u, 4000u) != 0u) { printf("FAIL bowl: a ring not struck rings\n"); bad++; }
                bw_struck[5] = 0u;
            }
            {   /* at rest nothing moves: not the pool, not the readout */
                uint32_t moved = 0;
                memset(bw_struck, 0, sizeof bw_struck); memset(bw_sl, 0, sizeof bw_sl); bw_wclear();
                ui_tone_i = 3; fm1_ms += 2000u; page(base, "pool-rest", PG_TONE);
                TICKS(6); memcpy(ab, fb, sizeof ab); memcpy(rest, fb, sizeof rest);
                for (f = 0; f < 5u; f++) {                                   /* (five more pictures, half a second apart) */
                    TICKS(10);
                    for (y2 = 44; y2 < 202u; y2++) for (x2 = 4; x2 < 236u; x2++) moved += ab[y2 * 240u + x2] != fb[y2 * 240u + x2];
                }
                if (moved) { printf("FAIL bowl: the page at rest moves (%u pixels changed in 2.5 s)\n", moved); bad++; }
                printf("bowl page at rest: %u pixels changed in 2.5 s\n", moved);
            }
            {   /* ONE RING STRUCK: its bowl grows into the pool, the water moves over the whole pool, the bowl leaves and the water settles and stops, flat again */
                uint32_t q4[4] = {0, 0, 0, 0}, n4[4] = {0, 0, 0, 0}, T = bw_decay_ms(&RS_RINGS[list.m[pk[0]].ring]), shelf = 0, sh2 = 0, nsl = 0, live0 = 0;
                static uint8_t ever[BW_PW * BW_PH];
                static uint16_t wr[BW_PW * BW_PH];
                int32_t cxm = 0;
                ui_tone_i = pk[0]; fm1_ms += 2000u; page(base, "pool-rest-2", PG_TONE); TICKS(4);
                memset(ever, 0, sizeof ever);
                for (y2 = 0; y2 < BW_PH; y2++) for (x2 = 0; x2 < BW_PW; x2++) wr[y2 * BW_PW + x2] = fb[(44u + 2u * y2) * 240u + 8u + 2u * x2];
                live0 = bw_live;
                STRIKE(&list.m[pk[0]]); TICKS(1); shot(base, "pool-struck-1");
                for (f = 0; f < 80u; f++) {                                   /* (four seconds) */
                    TICKS(1);
                    for (y2 = 1; y2 < BW_PH - 1u; y2++) for (x2 = 1; x2 < BW_PW - 1u; x2++)
                        if (fb[(44u + 2u * y2) * 240u + 8u + 2u * x2] != wr[y2 * BW_PW + x2]) ever[y2 * BW_PW + x2] = 1;
                    if (f == 3u) shot(base, "pool-struck-4");
                    if (f == 11u) {
                        shot(base, "pool-struck-12");
                        for (y2 = 44; y2 < 160u; y2++) for (x2 = 12; x2 < 228u; x2++) shelf += fb[y2 * 240u + x2] == VZ_PACK(154, 152, 145);        /* (the bowl's ledge) */
                        nsl = bw_nsl_on(); cxm = bw_find(list.m[pk[0]].ring)->cx16;
                    }
                    if (f == 23u) shot(base, "pool-struck-24");
                    if (f == 47u) shot(base, "pool-struck-48");
                }
                for (y2 = 1; y2 < BW_PH - 1u; y2++) for (x2 = 1; x2 < BW_PW - 1u; x2++) { uint32_t qi = (x2 >= BW_PW / 2u) + 2u * (y2 >= BW_PH / 2u); n4[qi]++; q4[qi] += ever[y2 * BW_PW + x2]; }
                if (!live0 && !bw_live && T > 1000u) printf("note: the water has already stopped %u ms after the strike\n", 4000u);
                if (shelf < 24u) { printf("FAIL bowl: a ring struck 0.6 s ago has no bowl in the pool (%u pixels of its ledge)\n", shelf); bad++; }
                if (nsl != 1u) { printf("FAIL bowl: one ring struck, %u bowls in the pool\n", nsl); bad++; }
                if (cxm < 104 * 16 || cxm > 120 * 16) { printf("FAIL bowl: the only bowl is not in the middle of the pool (%d)\n", (int)(cxm / 16)); bad++; }
                for (q = 0; q < 4u; q++) if (q4[q] * 100u < n4[q] * 50u) { printf("FAIL water: quarter %u of the pool moved in only %u of %u places\n", q, q4[q], n4[q]); bad++; }
                printf("water: places that moved in each quarter of the pool %u %u %u %u of %u %u %u %u; one bowl in the pool, at x %d\n", q4[0], q4[1], q4[2], q4[3], n4[0], n4[1], n4[2], n4[3], (int)(cxm / 16));
                fm1_ms += T; TICKS(2);                                       /* (the ring has died away) */
                for (f = 0; f < 400u && (bw_live || bw_nsl_on() || bw_nsl_any()); f++) TICKS(1);
                shot(base, "pool-settled");
                if (bw_live) { printf("FAIL water: the water has not stopped %u ms after the ring died away\n", f * 50u + 100u); bad++; }
                if (bw_nsl_any()) { printf("FAIL bowl: the bowl is still in the pool %u ms after the ring died away\n", f * 50u + 100u); bad++; }
                for (y2 = 44; y2 < 170u; y2++) for (x2 = 4; x2 < 236u; x2++) sh2 += rest[y2 * 240u + x2] != fb[y2 * 240u + x2];
                if (sh2) { printf("FAIL bowl: after the ring has died away %u pixels differ from the page at rest\n", sh2); bad++; }
                printf("water and bowl: both gone %u ms after the ring died away, %u pixels differ from rest\n", f * 50u, sh2);
                {   /* struck again: it moves again */
                    uint32_t mv = 0;
                    memcpy(ab, fb, sizeof ab);
                    STRIKE(&list.m[pk[0]]); TICKS(12);
                    for (y2 = 48; y2 < 156u; y2++) for (x2 = 12; x2 < 228u; x2++) mv += ab[y2 * 240u + x2] != fb[y2 * 240u + x2];
                    if (mv < 1000u) { printf("FAIL water: struck a second time only %u pixels moved in 0.6 s\n", mv); bad++; }
                }
            }
            SILENCE(); memset(bw_struck, 0, sizeof bw_struck); memset(bw_sl, 0, sizeof bw_sl); bw_wclear();
            {   /* A CHORD: three rings struck together are three bowls side by side, none on another, all inside the pool, and the pool is moving */
                uint32_t i3, mv = 0;
                ui_tone_i = pk[0]; fm1_ms += 2000u; page(base, "bowl-chord-pre", PG_TONE); TICKS(2);
                memcpy(ab, fb, sizeof ab);
                for (i3 = 0; i3 < 3u; i3++) STRIKE(&list.m[pk[i3]]);
                TICKS(12); shot(base, "bowl-chord");
                if (bw_nsl_on() != 3u) { printf("FAIL bowl: a chord of three rings gives %u bowls in the pool\n", bw_nsl_on()); bad++; }
                else {
                    uint32_t a, b2, bad2 = 0;
                    for (a = 0; a < BW_NS; a++) for (b2 = a + 1u; b2 < BW_NS; b2++)
                        if (bw_sl[a].st && bw_sl[b2].st) { int32_t d = (int32_t)bw_sl[a].cx16 - bw_sl[b2].cx16; if (d < 0) d = -d; if (d < 16 * (bw_sl[a].rd + bw_sl[b2].rd)) bad2++; }
                    for (a = 0; a < BW_NS; a++) if (bw_sl[a].st && (bw_sl[a].cx16 / 16 - bw_sl[a].rd < 4 || bw_sl[a].cx16 / 16 + bw_sl[a].rd > BW_SW - 4)) bad2++;
                    if (bad2) { printf("FAIL bowl: in a chord of three %u bowls overlap or leave the pool\n", bad2); bad++; }
                }
                for (y2 = 48; y2 < 156u; y2++) for (x2 = 12; x2 < 228u; x2++) mv += ab[y2 * 240u + x2] != fb[y2 * 240u + x2];
                if (mv < 2000u) { printf("FAIL water: a chord moved only %u pixels of the pool in 0.6 s\n", mv); bad++; }
                printf("chord: %u bowls in the pool, %u pool pixels moved in 0.6 s\n", bw_nsl_on(), mv);
            }
            SILENCE(); memset(bw_struck, 0, sizeof bw_struck); memset(bw_sl, 0, sizeof bw_sl); bw_wclear();
            {   /* STACKING: rings struck one after another stand in the pool in the order they were struck, and stay while they ring */
                uint32_t i3, okord = 1;
                int32_t cprev = -1;
                ui_tone_i = pk[0]; fm1_ms += 2000u; page(base, "bowl-stack-pre", PG_TONE); TICKS(2);
                for (i3 = 0; i3 < 3u; i3++) {
                    char nm[24];
                    STRIKE(&list.m[pk[i3]]); TICKS(8);
                    if (bw_nsl_on() != i3 + 1u) { printf("FAIL bowl: %u rings struck one by one, %u bowls in the pool\n", i3 + 1u, bw_nsl_on()); bad++; }
                    snprintf(nm, sizeof nm, "bowl-stack-%u", i3 + 1u); shot(base, nm);
                }
                TICKS(10);
                for (i3 = 0; i3 < 3u; i3++) {
                    bw_slot *s = bw_find(list.m[pk[i3]].ring);
                    if (!s || s->cx16 <= cprev) okord = 0; else cprev = s->cx16;
                }
                if (!okord) { printf("FAIL bowl: the bowls are not in the order the rings were struck\n"); bad++; }
                printf("stacking: three rings struck one by one, %u bowls, in order: %s\n", bw_nsl_on(), okord ? "yes" : "no");
            }
            SILENCE(); memset(bw_struck, 0, sizeof bw_struck); memset(bw_sl, 0, sizeof bw_sl); bw_wclear();
            {   /* LEAVING: a ring that dies away takes its bowl out of the pool and the others close up; the ones that ring stay */
                uint32_t rl = list.m[ishort].ring, rk = list.m[ilong].ring;
                int32_t c0, c1;
                ui_tone_i = pk[0]; fm1_ms += 2000u; page(base, "bowl-leave-pre", PG_TONE); TICKS(2);
                STRIKE(&list.m[ishort]); STRIKE(&list.m[ilong]); TICKS(6);
                if (tlong < tshort + 2000u) { printf("FAIL bowl: no ring sounds 2 s longer than the shortest (%u, %u ms)\n", tshort, tlong); bad++; }
                if (bw_nsl_on() != 2u) { printf("FAIL bowl: two rings struck, %u bowls\n", bw_nsl_on()); bad++; }
                c0 = bw_find(rk) ? bw_find(rk)->cx16 : 0;
                TICKS((tshort - 300u) / 50u); TICKS(1); shot(base, "bowl-leaving-1");
                TICKS(2); shot(base, "bowl-leaving-2");
                TICKS(20);
                if (bw_find(rl)) { printf("FAIL bowl: the short ring died away %u ms ago and its bowl is still in the pool\n", 1000u); bad++; }
                if (!bw_find(rk) || bw_find(rk)->st != 1u) { printf("FAIL bowl: the long ring still rings and its bowl is gone\n"); bad++; }
                c1 = bw_find(rk) ? bw_find(rk)->cx16 : 0;
                if (c1 == c0) { printf("FAIL bowl: the bowl that stays did not move over when the other left\n"); bad++; }
                if (c1 < 104 * 16 || c1 > 120 * 16) { printf("FAIL bowl: the bowl that stays is not in the middle of the pool (%d)\n", (int)(c1 / 16)); bad++; }
                printf("leaving: the short ring's bowl is gone, the long ring's moved from x %d to x %d\n", (int)(c0 / 16), (int)(c1 / 16));
            }
            SILENCE(); memset(bw_struck, 0, sizeof bw_struck); memset(bw_sl, 0, sizeof bw_sl); bw_wclear();
            {   /* THE BOWL FOLLOWS THE SOUND (3.7): a note held keeps its bowl past the ring's own decay time, and when it is let go the bowl leaves once the ring has faded;
                 * the bowls are the big ones (half width 26 to 52, depth 20 to 46 at full size) */
                uint32_t rr = list.m[ishort].ring, tk, held_ok = 1, gone = 0, big = 1, r2;
                memset(bw_struck, 0, sizeof bw_struck); memset(bw_sl, 0, sizeof bw_sl); bw_wclear(); SILENCE(); mo_qr = rs_qw;
                ui_tone_i = ishort; fm1_ms += 2000u; page(base, "bowl-held-pre", PG_TONE); TICKS(2);
                rs_post_ex(1u, rr + 1u, 100u, rr, 65536u, set.heard, set.dscale, 0u, 0u, 0u, 8u, 0u, 0u);        /* (sustain 8: held at full strength) */
                for (tk = 0; tk < 2u * tshort / 50u + 20u; tk++) { TICKS(1); if (!bw_find(rr) || bw_find(rr)->st != 1u) held_ok = 0; }
                shot(base, "bowl-held");
                rs_post(2u, rr + 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u);                                                /* (let go) */
                for (tk = 0; tk < tlong / 50u && !gone; tk++) { TICKS(1); if (!bw_find(rr)) gone = tk + 1u; }
                if (!held_ok) { printf("FAIL bowl: a note held for twice the ring's time lost its bowl\n"); bad++; }
                if (!gone || gone * 50u > tshort + 3000u) { printf("FAIL bowl: the held note was let go and its bowl is %s (%u ms)\n", gone ? "late" : "still there", gone * 50u); bad++; }
                for (r2 = 0; r2 < RS_NRINGS; r2++) {
                    bw_slot t3;
                    bw_slot_set(&t3, r2, 1u, 256);
                    if (t3.R < 26u || t3.R > 52u || t3.H < 20u || t3.H > 46u) big = 0;
                }
                if (!big) { printf("FAIL bowl: a bowl is outside 26..52 wide, 20..46 deep\n"); bad++; }
                printf("held: the bowl stood while the note was held and left %u ms after it was let go; all %u bowls are 26..52 wide, 20..46 deep\n", gone * 50u, (unsigned)RS_NRINGS);
            }
            SILENCE(); memset(bw_struck, 0, sizeof bw_struck); memset(bw_sl, 0, sizeof bw_sl); bw_wclear();
            {   /* THE WATER FOLLOWS THE NOTE (3.7): a low note pushes it slowly and splashes broad, a high one quickly and small; a free-mode octave moves it up */
                uint32_t rlo = 0, rhi = 0, a, b2, mono = 1, pairs = 0, zc[2], w2, x3;
                bw_slot sl[3];
                for (a = 0; a < RS_NRINGS; a++) { if (RS_RINGS[a].mhz < RS_RINGS[rlo].mhz) rlo = a; if (RS_RINGS[a].mhz > RS_RINGS[rhi].mhz) rhi = a; }
                bw_slot_set(&sl[0], rlo, 1u, 256); bw_slot_set(&sl[1], rhi, 1u, 256);
                for (a = 0; a < RS_NRINGS; a += 7u) for (b2 = 0; b2 < RS_NRINGS; b2 += 11u) {
                    bw_slot x1, x2;
                    if (RS_RINGS[a].mhz >= RS_RINGS[b2].mhz) continue;
                    bw_slot_set(&x1, a, 1u, 256); bw_slot_set(&x2, b2, 1u, 256);
                    pairs++; if (x1.fq[0] > x2.fq[0]) mono = 0;
                }
                if (!(sl[0].pq < sl[1].pq && sl[0].fq[0] >= 700u && sl[1].fq[0] <= 6500u && sl[1].fq[0] > sl[0].fq[0] + 1500u && mono)) {
                    printf("FAIL water: low ring pq %u at %u mHz, high ring pq %u at %u mHz, %u pairs in order: %u\n", sl[0].pq, sl[0].fq[0], sl[1].pq, sl[1].fq[0], pairs, mono); bad++;
                }
                for (w2 = 0; w2 < 2u; w2++) {                                 /* the waves themselves: more crests along the pool for the high note than for the low */
                    uint32_t rg = w2 ? rhi : rlo, cr = 0;
                    int32_t prev = 0;
                    memset(bw_struck, 0, sizeof bw_struck); memset(bw_sl, 0, sizeof bw_sl); bw_wclear(); SILENCE(); mo_qr = rs_qw;
                    ui_tone_i = 0; fm1_ms += 2000u; page(base, "water-pitch-pre", PG_TONE); TICKS(2);
                    rs_post_ex(1u, rg + 1u, 127u, rg, 65536u, 1u, 2u, 0u, 0u, 0u, 8u, 0u, 0u);      /* (one partial, held: the push goes on at the note's own rate) */
                    TICKS(50);
                    {
                        const int16_t *c = bw_cur();
                        int32_t row = bw_srow(&bw_sl[0]) + 8;
                        for (x3 = 2; x3 < BW_PW - 2u; x3++) {
                            int32_t v = c[row * BW_PW + x3];
                            if (v > 12) { if (prev < 0) cr++; prev = 1; } else if (v < -12) { if (prev > 0) cr++; prev = -1; }
                        }
                    }
                    zc[w2] = cr;
                    if (w2) { char nm[24]; snprintf(nm, sizeof nm, "water-high"); shot(base, nm); } else shot(base, "water-low");
                }
                if (!(zc[1] > zc[0] + 3u)) { printf("FAIL water: the crests along the pool: %u for the low note, %u for the high one\n", zc[0], zc[1]); bad++; }
                {                                                             /* a free-mode octave up (ratio x2) moves the drive up */
                    uint32_t rg = list.m[3].ring;
                    bw_slot nom, up;
                    memset(bw_sl, 0, sizeof bw_sl); SILENCE(); mo_qr = rs_qw;
                    bw_slot_set(&nom, rg, 1u, 256);
                    rs_post_ex(1u, rg + 1u, 100u, rg, 131072u, set.heard, set.dscale, 0u, 0u, 0u, 0u, 0u, 0u); FEED(2);
                    bw_slot_set(&up, rg, 1u, 256);
                    SILENCE();
                    if (!(up.pq > nom.pq + 20u && up.fq[0] > nom.fq[0])) { printf("FAIL water: a free-mode octave up: pq %u to %u, rate %u to %u mHz\n", nom.pq, up.pq, nom.fq[0], up.fq[0]); bad++; }
                    printf("water: pitch %u (%u mHz) to %u (%u mHz) over the ring range, %u crests low and %u high, an octave up moves pq %u to %u\n", sl[0].pq, sl[0].fq[0], sl[1].pq, sl[1].fq[0], zc[0], zc[1], nom.pq, up.pq);
                }
            }
            SILENCE(); memset(bw_struck, 0, sizeof bw_struck); memset(bw_sl, 0, sizeof bw_sl); bw_wclear();
            {   /* THE PERSONAL SETTINGS (3.7): STAY, WAVES, LOOK, NOTICE, and CLEAR */
                uint32_t sv = set.pool, ring = list.m[3].ring, tl[4], st2, w2, bad0 = bad;
                int32_t amp[4];
                uint32_t px[3], l2;
                /* STAY: how long the bowl of a struck ring stays, by the ticks it is there after the strike */
                for (st2 = 0; st2 < 4u; st2++) {
                    uint32_t t2 = 0, there = 1;
                    set.pool = (uint8_t)(st2 == 1u ? 1u : st2 == 0u ? 0u : st2);          /* (stored: 0 auto, 1 short, 2 long, 3 hold) */
                    memset(bw_struck, 0, sizeof bw_struck); memset(bw_sl, 0, sizeof bw_sl); bw_wclear(); SILENCE(); mo_qr = rs_qw;
                    ui_tone_i = 0; fm1_ms += 2000u; if (st2 == 0u) page(base, "pool-stay-pre", PG_TONE); else ui_tone_live(); TICKS(2);
                    rs_post_ex(1u, ring + 1u, 100u, ring, 65536u, set.heard, 2u, 0u, 0u, 0u, 0u, 0u, 0u);
                    TICKS(4);
                    while (there && t2 < 400u) { TICKS(1); t2++; there = bw_sl[0].st == 1u || bw_sl[1].st == 1u; }
                    tl[st2] = t2;
                }
                set.pool = 3u;                                                           /* (hold: still there at 400 ticks, and after a visit to another page) */
                ui_tone_view = 2; page(base, "pool-hold-away", PG_TONE); fm1_ms += 2000u; ui_tone_view = 1; page(base, "pool-hold-back", PG_TONE);
                {
                    uint32_t held = 0, i2;
                    for (i2 = 0; i2 < BW_NS; i2++) held += bw_sl[i2].st == 1u && bw_sl[i2].ring == ring;
                    if (!(tl[1] < tl[0] && tl[0] < tl[2] && tl[3] >= 400u && held == 1u)) {
                        printf("FAIL stay: ticks short %u, auto %u, long %u, hold %u (still there after a visit: %u)\n", tl[1], tl[0], tl[2], tl[3], held); bad++;
                    }
                }
                /* WAVES: the splash is calm < normal < strong < wild (stored 1 0 2 3) */
                for (w2 = 0; w2 < 4u; w2++) {
                    bw_slot s0;
                    int32_t hi = 0;
                    uint32_t x4, y4;
                    set.pool = (uint8_t)(w2 << 2);
                    memset(bw_sl, 0, sizeof bw_sl); bw_wclear(); bw_slot_set(&s0, ring, 1u, 256); s0.cx16 = 800;
                    bw_sl[0] = s0;
                    bw_seed(&bw_sl[0], 256u);
                    for (y4 = 1; y4 < BW_PH - 1u; y4++) for (x4 = 1; x4 < BW_PW - 1u; x4++) { int32_t v = bw_cur()[y4 * BW_PW + x4]; if (v > hi) hi = v; }
                    amp[w2] = hi;
                }
                if (!(amp[1] < amp[0] && amp[0] < amp[2] && amp[2] < amp[3])) { printf("FAIL waves: splash height normal %d, calm %d, strong %d, wild %d\n", amp[0], amp[1], amp[2], amp[3]); bad++; }
                /* LOOK: the still water is the look's own colour, and each look is a different one */
                for (l2 = 0; l2 < 3u; l2++) {
                    set.pool = (uint8_t)(l2 << 4);
                    memset(bw_sl, 0, sizeof bw_sl); bw_wclear();
                    bw_pool_draw();
                    px[l2] = cv_px[(2u * 40u) * (2u * BW_PW) + 2u * 50u];
                }
                if (!(px[0] != px[1] && px[1] != px[2] && px[0] != px[2] && px[0] == swap16(VZ_PACK(208, 233, 233)))) { printf("FAIL look: still water %04x %04x %04x\n", px[0], px[1], px[2]); bad++; }
                for (l2 = 0; l2 < 3u; l2++) {                                  /* the three looks with three bowls in them, to be seen */
                    static const char *const LN[3] = {"pool-look-teal", "pool-look-ink", "pool-look-sand"};
                    set.pool = (uint8_t)(l2 << 4);
                    memset(bw_struck, 0, sizeof bw_struck); memset(bw_sl, 0, sizeof bw_sl); bw_wclear(); SILENCE(); mo_qr = rs_qw;
                    ui_tone_i = 0; fm1_ms += 2000u; ui_tone_live();
                    TICKS(2); STRIKE(&list.m[3]); STRIKE(&list.m[9]); STRIKE(&list.m[14]); TICKS(30);
                    page(base, LN[l2], PG_TONE);
                }
                /* STAY on the bars: the bars of a struck ring stay shown by the same setting (short 3/4 of the time, long and hold 3/2) */
                {
                    uint32_t ms0 = bw_decay_ms(&RS_RINGS[ring]), s0, s1, s2, s3;
                    set.pool = 1u; s0 = bw_stay_ms(ms0);
                    set.pool = 0u; s1 = bw_stay_ms(ms0);
                    set.pool = 2u; s2 = bw_stay_ms(ms0);
                    set.pool = 3u; s3 = bw_stay_ms(ms0);
                    if (!(s0 < s1 && s1 < s2 && s2 == s3 && s1 == ms0)) { printf("FAIL stay on the bars: %u %u %u %u of %u ms\n", s0, s1, s2, s3, ms0); bad++; }
                }
                /* NOTICE: a note on the hint line stays twice as long on every page */
                set.pool = 0u; { uint32_t a0 = msg_ms(); set.pool = 0x40u; if (!(a0 == 1800u && msg_ms() == 3600u)) { printf("FAIL notice: %u then %u ms\n", a0, msg_ms()); bad++; } }
                /* the saved byte: every value stays inside its choices; a 3.6 blob (0) is the defaults */
                set.pool = 0xFFu; set_check();
                if (set.pool & 0x80u || PL_LOOK(set.pool) > 2u) { printf("FAIL pool byte: %02x after the check\n", set.pool); bad++; }
                set.pool = 0u;
                /* CLEAR: bowls gone, water still, nothing counted as struck */
                memset(bw_struck, 0, sizeof bw_struck); memset(bw_sl, 0, sizeof bw_sl); bw_wclear(); SILENCE(); mo_qr = rs_qw;
                ui_tone_i = 0; fm1_ms += 2000u; page(base, "pool-clear-pre", PG_TONE); TICKS(2);
                STRIKE(&list.m[3]); STRIKE(&list.m[5]); STRIKE(&list.m[9]); TICKS(6);
                {
                    uint32_t i2, before = 0, after = 0, strikes = 0;
                    for (i2 = 0; i2 < BW_NS; i2++) before += bw_sl[i2].st != 0u;
                    page(base, "pool-clear-three", PG_TONE);
                    SILENCE(); bw_clear(); mo_qr = rs_qw;
                    page(base, "pool-cleared", PG_TONE);
                    for (i2 = 0; i2 < BW_NS; i2++) after += bw_sl[i2].st != 0u;
                    for (i2 = 0; i2 < RS_NRINGS; i2++) strikes += bw_struck[i2] != 0u;
                    TICKS(6);
                    for (i2 = 0; i2 < BW_NS; i2++) after += bw_sl[i2].st != 0u;
                    if (!(before == 3u && after == 0u && strikes == 0u && !bw_live)) { printf("FAIL clear: bowls %u before, %u after, %u rings counted as struck, water moving %u\n", before, after, strikes, (unsigned)bw_live); bad++; }
                    STRIKE(&list.m[3]); TICKS(4);
                    for (i2 = 0, after = 0; i2 < BW_NS; i2++) after += bw_sl[i2].st == 1u;
                    if (after != 1u) { printf("FAIL clear: a ring struck after it has %u bowls\n", after); bad++; }
                }
                set.pool = (uint8_t)sv; SILENCE(); memset(bw_struck, 0, sizeof bw_struck); memset(bw_sl, 0, sizeof bw_sl); bw_wclear();
                printf("pool settings: stay %u < %u < %u < hold (ticks), splash %d %d %d %d, looks differ, bars follow stay, notices last twice as long, clear empties the pool%s\n", tl[1], tl[0], tl[2], amp[1], amp[0], amp[2], amp[3], bad == bad0 ? "" : " (SOME FAILED)");
            }
            {   /* THE FRAME-TIME GUARD (3.7): slow frames take steps away from the water, then the drawing; quick frames give them back */
                uint32_t k2, s_fast, s_mid, s_slow, s_back, sk_slow, wt1, wt2, n1, n2, n3, n4, late;
                bw_cost = 0; bw_slow = 0; bw_skip = 0;
                for (k2 = 0; k2 < 12u; k2++) bw_guard(8u);
                s_fast = bw_slow;
                for (k2 = 0; k2 < 12u; k2++) bw_guard(30u);
                s_mid = bw_slow;
                for (k2 = 0; k2 < 12u; k2++) bw_guard(45u);
                s_slow = bw_slow;
                for (k2 = 0; k2 < 12u; k2++) bw_guard(75u);
                sk_slow = bw_skip;
                n1 = bw_due(1000u, 960u, &wt1); wt2 = 0; n2 = bw_due(2000u, 1000u, &wt2); late = wt2;      /* (slowest: one step, and a late frame does not catch up) */
                for (k2 = 0; k2 < 20u; k2++) bw_guard(8u);
                s_back = bw_slow;
                n3 = bw_due(3000u, 2900u, &wt1); n4 = bw_due(3100u, 3050u, &wt2);              /* (quick again: three a frame at most, two for 50 ms) */
                if (!(s_fast == 0u && s_mid == 1u && s_slow == 2u && sk_slow == 1u && n1 == 1u && n2 == 1u && late == 2000u && s_back == 0u && bw_skip == 0u && n3 == 3u && n4 == 2u)) {
                    printf("FAIL guard: slow after fast %u, 30 ms %u, 45 ms %u, skip at 75 ms %u, steps %u %u (wt %u), back %u skip %u, steps %u %u\n", s_fast, s_mid, s_slow, sk_slow, n1, n2, late, s_back, (unsigned)bw_skip, n3, n4); bad++;
                }
                printf("guard: quick frames 0 taken off, 30 ms 1, 45 ms 2, 75 ms also every other frame, quick again 0; the steps a frame may take 3, then 1\n");
                bw_cost = 0; bw_slow = 0; bw_skip = 0;
            }
            {   /* TOO MANY: twelve rings struck together: eight bowls at most, scaled to fit the pool, and all of them go when the rings die away */
                uint32_t i3, bad2 = 0, a, tmax = 0;
                ui_tone_i = 3; fm1_ms += 2000u; page(base, "bowl-many-pre", PG_TONE); TICKS(2);
                rs_budget = 400u;                                            /* (the voices' budget raised for this one: none of the twelve is cut short, and the eight places all fill) */
                for (i3 = 0; i3 < 12u; i3++) { STRIKE(&list.m[i3]); if (bw_decay_ms(&RS_RINGS[list.m[i3].ring]) > tmax) tmax = bw_decay_ms(&RS_RINGS[list.m[i3].ring]); }
                TICKS(14); shot(base, "bowl-many");
                rs_budget = RS_PBUDGET;
                if (bw_nsl_on() != 8u) { printf("FAIL bowl: twelve rings struck, %u bowls in the pool (8 wanted)\n", bw_nsl_on()); bad++; }
                for (a = 0; a < BW_NS; a++) if (bw_sl[a].st && (bw_sl[a].cx16 / 16 - bw_sl[a].rd < 2 || bw_sl[a].cx16 / 16 + bw_sl[a].rd > BW_SW - 2 || bw_sl[a].rd < 2)) bad2++;
                if (bad2) { printf("FAIL bowl: with eight bowls %u leave the pool or vanish\n", bad2); bad++; }
                TICKS((tmax + 500u) / 50u + 2u);
                for (f = 0; f < 400u && (bw_live || bw_nsl_any()); f++) TICKS(1);
                if (bw_nsl_any() || bw_live) { printf("FAIL bowl: after all the rings have died away the pool has %u bowls and the water moves (live %u, max %d)\n", bw_nsl_any(), (uint32_t)bw_live, (int)bw_mx); bad++; }
                printf("many: eight bowls of twelve rings in the pool, all gone after %u ms\n", f * 50u);
            }
            {   /* the page drawn again while a ring rings keeps its bowl; drawn after a while away it shows the rings that sound, whole */
                uint32_t kept, whole;
                memset(bw_struck, 0, sizeof bw_struck); memset(bw_sl, 0, sizeof bw_sl); bw_wclear();
                ui_tone_i = pk[0]; fm1_ms += 2000u; page(base, "bowl-redraw-pre", PG_TONE); TICKS(2);
                STRIKE(&list.m[pk[0]]); STRIKE(&list.m[pk[1]]); TICKS(10);
                page(base, "bowl-redraw", PG_TONE); kept = bw_nsl_on();
                FEED(180); fm1_ms += 1000u;                                   /* (a second away from the page: the sound goes on, no frames are drawn) */
                page(base, "bowl-back", PG_TONE);
                whole = bw_find(list.m[pk[0]].ring) && bw_find(list.m[pk[0]].ring)->f == 256 && bw_find(list.m[pk[1]].ring) && bw_find(list.m[pk[1]].ring)->f == 256;
                if (kept != 2u || bw_nsl_on() != 2u || !whole) { printf("FAIL bowl: redrawn while two rings ring: %u bowls, after a second away %u (whole %u)\n", kept, bw_nsl_on(), whole); bad++; }
                printf("redraw: %u bowls kept, %u after a second away, whole: %u\n", kept, bw_nsl_on(), whole);
            }
            SILENCE(); memset(bw_struck, 0, sizeof bw_struck); memset(bw_sl, 0, sizeof bw_sl); bw_wclear();
            {   /* THE DECAY PICTURE, ALIVE (3.5): still at rest, a cursor runs along the time axis when the ring is struck, plain again when the time is up */
                static uint16_t fr[240 * 240];
                uint32_t d1 = 0, d2 = 0, d3 = 0, fx, fy, fT = (uint32_t)RS_RINGS[list.m[3].ring].decay_cs * 10u;
                bw_struck[list.m[3].ring] = 0u;
                ui_tone_i = 3; ui_tone_view = 2; fm1_ms += 20000u; page(base, "fade-rest", PG_TONE); TICKS(4);
                memcpy(fr, fb, sizeof fr);
                STRIKE(&list.m[3]); TICKS(6); shot(base, "fade-struck-1");
                for (fy = 44; fy < 124u; fy++) for (fx = 8; fx < 232u; fx++) d1 += fr[fy * 240u + fx] != fb[fy * 240u + fx];
                memcpy(ab, fb, sizeof ab);
                TICKS(30); shot(base, "fade-struck-2");
                for (fy = 44; fy < 124u; fy++) for (fx = 8; fx < 232u; fx++) d2 += ab[fy * 240u + fx] != fb[fy * 240u + fx];
                fm1_ms += fT + 300u; TICKS(2); shot(base, "fade-done");
                for (fy = 44; fy < 124u; fy++) for (fx = 8; fx < 232u; fx++) d3 += fr[fy * 240u + fx] != fb[fy * 240u + fx];
                if (d1 < 100u) { printf("FAIL fade: struck 0.3 s ago only %u pixels differ from the picture at rest\n", d1); bad++; }
                if (d2 < 500u) { printf("FAIL fade: the cursor moved only %u pixels in 1.5 s\n", d2); bad++; }
                if (d3 != 0u) { printf("FAIL fade: after the decay time %u pixels differ from the plain picture\n", d3); bad++; }
                printf("fade: the picture is struck: %u pixels differ at 0.3 s, the cursor moves %u pixels in 1.5 s, plain again after (%u differ)\n", d1, d2, d3);
                ui_tone_view = 1; bw_struck[list.m[3].ring] = 0u;
            }
            {   /* EVERY RING (3.7): a ring that is not the one under the cursor is struck, and every picture shows it; the decay picture cuts into bands, one for each ring */
                static uint16_t plain[240 * 240];
                uint32_t v, fy, fx, dv[8], okv = 1, A = 3, B = 9, C2 = 14, nbands, nafter, dpl = 0, T2;
                for (v = 0; v < 8u; v++) {
                    uint32_t d = 0;
                    memset(bw_struck, 0, sizeof bw_struck); memset(bw_sl, 0, sizeof bw_sl); bw_wclear(); SILENCE(); mo_qr = rs_qw; ui_sc_hold = 0; wf_ready = 0; ob_ready = 0;
                    ui_tone_i = A; ui_tone_view = v; fm1_ms += 20000u; page(base, "every-pre", PG_TONE); TICKS(6);
                    memcpy(ab, fb, sizeof ab);
                    STRIKE(&list.m[B]); TICKS(8);
                    for (fy = 44; fy < 170u; fy++) for (fx = 8; fx < 232u; fx++) d += ab[fy * 240u + fx] != fb[fy * 240u + fx];
                    dv[v] = d;
                    if (d < 60u) okv = 0;
                    { char nm[24]; snprintf(nm, sizeof nm, "every-view-%u", v); shot(base, nm); }
                }
                if (!okv) { printf("FAIL every ring: a ring that is not under the cursor was struck and a picture hardly moved: %u %u %u %u %u %u %u %u pixels\n", dv[0], dv[1], dv[2], dv[3], dv[4], dv[5], dv[6], dv[7]); bad++; }
                /* the bands: the ring under the cursor is silent, two others ring */
                memset(bw_struck, 0, sizeof bw_struck); SILENCE(); mo_qr = rs_qw; ui_sc_hold = 0;
                ui_tone_i = A; ui_tone_view = 2; fm1_ms += 20000u; page(base, "bands-pre", PG_TONE); TICKS(4);
                memcpy(plain, fb, sizeof plain);
                STRIKE(&list.m[B]); STRIKE(&list.m[C2]); TICKS(6); shot(base, "bands-3");
                nbands = ui_fb_n;
                T2 = (uint32_t)RS_RINGS[list.m[B].ring].decay_cs * 10u;
                if ((uint32_t)RS_RINGS[list.m[C2].ring].decay_cs * 10u > T2) T2 = (uint32_t)RS_RINGS[list.m[C2].ring].decay_cs * 10u;
                TICKS(T2 / 100u); shot(base, "bands-3-later");
                TICKS(T2 / 100u + 8u);
                nafter = ui_fb_n;
                for (fy = 44; fy < 124u; fy++) for (fx = 8; fx < 232u; fx++) dpl += plain[fy * 240u + fx] != fb[fy * 240u + fx];
                if (nbands != 3u || nafter != 1u || dpl != 0u) { printf("FAIL every ring: the decay picture had %u bands while two other rings rang, %u after, %u pixels off the plain picture\n", nbands, nafter, dpl); bad++; }
                printf("every ring: pictures moved by %u %u %u %u %u %u %u %u pixels, the decay picture had %u bands and is plain again after (%u pixels off)\n", dv[0], dv[1], dv[2], dv[3], dv[4], dv[5], dv[6], dv[7], nbands, dpl);
                ui_tone_view = 1; memset(bw_struck, 0, sizeof bw_struck); SILENCE();
            }
            if (getenv("FD_SEQ")) {                                     /* (the decay picture struck, a picture every 100 ms: for looking at, not a check) */
                uint32_t f;
                bw_struck[list.m[3].ring] = 0u;
                ui_tone_i = 3; ui_tone_view = 2; fm1_ms += 20000u; page(base, "fseq-pre", PG_TONE); TICKS(6);
                STRIKE(&list.m[3]); TICKS(1);
                for (f = 0; f < (uint32_t)atoi(getenv("FD_SEQ")); f++) { char nm[24]; snprintf(nm, sizeof nm, "fseq-%02u", f); shot(base, nm); TICKS(2); }
                ui_tone_view = 1; bw_struck[list.m[3].ring] = 0u;
            }
            if (getenv("BW_SEQ")) {                                     /* (three rings one after another, then a chord, a picture every 100 ms: for looking at, not a check) */
                uint32_t f2;
                ui_tone_i = pk[0]; fm1_ms += 2000u; page(base, "seq-pre", PG_TONE); TICKS(6);
                for (f2 = 0; f2 < (uint32_t)atoi(getenv("BW_SEQ")); f2++) {
                    char nm[24];
                    if (f2 == 2u) STRIKE(&list.m[pk[0]]);
                    if (f2 == 14u) STRIKE(&list.m[pk[1]]);
                    if (f2 == 26u) STRIKE(&list.m[pk[2]]);
                    if (f2 == 52u) { STRIKE(&list.m[0]); STRIKE(&list.m[8]); }
                    snprintf(nm, sizeof nm, "seq-%02u", f2); shot(base, nm); TICKS(2);
                }
                SILENCE(); memset(bw_struck, 0, sizeof bw_struck); memset(bw_sl, 0, sizeof bw_sl); bw_wclear();
            }
            {
                uint32_t y3, x3, ink0 = 0, ink1 = 0;
                ui_tone_view = 1; ui_tone_i = 8; fm1_ms += 2000u; page(base, "bowl-counter", PG_TONE);
                for (y3 = 24; y3 < 42u; y3++) for (x3 = 120; x3 < 164u; x3++) ink0 += fb[y3 * 240u + x3] != C_BG;
                if (ink0 != 0u) { printf("FAIL bowl: the counter is in the title row of the bowl page (%u pixels)\n", ink0); bad++; }
                ui_tone_view = 2; page(base, "strip-fade-counter", PG_TONE);
                for (y3 = 24; y3 < 42u; y3++) for (x3 = 120; x3 < 164u; x3++) ink1 += fb[y3 * 240u + x3] != C_BG;
                if (ink1 < 20u) { printf("FAIL bowl: the other pictures lost their counter (%u pixels)\n", ink1); bad++; }
                ui_tone_view = 1;
            }
            {
                uint32_t y3, x3, ink0 = 0, diffs = 0;
                sp_plan P;
                way_pick(WAY_CONTROL); recompute(); ui_exh = 0; mo_qr = rs_qw; memset(bw_struck, 0, sizeof bw_struck); bw_ring = 0xFFFFFFFFu; bw_lring = 0xFFFFFFFFu;
                (void)y3; (void)x3; (void)ink0; (void)diffs;
                /* the exhibition: the row is the piece's own rings, the title follows the ring struck last, not faster than every 1.2 s */
                memset(&P, 0, sizeof P);
                P.e[0].ring = (uint8_t)list.m[12].ring; P.e[1].ring = (uint8_t)list.m[4].ring; P.e[2].ring = (uint8_t)list.m[12].ring; P.e[3].ring = (uint8_t)list.m[7].ring; P.n = 4;
                bw_exh_set(&P);
                if (bw_xn != 3u) { printf("FAIL exhibition: the piece has %u rings, 3 wanted (a ring played twice is one bowl)\n", bw_xn); bad++; }
                else if (RS_RINGS[bw_xs[0]].mhz > RS_RINGS[bw_xs[1]].mhz || RS_RINGS[bw_xs[1]].mhz > RS_RINGS[bw_xs[2]].mhz) { printf("FAIL exhibition: the piece's bowls are not lowest pitch first\n"); bad++; }
                ui_exh = 1; bw_ring = 0xFFFFFFFFu; memset(bw_struck, 0, sizeof bw_struck); mo_qr = rs_qw; fm1_ms += 2000u;
                page(base, "exhibition-bowls", PG_TONE);
                if (bw_xpos(bw_ring) == 0xFFFFFFFFu) { printf("FAIL exhibition: the exhibition's big bowl shows a ring that is not in the piece (%u)\n", bw_ring); bad++; }
                {
                    uint32_t want = bw_xs[bw_xn - 1u], moved0 = bw_ring, got1, got2;
                    sp_mem sm;
                    sm.ring = (uint8_t)want; sm.cut = 0; sm.mhz = RS_RINGS[want].mhz;
                    STRIKE(&sm); TICKS(2);
                    got1 = bw_ring;
                    TICKS(30);
                    got2 = bw_ring;
                    if (want != moved0 && (got1 != moved0 || got2 != want)) { printf("FAIL exhibition: the title should wait for 1.2 s and then follow the ring struck (%u, %u, %u wanted)\n", got1, got2, want); bad++; }
                    if (bw_exh_ring(fm1_ms) != bw_ring) { printf("FAIL exhibition: the title is not on the ring it follows\n"); bad++; }
                    printf("exhibition: %u rings in the piece, the title went from %u to %u\n", bw_xn, moved0, got2);
                }
                shot(base, "exhibition-bowls-ringing");
                ui_exh = 0; bw_ring = 0xFFFFFFFFu; bw_xn = 0; SILENCE(); ui_tone_view = 0; ui_tone_i = 3;
            }
            {   /* Correction: what says how to take the cuts back */
                uint32_t on0, on1;
                way_pick(WAY_CORRECTION); recompute(); mk_uncut(); recompute(); ui_page = PG_MAKE;
                page(base, "make-cor-nocuts", PG_MAKE);
                for (on0 = 0, y2 = 68; y2 < 90u; y2++) for (x2 = 176; x2 < 240u; x2++) on0 += fb[y2 * 240u + x2] != C_BG;
                mk_sel(); recompute();
                page(base, "make-cor-undo-mark", PG_MAKE);
                for (on1 = 0, y2 = 68; y2 < 90u; y2++) for (x2 = 176; x2 < 240u; x2++) on1 += fb[y2 * 240u + x2] != C_BG;
                if (on0 != 0u || on1 < 20u) { printf("FAIL cuts: the mark for taking them back: %u pixels with none, %u with cuts\n", on0, on1); bad++; }
                if (!mk_uncut()) { printf("FAIL cuts: mk_uncut found nothing to take back after a cut\n"); bad++; }
                recompute(); page(base, "make-cor-undone", PG_MAKE);
                for (on0 = 0, y2 = 68; y2 < 90u; y2++) for (x2 = 176; x2 < 240u; x2++) on0 += fb[y2 * 240u + x2] != C_BG;
                if (on0 != 0u) { printf("FAIL cuts: the mark is still there after they are taken back\n"); bad++; }
                way_pick(WAY_CONTROL); recompute();
            }
        }
#undef RIPPLE_SHOT
#undef TICKS

        /* the hidden features: a pinned ring on the map, the keyboard and the scope (the tuner's target), a frozen trace, the picker */
        recompute(); ui_tone_i = 3; ui_pin = list.m[8].ring; set.bank = 0; ui_key_i = 7;
        page(base, "map-pinned", PG_MAP);
        way_pick(WAY_ORDERING); set.cur.ord.max_idx = 0; recompute(); ui_pin = lt_key_mem(12, 0)->ring; ui_key_i = 4;
        page(base, "keys-pinned", PG_KEYS);
        way_pick(WAY_GATHERING); recompute(); ui_tone_i = 2; ui_pin = list.m[8].ring; ui_tone_view = 5;
        STRIKE(&list.m[2]); FEED(3);
        page(base, "scope-pinned-target", PG_TONE);
        ui_sc_hold = 1; FEED(60); ui_tone_live(); page(base, "scope-frozen", PG_TONE);
        ui_sc_hold = 0; ui_pin = 0xFFu; ui_tone_view = 0; SILENCE(); way_pick(WAY_CONTROL); recompute();
        if (!(PICK_N == 20u && PICK_PAGE[14] == PG_STEPS && PICK_PAGE[15] == PG_SHAPE && PICK_PAGE[16] == PG_FX && PICK_PAGE[17] == PG_GLOBAL && PICK_PAGE[18] == PG_HELP && PICK_PAGE[19] == PG_KEEP && PICK_GL[15] == GL_EUCLID && PICK_GL[19] == GL_KEEP)) { printf("FAIL picker: SHAPE must sit after STEPS and FX, GLOBAL, HELP after it (an old blob's start page moves by one from FX on)\n"); bad++; }
        for (k = 0; k < PICK_N; k++) {          /* the picker, at each of its twenty places */
            char nm[24];
            lcd_fill(0, 0, 240, 240, C_BG);
            ui_page = PG_MAKE; ui_head(); ui_picker(k);   /* (as the app does it: the page it came from, then the picker alone) */
            snprintf(nm, sizeof nm, "picker-%u", k);
            ui_status(shot_cpu);
            shot(base, nm);
        }
        {                                       /* the status line counts the bells a key strikes (3.7): nothing for one, x2 and more for a chord or the tracks */
            uint32_t was_chord = set.hands.chord, was_keys = set.trk_keys, was_mode = set.voice.mode, i, j, one = 0, many = 0;
            set.voice.mode = 0; set.trk_keys = 0; set.hands.chord = 0;
            lcd_fill(0, 216, 240, 24, C_BG); ui_status(shot_cpu);
            for (j = 222; j < 238; j++) for (i = 52; i < 72; i++) one += fb[j * 240u + i] != C_BG;
            set.hands.chord = 2;
            lcd_fill(0, 216, 240, 24, C_BG); ui_status(shot_cpu);
            for (j = 222; j < 238; j++) for (i = 52; i < 72; i++) many += fb[j * 240u + i] != C_BG;
            set.hands.chord = (uint8_t)was_chord; set.trk_keys = (uint8_t)was_keys; set.voice.mode = (uint8_t)was_mode;
            if (!(one == 0 && many >= 12)) { printf("FAIL status chip: %u pixels with one bell, %u with a chord\n", one, many); bad++; }
        }
        {                                       /* the start-up screen (empty bar, half, full) and the standby screen (3.0.1) */
            static const uint32_t ST[3] = {0u, 4u, 8u};
            char nm[24];
            for (k = 0; k < 3u; k++) {
                ui_splash(0);
                if (ST[k]) ui_splash(ST[k]);
                snprintf(nm, sizeof nm, "startup-%u", ST[k]);
                shot(base, nm);
            }
            ui_standby();
            shot(base, "standby");
        }
        ui_help_scroll = 1; page(base, "help-hidden", PG_HELP);
        ui_help_scroll = 2; page(base, "help-symbols", PG_HELP);
        ui_help_scroll = 3; page(base, "help-about", PG_HELP);
        ui_help_scroll = 0;
        {                                       /* (3.10) HELP opens on what each control of the page you came from does */
            uint32_t id, k, r, n0 = bad, screens = 0, rows = 0, pg;
            static const struct { uint32_t pg, way, gl2, id; } MAP[] = {
                {PG_MAKE, 0, 0, HT_MAKE0}, {PG_MAKE, 1, 0, HT_MAKE1}, {PG_MAKE, 2, 0, HT_MAKE2}, {PG_MAKE, 3, 0, HT_MAKE3},
                {PG_LABEL, 0, 0, HT_LABEL}, {PG_TONE, 0, 0, HT_TONE}, {PG_EXHIB, 0, 0, HT_EXHIB},
                {PG_GLOBAL, 0, 0, HT_GLOBAL0}, {PG_GLOBAL, 0, 1, HT_GLOBAL1}, {PG_GLOBAL, 0, 2, HT_GLOBAL2},
                {PG_MIX, 0, 0, HT_TRACKS}, {PG_LANES, 0, 0, HT_TRACKS}, {PG_FX, 0, 0, HT_FX}, {PG_MAP, 0, 0, HT_MAP}, {PG_KEYS, 0, 0, HT_KEYS},
                {PG_VOICE, 0, 0, HT_VOICE}, {PG_LFO, 0, 0, HT_LFO}, {PG_TOUCH, 0, 0, HT_TOUCH}, {PG_SCULPT, 0, 0, HT_SCULPT},
                {PG_HANDS, 0, 0, HT_HANDS}, {PG_ARP, 0, 0, HT_ARP}, {PG_STEPS, 0, 0, HT_STEPS}, {PG_SHAPE, 0, 0, HT_SHAPE}, {PG_KEEP, 0, 0, HT_KEEP}};
            uint32_t seen[HT_N];
            memset(seen, 0, sizeof seen);
            for (k = 0; k < sizeof MAP / sizeof MAP[0]; k++) {      /* every page (and way, and GLOBAL card) is opened on its own words */
                ui_page = MAP[k].pg; set.way = (uint8_t)MAP[k].way; ui_gl2 = (uint8_t)MAP[k].gl2;
                if (ui_help_id() != MAP[k].id) { printf("FAIL help: page %u way %u card %u opens on words %u, not %u\n", MAP[k].pg, MAP[k].way, MAP[k].gl2, ui_help_id(), MAP[k].id); bad++; }
                seen[MAP[k].id]++;
            }
            for (id = 0; id < HT_N; id++) if (!seen[id] && id != HT_HELP) { printf("FAIL help: no page opens on the words %u\n", id); bad++; }
            set.way = WAY_CONTROL; ui_gl2 = 0;
            for (id = 0; id < HT_N; id++) {
                uint32_t ns;
                ui_help_for = (uint8_t)(id + 1u);
                ns = ui_help_ns();
                if (ns < 1u || ns > 5u) { printf("FAIL help: the words %u have %u screens\n", id, ns); bad++; }
                for (k = 0; k < ns; k++) {
                    char nm[40];
                    int32_t y = HT_BODY_Y;
                    uint32_t sc = HT_PAGE_SCR[id] + k, j;
                    for (r = HT_SCR_AT[sc]; r < HT_SCR_AT[sc + 1u]; r++) {      /* every line fits its place, and the screen its body */
                        const char *lab = HT_TEXT + HT_ROW_AT[r], *l1 = ht_after(lab), *l2 = ht_after(l1);
                        if (ty_w(lab, 1) > 36) { printf("FAIL help %u: the control %s is %d px wide\n", id, lab, ty_w(lab, 1)); bad++; }
                        if (ty_w(l1, 1) > 188 || ty_w(l2, 1) > 188) { printf("FAIL help %u: a line of %s runs off the screen\n", id, lab); bad++; }
                        if (!*l1) { printf("FAIL help %u: %s has no line\n", id, lab); bad++; }
                        y += *l2 ? HT_ROW_H2 : HT_ROW_H1;
                        rows++;
                    }
                    if (y > 200) { printf("FAIL help %u screen %u: the rows end at y %d, past 200\n", id, k, y); bad++; }
                    for (j = 24u * 240u; j < 222u * 240u; j++) fb[j] = C_BG;
                    ui_help_scroll = k;
                    snprintf(nm, sizeof nm, "help-this-%u-%u", id, k);
                    page(base, nm, PG_HELP);
                    for (j = 201u * 240u; j < 222u * 240u; j++)
                        if (fb[j] != C_BG) { printf("FAIL help %u screen %u: something is drawn below y 200 (x %u, y %u)\n", id, k, j % 240u, j / 240u); bad++; break; }
                    screens++;
                }
                if (id == HT_MAKE0) { ui_help_scroll = ns; page(base, "help-panel-after", PG_HELP); }     /* the picture cards come after */
                ui_page = PG_HELP; ui_help_scroll = 99; ui_draw_page();
                if (ui_help_scroll != ns + HELP_CARDS - 1u) { printf("FAIL help %u: turned past the end it stays on card %u, not %u\n", id, ui_help_scroll, ns + HELP_CARDS - 1u); bad++; }
            }
            ui_help_for = 0; ui_help_scroll = 99; page(base, "help-end", PG_HELP);
            if (ui_help_ns() != 0u || ui_help_scroll != HELP_CARDS - 1u) { printf("FAIL help: with no page the four cards stay four\n"); bad++; }
            ui_help_scroll = 0;
            (void)pg;
            printf("help: %u pages of words, %u screens drawn, %u controls, %s\n", (unsigned)HT_N, screens, rows, bad == n0 ? "all fit" : "PROBLEMS");
        }
        ui_msg = "PINNED"; ui_msg_until = fm1_ms + 1000; page(base, "map-note-pinned", PG_MAP); ui_msg = 0;
    }
    {                                           /* GLOBAL in every state its controls reach (K1 channel, K2 sync, K3 tempo, K4 click, SEL link) */
        uint32_t k;
        static const struct { uint8_t ch, sync_int, click, link, tempo, demo; const char *name; } G[] = {
            {0, 1, 0, 0, 120, 0, "global-omni-int"},   {1, 1, 0, 0, 120, 0, "global-ch1"},       {9, 1, 0, 0, 120, 0, "global-ch9"},
            {16, 1, 0, 0, 120, 0, "global-ch16"},      {0, 0, 0, 0, 120, 0, "global-auto"},      {0, 1, 1, 0, 120, 0, "global-click-on"},
            {0, 1, 0, 1, 120, 0, "global-link-on"},    {0, 1, 0, 2, 120, 0, "global-link-ctrl"}, {0, 1, 0, 0, 40, 0, "global-tempo-min"},
            {0, 1, 0, 0, 240, 0, "global-tempo-max"},  {16, 0, 1, 2, 200, 1, "global-everything"},
            {0, 1, 0, 0, 120, 1, "global-exhibition-on"}};
        for (k = 0; k < sizeof G / sizeof G[0]; k++) {
            set.ch = G[k].ch; set.sync_int = G[k].sync_int; set.click = G[k].click; link_mode = G[k].link; set.tempo = G[k].tempo; set.demo = G[k].demo;
            page(base, G[k].name, PG_GLOBAL);
        }
        set.ch = 0; set.sync_int = 1; set.click = 0; link_mode = 0; set.tempo = 120; set.demo = 0;
    }
    {                                           /* VOICE and LFO (2.7): the set mode, the free mode, the filter, the envelope, the two LFOs */
        vc_t *v = &set.voice;
        vc_defaults(v); v->ring_i = (uint8_t)vc_ring_near(261626u);
        ui_vc_row = 0; ui_lf_row = 0;
        page(base, "voice-set", PG_VOICE);
        v->mode = 1; v->oct = 4; v->att = 3; v->sus = 4; v->rel = 4; v->ftype = 1; v->cut = 20; v->res = 4; ui_vc_row = 2;
        page(base, "voice-free", PG_VOICE);
        v->mode = 3; v->oct = 1; v->att = 7; v->sus = 8; v->rel = 7; v->ftype = 2; v->cut = 12; v->res = 7; ui_vc_row = 5; v->ring_i = 40;
        page(base, "voice-free-wide", PG_VOICE);
        v->mode = 0; v->att = 0; v->sus = 8; v->rel = 0; v->ftype = 3; v->cut = 28; v->res = 1; ui_vc_row = 7;
        page(base, "voice-set-hold", PG_VOICE);
        vc_defaults(v); v->ring_i = (uint8_t)vc_ring_near(261626u);
        ui_lf_row = 0; page(base, "lfo-off", PG_LFO);
        v->mode = 1; v->rate[0] = 7; v->depth[0] = 3; v->shape[0] = 0; v->dest[0] = 3; v->rate[1] = 13; v->depth[1] = 6; v->shape[1] = 3; v->dest[1] = 2;
        ui_lf_row = 1; page(base, "lfo-vibrato", PG_LFO);
        v->mode = 0; v->rate[0] = 10; v->depth[0] = 8; v->shape[0] = 2; v->dest[0] = 1; v->rate[1] = 0; v->depth[1] = 5; v->shape[1] = 4; v->dest[1] = 2;
        ui_lf_row = 6; page(base, "lfo-tremolo-steps", PG_LFO);
        vc_defaults(v); v->ring_i = (uint8_t)vc_ring_near(261626u);
        ui_vc_row = 0; ui_lf_row = 0;
    }
    {                                           /* TOUCH and SCULPT (2.8): the defaults, struck, bowed, and drawbars set and a spotlight on */
        ts_t *t = &set.touch;
        static const uint8_t LV[8] = {180, 120, 90, 60, 40, 30, 20, 8};
        uint32_t i;
        for (i = 0; i < 8u; i++) rs_lv[i] = LV[i];
        ts_defaults(t); ui_ts_row = 0; ui_sc_bar = 0;
        page(base, "touch-off", PG_TOUCH);
        t->dyn = 4; t->hard = 4; t->bloom = 0; t->life = 3; ui_ts_row = 1;
        page(base, "touch-struck", PG_TOUCH);
        t->dyn = 0; t->hard = 0; t->bloom = 5; t->life = 2; ui_ts_row = 2;
        page(base, "touch-bowed", PG_TOUCH);
        ts_defaults(t); ui_sc_bar = 0;
        page(base, "sculpt-default", PG_SCULPT);
        t->bar[0] = 6; t->bar[1] = 0; t->bar[2] = 10; t->bar[3] = 8; t->bar[4] = 3; t->bar[5] = 9; t->bar[6] = 1; t->bar[7] = 8;
        t->slope = 3; t->sw_pos = 14; t->sw_dep = 5; t->sw_wid = 2; ui_sc_bar = 2;
        page(base, "sculpt-sculpted", PG_SCULPT);
        ui_sc_bar = 1;
        page(base, "sculpt-muted", PG_SCULPT);
        t->slope = -6; t->sw_pos = 0; t->sw_dep = 7; t->sw_wid = 3; ui_sc_bar = 7;
        page(base, "sculpt-wide", PG_SCULPT);
        ts_defaults(t); ui_ts_row = 0; ui_sc_bar = 0;
        for (i = 0; i < 8u; i++) rs_lv[i] = 0;
        play_vel_last = 0;
        page(base, "touch-quiet", PG_TOUCH);
        play_vel_last = 87;
    }
    {                                           /* HANDS (2.9): nothing set; a chord of set neighbours with a note kept; the free mode's chord and glide */
        hd_t *h = &set.hands;
        uint32_t keep_mode = set.voice.mode;
        hd_defaults(h); ui_hd_row = 0; latch[0] = latch[1] = latch[2] = latch[3] = 0; set.voice.mode = 0;
        page(base, "hands-off", PG_HANDS);
        h->hold = 1; h->chord = 4; h->glide = 3; ui_hd_row = 1; latch[1] = 0x5u;
        page(base, "hands-set-chord", PG_HANDS);
        set.voice.mode = 1; h->chord = 6; ui_hd_row = 2;
        page(base, "hands-free-chord", PG_HANDS);
        h->chord = 3; h->glide = 7; h->hold = 0; ui_hd_row = 0;
        page(base, "hands-free-glide", PG_HANDS);
        hd_defaults(h); latch[1] = 0; set.voice.mode = (uint8_t)keep_mode; ui_hd_row = 0;
        set.level = 3; page(base, "global-level", PG_GLOBAL); set.level = 8;
        {   /* the second card (3.7): the pool's personal settings, as they come and as one person might set them */
            uint32_t sv = set.pool;
            ui_gl2 = 1;
            set.pool = 0; page(base, "global-pool-default", PG_GLOBAL);
            set.pool = (uint8_t)(2u | 3u << 2 | 2u << 4 | 1u << 6); page(base, "global-pool-custom", PG_GLOBAL);
            set.pool = (uint8_t)(1u | 1u << 2 | 1u << 4); page(base, "global-pool-calm-ink", PG_GLOBAL);
            ui_gl2 = 2;                         /* the third card (3.10): NATURAL, as saved (0 full, 1 light, 2 off) */
            set.made = (uint8_t)(set.made & 15u); page(base, "global-natural-full", PG_GLOBAL);
            set.made = (uint8_t)(set.made & 15u | 1u << 4); page(base, "global-natural-light", PG_GLOBAL);
            set.made = (uint8_t)(set.made & 15u | 2u << 4); page(base, "global-natural-off", PG_GLOBAL);
            set.made = (uint8_t)(set.made & 15u);
            ui_gl2 = 0; set.pool = (uint8_t)sv;
        }
    }
    {                                           /* ARP and STEPS (3.0): off; an arpeggio on three keys held on; the free mode; a pattern stopped, running, written to */
        rh_t *h = &set.rhythm;
        uint32_t keep_mode = set.voice.mode;
        set.voice.mode = 0; rh_defaults(h); ui_ar_row = 0; rr_cur = 0; rr_write = 0; rr_pos = 0;
        held_notes[0] = held_notes[1] = held_notes[2] = held_notes[3] = 0; set.hands.hold = 0;
        page(base, "arp-off", PG_ARP);
        h->mode = RH_ARP; h->pat = 2; h->rate = 3; h->range = 2; h->gate = 4; h->swing = 2; ui_ar_row = 1; set.hands.hold = 1;
        held_notes[1] = 0x1Cu << 21;            /* (three keys down) */
        page(base, "arp-set-updown", PG_ARP);
        set.voice.mode = 1; h->pat = 4; h->range = 3; h->gate = 0; h->swing = 0; ui_ar_row = 3; set.hands.hold = 0;
        page(base, "arp-free-random", PG_ARP);
        held_notes[0] = held_notes[1] = held_notes[2] = held_notes[3] = 0;
        set.voice.mode = 0; rh_defaults(h); rr_cur = 0;
        page(base, "steps-default", PG_STEPS);
        h->mode = RH_STEPS; h->len = 12; h->rate = 3; h->gate = 5; h->swing = 2; rr_cur = 5; rr_pos = 3;
        h->step[2] = (uint8_t)rh_step_make(0u, 0u, 0u); h->step[5] = (uint8_t)rh_step_make(1u, 1u, 11u); h->step[9] = (uint8_t)rh_step_make(1u, 0u, 24u);
        page(base, "steps-running", PG_STEPS);
        set.voice.mode = 1; rr_write = 1; rr_cur = 2; h->gate = 0; h->swing = 0;
        page(base, "steps-free-write", PG_STEPS);
        h->mode = RH_STEPS; h->len = 12; h->rate = 3; h->gate = 5; h->swing = 0; set.voice.mode = 0; rr_write = 0; rr_cur = 5; rr_pos = 3;
        rx_defaults(&set.rx);
        page(base, "shape-default", PG_SHAPE);
        set.rx.hits = 5; set.rx.spin = 1; set.rx.roll = 1; set.rx.every = 3;      /* (3.3) five hits over twelve places, spun by one, a three-strike roll, an accent every three */
        set.rx.cr[5] = (uint8_t)(2u | RX_ROLLF); set.rx.cr[9] = 1u; set.rx.cr[0] = RX_ROLLF; set.rx.cr[7] = 3u;
        page(base, "shape-running", PG_SHAPE);
        h->mode = RH_OFF; set.rx.hits = 0; set.rx.spin = 0; set.rx.every = 0; rr_cur = 9; h->step[9] = (uint8_t)rh_step_make(0u, 0u, 24u);
        page(base, "shape-stopped-rest", PG_SHAPE);
        rx_defaults(&set.rx);
        set.voice.mode = (uint8_t)keep_mode; rr_write = 0; rr_cur = 0; rr_pos = 0; rh_defaults(h); ui_ar_row = 0; set.hands.hold = 0;
    }
    {                                           /* KEEP (3.4): empty, waiting, being taken, looping with an overdub, stopped, with slots kept */
        uint32_t i, t0 = 20000u;
        static const uint8_t N[12] = {60, 64, 67, 72, 67, 64, 62, 65, 69, 74, 69, 65};
        kp_clear(); kp_sel = 0; kp_pend = 0; kp_known = 0; memset(kp_info, 0, sizeof kp_info);
        fm1_ms = t0;
        page(base, "keep-empty", PG_KEEP);
        kp_rec_press(fm1_ms);
        page(base, "keep-waiting", PG_KEEP);
        fm1_ms = t0 + 400u; kp_input(fm1_ms, 1, N[0], 100);
        for (i = 1; i < 12u; i++) { fm1_ms = t0 + 400u + i * 300u; kp_input(fm1_ms, 0, N[i - 1u], 0); kp_input(fm1_ms + 150u, 1, N[i], 90); }
        fm1_ms = t0 + 400u + 12u * 300u; kp_input(fm1_ms, 0, N[11], 0);
        page(base, "keep-recording", PG_KEEP);
        fm1_ms += 700u; kp_rec_press(fm1_ms);
        fm1_ms += 900u; kp_poll(fm1_ms);
        page(base, "keep-playing", PG_KEEP);
        kp_rec_press(fm1_ms);
        kp_input(fm1_ms, 1, 79, 100); fm1_ms += 120u; kp_input(fm1_ms, 0, 79, 0); fm1_ms += 500u; kp_input(fm1_ms, 1, 55, 100); fm1_ms += 200u; kp_input(fm1_ms, 0, 55, 0);
        kp_poll(fm1_ms);
        page(base, "keep-overdub", PG_KEEP);
        kp_rec_press(fm1_ms); kp_play_press(fm1_ms);
        kp_known = 0xFFu; kp_info[0].len = 4200; kp_info[0].n = 24; kp_info[0].notes = 12; kp_info[2].len = 12800; kp_info[2].n = 340; kp_info[2].notes = 170; kp_info[5].len = 900; kp_info[5].n = 6; kp_info[5].notes = 3;
        kp_sel = 2;
        page(base, "keep-stopped-slots", PG_KEEP);
        kp_sel = 3; kp_pend = 4;
        page(base, "keep-saving", PG_KEEP);
        kp_sel = 0; kp_pend = 0;
        kp_level_adjust(-4);
        page(base, "keep-quiet-loop", PG_KEEP);
        kp_clear(); kp_known = 0; memset(kp_info, 0, sizeof kp_info); kp_level_adjust(10); kp_sel = 0; kp_pend = 0;
    }
    {                                           /* every notice the app raises (dinghy.c), on the page where it arises */
        uint32_t k;
        static const struct { const char *msg; uint32_t pg; } N[] = {
            {"NO SOUND", PG_MIX}, {"EMPTY", PG_MAKE}, {"SILENCE", PG_TONE}, {"PINNED", PG_KEYS}, {"UNPINNED", PG_KEYS}, {"RESET", PG_MAKE},
            {"NOT MADE", PG_EXHIB}, {"CLEARED", PG_EXHIB}, {"2 OF 4", PG_EXHIB}, {"BYPASSED", PG_FX}, {"ON", PG_FX}, {"ALL OFF", PG_FX},
            {"LEFT OUT", PG_MAKE}, {"KEPT", PG_MAKE}, {"COLLECTED", PG_MAKE}, {"CODE IN", PG_MAKE}, {"CODE OUT", PG_MAKE},
            {"EXHIBITION", PG_TONE}, {"STOPPED", PG_MAKE}, {"EXHIBITION ON", PG_GLOBAL}, {"EXHIBITION OFF", PG_GLOBAL},
            {"FREE", PG_VOICE}, {"SET", PG_VOICE}, {"HOLD", PG_VOICE}, {"RINGS", PG_VOICE}, {"LEVEL", PG_LFO}, {"CUTOFF", PG_LFO},
            {"PITCH", PG_LFO}, {"NOWHERE", PG_LFO}, {"SWEEP", PG_LFO}, {"STRUCK", PG_TOUCH}, {"BOWED", PG_TOUCH},
            {"MUTED", PG_SCULPT}, {"BACK", PG_SCULPT}, {"ALONE", PG_SCULPT}, {"ALL", PG_SCULPT}, {"FREE HANDS", PG_HANDS}, {"LET GO", PG_HANDS},
            {"BRIGHTNESS 45%", PG_MAKE}, {"BRIGHTNESS 100%", PG_TONE}, {"ARP ON", PG_ARP}, {"ARP OFF", PG_ARP}, {"SWING", PG_ARP}, {"STRAIGHT", PG_ARP},
            {"ROLLS", PG_SHAPE}, {"NO ROLL", PG_SHAPE}, {"PLAY A KEY", PG_KEEP}, {"UNDONE", PG_KEEP}, {"NOTHING TO UNDO", PG_KEEP}, {"CLEARED", PG_KEEP}, {"NOTHING KEPT", PG_KEEP}, {"LOADED 3", PG_KEEP}, {"SLOT 3 IS EMPTY", PG_KEEP}, {"ENV AGAIN TO REPLACE", PG_KEEP}, {"SEL AGAIN TO REPLACE", PG_KEEP}, {"KEPT IN 3", PG_KEEP}, {"NOT SAVED", PG_KEEP}, {"STOP PLAYING FIRST", PG_KEEP}, {"SAVES WHEN QUIET", PG_KEEP}, {"DICE", PG_STEPS}, {"WRITE ON", PG_STEPS}, {"WRITE OFF", PG_STEPS}, {"RUN", PG_STEPS}, {"STOP", PG_STEPS}};
        char nm[32];
        for (k = 0; k < sizeof N / sizeof N[0]; k++) {
            char *q;
            snprintf(nm, sizeof nm, "notice-%s", N[k].msg);
            for (q = nm; *q; q++) *q = *q == ' ' ? '-' : (char)(*q >= 'A' && *q <= 'Z' ? *q + 32 : *q);
            ui_msg = N[k].msg; ui_msg_until = fm1_ms + 1000;
            page(base, nm, N[k].pg);
        }
        ui_msg = 0; ui_msg_until = 0;
    }
    printf("%u screens drawn, %u problems\n", shot_n, bad);
    return bad ? 1 : 0;
}
