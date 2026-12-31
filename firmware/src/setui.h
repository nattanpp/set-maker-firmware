/* SPDX-License-Identifier: GPL-3.0-only */
/* The screens of SET-MAKER on the FM-1 (240 x 240, FONT_S 8 x 16: 30 characters a line). Drawn with gfx.c's strips, a row
 * at a time, so nothing needs a frame buffer. The pages are symbols and numbers (setglyph.h: 65 symbols of 16 x 16 and a 3 x 5
 * type, made by tools/gen_glyphs.py); the words left are the ones the work itself says (a way's name, the label's text). It reads the state of setapp.h and the few variables of dinghy.c that the
 * pages share (below); tests/setui_test.c draws every page to a PNG on a computer, with the real font.
 *
 *   MAKE        the working way: its settings, the 200 rings as a strip (kept tall, left out low), what it cost
 *   LABEL       the label the way wrote, field by field, and the three scales of what a set leaves out
 *   TONE        one ring's partials: what is heard, what is left out of the voice (six views)
 *   EXHIBITION  the four collected sets side by side: kept, left out, and a way to listen to them together
 *   GLOBAL      MIDI, sync, tempo, click (the template's), the VIBE link, and exhibition mode (ENV)
 *   HELP        four cards of pictures: the panel, what is hidden, the symbols, the build */
#ifndef SETUI_H
#define SETUI_H
#include "setviz.h"                             /* the pictures made from a ring */
#include "setsand.h"                            /* the sand on a plate, from what sounds now */
#include "setlive.h"                            /* the waterfall and the orbit: more pictures of what sounds now */
#include "setscope.h"                           /* the output's last 20 ms, and the tuner */
#include "setrhythm_run.h"                       /* the arpeggio and the steps (their state the pages show) */
#include "setkeep.h"                              /* the keys kept as played: the take and its eight places (3.4) */

/* The look is the site's (set-maker.eu): ink on white paper, one teal for what is kept or selected, greys for what is left out, a pale
 * rule and a tint of teal. Same colours as the site's own style sheet. The font is the FM-1's (8 x 16, one weight): the site's
 * semibold is drawn as the same text twice, one pixel apart; its sentence case is made at draw time (ui_fold). */
/* LOOK (the personal settings, GLOBAL's second card) recolours every screen: the colours below are the current look's, three tables of the same twelve.
 * Teal is the site's. Ink is the same paper with a black ink for the accent. Sand is a warm paper with a brown for the accent. Each pair keeps the contrast
 * the teal pair has (tests/setui_test.c measures it). */
static const uint16_t UI_LOOK[4][16] = {       /* (sixteen wide so a row is found by a shift; the fourth row is teal again, as set_check keeps LOOK to 0..2; entry 11 is the line through its target) */
    {RGB(255, 255, 255), RGB(21, 21, 21), RGB(50, 49, 46), RGB(82, 81, 78), RGB(118, 116, 110), RGB(76, 139, 140), RGB(58, 112, 113), RGB(230, 230, 228), RGB(228, 238, 238), RGB(154, 152, 145), RGB(244, 244, 242), RGB(166, 201, 202)},
    {RGB(255, 255, 255), RGB(17, 17, 17), RGB(40, 40, 40), RGB(78, 78, 78), RGB(116, 116, 116), RGB(70, 70, 70), RGB(34, 34, 34), RGB(228, 228, 228), RGB(232, 232, 232), RGB(150, 150, 150), RGB(244, 244, 244), RGB(176, 176, 176)},
    {RGB(250, 244, 232), RGB(38, 28, 18), RGB(60, 46, 34), RGB(96, 78, 62), RGB(124, 104, 84), RGB(170, 110, 52), RGB(130, 78, 30), RGB(232, 222, 202), RGB(240, 228, 204), RGB(160, 140, 112), RGB(244, 236, 220), RGB(212, 176, 130)},
    {RGB(255, 255, 255), RGB(21, 21, 21), RGB(50, 49, 46), RGB(82, 81, 78), RGB(118, 116, 110), RGB(76, 139, 140), RGB(58, 112, 113), RGB(230, 230, 228), RGB(228, 238, 238), RGB(154, 152, 145), RGB(244, 244, 242), RGB(166, 201, 202)},
};
#define UI_C(n) (UI_LOOK[PL_LOOK(set.pool)][n])
#define C_BG UI_C(0)                            /* paper     #ffffff (teal and ink), #faf4e8 (sand) */
#define C_INK UI_C(1)                           /* ink       #151515: values, the selected, titles */
#define C_TXT UI_C(2)                           /*           #32312e: running text */
#define C_MID UI_C(3)                           /*           #52514e: labels */
#define C_OFF UI_C(4)                           /*           #76746e: what is left out, inactive */
#define C_ACC UI_C(5)                           /* teal      #4c8b8c: what is kept, what sounds (bars, dots, lines) */
#define C_ACT UI_C(6)                           /* deep teal #3a7071: teal text and chips, 5.6 to 1 on white (C_ACC is 3.9 to 1) */
#define C_BAR UI_C(7)                           /*           #e6e6e4: an empty step, a rule */
#define C_TINT UI_C(8)                          /*           #e4eeee: the tolerance band */
#define C_RIM UI_C(9)                           /*           #9a9891: the plate's rim */
#define C_PLATE UI_C(10)                        /*           #f4f4f2: the plate itself */
#define C_TLINE UI_C(11)   /*     #a6c9ca: the line through its target (the kept dots show on it) */

enum { PG_MAKE, PG_LABEL, PG_TONE, PG_EXHIB, PG_GLOBAL, PG_HELP, PG_MIX, PG_FX, PG_MAP, PG_KEYS, PG_LANES, PG_VOICE, PG_LFO, PG_TOUCH, PG_SCULPT, PG_HANDS, PG_ARP, PG_STEPS, PG_SHAPE, PG_KEEP, PGS };
#define Y_TITLE 24
#define Y_ROW0 42
#define Y_CHART 152
#define Y_HINT 202
#define Y_STATUS 222
#define LAB_ITEMS 11u
#define TEXT_COLS 29u                           /* a line of running text: 29 characters, 4 px in from each side */
#define TEXT_LINES 11u

/* ---- shared with dinghy.c */
static uint32_t ui_exh;                         /* the exhibition is playing (3.2.2): its bowl picture shows the piece's own rings */
static uint32_t ui_page, ui_lab_item, ui_lab_scroll, ui_tone_i, ui_ex_sel, ui_help_scroll;
static uint32_t ui_mix_sel;                     /* MIX: the track under the cursor (0..4; 4 is the left out) */
static uint32_t ui_fx_row;                      /* FX: the setting under the cursor (0..7) */
static uint32_t ui_vc_row, ui_lf_row;           /* VOICE and LFO: the setting under the cursor (0..7 on each) */
static uint32_t ui_ts_row, ui_sc_bar;           /* TOUCH: its row (0..3); SCULPT: the drawbar under the cursor (0..7) */
static uint32_t ui_hd_row;                      /* HANDS: its row (0..3) */
static uint32_t ui_ar_row;                      /* ARP: its row (0..5) */
static uint32_t ui_key_i;                       /* KEYBOARD: the key under the cursor (0..26) */
static uint32_t ui_pin = 0xFFu;                 /* the pinned ring (0xFF none): SEL held on TONE, MAP, KEYS; the interval and the tuner use it */
static uint32_t ui_sc_hold;                     /* the scope is frozen (ENV on the scope) */
static uint32_t ui_tone_view;                     /* the TONE page's views: 0 partial bars, 1 bowl, 2 fade, 3 spectrum, 4 sand, 5 scope, 6 waterfall, 7 orbit (EDIT turns through them) */
static const char *ui_msg;                      /* a short note on the hint line, until ui_msg_until */
static uint32_t ui_msg_until;
/* how long a note stays on the hint line (ms): the personal settings' NOTICE makes it twice as long on every page */
static uint32_t msg_ms(void) { return PL_NOTICE(set.pool) ? 3600u : 1800u; }
static uint8_t trk_wait;                        /* the loops are on but the clock is stopped */
static uint32_t trk_step_now;                   /* the loops' last step (what the MIX page shows each track at) */
static uint8_t pb_on, pb_mv, pb_kind;           /* playing: 0 nothing, kind 1 a set, 2 as one, 3 listening; the movement 1..5 */

static const char *const WAY_UP[WAYS] = {"Control", "Correction", "Gathering", "Ordering"};
static const char *const MODE_UP[MODES] = {"CONCERT", "ALL AS ONE", "LAYERED", "IN SEQUENCE", "IN DIALOGUE"};

/* ---- strings */
static char ub_buf[160];
static lb_t ub;
static lb_t *u_start(void) { lb_start(&ub, ub_buf, sizeof ub_buf); return &ub; }

static uint32_t text_len(const char *s) { uint32_t n = 0; while (s[n]) n++; return n; }

static void ring_name(lb_t *b, uint32_t ring)   /* "LURIE BELL 12" or "SYNTHETIC 07" */
{
    const rs_ring *r = &RS_RINGS[ring];
    if (r->flags & 1u) {
        lb_s(b, "SYNTHETIC ");
        if (r->syn < 10u) lb_c(b, '0');
        lb_u(b, r->syn);
    } else {
        lb_s(b, "LURIE BELL ");
        lb_u(b, r->bell);
    }
}

/* ---- the site's sentence case. The screens' own text is written in capitals; it is drawn as the site writes it: the first letter
 * up, the rest down, except what is printed on the panel (SEL, ENV, FX, K1, ...), which stays as printed. Text that already has
 * lower case (a label, a ring's name in the site's words) is left as it is. The font is one width, so nothing moves. */
static const char *const UI_PANEL[] = {"SELECT", "ALGORITHM", "SEL", "ENV", "LFO", "EDIT", "GLO", "HOME", "SAVE", "ARP", "SEQ", "PLAY",
                                       "REC", "FX", "OCT", "PRESETS", "MIDI", "CPU", "BPM", "USB", "TRS", "CC"};
static uint32_t ui_tok_is(const char *t, uint32_t n, const char *w)
{
    uint32_t k;
    for (k = 0; k < n; k++) if (w[k] != t[k]) return 0;
    return !w[n];
}
static void ui_fold(char *d, const char *s, uint32_t cap, uint32_t up)
{
    uint32_t i, o = 0;
    for (i = 0; s[i] && o + 1u < cap;) {
        char ch = s[i];
        if ((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9')) {
            uint32_t j = i, digit = 0, lower = 0, k, keep = 0;
            while ((s[j] >= 'A' && s[j] <= 'Z') || (s[j] >= 'a' && s[j] <= 'z') || (s[j] >= '0' && s[j] <= '9')) {
                digit |= (uint32_t)(s[j] <= '9'); lower |= (uint32_t)(s[j] >= 'a'); j++;
            }
            if (lower || digit || (j - i == 1u && !i && !s[j])) keep = 1;      /* (written in the site's case already; K1; a lone M or S) */
            for (k = 0; k < sizeof UI_PANEL / sizeof UI_PANEL[0] && !keep; k++) keep = ui_tok_is(s + i, j - i, UI_PANEL[k]);
            if (ui_tok_is(s + i, j - i, "DB") && o + 3u < cap) { d[o++] = 'd'; d[o++] = 'B'; i = j; up = 0; continue; }       /* (decibels: dB) */
            if (ui_tok_is(s + i, j - i, "KHZ")) { d[o++] = 'k'; if (o + 2u < cap) { d[o++] = 'H'; d[o++] = 'z'; } i = j; up = 0; continue; }
            for (; i < j && o + 1u < cap; i++) {
                char c = s[i];
                if (c >= 'A' && c <= 'Z' && !keep && !up) c = (char)(c + 32);
                d[o++] = c;
                up = 0;
            }
            continue;
        }
        d[o++] = ch; i++;
    }
    d[o] = 0;
}
static uint32_t ui_up = 1;                      /* (the next text starts a sentence; ui_text clears it for a line that carries on) */
static void ui_cv_text(int32_t x, int32_t y, const felucca_font_t *f, const char *s, uint16_t c)
{
    char b[96];
    ui_fold(b, s, sizeof b, ui_up);
    cv_text(x, y, f, b, c);
}
#define cv_text ui_cv_text
static void ui_bold(int32_t x, int32_t y, const char *s, uint16_t c) { cv_text(x, y, &FONT_S, s, c); cv_text(x + 1, y, &FONT_S, s, c); }

/* ---- the symbols' chrome (setglyph.h draws the symbols; here are the bars and rows made of them) */
#include "setglyph.h"

static void lb_hz0(lb_t *b, uint32_t mhz)       /* 1866.4 (no unit) */
{
    uint32_t t = sm_tenths(mhz);
    lb_u(b, t / 10u); lb_c(b, '.'); lb_c(b, (char)('0' + t % 10u));
}
static char fm_buf[4][16];
static uint32_t fm_n;
static char *fm_slot(lb_t *b) { char *p = fm_buf[fm_n++ & 3u]; lb_start(b, p, 16); return p; }
static const char *fm_u(uint32_t v) { lb_t b; char *p = fm_slot(&b); lb_u(&b, v); return p; }
static const char *fm_hz(uint32_t mhz) { lb_t b; char *p = fm_slot(&b); lb_hz0(&b, mhz); return p; }
static const char *fm_pair(uint32_t a, uint32_t z) { lb_t b; char *p = fm_slot(&b); lb_u(&b, a); lb_c(&b, '/'); lb_u(&b, z); return p; }
static const char *fm_s1(uint32_t cs)           /* 7.8 */
{
    lb_t b; char *p = fm_slot(&b);
    uint32_t t = (cs + 5u) / 10u;
    lb_u(&b, t / 10u); lb_c(&b, '.'); lb_u(&b, t % 10u);
    return p;
}

static uint32_t st_y;                           /* a strip: a band of the screen drawn in one go */
static void st_begin(uint32_t y, uint32_t h) { st_y = y; cv_begin(240, h, C_BG); }
static void st_end(void) { cv_blit(0, st_y); }

/* the tab bar: the eight pages as symbols, the page you are on as a teal chip */
static const uint8_t TAB_GL[8] = {GL_MAKE, GL_LABEL, GL_TONE, GL_EXHIB, GL_VOICE, GL_FX, GL_GLOBAL, GL_HELP};
static uint32_t ui_tab_of(uint32_t pg)
{
    switch (pg) {
    case PG_MAKE: case PG_MAP: case PG_KEYS: return 0;
    case PG_LABEL: return 1;
    case PG_TONE: return 2;
    case PG_EXHIB: case PG_MIX: case PG_LANES: return 3;
    case PG_VOICE: case PG_LFO: case PG_TOUCH: case PG_SCULPT: case PG_HANDS: case PG_ARP: case PG_STEPS: case PG_SHAPE: case PG_KEEP: return 4;
    case PG_FX: return 5;
    case PG_GLOBAL: return 6;
    default: return 7;
    }
}
static void ui_tabs(void)
{
    uint32_t i, a = ui_tab_of(ui_page);
    st_begin(0, 24);
    for (i = 0; i < 8u; i++) {
        int32_t x = 4 + (int32_t)i * 29;
        if (i == a) { gl_box(x, 2, 27, 19, C_ACT, 1); gl_draw(TAB_GL[i], x + 6, 3, C_BG); }
        else gl_draw(TAB_GL[i], x + 6, 3, C_OFF);
    }
    cv_rect(4, 22, 232, 1, C_BAR);
    st_end();
}
static const char *ui_ver = "v" APP_VER;                            /* (the screens for the site show none: the build is not released) */
static void ui_head(void)                       /* the whole screen paper, and the tab bar */
{
    lcd_fill(0, 0, 240, 240, C_BG);
    ui_tabs();
}

/* the title row: a symbol and one word at the left; at the right, from the edge in: dots (where the page's button leads next),
 * then whatever the page adds (tr_*) */
static int32_t tr_x;
static void ui_title(uint32_t gl, const char *word)
{
    int32_t x = 4;
    st_begin(Y_TITLE, 16);
    if (gl < GL_N) { gl_draw(gl, 4, 0, C_ACT); x = 24; }
    ui_bold(x, 0, word, C_INK);
    tr_x = 236;
}
static void tr_dots(uint32_t n, uint32_t at)
{
    uint32_t i;
    int32_t x0 = tr_x - (int32_t)(n * 9u - 3u);
    for (i = 0; i < n; i++) gl_dot(x0 + (int32_t)i * 9, 5, 6, i == at ? C_ACT : C_OFF, i == at);
    tr_x = x0 - 8;
}
static void tr_glyph(uint32_t gl, uint16_t c) { tr_x -= 16; gl_draw(gl, tr_x, 0, c); tr_x -= 4; }
static void tr_text(const char *s, uint16_t c) { tr_x -= text_w(&FONT_S, s); cv_text(tr_x, 0, &FONT_S, s, c); tr_x -= 6; }
static void tr_count(uint16_t c, uint32_t fill, const char *s)      /* a dot and a number */
{
    tr_text(s, c);
    tr_x -= 6; gl_dot(tr_x, 5, 6, c, fill); tr_x -= 4;
}
static void ui_title_end(void) { st_end(); }

/* a readout: a symbol, a big number (the 3 x 5 type at 3x), and a unit in the panel's font */
static int32_t ui_ro(int32_t x, int32_t y, uint32_t gl, const char *num, const char *unit, uint16_t cn)
{
    if (gl < GL_N) { gl_draw(gl, x, y, C_ACT); x += 21; }
    x = ty_text(x, y + 1, num, cn, 3) - 3;
    if (unit && unit[0]) { x += 3; cv_text(x, y, &FONT_S, unit, C_MID); x += text_w(&FONT_S, unit); }
    return x;
}
static void ui_meter(int32_t x, int32_t y, uint32_t n, uint32_t of, uint16_t on)       /* of segments, n of them filled */
{
    gl_segs(x, y, n, of, 7, 8, 9, on, C_BAR);
}
#ifdef DINGHY_WEB
/* the browser build only: where the rows of the page are on the screen, so the page can turn a click on a row into the turns of
 * SELECT and ALGORITHM that the knobs would make. Filled while the page is drawn (every row asks ui_rowbg for its background,
 * the one under the cursor or not); read through fm1_rows_n() and the others (dinghy.c). The chip's build has none of it. */
#define WEB_ROWS 12u
static uint8_t web_row_y[WEB_ROWS], web_row_h[WEB_ROWS], web_row_cur[WEB_ROWS], web_nrows;
/* and the option chips of GLOBAL (ui_gchoice): each one with what a click on it does, as the knob or the button that would do it:
 * kind 0 turns knob id by n detents (signed), kind 1 presses button id n times; the chip that is on does nothing when clicked */
#define WEB_CHIPS 20u
static uint8_t web_chip_x[WEB_CHIPS], web_chip_y[WEB_CHIPS], web_chip_w[WEB_CHIPS], web_chip_on[WEB_CHIPS], web_chip_kind[WEB_CHIPS], web_chip_id[WEB_CHIPS], web_nchips;
static int8_t web_chip_n[WEB_CHIPS];
static uint8_t web_cx_set, web_cx_kind, web_cx_id;       /* what the next chip does (UI_CHIP_DO), used once */
static int8_t web_cx_n;
static void web_rows_reset(void) { web_nrows = 0; web_nchips = 0; web_cx_set = 0; }
static void web_chip_do(uint32_t kind, uint32_t id, int32_t n) { web_cx_set = 1; web_cx_kind = (uint8_t)kind; web_cx_id = (uint8_t)id; web_cx_n = (int8_t)n; }
static void web_chip_note(int32_t x, int32_t y, int32_t w, uint32_t on)
{
    uint32_t i;
    if (!web_cx_set) return;
    web_cx_set = 0;
    if (x < 0 || x > 239 || w < 1 || w > 240 || y < 0 || y > 239) return;
    for (i = 0; i < web_nchips; i++) if (web_chip_x[i] == (uint8_t)x && web_chip_y[i] == (uint8_t)y) break;
    if (i == web_nchips) { if (web_nchips >= WEB_CHIPS) return; web_nchips++; }
    web_chip_x[i] = (uint8_t)x; web_chip_y[i] = (uint8_t)y; web_chip_w[i] = (uint8_t)w; web_chip_on[i] = (uint8_t)(on != 0u);
    web_chip_kind[i] = web_cx_kind; web_chip_id[i] = web_cx_id; web_chip_n[i] = web_cx_n;
}
static void web_row_note(int32_t y, int32_t h, uint32_t cur)
{
    uint32_t i;
    if (y < 0 || y > 239 || h < 1 || h > 240) return;
    for (i = 0; i < web_nrows; i++) if (web_row_y[i] == (uint8_t)y) { web_row_h[i] = (uint8_t)h; web_row_cur[i] = (uint8_t)(cur != 0u); return; }
    if (web_nrows >= WEB_ROWS) return;
    web_row_y[web_nrows] = (uint8_t)y; web_row_h[web_nrows] = (uint8_t)h; web_row_cur[web_nrows] = (uint8_t)(cur != 0u); web_nrows++;
}
#define UI_ROW_NOTE(y, h, cur) web_row_note((int32_t)st_y + (y), (h), (cur))
#define UI_ROWS_RESET() web_rows_reset()
#define UI_CHIP_DO(kind, id, n) web_chip_do((kind), (id), (n))
#define UI_CHIP_NOTE(x, y, w, on) web_chip_note((x), (int32_t)st_y + (y), (w), (on))
#else
#define UI_ROW_NOTE(y, h, cur) ((void)0)
#define UI_ROWS_RESET() ((void)0)
#define UI_CHIP_DO(kind, id, n) ((void)0)
#define UI_CHIP_NOTE(x, y, w, on) ((void)0)
#endif
static void ui_rowbg(int32_t y, int32_t h, uint32_t cur)                               /* the row the cursor is on */
{
    UI_ROW_NOTE(y, h, cur);
    if (!cur) return;
    cv_rect(4, y, 232, h, C_TINT);
    cv_rect(2, y, 2, h, C_INK);
}

/* a small picture for a level among n: n bars of rising height, the first k+1 filled */
static void ui_steps(int32_t x, int32_t y, uint32_t k, uint32_t n, uint16_t on, uint16_t off)
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        int32_t h = 4 + (int32_t)i * 10 / (int32_t)(n > 1u ? n - 1u : 1u);
        cv_rect(x + (int32_t)i * 4, y + 14 - h, 3, h, i <= k ? on : off);
    }
}
/* a chip: a symbol or a mark inside a box, filled when on; the cursor's chip has a thick ink frame around it */
static void ui_chip(int32_t x, int32_t y, int32_t w, uint32_t on, uint32_t cursor)
{
    if (on) gl_box(x, y, w, 16, C_ACT, 1); else gl_box(x, y, w, 16, C_OFF, 0);
    if (cursor) gl_ring(x - 2, y - 2, w + 4, 20, C_INK, 2);
}

/* the hint row: what the four knobs, SEL and ENV do on this page, each as the panel's name and a symbol (GL_N: not used here).
 * A note ("Collected") takes the row for a moment. */
static const char *const HK_NAME[6] = {"K1", "K2", "K3", "K4", "SEL", "ENV"};
static void ui_hint(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t s, uint32_t e)
{
    const uint32_t g[6] = {a, b, c, d, s, e};
    uint32_t i;
    st_begin(Y_HINT, 18);
    if (ui_msg && fm1_ms < ui_msg_until) {
        cv_rect(4, 0, 232, 18, C_TINT);
        gl_draw(GL_CHECK, 8, 1, C_ACT);
        cv_text(28, 1, &FONT_S, ui_msg, C_INK);
    } else {
        for (i = 0; i < 6u; i++) {
            int32_t x = 4 + (int32_t)i * 39, lw = ty_w(HK_NAME[i], 1);
            if (g[i] >= GL_N) continue;                 /* (a knob this page does not use: nothing drawn) */
            gl_box(x, 0, 36, 18, C_PLATE, 1);
            ty_text(x + 3, 6, HK_NAME[i], C_MID, 1);
            gl_draw(g[i], x + 3 + lw + 3, 1, C_ACT);
        }
    }
    st_end();
}

/* ---- the status bar: bank, MIDI channel, what plays, and the load as eight segments */
static void ui_status(uint32_t cpu)
{
    int32_t x;
    lb_t *b;
    st_begin(Y_STATUS, 16);
    if (set.voice.mode) {                       /* FREE: the keys are semitones of one ring; OCT- and OCT+ move the octave */
        gl_draw(GL_FREE, 4, 0, C_ACT);
        b = u_start(); lb_c(b, set.voice.oct >= 3u ? '+' : '-'); lb_u(b, set.voice.oct >= 3u ? set.voice.oct - 3u : 3u - set.voice.oct);
        cv_text(22, 0, &FONT_S, ub_buf, C_ACT);
    } else {
        gl_draw(GL_BANK, 4, 0, C_MID);
        b = u_start(); lb_u(b, (uint32_t)set.bank + 1u); lb_c(b, '/'); lb_u(b, banks());
        cv_text(22, 0, &FONT_S, ub_buf, C_MID);
    }
    if (kb_bells() > 1u) {                      /* a key strikes more than one bell: x2, x3 ... (chord, or the keys on the tracks) */
        b = u_start(); lb_c(b, 'x'); lb_u(b, kb_bells() > 9u ? 9u : kb_bells());
        cv_text(52, 0, &FONT_S, ub_buf, C_ACC);
    }
    gl_draw(GL_MIDI, 74, 0, C_MID);
    if (set.ch) cv_text(92, 0, &FONT_S, fm_u(set.ch), C_MID); else cv_text(92, 0, &FONT_S, "OMNI", C_MID);
    x = 136;
    if (trk_on) {
        gl_draw(GL_LOOP, x, 0, C_ACT);
        if (trk_wait) gl_draw(GL_TEMPO, x + 18, 0, C_OFF);
    } else if (pb_on) {
        uint32_t i;
        gl_draw(GL_PLAY, x, 0, C_ACT);
        if (pb_kind == 3u) for (i = 0; i < 5u; i++) gl_dot(x + 20 + (int32_t)i * 6, 5, 4, i < pb_mv ? C_ACT : C_BAR, 1);
    }
    if (cpu) gl_segs(166, 4, (cpu + 11u) / 12u, 8, 7, 8, 9, cpu >= 80u ? C_INK : C_ACC, C_BAR);
    st_end();
}

/* ---- the page picker (HOME held, SELECT turned): every page as a symbol, the chosen one a teal block */
#define PICK_N 20u
static const uint8_t PICK_PAGE[PICK_N] = {PG_MAKE, PG_MAP, PG_KEYS, PG_LABEL, PG_TONE, PG_EXHIB, PG_MIX, PG_LANES, PG_VOICE, PG_LFO, PG_TOUCH, PG_SCULPT, PG_HANDS, PG_ARP, PG_STEPS, PG_SHAPE, PG_FX, PG_GLOBAL, PG_HELP, PG_KEEP};
static const uint8_t PICK_GL[PICK_N] = {GL_MAKE, GL_MAP, GL_KEYS, GL_LABEL, GL_TONE, GL_EXHIB, GL_TRACKS, GL_LANES, GL_VOICE, GL_LFO, GL_TOUCH, GL_SCULPT, GL_HANDS, GL_ARP, GL_STEPS, GL_EUCLID, GL_FX, GL_GLOBAL, GL_HELP, GL_KEEP};
static const char *const PICK_NAME[PICK_N] = {"MAKE", "MAP", "KEYS", "LABEL", "TONE", "EXHIBIT", "TRACKS", "LANES", "VOICE", "LFO", "TOUCH", "SCULPT", "HANDS", "ARP", "STEPS", "SHAPE", "FX", "GLOBAL", "HELP", "KEEP"};
static void ui_picker(uint32_t sel)
{
    uint32_t i, r, keep = ui_page;
    ui_page = PICK_PAGE[sel % PICK_N]; ui_tabs(); ui_page = keep;   /* (the tab row follows the pick) */
    lcd_fill(0, 24, 240, 198, C_BG);
    for (r = 0; r < 4u; r++) {                  /* twenty places: four rows of five */
        st_begin(28u + r * 46u, 44);
        for (i = 0; i < 5u; i++) {
            uint32_t n = r * 5u + i;
            int32_t x = 3 + (int32_t)i * 47;
            if (n >= PICK_N) break;
            if (n == sel) gl_box(x, 0, 45, 44, C_ACT, 1);
            gl_draw_s(PICK_GL[n], x + 6, 1, n == sel ? C_BG : C_OFF, 2);
            ty_text(x + 22 - ty_w(PICK_NAME[n], 1) / 2, 36, PICK_NAME[n], n == sel ? C_BG : C_MID, 1);
        }
        st_end();
    }
}
/* ---- the start-up screen and the standby screen (3.0.1). The start-up shows the bell, the name and the version for 1.8 s, or until a
 * touch, with a bar of eight segments that fills; the standby is the screen put out (and, on the FM-1, its backlight: dinghy.c). */
#define SM_VERSION "4.1.0"
#define SPLASH_MS 1800u
#define C_NIGHT RGB(0, 0, 0)
static void ui_splash_bell(uint32_t ms);        /* (setmotion.h: the bell, and the rings that go out from it) */
static void ui_splash(uint32_t step)            /* step 0: the whole screen; 1 to 8: only the bar, that many segments full */
{
    uint32_t i;
    if (!step) {
        lcd_fill(0, 0, 240, 240, C_BG);
        ui_splash_bell(0);
        st_begin(124, 16);
        ty_text((240 - ty_w("SET-MAKER", 3)) / 2, 0, "SET-MAKER", C_INK, 3);
        st_end();
        st_begin(150, 12);
        ty_text((240 - ty_w("FM-1  " SM_VERSION, 2)) / 2, 0, "FM-1  " SM_VERSION, C_MID, 2);
        st_end();
    }
    st_begin(184, 8);
    for (i = 0; i < 8u; i++) cv_rect(35 + (int32_t)i * 22, 0, 16, 6, i < step ? C_ACT : C_BAR);
    st_end();
}
static void ui_standby(void)
{
    lcd_fill(0, 0, 240, 240, C_NIGHT);
    cv_begin(240, 44, C_NIGHT);
    gl_draw(GL_TONE, 112, 0, RGB(52, 52, 52));
    ty_text((240 - ty_w("STANDBY", 1)) / 2, 26, "STANDBY", RGB(52, 52, 52), 1);
    ty_text((240 - ty_w("ANY KEY WAKES IT", 1)) / 2, 35, "ANY KEY WAKES IT", RGB(40, 40, 40), 1);
    cv_blit(0, 98);
}
#include "setmotion.h"                          /* the ripple, the page wipe, the bell and the shutter (3.2.0) */
/* ---- the pitch field, as on the site: every ring a dot, stacked above its pitch; kept in teal, left out in grey. The tolerance band
 * (Control and Correction) is a tint of teal behind the dots with a line through the target; dotted rules mark C4, C5, C6 and C7.
 * 2 x 2 dots on a grid of 3: the densest stack is 12 rings, 36 pixels. */
static void ui_chart(uint32_t y)
{
    static const uint32_t OCT_MHZ[4] = {261626u, 523251u, 1046502u, 2093005u};
    uint8_t stack[80];
    uint32_t i, k;
    int32_t span = chart_hi - chart_lo;
    cv_begin(240, 48, C_BG);
    if (set.way == WAY_CONTROL || set.way == WAY_CORRECTION) {   /* the band first, behind everything */
        uint32_t mhz = set.way == WAY_CONTROL ? set.cur.ctl.target_mhz : set.cur.cor.target_mhz;
        int32_t tol = (int32_t)(set.way == WAY_CONTROL ? set.cur.ctl.tol : set.cur.cor.tol) * CQ;
        int32_t c = sm_lg(mhz);
        int32_t x0 = (int32_t)((uint32_t)(c - tol - chart_lo) >> 8) * 231 / (span >> 8) + 4;
        int32_t x1 = (int32_t)((uint32_t)(c + tol - chart_lo) >> 8) * 231 / (span >> 8) + 4;
        int32_t xc = (int32_t)((uint32_t)(c - chart_lo) >> 8) * 231 / (span >> 8) + 4;
        if (c - tol < chart_lo) x0 = 4;
        if (c + tol > chart_hi) x1 = 235;
        if (x1 < x0 + 2) { x0 = xc - 1; x1 = xc + 1; }
        cv_rect(x0, 0, x1 - x0 + 2, 40, C_TINT);
        cv_rect(xc, 0, 1, 41, C_TLINE);
    }
    for (k = 0; k < 4u; k++) {                                   /* the octaves: a dotted rule and a tick under the baseline */
        int32_t lg = sm_lg(OCT_MHZ[k]), x, yy;
        if (lg < chart_lo || lg > chart_hi) continue;
        x = (int32_t)((uint32_t)(lg - chart_lo) >> 8) * 231 / (span >> 8) + 4;
        for (yy = 2; yy < 40; yy += 3) cv_rect(x, yy, 1, 1, C_OFF);
        cv_rect(x, 41, 1, 3, C_INK);
    }
    cv_rect(4, 40, 232, 1, C_OFF);
    for (i = 0; i < sizeof stack; i++) stack[i] = 0;
    for (i = 0; i < SM_N; i++) {
        uint32_t b = chart_x[i] / 3u, lv;
        if (b >= sizeof stack) b = sizeof stack - 1u;
        lv = stack[b]++;
        if (lv > 11u) continue;
        cv_rect(4 + (int32_t)b * 3, 37 - (int32_t)lv * 3, 2, 2, in_set[i] ? C_ACC : C_OFF);
    }
    cv_blit(0, y);
}

/* ---- MAKE: the working way, as symbols and numbers; the 200 rings below; what the knobs do under that */
static const uint8_t WAY_GL[WAYS] = {GL_CONTROL, GL_CORRECTION, GL_GATHERING, GL_ORDERING};
static const uint8_t TRK_GL[TRACKS] = {GL_CONTROL, GL_CORRECTION, GL_GATHERING, GL_ORDERING, GL_LEFT};   /* (the fifth track is the left out) */
static uint32_t ring_gl(uint32_t ring) { return RS_RINGS[ring].flags & 1u ? GL_SCOPE : GL_TONE; }   /* a cast bell, or a synthetic ring */
static const char *ring_no(uint32_t ring) { const rs_ring *r = &RS_RINGS[ring]; return fm_u(r->flags & 1u ? r->syn : r->bell); }
static void ring_tag(lb_t *b, uint32_t ring)    /* BELL 12, SYNTH 07 */
{
    const rs_ring *r = &RS_RINGS[ring];
    if (r->flags & 1u) { lb_s(b, "SYNTH "); if (r->syn < 10u) lb_c(b, '0'); lb_u(b, r->syn); }
    else { lb_s(b, "BELL "); lb_u(b, r->bell); }
}

static void tr_counts(void)                     /* kept and left out, as dots and numbers; the one being heard is in ink */
{
    uint32_t lo = set.left_out;
    tr_count(lo ? C_INK : C_OFF, lo, fm_u(res.ntray));
    tr_count(lo ? C_OFF : C_ACT, !lo, fm_u(res.nset));
}

/* where each ring sits against the target: every kept ring a bar in teal, the ones left out in grey, the tolerance a tint of teal */
static void ui_dev_hist(uint32_t y, int32_t h, uint32_t tol)
{
    uint8_t kb[56], tb[56];
    int32_t half = (int32_t)tol * (int32_t)CQ * 5 / 4, i, x;
    uint32_t k;
    if (half < 1) half = 1;
    for (k = 0; k < 56u; k++) kb[k] = tb[k] = 0;
    for (k = 0; k < res.nset; k++) {
        int32_t o = (int32_t)res.set_off[k];
        if (o >= -half && o <= half) { i = (o + half) * 56 / (2 * half + 1); if (kb[i] < 250u) kb[i]++; }
    }
    for (k = 0; k < res.ntray; k++) {
        int32_t o = (int32_t)res.tray_off[k];
        if (o >= -half && o <= half) { i = (o + half) * 56 / (2 * half + 1); if (tb[i] < 250u) tb[i]++; }
    }
    st_begin(y, (uint32_t)h);
    x = 8 + (half - (int32_t)tol * (int32_t)CQ) * 224 / (2 * half + 1);
    cv_rect(x, 0, 224 - 2 * (x - 8), h - 4, C_TINT);
    cv_rect(120, 0, 1, h - 3, C_TLINE);
    for (i = 0; i < 56; i++) {
        int32_t hk = (int32_t)kb[i] * 3, ht = (int32_t)tb[i] * 3;
        if (hk > h - 6) hk = h - 6;
        if (ht > h - 6) ht = h - 6;
        if (ht) cv_rect(8 + i * 4, h - 4 - ht, 3, ht, C_OFF);
        if (hk) cv_rect(8 + i * 4, h - 4 - hk, 3, hk, C_ACC);
    }
    cv_rect(4, h - 4, 232, 1, C_OFF);
    st_end();
}

/* Gathering's chips: a picture for each choice (a bell or a wave, rising bars, a long bar, strokes, a height), filled when it is on */
static void ui_gchip(int32_t x, int32_t y, uint32_t cat, uint32_t k, uint32_t n, uint32_t on, uint32_t cur)
{
    uint16_t c = on ? C_BG : C_OFF;
    int32_t i;
    ui_chip(x, y, 34, on, cur);
    switch (cat) {
    case 0: gl_draw(k ? GL_SCOPE : GL_TONE, x + 9, y, c); break;
    case 1: ui_steps(x + 9, y + 1, k, n, c, on ? C_TLINE : C_BAR); break;
    case 2: cv_rect(x + 5, y + 6, 8 + (int32_t)k * 8, 4, c); break;
    case 3: for (i = 0; i <= (int32_t)k * 2; i++) cv_rect(x + 17 - (int32_t)k * 4 + i * 4, y + 3 + (i & 1) * 3, 2, 10 - (i & 1) * 6, c); break;
    default: cv_rect(x + 13, y + 10 - (int32_t)k * 3 - 2 + 2, 8, 4, c); cv_rect(x + 8, y + 12 - (int32_t)k * 3 + 1, 18, 1, on ? C_TLINE : C_BAR); break;
    }
}
static void ui_gather_row(uint32_t y, uint32_t gl, uint32_t cat, uint32_t c0, uint32_t n)
{
    uint32_t k;
    st_begin(y, 18);
    gl_draw(gl, 4, 1, C_ACT);
    for (k = 0; k < n; k++) ui_gchip(30 + (int32_t)k * 40, 1, cat, k, n, chip_get(c0 + k), set.way == WAY_GATHERING && mk_cursor == c0 + k);
    st_end();
}

/* Ordering's rows: a symbol for the row, and the choice drawn */
static const uint8_t ORD_GL[ORD_ROWS] = {GL_ORDERING, GL_STAFF, GL_BOWL, GL_PITCH, GL_TIME, GL_DUP, GL_TOL, GL_GAP, GL_KEYS};
static void ui_ord_row(uint32_t y, uint32_t r)
{
    static const uint16_t SCALES[4] = {0xFFFu, 0xAB5u, 0x295u, 0x555u};     /* the pitch classes of all, major, pentatonic, whole tone (bit 0 = C) */
    const sm_ord_t *o = &set.cur.ord;
    uint32_t i, cur = r == mk_cursor, v;
    st_begin(y, 18);
    ui_rowbg(0, 18, cur);
    gl_draw(ORD_GL[r], 8, 1, cur ? C_ACT : C_MID);
    switch (r) {
    case 0:
        gl_draw(o->sort_by == 0u ? GL_PITCH : o->sort_by == 1u ? GL_TIME : GL_PARTS, 36, 1, C_INK);
        gl_draw(o->desc ? GL_DOWN : GL_UP, 60, 1, C_ACT);
        break;
    case 1:
        for (i = 0; i < 12u; i++) gl_dot(36 + (int32_t)i * 12, 5, 8, SCALES[o->scale & 3u] >> i & 1u ? C_ACT : C_OFF, SCALES[o->scale & 3u] >> i & 1u);
        break;
    case 2:
        for (i = 0; i < 3u; i++) {
            ui_chip(36 + (int32_t)i * 40, 1, 34, o->origin % 3u == i, 0);
            gl_draw(i == 0u ? GL_ALL : i == 1u ? GL_TONE : GL_SCOPE, 45 + (int32_t)i * 40, 1, o->origin % 3u == i ? C_BG : C_OFF);
        }
        break;
    case 3:
        v = o->reg % 5u;
        for (i = 0; i < 4u; i++) cv_rect(36 + (int32_t)i * 14, 4, 11, 10, (v == 0u || v == i + 1u) ? C_ACT : C_BAR);
        break;
    case 4:
        v = o->dec & 3u;
        for (i = 0; i < 3u; i++) cv_rect(36 + (int32_t)i * 22, 4, 19, 10, (v == 0u || v == i + 1u) ? C_ACT : C_BAR);
        break;
    case 5:
        v = o->dup % 3u;
        for (i = 0; i < 3u; i++) {
            ui_chip(36 + (int32_t)i * 40, 1, 34, v == i, 0);
            if (i == 0u) ty_text(49, 5, "1", v == i ? C_BG : C_OFF, 2);
            else gl_draw(i == 1u ? GL_TONE : GL_TIME, 45 + (int32_t)i * 40, 1, v == i ? C_BG : C_OFF);
        }
        break;
    case 6: ui_ro(36, 1, GL_N, fm_u(o->width), "ct", C_INK); break;
    case 7: ui_ro(36, 1, GL_N, fm_u(o->gap), "ct", C_INK); break;
    default:
        if (ORD_MAXN[o->max_idx % 5u]) ui_ro(36, 1, GL_N, fm_u(ORD_MAXN[o->max_idx % 5u]), 0, C_INK);
        else gl_draw(GL_ALL, 36, 1, C_ACT);
        break;
    }
    st_end();
}

static void ui_make(void)
{
    uint32_t w = set.way, i;
    ui_title(WAY_GL[w], WAY_UP[w]);
    tr_dots(3, 0);
    tr_counts();
    ui_title_end();

    if (w == WAY_CONTROL || w == WAY_CORRECTION) {
        uint32_t mhz = w == WAY_CONTROL ? set.cur.ctl.target_mhz : set.cur.cor.target_mhz;
        uint32_t tol = w == WAY_CONTROL ? set.cur.ctl.tol : set.cur.cor.tol;
        st_begin(44, 22);
        ui_ro(4, 2, GL_PITCH, fm_hz(mhz), "Hz", C_INK);
        ui_ro(130, 2, GL_TOL, fm_u(tol), "ct", C_INK);
        st_end();
        st_begin(68, 22);
        if (w == WAY_CONTROL) {
            ui_ro(4, 2, GL_SPREAD, fm_u((uint32_t)res.spread), "ct", C_TXT);
            ui_ro(130, 2, GL_LEFT, SM_PCT[res.ntray > SM_N ? SM_N : res.ntray], 0, C_TXT);
            st_end();
            ui_dev_hist(94, 46, tol);
        } else {
            ui_ro(4, 2, GL_RANGE, fm_u(set.cur.cor.range), "ct", C_INK);
            ui_ro(130, 2, GL_CUT, fm_u(res.ncuts), 0, C_TXT);
            if (res.ncuts) { const char *hl = "HOLD SEL: UNDO"; ty_text(236 - ty_w(hl, 1), 8, hl, C_MID, 1); }   /* (3.2.1: how to take the cuts back) */
            st_end();
            st_begin(92, 22);
            ui_ro(4, 2, GL_LOST, fm_u(res.nlost), 0, C_TXT);
            ui_ro(130, 2, GL_KEPT, fm_pair(res.nband, res.nset), 0, C_TXT);
            st_end();
            ui_dev_hist(116, 34, tol);
        }
    } else if (w == WAY_GATHERING) {
        ui_gather_row(44, GL_BOWL, 0, 0, 2);
        ui_gather_row(62, GL_PITCH, 1, 2, 4);
        ui_gather_row(80, GL_TIME, 2, 6, 3);
        ui_gather_row(98, GL_PARTS, 3, 9, 3);
        ui_gather_row(116, GL_STAFF, 4, 12, 4);
        st_begin(134, 18);
        if (set.cur.gat.layers | set.cur.gat.reg | set.cur.gat.dec | set.cur.gat.ovt | set.cur.gat.sec)
            ui_ro(4, 0, GL_SPREAD, fm_u((uint32_t)res.spread), "ct", C_TXT);
        else gl_draw(GL_BOUNDARY, 4, 0, C_OFF);
        st_end();
    } else {
        uint32_t top = mk_cursor > 2u ? mk_cursor - 2u : 0u;
        if (top > ORD_ROWS - 6u) top = ORD_ROWS - 6u;
        for (i = 0; i < 6u; i++) ui_ord_row(44u + 18u * i, top + i);
    }

    ui_chart(Y_CHART);
    if (w == WAY_CONTROL) ui_hint(GL_TOL, GL_N, GL_CUTOFF, GL_N, GL_N, GL_ASONE);
    else if (w == WAY_CORRECTION) ui_hint(GL_TOL, GL_RANGE, GL_CUTOFF, GL_N, GL_CUT, GL_ASONE);
    else if (w == WAY_GATHERING) ui_hint(GL_N, GL_N, GL_CUTOFF, GL_N, GL_CHECK, GL_ASONE);
    else ui_hint(GL_TOL, GL_GAP, GL_CUTOFF, GL_N, GL_UP, GL_ASONE);   /* (K1 is the duplicates' width: the row that carries the tolerance symbol) */
}
/* ---- running text, wrapped to 29 characters, with a line scroll */
static uint16_t wl_s[128], wl_n[128];
static uint32_t wl_cnt;
static void wrap(const char *t)
{
    uint32_t i = 0, n = text_len(t);
    wl_cnt = 0;
    while (i < n && wl_cnt < 128u) {
        uint32_t j = i, last = 0, len = 0;
        while (j < n && t[j] != '\n' && len < TEXT_COLS) {
            if (t[j] == ' ') last = j;
            j++; len++;
        }
        if (j < n && t[j] != '\n' && last > i) j = last;     /* (a word that does not fit goes to the next line) */
        wl_s[wl_cnt] = (uint16_t)i; wl_n[wl_cnt++] = (uint16_t)(j - i);
        i = j;
        if (i < n && (t[i] == ' ' || t[i] == '\n')) i++;
    }
    if (!wl_cnt) { wl_s[0] = 0; wl_n[0] = 0; wl_cnt = 1; }
}
static void ui_text(uint32_t y0, const char *t, uint32_t scroll, uint32_t lines)
{
    uint32_t k;
    char s[TEXT_COLS + 2u];
    for (k = 0; k < lines; k++) {
        uint32_t li = scroll + k, m = 0, q = li < wl_cnt ? wl_s[li] : 0;
        if (li < wl_cnt) for (; m < wl_n[li] && m < TEXT_COLS + 1u; m++) s[m] = t[wl_s[li] + m];
        s[m] = 0;
        while (q && t[q - 1u] == ' ') q--;
        ui_up = !q || t[q - 1u] == '.' || t[q - 1u] == '\n' || t[q - 1u] == ':';
        cv_begin(240, 16, C_BG);
        cv_text(4, 0, &FONT_S, s, C_TXT);
        ui_up = 1;
        cv_blit(0, y0 + 16u * k);
    }
}
/* ---- LABEL */
static char tbuf[1100];
static const char *const LAB_HEAD[LAB_ITEMS] = {"HEADLINE", "QUOTES", "FIXED", "RISKED", "GIVEN", "CHOSEN", "PAYS", "REMAINDER",
                                                "FOOTER", "COMMON", "LEAVES OUT"};
static const char *label_text(uint32_t item)
{
    lb_t b;
    const sm_label *L = label_of_work();
    uint32_t left = res.ntray;
    lb_start(&b, tbuf, sizeof tbuf);
    switch (item) {
    case 0: lb_s(&b, L->title); lb_s(&b, "\n"); lb_s(&b, L->summary); lb_s(&b, "\n\n"); lb_s(&b, L->headline); break;
    case 1: lb_s(&b, L->quotes); break;
    case 2: lb_s(&b, L->fixed); break;
    case 3: lb_s(&b, L->risked); break;
    case 4: lb_s(&b, L->given); break;
    case 5: lb_s(&b, L->chosen); break;
    case 6: lb_s(&b, L->pays); break;
    case 7: lb_s(&b, L->remainder); break;
    case 8: lb_s(&b, L->footer); break;
    case 9:
        lb_s(&b, "QUOTES\n" SM_COMMON_QUOTES "\n\nFIXED\n" SM_COMMON_FIXED "\n\nRISKED\n" SM_COMMON_RISKED
                 "\n\nGIVEN\n" SM_COMMON_GIVEN "\n\nCHOSEN\n" SM_COMMON_CHOSEN "\n\nPAYS\n" SM_COMMON_PAYS "\n\nREMAINDER\n" SM_COMMON_REMAINDER);
        break;
    default:
        lb_s(&b, "Every set exists by what it leaves out, and the leaving out comes at three scales.\n\nRINGS\n");
        lb_u(&b, res.nset); lb_s(&b, " kept, "); lb_u(&b, left); lb_s(&b, " left out ("); lb_s(&b, SM_PCT[left > SM_N ? SM_N : left]);
        lb_s(&b, ").\n\nSOURCES\n14 looked at, 1 used, 13 left out (93%).\n\nMAKER'S BOWLS\n9 made, 0 in the collection, 9 left out (100%).\n\n"
                 "What a set leaves out is not only what was rejected. A rule I state leaves things out without my choosing each one. "
                 "My own making is among them: the bowls I made are not in the collection, because it holds only what others measured and licensed.");
        break;
    }
    return tbuf;
}

/* ---- LABEL: the label's own words stay (they are the work), the page around them is a field strip and arrows */
static void tr_dotsp(uint32_t n, uint32_t at, int32_t d, int32_t pitch)
{
    uint32_t i;
    int32_t x0 = tr_x - ((int32_t)n * pitch - (pitch - d));
    for (i = 0; i < n; i++) gl_dot(x0 + (int32_t)i * pitch, 6 - d / 2, d, i == at ? C_ACT : C_OFF, i == at);
    tr_x = x0 - 8;
}
static void tr_mask(uint32_t mask, uint32_t n, uint16_t on)             /* n dots, filled where the bit is set */
{
    uint32_t i;
    int32_t x0 = tr_x - (int32_t)(n * 9u - 3u);
    for (i = 0; i < n; i++) gl_dot(x0 + (int32_t)i * 9, 5, 6, mask >> i & 1u ? on : C_OFF, mask >> i & 1u);
    tr_x = x0 - 8;
}
static void ui_label(void)
{
    const char *t;
    uint32_t item = ui_lab_item % LAB_ITEMS, maxs;
    t = label_text(item);
    wrap(t);
    maxs = wl_cnt > TEXT_LINES ? wl_cnt - TEXT_LINES : 0u;
    if (ui_lab_scroll > maxs) ui_lab_scroll = maxs;
    ui_title(GL_LABEL, LAB_HEAD[item]);
    tr_dotsp(LAB_ITEMS, item, 4, 7);
    if (ui_lab_scroll < maxs) tr_glyph(GL_DOWN, C_ACT);
    if (ui_lab_scroll > 0u) tr_glyph(GL_UP, C_ACT);
    ui_title_end();
    ui_text(Y_ROW0, t, ui_lab_scroll, TEXT_LINES);
}

/* ---- TONE's views: pictures made from the ring's own numbers (setviz.h; the same method runs on the site) */
static vz_pool ui_pool;
static uint8_t ui_pool_ok;
static vz_bowl ui_bw;
static vz_fade ui_fd;
static vz_spec ui_sp;
static sd_t ui_sd;
#define TONE_VIEWS 8u

static void ui_spec_draw(void)                  /* the live spectrum, redrawn on its own every few frames */
{
    int32_t x, y;
    if (!ui_sp.w) vz_spec_init(&ui_sp, 224, 80);
    vz_spec_voices(&ui_sp);
    cv_begin(224, 80, C_BG);
    for (y = 0; y < 80; y++)
        for (x = 0; x < 224; x++) {
            uint16_t c = vz_spec_px(&ui_sp, x, y);
            if (c) cv_pset(x, y, c);
        }
    cv_blit(8, 44);
}
static void ui_sand_text(uint32_t force)        /* what the sand follows: how many rings and partials sound now */
{
    static uint32_t last = 0xFFFFFFFFu;
    uint32_t now = (ui_sd.level > 0 ? 1u : 0u) | (ui_sd.rings << 1) | (ui_sd.parts << 8);
    if (!force && now == last) return;
    last = now;
    st_begin(156, 22);
    if (ui_sd.level > 0) { ui_ro(40, 2, GL_TONE, fm_u(ui_sd.rings), 0, C_INK); ui_ro(136, 2, GL_PARTS, fm_u(ui_sd.parts), 0, C_INK); }
    else gl_draw(GL_SAND, 112, 2, C_OFF);
    st_end();
}
static void ui_sand_draw(uint32_t step)
{
    int32_t S = SD_S, R2 = SD_S - 2, y;
    uint32_t i;
    if (!ui_sd.ready) sd_init(&ui_sd);
    if (step) { sd_collect(&ui_sd); sd_step(&ui_sd, PL_WV[PL_WAVES(set.pool)]); }
    cv_begin((uint32_t)S, (uint32_t)S, C_BG);
    for (y = 0; y < S; y++) {                   /* the plate: a rim, then the plate inside it, row by row */
        int32_t dy = 2 * y + 1 - S, d2 = R2 * R2 - dy * dy, hw, x0, x1;
        if (d2 < 0) continue;
        hw = (int32_t)vz_isqrt((uint32_t)d2);
        x0 = (S - hw) / 2; x1 = (S - 1 + hw) / 2;
        cv_rect(x0, y, x1 - x0 + 1, 1, C_RIM);
        d2 = (R2 - 2) * (R2 - 2) - dy * dy;
        if (d2 >= 0) {
            hw = (int32_t)vz_isqrt((uint32_t)d2);
            x0 = (S - hw) / 2; x1 = (S - 1 + hw) / 2;
            cv_rect(x0, y, x1 - x0 + 1, 1, C_PLATE);
        }
    }
    for (i = 0; i < SD_N; i++) cv_rect(ui_sd.x[i], ui_sd.y[i], 2, 2, C_ACT);
    cv_blit((uint32_t)(240 - S) / 2u, 46);
}

static void ui_wf_draw(uint32_t step)           /* the waterfall: the spectrum's rows, the newest at the top */
{
    uint32_t y, x;
    if (!ui_sp.w) vz_spec_init(&ui_sp, 224, 80);
    wf_touch(fm1_ms);
    if (step && !ui_sc_hold) { vz_spec_voices(&ui_sp); wf_push(&ui_sp); }
    cv_begin(WF_W, WF_H, C_BG);
    for (y = 0; y < WF_H; y++) {
        uint32_t sc = wf_scale(y);                              /* the older the row, the dimmer */
        for (x = 0; x < WF_W; x++) {
            uint32_t lv = wf_at(y, x);
            if (lv) { lv = (lv * sc + 255u) >> 8; cv_pset((int32_t)x, (int32_t)y, wf_pal[lv ? lv : 1u]); }
        }
        if (wf_marked(y)) {                                     /* a ring was struck here: a tick at each edge, fading as the row ages */
            uint16_t c = mo_mix(C_ACT, C_BG, y * 224u / WF_H);
            cv_rect(0, (int32_t)y, 5, 1, c);
            cv_rect((int32_t)WF_W - 5, (int32_t)y, 5, 1, c);
        }
    }
    cv_blit(8, 44);
}
static void ui_orb_draw(uint32_t step)          /* the orbit: the pitch wheel, a dot for each partial that sounds */
{
    static const uint8_t NB[7] = {0, 16, 32, 40, 56, 72, 88};
    static const char *const NN[7] = {"C", "D", "E", "F", "G", "A", "B"};
    int32_t cx = OB_S / 2, cy = OB_S / 2;
    uint32_t o, b, i;
    if (!ob_ready) ob_init();
    if (step) ob_step(&ob_s);
    cv_begin(OB_S, OB_S, C_BG);
    {                                           /* the arm: turns once in twelve seconds, a short faint trail behind it */
        uint32_t a0 = (fm1_ms / 125u) % OB_B, t;
        for (t = 0; t < 4u; t++) {
            uint32_t a = (a0 + OB_B - t) % OB_B;
            cv_line(cx, cy, cx + (((int32_t)ob_sn[a] * 46 + 16384) >> 15), cy - (((int32_t)ob_cs[a] * 46 + 16384) >> 15),
                    mo_mix(C_BG, C_ACC, 64u - t * 15u));
        }
    }
    for (o = 0; o < OB_O; o++) {                /* the orbits: a ring of faint points, a darker one at every semitone */
        int32_t R = ob_radius(o);
        for (b = 0; b < OB_B; b++)
            cv_pset(cx + (((int32_t)ob_sn[b] * R + 16384) >> 15), cy - (((int32_t)ob_cs[b] * R + 16384) >> 15),
                    (b & 7u) == 0u ? C_RIM : C_BAR);
    }
    for (i = 0; i < 7u; i++) {                  /* the notes of C major round the edge, C in ink */
        int32_t w = ty_w(NN[i], 1), R = 48;
        b = NB[i];
        ty_text(cx + (((int32_t)ob_sn[b] * R + 16384) >> 15) - w / 2, cy - (((int32_t)ob_cs[b] * R + 16384) >> 15) - 2,
                NN[i], i == 0u ? C_INK : C_MID, 1);
    }
    for (o = 0; o < OB_O; o++) {                /* the partials, the outer orbits last */
        int32_t R = ob_radius(o);
        for (b = 0; b < OB_B; b++) {
            uint32_t c = ob_s.c[o][b], sz;
            int32_t px, py;
            if (!c) continue;
            sz = ob_size(c);
            px = cx + (((int32_t)ob_sn[b] * R + 16384) >> 15) - (int32_t)(sz >> 1);
            py = cy - (((int32_t)ob_cs[b] * R + 16384) >> 15) - (int32_t)(sz >> 1);
            cv_rect(px, py, (int32_t)sz, (int32_t)sz, ob_col(c));
        }
    }
    for (i = 0; i < MO_ORP; i++) {              /* a ring was struck: a ripple round the place of its first partial */
        uint32_t e, ro, rb;
        int32_t R;
        if (!mo_obon[i]) continue;
        e = fm1_ms - mo_obt[i];
        if (e >= MO_ORP_MS) { mo_obon[i] = 0; continue; }
        ro = mo_ob[i] >> 8; rb = mo_ob[i] & 255u;
        R = ob_radius(ro);
        mo_circle(cx + (((int32_t)ob_sn[rb] * R + 16384) >> 15), cy - (((int32_t)ob_cs[rb] * R + 16384) >> 15),
                  3 + (int32_t)(e * 16u / MO_ORP_MS), mo_mix(C_ACT, C_BG, e * 256u / MO_ORP_MS));
    }
    cv_blit((uint32_t)(240 - OB_S) / 2u, 46);
}
static void ui_orb_text(uint32_t force)         /* what the orbit follows: how many rings and partials sound now */
{
    static uint32_t last = 0xFFFFFFFFu;
    uint32_t now = (ob_s.parts ? 1u : 0u) | (ob_s.rings << 1) | (ob_s.parts << 8);
    if (!force && now == last) return;
    last = now;
    st_begin(156, 22);
    if (ob_s.parts) { ui_ro(40, 2, GL_TONE, fm_u(ob_s.rings), 0, C_INK); ui_ro(136, 2, GL_PARTS, fm_u(ob_s.parts), 0, C_INK); }
    else { const char *w = "NOTHING SOUNDS"; ty_text(120 - ty_w(w, 2) / 2, 5, w, C_OFF, 2); }
    st_end();
}
static void ui_scope_live(void);                /* (settools.h) */

static void ui_axis(int32_t x100, int32_t x1k, int32_t x10k, uint32_t y)   /* 100 Hz, 1 kHz, 10 kHz */
{
    cv_rect(x100, y, 1, 4, C_OFF); cv_rect(x1k, y, 1, 4, C_OFF); cv_rect(x10k, y, 1, 4, C_OFF);
    ty_text(x100 - ty_w("100", 1) / 2, (int32_t)y + 6, "100", C_OFF, 1);
    ty_text(x1k - ty_w("1K", 1) / 2, (int32_t)y + 6, "1K", C_OFF, 1);
    ty_text(x10k - ty_w("10K", 1) / 2, (int32_t)y + 6, "10K", C_OFF, 1);
}

#include "setbowl.h"                          /* the pool of water and a bowl for each ring that sounds (3.2.1, 3.6) */

/* the decay picture, alive (3.5): a ring struck, a cursor runs along the time axis at real time. What it has passed is dimmed, and on each
 * partial's row a bright head sits where the cursor is, as bright as that partial still rings there. When the time is up it is the plain picture again. */
static uint8_t ui_fd_on, ui_fd_xo;              /* 1 while the cursor is on the picture, and the column it was last drawn at */
static void ui_fade_cols_g(const vz_fade *g, int32_t y0, int32_t x0, int32_t x1, int32_t xn)   /* the columns x0..x1 of the picture g, its top at row y0 of the picture's place */
{
    int32_t rh, x, y, fb, row, l;
    uint32_t cr, cg, cb;
    if (x1 > g->w) x1 = g->w;
    if (x1 <= x0 || !g->n) return;
    rh = g->h / g->n;
    cv_begin(x1 - x0, g->h, C_BG);
    for (y = 0; y < g->h; y++) {
        fb = g->h - 1 - y; row = fb / rh;
        if (row >= g->n || (rh >= 3 && fb % rh == rh - 1)) continue;
        if (g->kind[row] == 0u) { cr = VZ_INK; cg = VZ_INK; cb = VZ_INK; }
        else if (g->kind[row] == 1u) { cr = VZ_TEAL_R; cg = VZ_TEAL_G; cb = VZ_TEAL_B; }
        else { cr = 154; cg = 152; cb = 145; }
        for (x = x0; x < x1; x++) {
            l = g->lev[row][x];
            if (xn >= 0) { if (x < xn) l = l * 85 >> 8; else if (x < xn + 3) l = 90 + (l * 165 >> 8); }     /* (what has sounded, and the head) */
            cv_pset(x - x0, y, VZ_PACK(VZ_MIX(cr, l), VZ_MIX(cg, l), VZ_MIX(cb, l)));
        }
    }
    cv_blit(8 + x0, 44 + y0);
}
static void ui_fade_cols(int32_t x0, int32_t x1, int32_t xn) { ui_fade_cols_g(&ui_fd, 0, x0, x1, xn); }

/* when more than one ring sounds the picture is cut into bands, one for each: the ring under the cursor on top, then the others in the order they were struck (the
 * three struck last), each band the plain picture of its ring with a cursor of its own running at the ring's time. Back to one ring it is the single picture. */
#define FD_MAXB 4u
static vz_fade ui_fb[FD_MAXB] BW_POOL;
static uint8_t ui_fb_ring[FD_MAXB] BW_POOL, ui_fb_xo[FD_MAXB] BW_POOL, ui_fb_n BW_POOL;   /* the bands: their rings, the column each cursor was drawn at (255: none), how many */
static int32_t ui_fb_xn(uint32_t ring)                          /* the cursor's column for a ring: -1 when it is not ringing */
{
    uint32_t t0 = bw_struck[ring], T = (uint32_t)RS_RINGS[ring].decay_cs * 10u;
    if (T < 200u) T = 200u;
    if (!t0 || fm1_ms - t0 >= T) return -1;
    return (int32_t)((fm1_ms - t0) * 224u / T);
}
static uint32_t ui_fb_pick(uint32_t ring, uint8_t *out)         /* the rings to show: the cursor's, then up to three that ring now, oldest strike first */
{
    uint32_t i, k, n = 1u, tt[FD_MAXB];
    out[0] = (uint8_t)ring; tt[0] = 0xFFFFFFFFu;
    for (i = 0; i < RS_NRINGS; i++) {
        uint32_t t0 = bw_struck[i], T = (uint32_t)RS_RINGS[i].decay_cs * 10u;
        if (i == ring || !t0) continue;
        if (T < 200u) T = 200u;
        if (fm1_ms - t0 >= T) continue;
        if (n == FD_MAXB) {
            if (t0 <= tt[1]) continue;
            for (k = 1; k + 1u < n; k++) { out[k] = out[k + 1u]; tt[k] = tt[k + 1u]; }
            n--;
        }
        k = n++; out[k] = (uint8_t)i; tt[k] = t0;
        while (k > 1u && tt[k] < tt[k - 1u]) { uint8_t o = out[k]; uint32_t t = tt[k]; out[k] = out[k - 1u]; tt[k] = tt[k - 1u]; out[k - 1u] = o; tt[k - 1u] = t; k--; }
    }
    return n;
}
static void ui_fade_plain(const rs_ring *r)                     /* the single picture, plain */
{
    int32_t x, y;
    uint16_t c;
    vz_fade_make(&ui_fd, r, set.heard, set.dscale, 224, 80);
    cv_begin(224, 80, C_BG);
    for (y = 0; y < 80; y++)
        for (x = 0; x < 224; x++) { c = vz_fade_px(&ui_fd, x, y); if (c) cv_pset(x, y, c); }
    cv_blit(8, 44);
    ui_fd_on = 0;
}
static void ui_fade_bands(const uint8_t *want, uint32_t nb)
{
    uint32_t i, same = nb == ui_fb_n;
    int32_t bh = nb > 1u ? (80 - 2 * (int32_t)(nb - 1u)) / (int32_t)nb : 80, xn, xo;
    for (i = 0; same && i < nb; i++) if (want[i] != ui_fb_ring[i]) same = 0;
    if (nb < 2u) { ui_fade_plain(&RS_RINGS[want[0]]); ui_fb_n = 1u; return; }      /* (back to one ring) */
    if (!same) {                                                /* a ring came or went: all the bands drawn again */
        cv_begin(224, 80, C_BG); cv_blit(8, 44);
        for (i = 0; i < nb; i++) {
            xn = ui_fb_xn(want[i]);
            vz_fade_make(&ui_fb[i], &RS_RINGS[want[i]], set.heard, set.dscale, 224, bh);
            ui_fb_ring[i] = want[i]; ui_fb_xo[i] = xn < 0 ? 255u : (uint8_t)xn;
            ui_fade_cols_g(&ui_fb[i], (int32_t)i * (bh + 2), 0, 224, xn);
        }
        ui_fb_n = (uint8_t)nb; ui_fd_on = 0;
        return;
    }
    for (i = 0; i < nb; i++) {                                  /* the cursors move on: only the columns that changed are drawn */
        int32_t y0 = (int32_t)i * (bh + 2);
        xn = ui_fb_xn(ui_fb_ring[i]); xo = ui_fb_xo[i];
        if (xn < 0) { if (xo != 255) { ui_fade_cols_g(&ui_fb[i], y0, 0, 224, -1); ui_fb_xo[i] = 255u; } continue; }
        if (xo != 255 && xn == xo) continue;
        if (xo == 255) ui_fade_cols_g(&ui_fb[i], y0, 0, xn + 3, xn);
        else if (xn < xo) ui_fade_cols_g(&ui_fb[i], y0, 0, xo + 3, xn);
        else ui_fade_cols_g(&ui_fb[i], y0, xo, xn + 3, xn);
        ui_fb_xo[i] = (uint8_t)xn;
    }
}
static void ui_fade_live(const rs_ring *r, uint32_t ring)
{
    uint32_t t0 = ring < RS_NRINGS ? bw_struck[ring] : 0u, T = (uint32_t)r->decay_cs * 10u, age = fm1_ms - t0, nb;
    uint8_t want[FD_MAXB];
    int32_t xn, xo;
    nb = ring < RS_NRINGS ? ui_fb_pick(ring, want) : 1u;
    if (nb > 1u || ui_fb_n > 1u) { ui_fade_bands(want, nb); return; }       /* (more than one ring rings, or they just stopped: the bands) */
    if (T < 200u) T = 200u;
    if (!t0 || age >= T) { if (ui_fd_on) { ui_fade_cols(0, 224, -1); ui_fd_on = 0; } return; }      /* (not ringing: the plain picture, once) */
    xn = (int32_t)(age * 224u / T);
    xo = ui_fd_on ? (int32_t)ui_fd_xo : 0;
    if (ui_fd_on && xn == xo) return;
    if (xn < xo) ui_fade_cols(0, xo + 3, xn);                       /* (struck again: the cursor starts over) */
    else ui_fade_cols(xo, xn + 3, xn);                              /* (only the columns that changed are drawn) */
    ui_fd_on = 1; ui_fd_xo = (uint8_t)xn;
}

static void ui_tone_pic(const sp_mem *m, const rs_ring *r)     /* the views after the bars */
{
    if (!ui_pool_ok) { ui_pool = vz_pool_of(); ui_pool_ok = 1; }
    if (ui_tone_view == 1u) {                   /* the pool of water, and a bowl on the shelf for each ring that sounds (setbowl.h) */
        bw_prepare(r, m->ring, fm1_ms);
        bw_frame(r, fm1_ms, 1);
    } else if (ui_tone_view == 2u) {            /* the partials fading over the ring's decay time */
        static const char *const DECAY[5] = {"x0.25", "x0.5", "x1", "x2", "x4"};
        ui_fade_plain(r); ui_fb_n = 0;
        st_begin(126, 40);                      /* the time axis, and what the colours are */
        ty_text(8, 0, "0", C_OFF, 1);
        { const char *e = fm_s1(r->decay_cs); ty_text(232 - ty_w(e, 1) - 8, 0, e, C_OFF, 1); ty_text(232 - 6, 0, "S", C_OFF, 1); }
        cv_rect(8, 14, 12, 6, C_INK); ty_text(24, 15, "PITCH", C_MID, 1);
        cv_rect(68, 14, 12, 6, C_ACT); ty_text(84, 15, "HEARD", C_MID, 1);
        cv_rect(128, 14, 12, 6, RGB(110, 110, 120)); ty_text(144, 15, "LEFT OUT", C_MID, 1);
        st_end();
        st_begin(170, 22);
        ui_ro(4, 2, GL_TIME, fm_s1(r->decay_cs), "s", C_INK);
        ui_ro(130, 2, GL_FADE, DECAY[set.dscale % 5u], 0, C_INK);
        st_end();
    } else if (ui_tone_view == 4u) {            /* sand on the plate, shaken by what sounds now */
        ui_sand_draw(0);
        ui_sand_text(1);
    } else if (ui_tone_view == 5u) {            /* the output's last 20 ms, and a tuner for the ring that sounds */
        ui_scope_live();
    } else if (ui_tone_view == 6u) {            /* the spectrum over the last four seconds */
        ui_wf_draw(0);
        st_begin(126, 20);
        ui_axis(24, 116, 208, 0);
        st_end();
        st_begin(154, 20);
        gl_draw(GL_SPECTRUM, 8, 2, C_ACT);
        ty_text(30, 5, "LAST 4 SECONDS", C_MID, 2);
        if (ui_sc_hold) gl_draw(GL_FREEZE, 214, 2, C_INK);
        st_end();
    } else if (ui_tone_view == 7u) {            /* a pitch wheel: one orbit an octave, a dot for each partial */
        ui_orb_draw(1);
        ui_orb_text(1);
    } else {                                    /* what sounds now */
        ui_spec_draw();
        st_begin(126, 20);
        ui_axis(24, 116, 208, 0);
        st_end();
        st_begin(154, 20);
        gl_draw(GL_SPECTRUM, 8, 2, C_ACT);
        ty_text(30, 5, "-78 TO -12 DB", C_MID, 2);
        st_end();
    }
    (void)m;
}

/* ---- the exhibition's bowls (3.2.2): the pool and the shelf as everywhere; the title and the readout are for the ring struck last */
static void ui_tone_exh(void)
{
    uint32_t ring = bw_exh_ring(fm1_ms);
    const rs_ring *r = &RS_RINGS[ring];
    lb_t *b;
    if (!ui_pool_ok) { ui_pool = vz_pool_of(); ui_pool_ok = 1; }
    if (ring != bw_ring) bw_lmove = fm1_ms;
    b = u_start(); ring_tag(b, ring);
    ui_title(ring_gl(ring), ub_buf);
    tr_dots(TONE_VIEWS, 1u);
    ui_title_end();
    bw_prepare(r, ring, fm1_ms);
    bw_frame(r, fm1_ms, 1);
    ui_hint(GL_PARTS, GL_FADE, GL_CUTOFF, GL_DAMP, GL_STRIKE, GL_ASONE);
}

/* ---- TONE: one ring's partials */
/* the bars: the partials of the ring under the cursor on a frequency axis, 60 Hz .. 20 kHz, and (3.7) over them a thin teal bar for each partial of every ring that
 * sounds, as high as that ring still rings */
static uint8_t ui_bars_on;                      /* 1 while the bars were drawn with a ring sounding */
static uint32_t ui_bars_strip(const rs_ring *r)
{
    uint32_t k, i, any = 0;
    st_begin(70, 56);
    for (k = 0; k < RS_NP; k++) {
        const rs_part *q = &r->p[k];
        int32_t h;
        if (!q->inc) continue;
        h = (int32_t)q->bh * 40 / 58;
        cv_rect((int32_t)q->bx - 1, 41 - h, 3, h, k == 0u ? C_INK : k < set.heard ? C_ACC : C_OFF);
    }
    for (i = 0; i < RS_NRINGS; i++) {
        uint32_t e;
        if (!bw_struck[i]) continue;
        e = bw_env_of(i, fm1_ms, bw_stay_ms(bw_decay_ms(&RS_RINGS[i])));
        if (!e) continue;
        any = 1;
        for (k = 0; k < RS_NP; k++) {
            const rs_part *q = &RS_RINGS[i].p[k];
            int32_t h = (int32_t)q->bh * 40 / 58 * (int32_t)e >> 8;
            if (!q->inc || (k && k >= set.heard) || h < 1) continue;
            cv_rect((int32_t)q->bx, 41 - h, 1, h, C_ACT);
        }
    }
    cv_rect(4, 41, 232, 1, C_OFF);
    ui_axis(24, 116, 208, 42);
    st_end();
    return any;
}
static void ui_bars_live(const rs_ring *r)
{
    uint32_t i, any = 0;
    for (i = 0; i < RS_NRINGS && !any; i++) any = bw_struck[i] && bw_env_of(i, fm1_ms, bw_stay_ms(bw_decay_ms(&RS_RINGS[i])));
    if (any || ui_bars_on) ui_bars_on = (uint8_t)ui_bars_strip(r);       /* (drawn while something rings, and once more when it has stopped) */
}
static void ui_tone(void)
{
    if (ui_exh && ui_tone_view == 1u && bw_xn) { ui_tone_exh(); return; }
    lb_t *b;
    const rs_ring *r;
    const sp_mem *m;
    uint32_t tot, heard;
    if (!list.n) {
        ui_title(GL_TONE, "Tone");
        ui_title_end();
        st_begin(84, 32); gl_draw_s(GL_LEFT, 104, 0, C_OFF, 2); st_end();
        {                                       /* (3.0.2) say why: a blank page looked like a broken one */
            const char *w1 = "THE SET IS EMPTY", *w2 = "PRESS HOME TO MAKE";
            st_begin(124, 28);
            ty_text(120 - ty_w(w1, 2) / 2, 0, w1, C_MID, 2);
            ty_text(120 - ty_w(w2, 2) / 2, 16, w2, C_TXT, 2);
            st_end();
        }
        ui_hint(GL_N, GL_N, GL_CUTOFF, GL_N, GL_N, GL_N);
        return;
    }
    if (ui_tone_i >= list.n) ui_tone_i = list.n - 1u;
    m = &list.m[ui_tone_i]; r = &RS_RINGS[m->ring];
    b = u_start(); ring_tag(b, m->ring);
    ui_title(ring_gl(m->ring), ub_buf);
    tr_dots(TONE_VIEWS, ui_tone_view % TONE_VIEWS);
    if (ui_tone_view != 1u) tr_text(fm_pair(ui_tone_i + 1u, list.n), C_MID);   /* (the bowl picture has the row of bowls instead: 3.2.2) */
    if (ui_pin != 0xFFu && ui_pin == m->ring) tr_glyph(GL_PIN, C_INK);
    ui_title_end();
    if (ui_tone_view) {
        ui_tone_pic(m, r);
        ui_hint(GL_PARTS, GL_FADE, GL_CUTOFF, GL_DAMP, GL_STRIKE, (ui_tone_view == 5u || ui_tone_view == 6u) ? GL_FREEZE : ui_tone_view == 1u ? GL_STOP : GL_ASONE);
        return;
    }
    st_begin(44, 22);
    ui_ro(4, 2, GL_PITCH, fm_hz(m->mhz), "Hz", C_INK);
    if (m->cut) ui_ro(130, 2, GL_CUT, fm_pair(m->cut, 5), 0, C_TXT);
    st_end();
    ui_bars_on = (uint8_t)ui_bars_strip(r);     /* the partials as bars on a frequency axis, and the rings that sound over them */
    tot = r->total < RS_NP ? r->total : RS_NP;
    heard = set.heard < tot ? set.heard : tot;
    st_begin(132, 22);
    ui_ro(4, 2, GL_PARTS, fm_pair(heard, tot), 0, C_INK);
    ui_ro(130, 2, GL_SOUND, fm_u(r->energy), "%", C_TXT);
    st_end();
    st_begin(162, 20);
    gl_draw(GL_FADE, 4, 2, C_ACT);
    gl_segs(24, 6, set.dscale % 5u + 1u, 5, 7, 8, 9, C_ACC, C_BAR);
    gl_draw(GL_CUTOFF, 80, 2, C_ACT);           /* K3: the brightness, the filter's cutoff (VOICE's), all 12 lit while the filter is off */
    gl_segs(100, 6, set.voice.ftype ? 1u + (uint32_t)set.voice.cut * 11u / 31u : 12u, 12, 4, 8, 5, C_ACC, C_BAR);
    ui_chip(176, 2, 34, set.damp, 0);
    gl_draw(GL_DAMP, 185, 2, set.damp ? C_BG : C_OFF);
    st_end();
    ui_hint(GL_PARTS, GL_FADE, GL_CUTOFF, GL_DAMP, GL_STRIKE, GL_ASONE);
}

/* ---- EXHIBITION: the four collected sets, side by side */
static void tr_made(void) { tr_mask(set.made, 4, C_ACT); }
static void ui_exhib(void)
{
    uint32_t w, made = made_count(), sel = ui_ex_sel % WAYS, i;
    const sm_label *L;
    ui_title(GL_EXHIB, "Exhibition");
    tr_dots(3, 0);
    tr_made();
    ui_title_end();
    for (w = 0; w < WAYS; w++) {
        uint32_t on = set.made >> w & 1u;
        st_begin(44u + 20u * w, 20);
        ui_rowbg(0, 20, w == sel);
        gl_draw(WAY_GL[w], 8, 2, on ? C_ACT : C_OFF);
        if (on) {
            uint32_t bw = ex_left[w] * 100u / SM_N, kw = 100u - bw;
            const char *kk = fm_u(ex_kept[w]), *ll = fm_u(ex_left[w]);
            ty_text(86 - ty_w(kk, 2), 5, kk, C_ACT, 2);
            cv_rect(92, 6, (int32_t)kw, 8, C_ACC);
            cv_rect(92 + (int32_t)kw, 6, (int32_t)bw, 8, C_OFF);
            ty_text(200, 5, ll, C_MID, 2);
        } else ty_text(78, 5, "-", C_OFF, 2);
        st_end();
    }
    if (set.made >> sel & 1u) {
        L = label_of_slot(sel);
        wrap(L->title);
        ui_text(128, L->title, 0, 1);
        wrap(L->summary);
        ui_text(144, L->summary, 0, 2);
    }
    st_begin(182, 18);
    gl_draw(GL_PLAY, 4, 1, made == 4u ? C_ACT : C_OFF);
    for (i = 0; i < MODES; i++) gl_dot(28 + (int32_t)i * 9, 6, 6, made == 4u ? C_ACT : C_OFF, i == set.listen % MODES);
    cv_text(84, 1, &FONT_S, MODE_UP[set.listen % MODES], made == 4u ? C_INK : C_OFF);
    st_end();
    ui_hint(GL_EXHIB, GL_N, GL_CUTOFF, GL_N, GL_PLAY, GL_MAKE);
}

/* ---- TRACKS: the four collected sets and the left out as five tracks, played together (SEQ again, on the Exhibition) */
static const char *const LOOP_NAME[3] = {"1/16", "1/8", "1/4"};
static uint32_t ui_tr_mask(void)
{
    uint32_t w, m = 0;
    for (w = 0; w < TRACKS; w++) if (trk_audible(w)) m |= 1u << w;
    return m;
}
static void ui_mix(void)
{
    uint32_t w, sel = ui_mix_sel % TRACKS, i;
    ui_title(GL_TRACKS, "Tracks");
    tr_dots(3, 1);
    tr_mask(ui_tr_mask(), TRACKS, C_ACT);
    ui_title_end();
    for (w = 0; w < TRACKS; w++) {
        uint32_t made = w == TRK_LEFT ? trk_has(w) : set.made >> w & 1u, on = trk_audible(w), lv = set.trk_lvl[w] > 8u ? 8u : set.trk_lvl[w];
        st_begin(44u + 22u * w, 22);
        ui_rowbg(0, 22, w == sel);
        gl_draw(TRK_GL[w], 8, 3, !made ? C_OFF : !on ? C_MID : C_ACT);
        if (!made) ty_text(80, 6, "-", C_OFF, 2);
        else {
            const char *s;
            lb_t b;
            char sb[16];
            if (set.trk_mute >> w & 1u) gl_draw(GL_MUTE, 30, 3, C_INK);
            if (set.trk_solo >> w & 1u) gl_draw(GL_SOLO, 50, 3, C_INK);
            for (i = 0; i < 8u; i++) cv_rect(74 + (int32_t)i * 9, 7, 7, 8, i < lv ? (on ? C_ACC : C_OFF) : C_BAR);
            lb_start(&b, sb, sizeof sb);
            if (trk_on && on) { lb_u(&b, trk_step_now % xl[w].n + 1u); lb_c(&b, '/'); }
            lb_u(&b, xl[w].n);
            s = sb;
            ty_text(234 - ty_w(s, 2), 6, s, on ? C_ACT : C_MID, 2);
        }
        st_end();
    }
    st_begin(158, 22);
    gl_draw(GL_TEMPO, 4, 3, C_ACT);
    ty_text(26, 6, LOOP_NAME[set.trk_rate % 3u], C_INK, 2);
    gl_draw(GL_KEYS, 100, 3, C_ACT);
    gl_draw(set.trk_keys ? GL_ALL : GL_KEPT, 120, 3, C_INK);
    if (trk_on) { gl_draw(GL_LOOP, 170, 3, C_ACT); if (trk_wait) gl_draw(GL_TEMPO, 190, 3, C_OFF); }
    st_end();
    ui_hint(GL_LEVEL, GL_TEMPO, GL_CUTOFF, GL_KEYS, GL_MUTE, GL_SOLO);
}

/* ---- FX: boundary, drive, echo, room */
static const uint8_t FX_ROW_GL[FX_ROWS] = {GL_BOUNDARY, GL_PITCH, GL_DRIVE, GL_ECHO, GL_TIME, GL_LOOP, GL_ROOM, GL_SIZE};
static void ui_fx(void)
{
    const fx_t *f = &set.fx;
    uint32_t r, sel = ui_fx_row % FX_ROWS;
    lb_t *b;
    ui_title(GL_FX, "Effects");
    if (f->bypass) tr_glyph(GL_BYPASS, C_INK); else if (fx_active(f)) tr_glyph(GL_CHECK, C_ACT);
    ui_title_end();
    for (r = 0; r < FX_ROWS; r++) {
        uint16_t cv = C_INK, cb = C_ACC, cg = C_ACT;
        uint32_t dim = f->bypass || (r == FXR_PITCH && !f->bnd_mode) || ((r == FXR_TIME || r == FXR_REPEATS) && !f->echo_mix) || (r == FXR_SIZE && !f->room_mix);
        st_begin(42u + 18u * r, 18);
        ui_rowbg(0, 18, r == sel);
        if (dim) { cv = C_OFF; cb = C_OFF; cg = C_OFF; }
        gl_draw(FX_ROW_GL[r], 8, 1, cg);
        b = u_start();
        switch (r) {
        case FXR_MODE:
            if (f->bnd_mode) gl_draw(f->bnd_mode == 1u ? GL_UP : GL_DOWN, 32, 1, cv);
            else ty_text(32, 6, "OFF", C_OFF, 1);
            break;
        case FXR_PITCH: {
            uint32_t hz = FX_BND_HZ[f->bnd_step & 31u];
            if (hz < 1000u) { lb_u(b, hz); lb_s(b, " Hz"); }
            else { uint32_t t = (hz + 50u) / 100u; lb_u(b, t / 10u); lb_c(b, '.'); lb_u(b, t % 10u); lb_s(b, " kHz"); }
            cv_text(32, 1, &FONT_S, ub_buf, cv);
            break; }
        case FXR_DRIVE: if (f->drive) cv_text(32, 1, &FONT_S, fm_u(f->drive), cv); else ty_text(32, 6, "OFF", C_OFF, 1); break;
        case FXR_ECHO: if (f->echo_mix) cv_text(32, 1, &FONT_S, fm_u(f->echo_mix), cv); else ty_text(32, 6, "OFF", C_OFF, 1); break;
        case FXR_TIME:
            lb_u(b, f->echo_time); lb_s(b, "/16");
            cv_text(32, 1, &FONT_S, ub_buf, cv);
            b = u_start(); lb_u(b, fx_echo_ms(ui_bpm(), f->echo_time)); lb_s(b, " ms");
            cv_text(86, 1, &FONT_S, ub_buf, dim ? C_OFF : C_MID);
            break;
        case FXR_REPEATS: cv_text(32, 1, &FONT_S, fm_u(f->echo_fb), cv); break;
        case FXR_ROOM: if (f->room_mix) cv_text(32, 1, &FONT_S, fm_u(f->room_mix), cv); else ty_text(32, 6, "OFF", C_OFF, 1); break;
        default: cv_text(32, 1, &FONT_S, fm_u(f->room_size), cv); break;
        }
        if (r == FXR_DRIVE) gl_segs(164, 5, f->drive, 7, 7, 8, 9, cb, C_BAR);
        else if (r == FXR_ECHO) gl_segs(164, 5, f->echo_mix, 8, 7, 8, 9, cb, C_BAR);
        else if (r == FXR_REPEATS) gl_segs(164, 5, f->echo_fb, 8, 7, 8, 9, cb, C_BAR);
        else if (r == FXR_ROOM) gl_segs(164, 5, f->room_mix, 8, 7, 8, 9, cb, C_BAR);
        else if (r == FXR_SIZE) gl_segs(164, 5, f->room_size, 8, 7, 8, 9, cb, C_BAR);
        else if (r == FXR_PITCH) gl_segs(164, 5, 1u + f->bnd_step * 7u / 31u, 8, 7, 8, 9, cb, C_BAR);
        st_end();
    }
    ui_hint(GL_PITCH, GL_DRIVE, GL_ECHO, GL_ROOM, GL_BYPASS, GL_N);
}

/* ---- VOICE (2.7): how a key sounds. The free mode (the keys play one ring as semitones, the wheel bends), the envelope, the filter */
static const uint8_t VC_ROW_GL[8] = {GL_FREE, GL_TONE, GL_ATTACK, GL_SUSTAIN, GL_RELEASE, GL_FLP, GL_CUTOFF, GL_RESO};
static const char *const VC_ATT_TXT[8] = {"0 ms", "6 ms", "25 ms", "60 ms", "150 ms", "0.4 s", "1 s", "2.5 s"};
static const char *const VC_REL_TXT[8] = {"OFF", "80 ms", "0.2 s", "0.5 s", "1.2 s", "2.5 s", "5 s", "10 s"};
static const uint8_t VC_FT_GL[4] = {GL_N, GL_FLP, GL_FBP, GL_FHP};
static const char *const VC_FT_TXT[4] = {"OFF", "LOW-PASS", "BAND-PASS", "HIGH-PASS"};
static void ui_hz_text(lb_t *b, uint32_t hz)    /* 840 Hz, 1.4 kHz */
{
    if (hz < 1000u) { lb_u(b, hz); lb_s(b, " Hz"); }
    else { uint32_t t = (hz + 50u) / 100u; lb_u(b, t / 10u); lb_c(b, '.'); lb_u(b, t % 10u); lb_s(b, " kHz"); }
}
static void ui_voice(void)
{
    const vc_t *v = &set.voice;
    uint32_t r, sel = ui_vc_row % 8u, fr = v->mode != 0u;
    lb_t *b;
    ui_title(GL_VOICE, "Voice");
    if (fr) {
        b = u_start(); lb_s(b, "OCT "); lb_c(b, v->oct >= 3u ? '+' : '-'); lb_u(b, v->oct >= 3u ? v->oct - 3u : 3u - v->oct);
        tr_text(ub_buf, C_INK);
        tr_glyph(GL_FREE, C_ACT);
    }
    ui_title_end();
    for (r = 0; r < 8u; r++) {
        uint16_t cv = C_INK, cb = C_ACC, cg = C_ACT;
        uint32_t dim = (r == VCR_RING && !fr) || ((r == VCR_CUT || r == VCR_RES) && !v->ftype);
        st_begin(42u + 18u * r, 18);
        ui_rowbg(0, 18, r == sel);
        if (dim) { cv = C_OFF; cb = C_OFF; cg = C_OFF; }
        gl_draw(VC_ROW_GL[r], 8, 1, cg);
        switch (r) {
        case VCR_MODE:
            if (fr) {
                cv_text(32, 1, &FONT_S, "FREE", cv);
                gl_draw(GL_BEND, 68, 1, C_MID);
                cv_text(86, 1, &FONT_S, fm_u(VC_BEND[v->mode & 3u]), C_MID);
            } else {
                cv_text(32, 1, &FONT_S, "SET", cv);
                cv_text(68, 1, &FONT_S, "pitch is given", C_MID);
            }
            break;
        case VCR_RING: {
            uint32_t ring = by_pitch[v->ring_i % RS_NRINGS];
            cv_text(32, 1, &FONT_S, fm_hz(RS_RINGS[ring].mhz), cv);
            cv_text(100, 1, &FONT_S, ring_no(ring), dim ? C_OFF : C_MID);
            break; }
        case VCR_ATT: cv_text(32, 1, &FONT_S, VC_ATT_TXT[v->att & 7u], cv); break;
        case VCR_SUS: cv_text(32, 1, &FONT_S, v->sus == 0u ? "rings" : v->sus >= 8u ? "holds" : fm_u(v->sus), cv); break;
        case VCR_REL: cv_text(32, 1, &FONT_S, VC_REL_TXT[v->rel & 7u], v->rel ? cv : C_OFF); break;
        case VCR_TYPE:
            if (v->ftype) { gl_draw(VC_FT_GL[v->ftype & 3u], 32, 1, cv); cv_text(52, 1, &FONT_S, VC_FT_TXT[v->ftype & 3u], cv); }
            else ty_text(32, 6, "OFF", C_OFF, 1);
            break;
        case VCR_CUT:
            b = u_start(); ui_hz_text(b, FX_BND_HZ[v->cut & 31u]);
            cv_text(32, 1, &FONT_S, ub_buf, cv);
            break;
        default: cv_text(32, 1, &FONT_S, fm_u(v->res), cv); break;
        }
        if (r == VCR_ATT) gl_segs(164, 5, v->att, 8, 7, 8, 9, cb, C_BAR);
        else if (r == VCR_SUS) gl_segs(164, 5, v->sus, 8, 7, 8, 9, cb, C_BAR);
        else if (r == VCR_REL) gl_segs(164, 5, v->rel, 8, 7, 8, 9, cb, C_BAR);
        else if (r == VCR_CUT) gl_segs(164, 5, 1u + (uint32_t)(v->cut & 31u) * 7u / 31u, 8, 7, 8, 9, cb, C_BAR);
        else if (r == VCR_RES) gl_segs(164, 5, v->res, 8, 7, 8, 9, cb, C_BAR);
        st_end();
    }
    ui_hint(GL_ATTACK, GL_RELEASE, GL_CUTOFF, GL_RESO, GL_FREE, GL_SUSTAIN);
}

/* ---- LFO (2.7): two slow waves, each with a rate, a depth, a shape and one place to go: level, cutoff, or pitch (free mode) */
static const char *const LF_HZ_TXT[11] = {"0.05 Hz", "0.09 Hz", "0.17 Hz", "0.3 Hz", "0.55 Hz", "1 Hz", "1.8 Hz", "3.3 Hz", "6 Hz", "11 Hz", "20 Hz"};
static const char *const LF_SYNC_TXT[5] = {"4 beats", "2 beats", "1 beat", "1/2 beat", "1/4 beat"};
static const uint8_t LF_SHAPE_GL[5] = {GL_SHSINE, GL_SHTRI, GL_SHSQ, GL_SHSAW, GL_SHSTEPS};
static const uint8_t LF_DEST_GL[5] = {GL_N, GL_LEVEL, GL_CUTOFF, GL_PITCH, GL_SWEEP};
static const char *const LF_DEST_TXT[5] = {"OFF", "LEVEL", "CUTOFF", "PITCH", "SWEEP"};
static void ui_lfo(void)
{
    const vc_t *v = &set.voice;
    uint32_t r, sel = ui_lf_row % 8u;
    ui_title(GL_LFO, "LFO");
    ui_title_end();
    for (r = 0; r < 8u; r++) {
        uint32_t n = r >> 2, k = r & 3u;
        uint16_t cv = C_INK, cb = C_ACC, cg = C_ACT;
        uint32_t dim = !v->depth[n] || !v->dest[n];
        static const uint8_t GL4[4] = {GL_RATE, GL_DEPTH, GL_SHAPE, GL_DEST};
        st_begin(42u + 18u * r, 18);
        ui_rowbg(0, 18, r == sel);
        if (dim && k) { cv = C_OFF; cb = C_OFF; cg = C_OFF; }
        ty_text(7, 6, n ? "2" : "1", k ? C_OFF : C_MID, 1);
        gl_draw(GL4[k], 13, 1, cg);
        switch (k) {
        case 0: {
            uint32_t rt = v->rate[n] & 15u;
            cv_text(32, 1, &FONT_S, rt < 11u ? LF_HZ_TXT[rt] : LF_SYNC_TXT[rt - 11u], cv);
            if (rt >= 11u) gl_draw(GL_TEMPO, 120, 1, C_MID);
            break; }
        case 1: cv_text(32, 1, &FONT_S, fm_u(v->depth[n]), cv); gl_segs(164, 5, v->depth[n], 8, 7, 8, 9, cb, C_BAR); break;
        case 2: gl_draw(LF_SHAPE_GL[v->shape[n] % 5u], 32, 1, cv); break;
        default:
            if (v->dest[n]) { gl_draw(LF_DEST_GL[v->dest[n] % 5u], 32, 1, cv); cv_text(52, 1, &FONT_S, LF_DEST_TXT[v->dest[n] % 5u], cv); }
            else ty_text(32, 6, "OFF", C_OFF, 1);
            break;
        }
        st_end();
    }
    ui_hint(GL_RATE, GL_DEPTH, GL_RATE, GL_DEPTH, GL_DEST, GL_SHAPE);
}

/* ---- TOUCH and SCULPT (2.8): how a key is struck, and eight drawbars for the partials of every ring */
static const char *const TS_BL_TXT[8] = {"OFF", "17 ms", "41 ms", "87 ms", "0.17 s", "0.35 s", "0.7 s", "1.4 s"};
static const uint8_t TS_ROW_GL[4] = {GL_DYN, GL_HARD, GL_BLOOM, GL_LIFE};
static uint32_t ui_lvh(uint32_t lv, uint32_t h)  /* a loudness 0..255 as a height: square-rooted, so the weak partials show too */
{
    uint32_t r = 0, x = lv * 255u;
    while ((r + 1u) * (r + 1u) <= x) r++;
    return r * h / 255u;
}
static void ui_touch_bars(void)                  /* the last strike's speed, and what each partial slot sounds now (drawn again as it moves) */
{
    uint32_t p;
    st_begin(124, 74);
    gl_draw(GL_DYN, 8, 0, C_ACT);
    if (play_vel_last) cv_text(28, 1, &FONT_S, fm_u(play_vel_last), C_INK); else ty_text(28, 6, "--", C_OFF, 1);
    for (p = 0; p < 8u; p++) {
        int32_t x = 12 + (int32_t)p * 28;
        uint32_t h = ui_lvh(rs_lv[p], 44u);
        cv_rect(x, 62 - 44, 20, 44, C_PLATE);
        if (h) cv_rect(x, 62 - (int32_t)h, 20, (int32_t)h, C_ACC);
        cv_rect(x, 62, 20, 1, C_RIM);
        ty_text(x + 8, 66, fm_u(p + 1u), C_OFF, 1);
    }
    st_end();
}
static void ui_touch(void)
{
    const ts_t *t = &set.touch;
    uint32_t r, sel = ui_ts_row % 4u;
    ui_title(GL_TOUCH, "Touch");
    ui_title_end();
    for (r = 0; r < 4u; r++) {
        uint32_t v = r == TSR_DYN ? t->dyn : r == TSR_HARD ? t->hard : r == TSR_BLOOM ? t->bloom : t->life;
        uint16_t cv = v ? C_INK : C_OFF, cb = v ? C_ACC : C_OFF, cg = v ? C_ACT : C_OFF;
        st_begin(42u + 20u * r, 20);
        ui_rowbg(0, 20, r == sel);
        gl_draw(TS_ROW_GL[r], 8, 2, cg);
        if (!v) ty_text(32, 7, rs_nat && r != TSR_BLOOM ? "AUTO" : "OFF", C_OFF, 1);   /* (natural: 0 is the floor every strike gets, not none) */
        else cv_text(32, 2, &FONT_S, r == TSR_BLOOM ? TS_BL_TXT[v & 7u] : fm_u(v), cv);
        gl_segs(164, 6, v, 8, 7, 8, 9, cb, C_BAR);
        st_end();
    }
    ui_touch_bars();
    ui_hint(GL_DYN, GL_HARD, GL_BLOOM, GL_LIFE, GL_STRIKE, GL_SUSTAIN);
}

#define SK_Y 42
#define SK_H 84                                 /* (224 x 84 is what a strip holds: CV_MAX is 240 x 112) */
static void ui_sculpt_bars(void)                 /* the eight drawbars, and under each what its partial sounds now */
{
    uint32_t p;
    cv_begin(224, SK_H, C_BG);
    for (p = 0; p < 8u; p++) {
        int32_t x = (int32_t)p * 28, cx = x + 14, top = 2, th = 68;
        uint32_t lv = set.touch.bar[p] % 11u, h = ui_lvh(rs_lv[p], (uint32_t)th), cur = p == ui_sc_bar % 8u;
        int32_t hy = top + (int32_t)(10u - lv) * (th - 7) / 10;
        if (cur) cv_rect(x + 1, 0, 26, SK_H, C_TINT);
        cv_rect(cx - 1, top, 2, th, C_RIM);
        cv_rect(cx - 9, top + 2 * (th - 7) / 10 + 3, 18, 1, C_RIM);             /* (level 8: the ring as measured) */
        if (h) cv_rect(x + 3, top + th - (int32_t)h, 5, (int32_t)h, C_ACC);      /* what sounds now */
        if (lv) { cv_rect(cx - 7, hy, 14, 7, cur ? C_INK : C_ACT); }
        else gl_ring(cx - 7, top + th - 7, 14, 7, C_OFF, 1);                  /* muted: an empty handle at the bottom */
        ty_text(cx - 1, top + th + 6, fm_u(p + 1u), cur ? C_INK : C_OFF, 1);
    }
    cv_blit(8, SK_Y);
}
static void ui_sculpt(void)
{
    const ts_t *t = &set.touch;
    uint32_t i, bar = t->bar[ui_sc_bar % 8u] % 11u;
    int32_t db = TS_BAR_DB[bar];
    lb_t *b;
    static const uint8_t MGL[4] = {GL_SLOPE, GL_SWEEP, GL_DEPTH, GL_RANGE};
    ui_title(GL_SCULPT, "Sculpt");
    b = u_start();
    if (!bar) lb_s(b, "MUTE");
    else { lb_c(b, db < 0 ? '-' : db > 0 ? '+' : ' '); lb_u(b, (uint32_t)(db < 0 ? -db : db)); lb_s(b, " dB"); }
    tr_text(ub_buf, bar ? C_INK : C_OFF);
    ui_title_end();
    ui_sculpt_bars();
    st_begin(SK_Y + SK_H + 10, 52);
    for (i = 0; i < 4u; i++) {
        int32_t x0 = 4 + (int32_t)i * 58;
        uint32_t on = i == 0u ? t->slope != 0 : i == 1u ? t->sw_dep != 0u : i == 2u ? t->sw_dep != 0u : t->sw_dep != 0u;
        gl_draw(MGL[i], x0 + 19, 0, on ? C_ACT : C_OFF);
        if (i == 0u) {                                                      /* the slope: centred, to the left it dims the weak, to the right it lifts them */
            cv_rect(x0 + 2, 24, 52, 6, C_BAR);
            cv_rect(x0 + 28, 22, 1, 10, C_RIM);
            if (t->slope > 0) cv_rect(x0 + 29, 24, t->slope * 3, 6, C_ACC);
            else if (t->slope < 0) cv_rect(x0 + 28 + t->slope * 3, 24, -t->slope * 3, 6, C_ACC);
        } else if (i == 1u) {                                               /* where the light stands */
            cv_rect(x0 + 2, 24, 52, 6, C_BAR);
            gl_dot(x0 + 2 + (int32_t)t->sw_pos * 46 / 28, 22, 8, t->sw_dep ? C_ACC : C_OFF, 1);
        } else if (i == 2u) gl_bar(x0 + 2, 24, 52, 6, t->sw_dep, 7u, t->sw_dep ? C_ACC : C_OFF);
        else gl_bar(x0 + 2, 24, 52, 6, (uint32_t)t->sw_wid + 1u, 4u, t->sw_dep ? C_ACC : C_OFF);
    }
    st_end();
    ui_hint(GL_SLOPE, GL_SWEEP, GL_DEPTH, GL_RANGE, GL_MUTE, GL_SOLO);
}

/* ---- HANDS (2.9): hold, chords, glide */
static void ui_gchoice(int32_t x, int32_t w, uint32_t on, uint32_t gl, const char *word);
static void ui_hands(void)
{
    const hd_t *h = &set.hands;
    uint32_t i, sel = ui_hd_row % HD_ROWS, fr = set.voice.mode != 0u, c = h->chord % HD_CHORDS, nk = hd_latched(latch);
    lb_t *b;
    ui_title(GL_HANDS, "Hands");
    ui_title_end();
    st_begin(42, 24);                           /* HOLD: a key let go keeps ringing; the next press lets it go */
    ui_rowbg(0, 24, sel == HDR_HOLD);
    gl_draw(GL_HOLD, 8, 4, h->hold ? C_ACT : C_OFF);
    ui_gchoice(32, 50, !h->hold, GL_N, "OFF");
    ui_gchoice(88, 62, h->hold, GL_N, "LATCH");
    if (nk) { b = u_start(); lb_u(b, nk); lb_s(b, " KEPT"); ty_text(164, 9, ub_buf, C_INK, 1); }
    st_end();
    st_begin(70, 52);                           /* CHORD: the shape, and where its rings sit above the key */
    ui_rowbg(0, 52, sel == HDR_CHORD);
    gl_draw(GL_CHORD, 8, 2, c ? C_ACT : C_OFF);
    if (!c) ty_text(32, 7, "OFF", C_OFF, 1);
    else if (fr) cv_text(32, 2, &FONT_S, HD_FREE_TXT[c], C_INK);
    else {
        b = u_start();
        for (i = 0; i < 3u && HD_SET[c][i]; i++) { lb_c(b, '+'); lb_u(b, HD_SET[c][i]); lb_c(b, ' '); }
        cv_text(32, 2, &FONT_S, ub_buf, C_INK);
    }
    gl_segs(164, 6, c, 7, 7, 8, 9, c ? C_ACC : C_OFF, C_BAR);
    {
        uint32_t cells = fr ? 13u : 9u;         /* the key's own place, then what the chord adds: semitones (free) or the next rings (set) */
        int32_t pitch = fr ? 17 : 25, w = fr ? 14 : 22;
        for (i = 0; i < cells; i++) {
            uint32_t k, on = 0;
            for (k = 0; k < 3u; k++) { uint32_t o = fr ? HD_FREE[c][k] : HD_SET[c][k]; if (o && o == i) on = 1; }
            cv_rect(8 + (int32_t)i * pitch, 26, w, 10, i == 0u ? C_INK : on ? C_ACC : C_BAR);
        }
    }
    ty_text(8, 41, fr ? "FREE: SEMITONES ABOVE THE KEY" : "SET: THE NEXT RINGS IN THE SET", C_MID, 1);
    st_end();
    st_begin(126, 24);                          /* GLIDE: free mode only */
    ui_rowbg(0, 24, sel == HDR_GLIDE);
    gl_draw(GL_GLIDE, 8, 4, h->glide && fr ? C_ACT : C_OFF);
    if (!h->glide) ty_text(32, 9, "OFF", C_OFF, 1);
    else cv_text(32, 4, &FONT_S, fm_u(h->glide), fr ? C_INK : C_OFF);
    gl_segs(164, 8, h->glide, 7, 7, 8, 9, fr ? C_ACC : C_OFF, C_BAR);
    st_end();
    st_begin(152, 24);                          /* KEYS: the whole keyboard, or only the keys that have a ring */
    ui_rowbg(0, 24, sel == HDR_KEYS);
    gl_draw(GL_KEYS, 8, 4, C_ACT);
    ui_gchoice(32, 50, !h->fill, GL_N, "SET");
    ui_gchoice(88, 62, h->fill, GL_N, "WHOLE");
    st_end();
    if (!fr) { st_begin(180, 12); ty_text(8, 2, "GLIDE NEEDS THE FREE MODE ON VOICE", C_MID, 1); st_end(); }
    ui_hint(GL_HOLD, GL_CHORD, GL_GLIDE, GL_KEYS, GL_HOLD, GL_RELEASE);
}

/* ---- ARP and STEPS (3.0): the arpeggiator and the step sequencer, both on the clock */
static const uint8_t RH_ROW_GL[RH_ROWS] = {GL_PLAY, GL_ARP, GL_TEMPO, GL_RANGE, GL_GATE, GL_SWING};
static uint32_t ui_held_count(void)             /* the keys down (or kept) */
{
    uint32_t i, n = 0;
    for (i = 0; i < 4u; i++) { uint32_t v = held_notes[i]; while (v) { v &= v - 1u; n++; } }
    return n;
}
static void ui_gate_text(uint32_t x, uint32_t y, uint32_t g, uint16_t c)
{
    if (!g) { cv_text((int32_t)x, (int32_t)y, &FONT_S, "OPEN", c); return; }
    { lb_t *b = u_start(); lb_u(b, g); lb_s(b, "/8"); cv_text((int32_t)x, (int32_t)y, &FONT_S, ub_buf, c); }
}
static void ui_arp(void)
{
    const rh_t *h = &set.rhythm;
    uint32_t r, sel = ui_ar_row % RH_ROWS, fr = set.voice.mode != 0u, nk = ui_held_count();
    lb_t *b;
    ui_title(GL_ARP, "Arpeggio");
    if (h->mode == RH_ARP) { tr_text("ON", C_ACT); tr_glyph(GL_PLAY, C_ACT); } else tr_text(h->mode == RH_STEPS ? "STEPS" : "OFF", C_OFF);
    ui_title_end();
    for (r = 0; r < RH_ROWS; r++) {
        st_begin(42u + 18u * r, 18);
        ui_rowbg(0, 18, r == sel);
        gl_draw(RH_ROW_GL[r], 8, 1, r == RHR_MODE ? (h->mode ? C_ACT : C_OFF) : C_ACT);
        switch (r) {
        case RHR_MODE:
            ui_gchoice(32, 50, h->mode == RH_OFF, GL_N, "OFF");
            ui_gchoice(88, 50, h->mode == RH_ARP, GL_N, "ARP");
            ui_gchoice(144, 66, h->mode == RH_STEPS, GL_N, "STEPS");
            break;
        case RHR_PAT: cv_text(32, 1, &FONT_S, RH_PAT_TXT[h->pat % RH_PATS], C_INK); break;
        case RHR_RATE: cv_text(32, 1, &FONT_S, RH_RATE_TXT[h->rate % RH_RATES], C_INK); break;
        case RHR_RANGE: cv_text(32, 1, &FONT_S, fm_u(h->range), C_INK); break;
        case RHR_GATE: ui_gate_text(32, 1, h->gate, C_INK); break;
        default:
            if (h->swing) cv_text(32, 1, &FONT_S, fm_u(h->swing), C_INK); else cv_text(32, 1, &FONT_S, "STRAIGHT", C_OFF);
            break;
        }
        if (r == RHR_RATE) gl_segs(164, 5, (uint32_t)h->rate + 1u, 6, 7, 8, 9, C_ACC, C_BAR);
        else if (r == RHR_RANGE) gl_segs(164, 5, h->range, 4, 7, 8, 9, C_ACC, C_BAR);
        else if (r == RHR_GATE) gl_segs(164, 5, h->gate, 8, 7, 8, 9, C_ACC, C_BAR);
        else if (r == RHR_SWING) gl_segs(164, 5, h->swing, 4, 7, 8, 9, C_ACC, C_BAR);
        st_end();
    }
    st_begin(154, 44);                          /* what it will do */
    b = u_start();
    if (nk) { lb_u(b, nk); lb_s(b, nk == 1u ? " KEY HELD" : " KEYS HELD"); } else lb_s(b, "HOLD KEYS DOWN: THE ARP PLAYS THEM");
    ty_text(8, 2, ub_buf, nk ? C_INK : C_MID, 1);
    ty_text(8, 12, fr ? "FREE: A RANGE IS AN OCTAVE EACH" : "SET: A RANGE IS 2 RINGS UP THE LIST", C_MID, 1);
    ty_text(8, 22, set.hands.hold ? "HOLD IS ON: IT PLAYS ON ITS OWN" : "ENV: HOLD KEEPS IT PLAYING", set.hands.hold ? C_ACT : C_MID, 1);
    ty_text(8, 32, "ARP BUTTON: ON OR OFF  HELD: STEPS", C_MID, 1);
    st_end();
    ui_hint(GL_ARP, GL_TEMPO, GL_RANGE, GL_GATE, GL_SWING, GL_HOLD);
}
static void ui_stepseq(void)
{
    const rh_t *h = &set.rhythm;
    uint32_t i, fr = set.voice.mode != 0u, cur = rr_cur & 15u, run = h->mode == RH_STEPS, cs = h->step[cur];
    lb_t *b;
    ui_title(GL_STEPS, "Steps");
    tr_text(run ? "RUN" : "STOP", run ? C_ACT : C_OFF);
    if (rr_write) tr_glyph(GL_WRITE, C_ACT);
    ui_title_end();
    st_begin(42, 66);                           /* the pattern: a bar a step, as high as the place it sounds; a rest is a dot; the cursor is underlined */
    for (i = 0; i < 16u; i++) {
        uint32_t s = h->step[i], in = i < h->len, now = run && in && rr_pos == i, on = in ? rx_on(h, &set.rx, i) : rh_step_on(s);
        int32_t x = 8 + (int32_t)i * 14, hgt = 4 + (int32_t)rh_step_val(s) * 2;
        if (now) cv_rect(x - 2, 0, 14, 62, C_TINT);
        if (!on) cv_rect(x + 3, 56, 4, 4, in ? C_OFF : C_BAR);
        else {
            cv_rect(x, 60 - hgt, 10, hgt, in ? (rh_step_acc(s) ? C_INK : C_ACC) : C_BAR);
            if (rh_step_acc(s)) cv_rect(x + 3, 60 - hgt - 5, 4, 3, in ? C_INK : C_BAR);
        }
        if (i == cur) cv_rect(x - 1, 63, 12, 3, C_INK);
    }
    st_end();
    st_begin(112, 18);                          /* the step under the cursor */
    b = u_start(); lb_s(b, "STEP "); lb_u(b, cur + 1u);
    cv_text(8, 1, &FONT_S, ub_buf, C_INK);
    if (!rx_on(h, &set.rx, cur)) cv_text(80, 1, &FONT_S, "REST", C_OFF);
    else {
        b = u_start(); lb_c(b, '+'); lb_u(b, rh_step_val(cs)); lb_s(b, fr ? " SEMITONES" : rh_step_val(cs) == 1u ? " PLACE" : " PLACES");
        cv_text(80, 1, &FONT_S, ub_buf, C_INK);
        if (rh_step_acc(cs)) gl_draw(GL_ACCENT, 216, 1, C_ACT);
    }
    st_end();
    st_begin(134, 20);                          /* the four settings: length, rate, gate, swing */
    gl_draw(GL_STEPS, 4, 2, C_ACT); cv_text(22, 4, &FONT_S, fm_u(h->len), C_INK);
    gl_draw(GL_TEMPO, 64, 2, C_ACT); cv_text(82, 4, &FONT_S, RH_RATE_TXT[h->rate % RH_RATES], C_INK);
    gl_draw(GL_GATE, 124, 2, C_ACT); ui_gate_text(142, 4, h->gate, C_INK);
    gl_draw(GL_SWING, 184, 2, C_ACT); if (h->swing) cv_text(202, 4, &FONT_S, fm_u(h->swing), C_INK); else cv_text(202, 4, &FONT_S, "-", C_OFF);
    st_end();
    st_begin(158, 40);                          /* how it is played */
    ty_text(8, 2, fr ? "BASE: THE LOWEST KEY HELD IN SEMITONES" : "BASE: THE LOWEST KEY HELD ON THE SET LIST", C_MID, 1);
    ty_text(8, 12, rr_write ? "WRITE ON: A KEY WRITES THE STEP" : "REC: WRITE THE STEPS WITH THE KEYS", rr_write ? C_ACT : C_MID, 1);
    ty_text(8, 22, "ARP BUTTON: DICE   FX HELD: CLEAR", C_MID, 1);
    ty_text(8, 32, "PLAY: RUN OR STOP", C_MID, 1);
    st_end();
    ui_hint(GL_STEPS, GL_TEMPO, GL_GATE, GL_SWING, GL_ACCENT, GL_REST);
}

/* ---- SHAPE (3.3): Euclid, chance, rolls, the accent that counts on its own */
static const char *const RX_CH_TXT[4] = {"ALWAYS", "3 IN 4", "HALF", "1 IN 4"};
static void ui_shape(void)
{
    const rh_t *h = &set.rhythm;
    const rx_t *x = &set.rx;
    uint32_t i, cur = rr_cur & 15u, run = h->mode == RH_STEPS, hits = x->hits > h->len ? h->len : x->hits;
    lb_t *b;
    ui_title(GL_EUCLID, "Shape");
    tr_text(run ? "RUN" : "STOP", run ? C_ACT : C_OFF);
    ui_title_end();
    st_begin(42, 70);                           /* the pattern as it plays: a bar a step as high as its place, a rest a dot; under it the roll's ticks and the chance's pips */
    for (i = 0; i < 16u; i++) {
        uint32_t s = h->step[i], in = i < h->len, on = in && rx_on(h, x, i), now = run && in && rr_pos == i, ch = rx_chance(x, i), k;
        int32_t px = 8 + (int32_t)i * 14, hgt = 3 + (int32_t)rh_step_val(s) * 2;
        uint16_t ink = in ? C_INK : C_BAR;
        if (hgt > 48) hgt = 48;
        if (now) cv_rect(px - 2, 0, 14, 66, C_TINT);
        if (!on) cv_rect(px + 3, 44, 4, 4, in ? C_OFF : C_BAR);
        else {
            cv_rect(px, 48 - hgt, 10, hgt, in ? (rh_step_acc(s) ? C_INK : C_ACC) : C_BAR);
            if (rh_step_acc(s)) cv_rect(px + 3, 48 - hgt - 5, 4, 3, ink);
        }
        if (in && rx_rolls_step(x, i)) for (k = 0; k < 3u; k++) cv_rect(px + (int32_t)k * 4, 51, 2, 5, C_ACT);
        for (k = 0; k < 4u; k++) cv_rect(px + (int32_t)k * 3, 58, 2, 2, !in ? C_BAR : k < 4u - ch ? C_ACT : C_BAR);
        if (i == cur) cv_rect(px - 1, 64, 12, 3, C_INK);
    }
    st_end();
    st_begin(114, 18);                          /* the step under the cursor: its chance and whether it rolls */
    b = u_start(); lb_s(b, "STEP "); lb_u(b, cur + 1u);
    cv_text(8, 1, &FONT_S, ub_buf, C_INK);
    gl_draw(GL_DICE, 78, 1, rx_chance(x, cur) ? C_ACT : C_OFF);
    cv_text(98, 1, &FONT_S, RX_CH_TXT[rx_chance(x, cur) & 3u], rx_chance(x, cur) ? C_INK : C_OFF);
    gl_draw(GL_ROLL, 164, 1, rx_rolls_step(x, cur) ? C_ACT : C_OFF);
    if (rx_rolls_step(x, cur)) { b = u_start(); lb_u(b, rx_rolls_n(x)); lb_c(b, 'X'); cv_text(184, 1, &FONT_S, ub_buf, C_INK); }
    else cv_text(184, 1, &FONT_S, "NO", C_OFF);
    st_end();
    st_begin(136, 20);                          /* the four settings: hits, spin, the roll's strikes, the accent every n */
    gl_draw(GL_EUCLID, 4, 2, hits ? C_ACT : C_OFF);
    if (hits) { b = u_start(); lb_u(b, hits); lb_c(b, '/'); lb_u(b, h->len); cv_text(22, 4, &FONT_S, ub_buf, C_INK); }
    else cv_text(22, 4, &FONT_S, "OFF", C_OFF);
    gl_draw(GL_LOOP, 64, 2, hits && x->spin ? C_ACT : C_OFF);
    if (hits && x->spin) cv_text(82, 4, &FONT_S, fm_u(x->spin), C_INK); else cv_text(82, 4, &FONT_S, "-", C_OFF);
    gl_draw(GL_ROLL, 124, 2, C_ACT); cv_text(142, 4, &FONT_S, fm_u(rx_rolls_n(x)), C_INK);
    gl_draw(GL_ACCENT, 184, 2, x->every ? C_ACT : C_OFF);
    if (x->every) cv_text(202, 4, &FONT_S, fm_u(x->every), C_INK); else cv_text(202, 4, &FONT_S, "OFF", C_OFF);
    st_end();
    st_begin(158, 40);                          /* how it is played */
    ty_text(8, 2, hits ? "EUCLID: THE HITS PLAY, THE PLACES STAY" : "HITS 0: THE STEPS AS DRAWN ON STEPS", hits ? C_ACT : C_MID, 1);
    ty_text(8, 12, "ALGORITHM: THE CHANCE OF THIS STEP", C_MID, 1);
    ty_text(8, 22, "SEL: THIS STEP ROLLS   ENV LIT: A REST", C_MID, 1);
    ty_text(8, 32, "FX HELD: CLEAR   PLAY: RUN OR STOP", C_MID, 1);
    st_end();
    ui_hint(GL_EUCLID, GL_LOOP, GL_ROLL, GL_ACCENT, GL_ROLL, GL_N);
}

/* ---- KEEP (3.4): the keys as you played them, kept and looped; eight places to keep a take */
static const char *const KP_WORD[6] = {"EMPTY", "WAIT", "REC", "PLAY", "DUB", "STOP"};
static void lb_secs(lb_t *b, uint32_t ms) { lb_u(b, ms / 1000u); lb_c(b, '.'); lb_c(b, (char)('0' + ms % 1000u / 100u)); }
static void ui_keep(void)
{
    uint32_t i, st = kp.st, n = kp_take.h.n, len = kp_take.h.len, span, lo = 127u, hi = 0u, rec = st == KP_REC, head = 0, has_head = 0, blink = fm1_ms / 350u & 1u;
    uint32_t el = rec ? fm1_ms - kp.t0 : 0u;
    lb_t *b;
    ui_title(GL_KEEP, "Keep");
    if (st == KP_REC || st == KP_DUB) { tr_text(KP_WORD[st], C_INK); tr_x -= 2; tr_glyph(GL_REC, C_ACT); }
    else tr_text(KP_WORD[st == KP_IDLE && n ? KP_STOP : st], st == KP_PLAY ? C_ACT : st == KP_ARM && blink ? C_ACT : C_OFF);
    ui_title_end();
    span = rec ? (el < 4000u ? 4000u : el) : len;            /* the strip: the whole loop, or while it is taken the first four seconds, then all there is */
    if (rec) { head = el * 224u / span; has_head = 1; }
    else if (kp_playing() && len) { head = kp_pos(fm1_ms) * 224u / len; has_head = 1; }
    for (i = 0; i < n; i++) if (kp_take.e[i].nk & 128u) { uint32_t k = kp_take.e[i].nk & 127u; if (k < lo) lo = k; if (k > hi) hi = k; }
    st_begin(42, 70);                           /* the take: a dot where a note was struck, as high as its pitch; the last pass of notes in teal; the playhead */
    if (has_head) cv_rect(8 + (int32_t)head - 1, 0, 4, 66, C_TINT);
    cv_rect(8, 66, 224, 1, C_BAR);
    if (n && span) {
        for (i = 0; i < n; i++) {
            uint32_t nk = kp_take.e[i].nk, t = kp_take.e[i].t;
            int32_t px, py;
            if (!(nk & 128u)) continue;
            px = 8 + (int32_t)(t * 224u / span);
            py = 60 - (int32_t)(((nk & 127u) - lo) * 54u / (hi > lo ? hi - lo : 1u));
            if (px > 230) continue;
            cv_rect(px, py, 4, 4, kp_take.e[i].vl & 128u ? C_ACT : C_INK);
        }
    } else if (st == KP_ARM) {
        if (blink) ty_text(120 - ty_w("PLAY A KEY TO BEGIN", 1) / 2, 28, "PLAY A KEY TO BEGIN", C_ACT, 1);
    } else {
        ty_text(120 - ty_w("NOTHING KEPT", 1) / 2, 22, "NOTHING KEPT", C_OFF, 1);
        ty_text(120 - ty_w("PRESS REC AND PLAY", 1) / 2, 36, "PRESS REC AND PLAY", C_MID, 1);
    }
    if (has_head) cv_rect(8 + (int32_t)head, 0, 2, 66, C_ACC);
    st_end();
    st_begin(114, 18);                          /* how long, how many notes, how loud the loop plays */
    gl_draw(GL_TIME, 4, 1, n || rec ? C_ACT : C_OFF);
    b = u_start(); lb_secs(b, rec ? el : len); lb_c(b, 'S');
    cv_text(22, 1, &FONT_S, ub_buf, n || rec ? C_INK : C_OFF);
    b = u_start(); lb_u(b, kp_notes()); lb_s(b, " NOTES");
    cv_text(80, 1, &FONT_S, ub_buf, n ? C_INK : C_OFF);
    gl_draw(GL_LEVEL, 160, 1, C_ACT);
    gl_bar(180, 6, 52, 8, kp.level, KP_LEVELS, C_ACC);
    st_end();
    st_begin(136, 22);                          /* the eight places: filled where a take is kept, the chosen one framed */
    for (i = 0; i < KP_NSLOT; i++) {
        int32_t x = 8 + (int32_t)i * 28;
        uint32_t has = kp_info[i].n != 0u, sel = i == kp_sel, pend = kp_pend == i + 1u;
        if (sel) gl_ring(x - 2, 0, 30, 22, C_INK, 2);
        if (has) gl_box(x, 3, 26, 16, C_ACT, 1); else gl_box(x, 3, 26, 16, C_OFF, 0);
        if (pend) { if (blink) ty_text(x + 13 - ty_w("...", 1) / 2, 8, "...", has ? C_BG : C_ACT, 1); }
        else ty_text(x + 13 - ty_w(fm_u(i + 1u), 1) / 2, 8, fm_u(i + 1u), has ? C_BG : C_OFF, 1);
    }
    st_end();
    st_begin(158, 40);                          /* what is in the chosen place, and what the buttons do */
    b = u_start(); lb_s(b, "SLOT "); lb_u(b, kp_sel + 1u);
    if (kp_info[kp_sel & 7u].n) { lb_s(b, ": "); lb_secs(b, kp_info[kp_sel & 7u].len); lb_s(b, "S  "); lb_u(b, kp_info[kp_sel & 7u].notes); lb_s(b, " NOTES"); }
    else lb_s(b, kp_known >> (kp_sel & 7u) & 1u ? ": EMPTY" : "");
    ty_text(8, 2, ub_buf, C_INK, 1);
    ty_text(8, 12, "REC: TAKE OR OVERDUB   PLAY: LOOP", C_MID, 1);
    ty_text(8, 22, "ARP: UNDO   FX HELD: CLEAR   SELECT: SLOT", C_MID, 1);
    ty_text(8, 32, "SEL: LOAD THE SLOT   ENV: SAVE INTO IT", C_MID, 1);
    st_end();
    ui_hint(GL_LEVEL, GL_N, GL_N, GL_N, GL_UP, GL_COLLECT);
}

/* ---- GLOBAL (the template's): MIDI, sync, tempo, click, link */
static void ui_gchoice(int32_t x, int32_t w, uint32_t on, uint32_t gl, const char *word)
{
    UI_CHIP_NOTE(x, 1, w, on);
    ui_chip(x, 1, w, on, 0);
    if (gl < GL_N) gl_draw(gl, x + 3, 0, on ? C_BG : C_OFF);
    ty_text(x + (gl < GL_N ? 22 : 5), 6, word, on ? C_BG : C_OFF, 1);
}
typedef char start_pages_agree[SET_STARTS == PICK_N ? 1 : -1];
static const char *ui_sleep_name(uint32_t c)
{
    static const char *const N[SET_SLEEPS] = {"OFF", "1M", "2M", "5M", "10M", "30M"};
    return N[c % SET_SLEEPS];
}

static uint8_t ui_gl2;                          /* GLOBAL's card: 0 the first, 1 the personal settings (3.7), 2 NATURAL (4.0); ARP turns to the next */
/* the second card: four choices for the whole instrument, each turned by a knob (K1 STAY, K2 WAVES, K3 LOOK, K4 NOTICE), saved with the settings */
static void ui_gpool(void)
{
    static const char *const STAY[4] = {"SHORT", "AUTO", "LONG", "HOLD"}, *const WAVES[4] = {"CALM", "NORMAL", "STRONG", "WILD"};
    static const char *const LOOK[3] = {"TEAL", "INK", "SAND"}, *const NOTICE[2] = {"NORMAL", "LONG"};
    static const char *const ROW[4] = {"STAY", "WAVES", "LOOK", "NOTICE"}, *const SAYS[4] = {"how long a ring stays shown", "how lively water and sand are", "the colours of every screen", "how long messages stay"};
    uint32_t cur[4], n[4] = {4, 4, 3, 2}, i, j;
    cur[0] = PL_ORD[PL_STAY(set.pool)]; cur[1] = PL_ORD[PL_WAVES(set.pool)]; cur[2] = PL_LOOK(set.pool); cur[3] = PL_NOTICE(set.pool);
    ui_title(GL_GLOBAL, "Global");
    tr_dots(3, 1);
    ty_text(tr_x - ty_w("ARP HELD: RESET", 1), 4, "ARP HELD: RESET", C_OFF, 1);     /* (the reset: it puts them back as they came) */
    ui_title_end();
    for (i = 0; i < 4u; i++) {
        const char *const *w = i == 0u ? STAY : i == 1u ? WAVES : i == 2u ? LOOK : NOTICE;
        st_begin(44 + (int32_t)i * 38, 38);
        ty_text(4, 6, ROW[i], C_MID, 1);
        for (j = 0; j < n[i]; j++) {
            UI_CHIP_DO(0, ENC_KNOB1 + i, (int32_t)j - (int32_t)cur[i]);       /* (K1 STAY, K2 WAVES, K3 LOOK, K4 NOTICE) */
            ui_gchoice(54 + (int32_t)j * 46, 42, cur[i] == j, GL_N, w[j]);
        }
        cv_text(4, 21, &FONT_S, SAYS[i], C_OFF);
        st_end();
    }
    ui_hint(GL_HOLD, GL_SWEEP, GL_BLOOM, GL_TIME, GL_N, GL_N);
}

/* the third card (4.0): NATURAL, how alive each strike sounds, for the whole instrument: off, light or full (K1), with what each one does */
static void ui_gnat(void)
{
    static const char *const W[3] = {"OFF", "LIGHT", "FULL"}, *const SAYS[3] = {"the ring exactly as measured", "a little chance and shimmer", "chance, shimmer, a soft tick"};
    uint32_t i, cur = NAT_LEVEL();
    ui_title(GL_GLOBAL, "Global");
    tr_dots(3, 2);
    ty_text(tr_x - ty_w("FX HELD: ORIGINAL BELLS", 1), 4, "FX HELD: ORIGINAL BELLS", C_OFF, 1);
    ui_title_end();
    st_begin(44, 38);
    ty_text(4, 6, "NATURAL", C_MID, 1);
    for (i = 0; i < 3u; i++) {
        UI_CHIP_DO(0, ENC_KNOB1, (int32_t)i - (int32_t)cur);
        ui_gchoice(54 + (int32_t)i * 58, 54, cur == i, i ? GL_LIFE : GL_N, W[i]);
    }
    cv_text(4, 21, &FONT_S, "how alive each strike sounds", C_OFF);
    st_end();
    for (i = 0; i < 3u; i++) {
        st_begin(82 + (int32_t)i * 38, 38);
        ty_text(4, 6, W[i], cur == i ? C_ACT : C_MID, 1);
        cv_text(4, 21, &FONT_S, SAYS[i], cur == i ? C_TXT : C_OFF);
        st_end();
    }
    ui_hint(GL_LIFE, GL_N, GL_N, GL_N, GL_N, GL_N);
}

static void ui_global(void)
{
    uint32_t i;
    if (ui_gl2 == 2u) { ui_gnat(); return; }
    if (ui_gl2) { ui_gpool(); return; }
    ui_title(GL_GLOBAL, "Global");
    tr_dots(3, 0);
    ty_text(tr_x - ty_w("FX HELD: BASIC", 1), 4, "FX HELD: BASIC", C_OFF, 1);     /* (4.0: everything back to basic, to begin a new selection) */
    ui_title_end();
    st_begin(44, 20);                           /* MIDI: the channel, or all sixteen */
    gl_draw(GL_MIDI, 4, 2, C_ACT);
    if (set.ch) ty_text(28, 4, fm_u(set.ch), C_INK, 3); else cv_text(28, 2, &FONT_S, "OMNI", C_INK);
    for (i = 1; i <= 16u; i++) gl_dot(66 + (int32_t)(i - 1u) * 10, 7, 6, !set.ch || set.ch == i ? C_ACT : C_OFF, !set.ch || set.ch == i);
    st_end();
    st_begin(68, 20);                           /* sync: the tempo from here, or from the clock that comes in */
    gl_draw(GL_SYNC, 4, 2, C_ACT);
    UI_CHIP_DO(0, ENC_KNOB2, 1);
    ui_gchoice(28, 64, set.sync_int, GL_TEMPO, "INT");
    UI_CHIP_DO(0, ENC_KNOB2, -1);
    ui_gchoice(98, 64, !set.sync_int, GL_LINK, "AUTO");
    st_end();
    st_begin(92, 22);                           /* tempo */
    ui_ro(4, 2, GL_TEMPO, fm_u(set.tempo), "BPM", C_INK);
    gl_bar(130, 7, 104, 8, (uint32_t)set.tempo - 40u, 200u, C_ACC);
    st_end();
    st_begin(116, 20);                          /* click */
    gl_draw(GL_CLICK, 4, 2, C_ACT);
    UI_CHIP_DO(0, ENC_KNOB4, -1);
    ui_gchoice(28, 46, !set.click, GL_N, "OFF");
    UI_CHIP_DO(0, ENC_KNOB4, 1);
    ui_gchoice(80, 46, set.click, GL_N, "ON");
    gl_draw(GL_LEVEL, 136, 2, C_ACT);           /* the software level (ALGORITHM): the panel's MASTER knob is the volume */
    gl_bar(158, 7, 76, 8, set.level, 11u, C_ACC);
    st_end();
#if !BOARD_SMK37
    st_begin(140, 20);                          /* the VIBE FM link */
    gl_draw(GL_LINK, 4, 2, C_ACT);
    for (i = 0; i < 3u; i++) {
        UI_CHIP_DO(1, BTN_SEL, (int32_t)((i + 3u - link_mode % 3u) % 3u));      /* (SEL goes round: OFF, ON, CTRL, OFF) */
        ui_gchoice(28 + (int32_t)i * 52, 46, link_mode % 3u == i, GL_N, i == 0u ? "OFF" : i == 1u ? "ON" : "CTRL");
    }
    st_end();
#endif
    st_begin(164, 20);                          /* exhibition mode: left alone for a minute, it plays what was collected (ENV) */
    gl_draw(GL_DEMO, 4, 2, set.demo ? C_ACT : C_OFF);
    UI_CHIP_DO(1, BTN_ENV, set.demo ? 1 : 0);
    ui_gchoice(28, 46, !set.demo, GL_N, "OFF");
    UI_CHIP_DO(1, BTN_ENV, set.demo ? 0 : 1);
    ui_gchoice(80, 46, set.demo, GL_N, "ON");
    ty_text(138, 7, "1", set.demo ? C_INK : C_OFF, 2);
    gl_draw(GL_TIME, 150, 2, set.demo ? C_ACT : C_OFF);
    st_end();
    st_begin(186, 16);
    ty_text(4, 5, "REC", C_MID, 1);
    gl_draw(GL_TEMPO, 22, 0, C_OFF);
    ty_text(52, 5, "START", C_MID, 1);                       /* (3.2.2) the page it opens on (SELECT), and when the screen sleeps (OCT- and OCT+) */
    ty_text(52 + ty_w("START", 1) + 4, 5, PICK_NAME[set.start % PICK_N], C_INK, 1);
    ty_text(150, 5, "SLEEP", C_MID, 1);
    ty_text(150 + ty_w("SLEEP", 1) + 4, 5, ui_sleep_name(set.sleep), set.sleep ? C_INK : C_OFF, 1);
    st_end();
    ui_hint(GL_MIDI, GL_SYNC, GL_TEMPO, GL_CLICK, GL_LINK, GL_DEMO);
}

/* ---- HELP: first what each control does on the page you came from (4.0; the words are firmware/gen/helptext_data.h, made by
 * tools/gen_helptext.py: no pointers, so they stay in flash), then four cards, as pictures (ALGORITHM turns them): the panel, what is hidden,
 * the symbols, the build */
#include "helptext_data.h"
#define HELP_CARDS 4u
static uint8_t ui_help_for;                     /* the page HELP was opened from, as its HT id plus 1 (0: none, so the four cards alone) */
static uint32_t ui_help_id(void)                /* the words of the page that is showing now */
{
    switch (ui_page) {
    case PG_MAKE: return HT_MAKE0 + (set.way < WAYS ? (uint32_t)set.way : 0u);
    case PG_LABEL: return HT_LABEL;
    case PG_TONE: return HT_TONE;
    case PG_EXHIB: return HT_EXHIB;
    case PG_GLOBAL: return HT_GLOBAL0 + (ui_gl2 > 2u ? 2u : (uint32_t)ui_gl2);
    case PG_MIX: case PG_LANES: return HT_TRACKS;
    case PG_FX: return HT_FX;
    case PG_MAP: return HT_MAP;
    case PG_KEYS: return HT_KEYS;
    case PG_VOICE: return HT_VOICE;
    case PG_LFO: return HT_LFO;
    case PG_TOUCH: return HT_TOUCH;
    case PG_SCULPT: return HT_SCULPT;
    case PG_HANDS: return HT_HANDS;
    case PG_ARP: return HT_ARP;
    case PG_STEPS: return HT_STEPS;
    case PG_SHAPE: return HT_SHAPE;
    case PG_KEEP: return HT_KEEP;
    default: return HT_HELP;
    }
}
static uint32_t ui_help_ns(void)                /* how many screens of this page's controls come first */
{
    return ui_help_for ? (uint32_t)HT_PAGE_SCR[ui_help_for] - (uint32_t)HT_PAGE_SCR[ui_help_for - 1u] : 0u;
}
static const char *ht_after(const char *s) { while (*s) s++; return s + 1; }
static void ui_help_this(uint32_t k)            /* the k-th screen of the page's controls: the control on a plate, and in a line or two what it does */
{
    uint32_t p = (uint32_t)ui_help_for - 1u, sc = HT_PAGE_SCR[p] + k, ns = ui_help_ns(), r;
    int32_t y = HT_BODY_Y;
    st_begin(44, 14);
    ty_text(4, 4, "THIS PAGE", C_MID, 1);
    ty_text(4 + ty_w("THIS PAGE", 1) + 6, 4, HT_TEXT + HT_NAME_AT[p], C_ACT, 1);
    if (ns > 1u) {
        char n[4];
        n[0] = (char)('1' + k); n[1] = '/'; n[2] = (char)('0' + ns); n[3] = 0;
        ty_text(236 - ty_w(n, 1), 4, n, C_OFF, 1);
    }
    st_end();
    for (r = HT_SCR_AT[sc]; r < HT_SCR_AT[sc + 1u]; r++) {
        const char *lab = HT_TEXT + HT_ROW_AT[r], *l1 = ht_after(lab), *l2 = ht_after(l1);
        uint32_t two = *l2 != 0;
        int32_t h = two ? HT_ROW_H2 : HT_ROW_H1;
        st_begin((uint32_t)y, (uint32_t)h);
        gl_box(4, 0, 40, h - 1, C_PLATE, 1);
        ty_text(6, (h - 6) / 2, lab, C_MID, 1);
        ty_text(48, two ? 2 : 3, l1, C_INK, 1);
        if (two) ty_text(48, 9, l2, C_MID, 1);
        st_end();
        y += h;
    }
}
static void ui_hchip(int32_t x, int32_t y, const char *label, uint32_t gl, uint32_t hold, int32_t w)
{
    int32_t lw = ty_w(label, 1);
    gl_box(x, y, w, 20, C_PLATE, 1);
    ty_text(x + 3, y + 8, label, C_MID, 1);
    if (gl < GL_N) gl_draw(gl, x + w - 19, y + 2, C_ACT);
    if (hold) gl_draw(GL_TIME, x + 3 + lw + 2, y + 2, C_INK);
}
static void ui_help(void)
{
    static const struct { const char *n; uint8_t g; } PANEL[14] = {
        {"HOME", GL_MAKE}, {"EDIT", GL_TONE}, {"SEQ", GL_EXHIB}, {"FX", GL_FX}, {"SAVE", GL_LABEL}, {"GLO", GL_GLOBAL}, {"LFO", GL_VOICE},
        {"ARP", GL_LEFT}, {"REC", GL_COLLECT}, {"PLAY", GL_PLAY}, {"ENV", GL_ASONE}, {"SEL", GL_STRIKE}, {"OCT-", GL_DOWN}, {"OCT+", GL_UP}};
    static const struct { const char *a, *b; uint8_t hold, out; } HID[10] = {
        {"HOME", "SELECT", 0, GL_ALL}, {"SEL", "KEY", 0, GL_MAP}, {"SEL", 0, 1, GL_PIN}, {"OCT-", "OCT+", 0, GL_BANK},
        {"F3", "G5", 0, GL_STOP}, {"EDIT", 0, 1, GL_SCOPE}, {"SEQ", 0, 1, GL_LANES}, {"LFO", 0, 1, GL_HELP}, {"ENV", 0, 0, GL_FREEZE}, {"FX", 0, 1, GL_BYPASS}};
    static const struct { const char *w; uint8_t g; } LEG[18] = {
        {"Control", GL_CONTROL}, {"Correction", GL_CORRECTION}, {"Gathering", GL_GATHERING}, {"Ordering", GL_ORDERING}, {"Kept", GL_KEPT},
        {"Left out", GL_LEFT}, {"Sounds", GL_SOUND}, {"Tolerance", GL_TOL}, {"Range", GL_RANGE}, {"Cuts", GL_CUT}, {"Lost", GL_LOST},
        {"Spread", GL_SPREAD}, {"Partials", GL_PARTS}, {"Level", GL_LEVEL}, {"Damping", GL_DAMP}, {"Bank", GL_BANK}, {"Boundary", GL_BOUNDARY},
        {"Pinned", GL_PIN}};
    uint32_t card = ui_help_scroll, i, ns = ui_help_ns();
    if (card >= HELP_CARDS + ns) card = HELP_CARDS + ns - 1u;
    ui_help_scroll = card;
    ui_title(GL_HELP, "Help");
    tr_dots(HELP_CARDS + ns, card);
    ui_title_end();
    if (card < ns) {
        ui_help_this(card);
        return;
    }
    card -= ns;
    if (card == 0u) {
        uint32_t row, col;
        for (row = 0; row < 4u; row++) {
            st_begin(44u + 24u * row, 22);
            for (col = 0; col < 4u; col++) {
                uint32_t n = row * 4u + col;
                if (n < 14u) ui_hchip(4 + (int32_t)col * 58, 0, PANEL[n].n, PANEL[n].g, 0, 56);
            }
            st_end();
        }
        st_begin(144, 22);
        ty_text(4, 8, "PRESETS", C_MID, 1);
        for (i = 0; i < 4u; i++) gl_draw(WAY_GL[i], 52 + (int32_t)i * 22, 2, C_ACT);
        st_end();
    } else if (card == 1u) {
        for (i = 0; i < 10u; i++) {
            int32_t x = 4, w;
            st_begin(44u + 16u * i, 16);
            w = ty_w(HID[i].a, 1) + 8 + (HID[i].hold ? 17 : 0);
            gl_box(x, 0, w, 15, C_PLATE, 1); ty_text(x + 4, 5, HID[i].a, C_MID, 1);
            if (HID[i].hold) gl_draw(GL_TIME, x + 4 + ty_w(HID[i].a, 1) + 2, 0, C_INK);
            x += w + 4;
            if (HID[i].b) {
                cv_rect(x, 7, 6, 2, C_OFF); cv_rect(x + 2, 5, 2, 6, C_OFF); x += 10;
                w = ty_w(HID[i].b, 1) + 8;
                gl_box(x, 0, w, 15, C_PLATE, 1); ty_text(x + 4, 5, HID[i].b, C_MID, 1);
                x += w + 4;
            }
            cv_rect(x, 5, 8, 2, C_OFF); cv_rect(x, 9, 8, 2, C_OFF); x += 14;
            gl_draw(HID[i].out, x, 0, C_ACT);
            st_end();
        }
    } else if (card == 2u) {
        for (i = 0; i < 18u; i++) {
            if (i % 2u == 0u) st_begin(44u + 18u * (i / 2u), 18);
            gl_draw(LEG[i].g, 4 + (int32_t)(i % 2u) * 118, 1, C_ACT);
            cv_text(24 + (int32_t)(i % 2u) * 118, 1, &FONT_S, LEG[i].w, C_TXT);
            if (i % 2u == 1u) st_end();
        }
    } else {
        st_begin(70, 40); gl_draw_s(GL_MAKE, 104, 4, C_ACT, 2); st_end();
        st_begin(118, 16); ui_bold(120 - text_w(&FONT_S, "Set-maker") / 2, 0, "Set-maker", C_INK); st_end();
        st_begin(138, 16); cv_text(120 - text_w(&FONT_S, ui_ver) / 2, 0, &FONT_S, ui_ver, C_OFF); st_end();
        st_begin(158, 16); cv_text(120 - text_w(&FONT_S, "set-maker.eu") / 2, 0, &FONT_S, "set-maker.eu", C_MID); st_end();
    }
}

#include "setlights.h"                          /* what the panel's lights say: also what the tool pages redraw on */
#include "settools.h"                           /* pitch map, keyboard, lanes, scope */

static void ui_draw_page(void);
static void ui_tone_live(void)                  /* what moves on its own: called every 50 ms when nothing else redrew */
{
    if (ui_page == PG_MAP || ui_page == PG_KEYS) {      /* a ring starts or stops sounding: the page is drawn again */
        uint32_t sg = lt_scan();
        if (sg != ui_lt_sig) ui_draw_page();
        return;
    }
    if (ui_page == PG_TOUCH) { ui_touch_bars(); return; }        /* the partials sounding now */
    if (ui_page == PG_SCULPT) { ui_sculpt_bars(); return; }
    if (ui_page == PG_TONE && ui_exh && ui_tone_view == 1u && bw_xn) {      /* the exhibition's bowls: the page is drawn again when the title moves to another ring */
        if (bw_exh_ring(fm1_ms) != bw_ring) ui_draw_page();
        else bw_frame(&RS_RINGS[bw_ring], fm1_ms, 0);
        return;
    }
    if (ui_page != PG_TONE || !list.n) return;
    if (ui_tone_view == 0u) { if (ui_tone_i < list.n) ui_bars_live(&RS_RINGS[list.m[ui_tone_i].ring]); }
    else if (ui_tone_view == 3u) ui_spec_draw();
    else if (ui_tone_view == 1u) { if (ui_tone_i < list.n) bw_frame(&RS_RINGS[list.m[ui_tone_i].ring], fm1_ms, 0); }
    else if (ui_tone_view == 2u) { if (ui_tone_i < list.n) ui_fade_live(&RS_RINGS[list.m[ui_tone_i].ring], list.m[ui_tone_i].ring); }
    else if (ui_tone_view == 4u) { ui_sand_draw(1); ui_sand_text(0); }
    else if (ui_tone_view == 5u) ui_scope_live();
    else if (ui_tone_view == 6u) ui_wf_draw(1);
    else if (ui_tone_view == 7u) { ui_orb_draw(1); ui_orb_text(0); }
}

/* the buttons that step through views: HOME on the make page and its two tools, SEQ on the exhibition, the tracks and the lanes */
static uint32_t ui_home_next(uint32_t pg) { return pg == PG_MAKE ? PG_MAP : pg == PG_MAP ? PG_KEYS : PG_MAKE; }
static uint32_t ui_seq_next(uint32_t pg) { return pg == PG_EXHIB ? PG_MIX : pg == PG_MIX ? PG_LANES : PG_EXHIB; }

static void ui_draw_page(void)
{
    UI_ROWS_RESET();
    ui_tabs();
    switch (ui_page) {
    case PG_MAKE: ui_make(); break;
    case PG_LABEL: ui_label(); break;
    case PG_TONE: ui_tone(); break;
    case PG_EXHIB: ui_exhib(); break;
    case PG_GLOBAL: ui_global(); break;
    case PG_MIX: ui_mix(); break;
    case PG_FX: ui_fx(); break;
    case PG_VOICE: ui_voice(); break;
    case PG_LFO: ui_lfo(); break;
    case PG_TOUCH: ui_touch(); break;
    case PG_SCULPT: ui_sculpt(); break;
    case PG_HANDS: ui_hands(); break;
    case PG_ARP: ui_arp(); break;
    case PG_STEPS: ui_stepseq(); break;
    case PG_SHAPE: ui_shape(); break;
    case PG_KEEP: ui_keep(); break;
    case PG_MAP: ui_map(); break;
    case PG_KEYS: ui_keys(); break;
    case PG_LANES: ui_lanes(); break;
    default: ui_help(); break;
    }
}

#endif
