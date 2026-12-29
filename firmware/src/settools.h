/* SPDX-License-Identifier: GPL-3.0-only */
/* The tools: four ways of seeing what the instrument is doing, drawn in the site's look like the other pages.
 *
 *   PITCH MAP   HOME again: the 200 rings on the pitch field, kept in teal and left out in grey, the ones that sound in ink, the
 *               cursor's ring marked, a pinned ring bracketed to it with the interval, and the bank's 27 keys as ticks under the axis
 *   KEYBOARD    HOME again: the 27 keys of the bank as a keyboard, which have a ring and which sound, and a line from each key
 *               to the pitch of its ring
 *   LANES       SEQ again, after the tracks: the four loops as four lanes with a playhead each, and when they meet again
 *   SCOPE       EDIT again, after the sand: the output's last 20 ms, and a tuner for the ring that sounds, is selected, or is pinned
 *
 * Everything on them is derived from the state the other pages read (the set, the tracks, the voices, the output). */
#ifndef SETTOOLS_H
#define SETTOOLS_H
#include "setinterval.h"
#include "setbeat.h"

static const uint32_t TL_OCT[4] = {261626u, 523251u, 1046502u, 2093005u};   /* C4 C5 C6 C7 */
static const char *const TL_OCT_NAME[4] = {"C4", "C5", "C6", "C7"};

static int32_t tl_x_lg(int32_t lg)              /* a log pitch's place on the field: 4..235 */
{
    int32_t span = chart_hi - chart_lo, d = lg - chart_lo;
    if (d < 0) d = 0;
    if (d > span) d = span;
    return (int32_t)((uint32_t)d >> 8) * 231 / (span >> 8) + 4;
}

/* Control and Correction have a target and a tolerance: 1 and their values */
static uint32_t tl_target(uint32_t *mhz, uint32_t *tol)
{
    if (set.way == WAY_CONTROL) { *mhz = set.cur.ctl.target_mhz; *tol = set.cur.ctl.tol; return 1; }
    if (set.way == WAY_CORRECTION) { *mhz = set.cur.cor.target_mhz; *tol = set.cur.cor.tol; return 1; }
    return 0;
}
static void tl_band(int32_t h)                  /* the tolerance band behind the dots, as on the MAKE page's field */
{
    uint32_t mhz, tol;
    int32_t c, t, x0, x1, xc;
    if (!tl_target(&mhz, &tol)) return;
    c = sm_lg(mhz); t = (int32_t)tol * CQ;
    x0 = tl_x_lg(c - t); x1 = tl_x_lg(c + t); xc = tl_x_lg(c);
    if (x1 < x0 + 2) { x0 = xc - 1; x1 = xc + 1; }
    cv_rect(x0, 0, x1 - x0 + 2, h, C_TINT);
    cv_rect(xc, 0, 1, h + 1, C_TLINE);
}
static void tl_legend_in(void)                  /* kept, sounds and left out in their colours, as three symbols (into the strip begun) */
{
    gl_draw(GL_KEPT, 4, 0, C_ACT); gl_draw(GL_SOUND, 24, 0, C_INK); gl_draw(GL_LEFT, 44, 0, C_OFF);
}

/* the interval between the ring under the cursor and the pinned one: the simple ratio if there is one, the octaves, the cents */
static uint32_t tl_pinned(void) { return ui_pin != 0xFFu && ui_pin < RS_NRINGS; }
static void tl_beat_in(const sp_mem *m)         /* the beat between that ring (as it sounds) and the pinned one, in Hz (into the strip begun) */
{
    uint32_t mhz = 0;
    lb_t b;
    char sb[12];
    if (bt_beat(&RS_RINGS[m->ring], sp_ratio(m), &RS_RINGS[ui_pin], 65536u, &mhz)) {
        uint32_t t = (mhz + 50u) / 100u;        /* tenths of a hertz */
        gl_draw(GL_BEAT, 4, 0, C_ACT);
        lb_start(&b, sb, sizeof sb); lb_u(&b, t / 10u); lb_c(&b, '.'); lb_u(&b, t % 10u);
        ty_text(24, 3, sb, C_INK, 2);
    } else gl_draw(GL_BEAT, 4, 0, C_OFF);       /* no two of their partials within 20 Hz: nothing to hear */
}
static void tl_interval_in(const sp_mem *m)     /* into the strip begun */
{
    ch_iv v;
    int32_t d = tn_cents(m->mhz, RS_RINGS[ui_pin].mhz);
    uint32_t a = (uint32_t)(d < 0 ? -d : d), i;
    lb_t b;
    char sb[12];
    v = ch_interval((int32_t)a);
    gl_draw(GL_PIN, 70, 0, C_INK);
    ty_text(90, 3, ring_no(ui_pin), C_INK, 2);
    if (v.num) {
        lb_start(&b, sb, sizeof sb); lb_u(&b, v.num); lb_c(&b, ':'); lb_u(&b, v.den);
        ty_text(128, 3, sb, C_ACT, 2);
    }
    for (i = 0; i < v.oct && i < 6u; i++) gl_dot(172 + (int32_t)i * 7, 5, 5, C_ACT, 1);
    lb_start(&b, sb, sizeof sb); lb_u(&b, a);
    ty_text(234 - ty_w(sb, 1), 6, sb, C_MID, 1);
    tl_beat_in(m);
}
static void tl_note(lb_t *b, uint32_t mhz)      /* C#4 +12 */
{
    int32_t semi, cents;
    tn_note(mhz, &semi, &cents);
    tn_name(b, semi); lb_c(b, ' '); tn_signed(b, cents);
}

/* ---- PITCH MAP */
static uint32_t ui_lt_sig;                      /* what sounded when a tool page was last drawn: it is drawn again when this moves */

static void ui_map(void)
{
    uint8_t stack[58];
    uint32_t i, k, w, np = 0, mn = 0xFFFFFFFFu, mx = 0, pinned = tl_pinned();
    int32_t bx = -1, by = 0, px = -1, py = 0, xlo = 999, xhi = -1, yy, x;
    const sp_mem *cur = 0;
    lb_t *b;
    if (list.n) { if (ui_tone_i >= list.n) ui_tone_i = list.n - 1u; cur = &list.m[ui_tone_i]; }
    ui_lt_sig = lt_scan();
    ui_title(GL_MAP, "Map");
    tr_dots(3, 1);
    tr_counts();
    if (pinned) tr_glyph(GL_PIN, C_INK);
    ui_title_end();

    cv_begin(240, 64, C_BG);                    /* the field */
    tl_band(56);
    for (k = 0; k < 4u; k++) {
        int32_t lg = sm_lg(TL_OCT[k]);
        if (lg < chart_lo || lg > chart_hi) continue;
        x = tl_x_lg(lg);
        for (yy = 2; yy < 54; yy += 3) cv_rect(x, yy, 1, 1, C_OFF);
        cv_rect(x, 57, 1, 5, C_INK);
    }
    cv_rect(4, 56, 232, 1, C_OFF);
    for (i = 0; i < sizeof stack; i++) stack[i] = 0;
    for (i = 0; i < SM_N; i++) {                /* 3 x 3 dots on a grid of 4: the densest stack is 13 */
        uint32_t c = chart_x[i] / 4u, lv;
        if (c >= sizeof stack) c = sizeof stack - 1u;
        lv = stack[c]++;
        if (lv > 12u) continue;
        yy = 53 - (int32_t)lv * 4;
        cv_rect(4 + (int32_t)c * 4, yy, 3, 3, lt_ring(i) ? C_INK : in_set[i] ? C_ACC : C_OFF);
        if (cur && i == cur->ring) { bx = 4 + (int32_t)c * 4; by = yy; }
        if (pinned && i == ui_pin) { px = 4 + (int32_t)c * 4; py = yy; }
    }
    if (bx >= 0) {                              /* the cursor's ring: boxed, with a dotted line down to the axis */
        for (yy = 0; yy < 56; yy += 2) if (yy < by - 2 || yy > by + 4) cv_rect(bx + 1, yy, 1, 1, C_INK);
        cv_rect(bx - 1, by - 1, 5, 1, C_INK); cv_rect(bx - 1, by + 3, 5, 1, C_INK);
        cv_rect(bx - 1, by - 1, 1, 5, C_INK); cv_rect(bx + 3, by - 1, 1, 5, C_INK);
    }
    if (px >= 0) {                              /* the pinned ring: a bracket from the cursor to it, and a line down to the axis */
        int32_t lo = bx >= 0 && bx < px ? bx : px, hi = bx > px ? bx : px;
        for (yy = 0; yy < 56; yy += 4) if (yy < py - 2 || yy > py + 4) cv_rect(px + 1, yy, 1, 2, C_ACT);
        cv_rect(px - 2, py - 2, 7, 1, C_ACT); cv_rect(px - 2, py + 4, 7, 1, C_ACT);
        cv_rect(px - 2, py - 2, 1, 7, C_ACT); cv_rect(px + 4, py - 2, 1, 7, C_ACT);
        if (bx >= 0 && bx != px) {
            cv_rect(lo + 1, 1, hi - lo + 1, 2, C_ACT);
            cv_rect(lo + 1, 1, 2, 5, C_ACT); cv_rect(hi, 1, 2, 5, C_ACT);
        }
    }
    cv_blit(0, 44);

    cv_begin(240, 28, C_BG);                    /* the axis' names, and the bank's keys as ticks */
    for (k = 0; k < 4u; k++) {
        int32_t lg = sm_lg(TL_OCT[k]), tw = text_w(&FONT_S, TL_OCT_NAME[k]), tx;
        if (lg < chart_lo || lg > chart_hi) continue;
        tx = tl_x_lg(lg) - tw / 2;
        if (tx < 2) tx = 2;
        if (tx + tw > 238) tx = 238 - tw;
        cv_text(tx, 0, &FONT_S, TL_OCT_NAME[k], C_OFF);
    }
    for (k = 0; k < BANK_KEYS; k++)
        for (w = 0; w < LT_TRACKS(); w++) {
            const sp_mem *q = lt_key_mem(k, w);
            if (!q) continue;
            x = 4 + (int32_t)chart_x[q->ring];
            if (lt_ring(q->ring)) cv_rect(x, 16, 1, 7, C_INK); else cv_rect(x, 17, 1, 6, C_ACC);
            if (x < xlo) xlo = x;
            if (x > xhi) xhi = x;
            if (q->mhz < mn) mn = q->mhz;
            if (q->mhz > mx) mx = q->mhz;
            np++;
        }
    if (np) {
        cv_rect(xlo, 24, xhi - xlo + 1, 1, C_INK);
        cv_rect(xlo, 22, 1, 5, C_INK); cv_rect(xhi, 22, 1, 5, C_INK);
    }
    cv_blit(0, 108);

    st_begin(138, 22);                          /* the ring under the cursor: which, how high */
    if (cur) {
        gl_draw(ring_gl(cur->ring), 4, 2, C_ACT);
        ty_text(25, 3, ring_no(cur->ring), C_INK, 3);
        ui_ro(84, 2, GL_PITCH, fm_hz(cur->mhz), "Hz", C_INK);
    } else gl_draw(GL_LEFT, 4, 2, C_OFF);
    st_end();
    st_begin(162, 18);                          /* its note, and whether it is within the tolerance */
    if (cur) {
        uint32_t tg, tol;
        b = u_start(); tl_note(b, cur->mhz);
        gl_draw(GL_STAFF, 4, 1, C_ACT);
        cv_text(24, 1, &FONT_S, ub_buf, C_TXT);
        cv_text(24 + text_w(&FONT_S, ub_buf) + 4, 1, &FONT_S, "ct", C_MID);
        if (tl_target(&tg, &tol)) { int32_t d = tn_cents(cur->mhz, tg); gl_draw((d < 0 ? -d : d) <= (int32_t)tol ? GL_CHECK : GL_LOST, 214, 1, (d < 0 ? -d : d) <= (int32_t)tol ? C_ACT : C_OFF); }
    }
    st_end();
    st_begin(184, 16);
    if (pinned && cur) tl_interval_in(cur);     /* (with the beat in the legend's place) */
    else tl_legend_in();
    st_end();
    ui_hint(GL_N, GL_N, GL_CUTOFF, GL_N, GL_STRIKE, GL_ASONE);
}

/* ---- KEYBOARD */
static void ui_keys(void)
{
    uint32_t k, w, has, on, wi = 0, c = 0, pass, pinned = tl_pinned();
    int32_t kx[BANK_KEYS], white[BANK_KEYS], i;
    const sp_mem *q = 0;
    if (ui_key_i >= BANK_KEYS) ui_key_i = BANK_KEYS - 1u;
    ui_lt_sig = lt_scan();
    lt_keys(&has, &on);
    ui_title(GL_KEYS, "Keys");
    tr_dots(3, 2);
    tr_counts();
    if (pinned) tr_glyph(GL_PIN, C_INK);
    ui_title_end();
    for (k = 0; k < BANK_KEYS; k++) {           /* key 0 is F3: a black key sits on the line between two white ones */
        uint32_t pc = (5u + k) % 12u;
        white[k] = !(pc == 1u || pc == 3u || pc == 6u || pc == 8u || pc == 10u);
        if (white[k]) { kx[k] = 8 + (int32_t)wi * 14 + 6; wi++; }
        else kx[k] = 8 + (int32_t)wi * 14 - 1;
    }
    cv_begin(240, 62, C_BG);
    for (k = 0; k < BANK_KEYS; k++) if (white[k]) {
        int32_t x = kx[k] - 6;
        uint32_t hs = has >> k & 1u, sn = on >> k & 1u;
        cv_rect(x, 0, 13, 56, C_RIM);
        cv_rect(x + 1, 1, 11, 54, sn ? C_ACC : hs ? C_BG : C_BAR);
        if (hs) cv_rect(x + 4, 46, 5, 5, sn ? C_BG : C_ACC);
    }
    for (k = 0; k < BANK_KEYS; k++) if (!white[k]) {
        int32_t x = kx[k] - 4;
        uint32_t hs = has >> k & 1u, sn = on >> k & 1u;
        cv_rect(x, 0, 8, 34, sn ? C_ACT : hs ? C_INK : C_OFF);
        if (hs) cv_rect(x + 2, 27, 4, 4, sn ? C_BG : C_ACC);
    }
    if (pinned)                                 /* the pinned ring's key (if the bank has it): a square at the top */
        for (k = 0; k < BANK_KEYS; k++) {
            const sp_mem *m = lt_key_mem(k, 0);
            if (m && m->ring == ui_pin) cv_rect(kx[k] - 2, white[k] ? 4 : 2, 5, 5, white[k] ? C_INK : C_BG);
        }
    cv_rect(kx[ui_key_i] - 3, 58, 7, 4, C_INK);   /* the cursor, under its key */
    cv_blit(0, 44);

    cv_begin(240, 26, C_BG);                    /* from each key down to the pitch of its ring; the ones that sound over the rest */
    for (pass = 0; pass < 2u; pass++)
        for (k = 0; k < BANK_KEYS; k++)
            for (w = 0; w < LT_TRACKS(); w++) {
                int32_t tx;
                q = lt_key_mem(k, w);
                if (!q || (uint32_t)lt_ring(q->ring) != pass) continue;
                tx = 4 + (int32_t)chart_x[q->ring];
                for (i = 0; i < 26; i++) cv_pset(kx[k] + ((tx - kx[k]) * i) / 25, i, pass ? C_ACT : C_TLINE);
            }
    cv_blit(0, 106);

    cv_begin(240, 14, C_BG);                    /* the pitch field's ticks: every ring faint, the set a little stronger, the bank's keys teal */
    for (c = 0; c < SM_N; c++) cv_rect(4 + (int32_t)chart_x[c], 5, 1, 6, in_set[c] ? C_TLINE : C_BAR);
    for (k = 0; k < BANK_KEYS; k++)
        for (w = 0; w < LT_TRACKS(); w++) {
            q = lt_key_mem(k, w);
            if (!q) continue;
            if (lt_ring(q->ring)) cv_rect(4 + (int32_t)chart_x[q->ring], 0, 1, 14, C_INK);
            else cv_rect(4 + (int32_t)chart_x[q->ring], 1, 1, 12, C_ACC);
        }
    cv_blit(0, 132);

    q = 0; c = 0;
    for (w = 0; w < LT_TRACKS(); w++) { const sp_mem *m = lt_key_mem(ui_key_i, w); if (m) { c++; if (!q) q = m; } }
    st_begin(152, 22);                          /* the key: its number, its ring's number, how high */
    ui_ro(4, 2, GL_KEYS, fm_u(ui_key_i + 1u), 0, C_INK);
    if (c && !set.trk_keys) {
        gl_draw(ring_gl(q->ring), 70, 2, C_ACT);
        ty_text(91, 3, ring_no(q->ring), C_INK, 3);
        ui_ro(134, 2, GL_PITCH, fm_hz(q->mhz), "Hz", C_INK);
    } else if (c) {
        gl_draw(GL_TRACKS, 70, 2, C_ACT);
        ty_text(91, 3, fm_u(c), C_INK, 3);
        ui_ro(134, 2, GL_PITCH, fm_hz(q->mhz), "Hz", C_INK);
    } else gl_draw(GL_LEFT, 70, 2, C_OFF);
    st_end();
    {
        st_begin(176, 18);
        if (pinned && c) tl_interval_in(q);
        else if (c) {
            lb_t *b = u_start();
            tl_note(b, q->mhz);
            gl_draw(GL_STAFF, 4, 1, C_ACT);
            cv_text(24, 1, &FONT_S, ub_buf, C_TXT);
            cv_text(24 + text_w(&FONT_S, ub_buf) + 4, 1, &FONT_S, "ct", C_MID);
        }
        st_end();
    }
    ui_hint(GL_N, GL_N, GL_CUTOFF, GL_N, GL_STRIKE, GL_ASONE);
}

/* ---- LANES */
static uint32_t tl_gcd(uint32_t a, uint32_t b) { while (b) { uint32_t t = a % b; a = b; b = t; } return a; }
/* how many steps until the sounding tracks' loops are all back at their first ring together; 0 if none sounds, 99999 for more than that */
static uint32_t tl_cycle(void)
{
    uint32_t w, l = 0;
    for (w = 0; w < TRACKS; w++) {
        uint32_t n = xl[w].n, g, q;
        if (!trk_audible(w) || !n) continue;
        if (!l) { l = n; continue; }
        g = tl_gcd(l, n); q = l / g;
        if (q > 99999u / n) return 99999u;
        l = q * n;
    }
    return l;
}
static uint32_t tl_step_ms(void) { return (uint32_t)TRK_TICKS[set.trk_rate % 3u] * 2500u / (ui_bpm() ? ui_bpm() : 120u); }

static void ui_lanes(void)
{
    uint32_t w, i, sel = ui_mix_sel % TRACKS, cyc = tl_cycle();
    lb_t *b;
    ui_title(GL_LANES, "Lanes");
    tr_dots(3, 2);
    tr_mask(ui_tr_mask(), TRACKS, C_ACT);
    ui_title_end();
    for (w = 0; w < TRACKS; w++) {
        uint32_t made = w == TRK_LEFT ? trk_has(w) : set.made >> w & 1u, on = trk_audible(w), n = xl[w].n, head = 0, span = (uint32_t)(chart_hi - chart_lo) >> 8;
        st_begin(44u + 25u * w, 25);
        ui_rowbg(0, 25, w == sel);
        gl_draw(TRK_GL[w], 8, 0, !made ? C_OFF : !on ? C_MID : C_ACT);
        if (!made || !n) {
            cv_rect(4, 23, 232, 1, C_BAR);
        } else {
            char sb[16];
            lb_t lb;
            if (set.trk_mute >> w & 1u) gl_draw(GL_MUTE, 30, 0, C_INK);
            if (set.trk_solo >> w & 1u) gl_draw(GL_SOLO, 50, 0, C_INK);
            if (trk_on && on) head = trk_step_now % n;
            lb_start(&lb, sb, sizeof sb);
            if (trk_on && on) { lb_u(&lb, head + 1u); lb_c(&lb, '/'); }
            lb_u(&lb, n);
            ty_text(234 - ty_w(sb, 2), 2, sb, on ? C_ACT : C_MID, 2);
            cv_rect(4, 23, 232, 1, C_BAR);
            for (i = 0; i < n; i++) {           /* the loop: a column a ring, as tall as its pitch is high; the part already played in teal */
                int32_t d = sm_rlg[xl[w].m[i].ring] - chart_lo, h;
                int32_t x = 4 + (int32_t)(n > 1u ? i * 231u / (n - 1u) : 0u);
                if (d < 0) d = 0;
                h = 2 + (span ? (int32_t)(((uint32_t)d >> 8) * 5u / span) : 0);
                cv_rect(x, 23 - h, 1, h, !on ? C_OFF : (trk_on && i <= head) ? C_ACC : C_TLINE);
            }
            if (trk_on && on) {                 /* the playhead */
                int32_t x = 4 + (int32_t)(n > 1u ? head * 231u / (n - 1u) : 0u);
                cv_rect(x - 1, 13, 3, 11, C_INK);
            }
        }
        st_end();
    }
    st_begin(172, 22);                          /* when the loops meet again, how long that is, at what tempo */
    if (!cyc) gl_draw(GL_LOOP, 4, 2, C_OFF);
    else {
        uint32_t left = cyc - (trk_on ? trk_step_now % cyc : 0u);
        ui_ro(4, 2, GL_LOOP, cyc == 99999u ? "99999+" : fm_u(trk_on && cyc < 99999u ? left : cyc), 0, C_INK);
        if (cyc < 99999u) {
            uint32_t s = (cyc * tl_step_ms() + 500u) / 1000u;
            b = u_start();
            if (s >= 60u) { lb_u(b, s / 60u); lb_c(b, ':'); if (s % 60u < 10u) lb_c(b, '0'); lb_u(b, s % 60u); }
            else lb_u(b, s);
            ui_ro(98, 2, GL_TIME, ub_buf, s >= 60u ? 0 : "s", C_TXT);
        }
        ui_ro(176, 2, GL_TEMPO, fm_u(ui_bpm() ? ui_bpm() : 120u), 0, C_TXT);
    }
    st_end();
    ui_hint(GL_LEVEL, GL_TEMPO, GL_CUTOFF, GL_KEYS, GL_MUTE, GL_SOLO);
}

/* ---- SCOPE (TONE's sixth view) */
static sc_trace_t ui_sc;
static void ui_scope_live(void)
{
    int32_t x, y0, y1, lo, hi, semi = 0, cents = 0, ref = 0, half = 100, mid = 120, px;
    uint32_t mhz = 0, any, sounding = 1, tg = 0, tol = 0, has_t;
    int32_t ring = -1;
    tn_src src;
    lb_t *b;
    char sb[16];
    if (!ui_sc_hold) sc_read(&ui_sc);
    cv_begin(SC_W, SC_H, C_BG);
    cv_rect(0, 0, (int32_t)SC_W, 1, C_BAR); cv_rect(0, SC_H - 1, (int32_t)SC_W, 1, C_BAR);
    for (x = 0; x < (int32_t)SC_W; x += 56) for (y0 = 2; y0 < SC_H - 2; y0 += 4) cv_rect(x, y0, 1, 1, C_BAR);   /* 5 ms apart */
    cv_rect(0, SC_H / 2, (int32_t)SC_W, 1, C_BAR);
    for (x = 0; x < (int32_t)SC_W; x++) {
        y0 = SC_H / 2 - ui_sc.y[x];
        y1 = x ? SC_H / 2 - ui_sc.y[x - 1] : y0;
        lo = y0 < y1 ? y0 : y1; hi = y0 < y1 ? y1 : y0;
        cv_rect(x, lo, 1, hi - lo + 1, ui_sc.db == -99 ? C_OFF : C_ACT);
    }
    cv_blit(8, 44);
    st_begin(108, 18);                          /* the peak, and the span, in the small type; a frozen trace says so */
    if (ui_sc.db != -99) { lb_t pb; lb_start(&pb, sb, sizeof sb); lb_s(&pb, "-"); lb_u(&pb, (uint32_t)(-ui_sc.db)); lb_s(&pb, " DB"); ty_text(8, 7, sb, C_MID, 1); }
    ty_text(232 - ty_w("20 MS", 1), 7, "20 MS", C_OFF, 1);
    if (ui_sc_hold) gl_draw(GL_FREEZE, 110, 1, C_INK);
    st_end();

    any = tn_loudest(&src);                     /* the ring to tune: the loudest that sounds, else the one the cursor is on */
    if (any) { ring = src.ring; mhz = src.mhz; }
    else if (list.n) { const sp_mem *m = &list.m[ui_tone_i % list.n]; ring = (int32_t)m->ring; mhz = m->mhz; sounding = 0; }
    has_t = tl_target(&tg, &tol);
    if (tl_pinned()) { has_t = 1; tg = RS_RINGS[ui_pin].mhz; tol = 10u; }       /* a pinned ring is the target, within 10 cents */
    if (ring < 0 || !mhz) {
        st_begin(126, 76); st_end();
        return;
    }
    st_begin(126, 22);
    gl_draw(ring_gl((uint32_t)ring), 4, 2, C_ACT);
    ty_text(25, 3, ring_no((uint32_t)ring), C_INK, 3);
    ui_ro(84, 2, GL_PITCH, fm_hz(mhz), "Hz", C_INK);
    if (tl_pinned()) gl_draw(GL_PIN, 214, 2, C_INK);
    st_end();
    tn_note(mhz, &semi, &cents);
    if (has_t) { ref = tn_cents(mhz, tg); half = 100; } else { ref = cents; half = 50; }
    cv_begin(240, 14, C_BG);                    /* the gauge: the target (or the nearest note) in the middle */
    if (has_t) {
        int32_t t0 = mid - (int32_t)tol * 112 / half, t1 = mid + (int32_t)tol * 112 / half;
        if (t0 < 8) t0 = 8;
        if (t1 > 232) t1 = 232;
        cv_rect(t0, 0, t1 - t0 + 1, 14, C_TINT);
    }
    cv_rect(8, 7, 224, 1, C_OFF);
    for (x = -4; x <= 4; x++) cv_rect(mid + x * 28, x ? 3 : 0, 1, x ? 8 : 14, x ? C_OFF : C_INK);
    px = mid + ref * 112 / half;
    if (px < 10) px = 10;
    if (px > 230) px = 230;
    cv_rect(px - 1, 0, 3, 14, C_ACT);
    cv_blit(0, 152);
    st_begin(170, 18);                          /* the nearest note and how far from it; sounding, or only selected */
    b = u_start(); tn_name(b, semi); lb_c(b, ' '); tn_signed(b, cents);
    gl_draw(GL_STAFF, 4, 1, C_ACT);
    cv_text(24, 1, &FONT_S, ub_buf, C_TXT);
    cv_text(24 + text_w(&FONT_S, ub_buf) + 4, 1, &FONT_S, "ct", C_MID);
    if (sounding) gl_draw(GL_SOUND, 190, 1, C_ACT);
    if (has_t) { uint32_t in = (ref < 0 ? -ref : ref) <= (int32_t)tol; gl_draw(in ? GL_CHECK : GL_LOST, 214, 1, in ? C_ACT : C_OFF); }
    st_end();
    st_begin(186, 16);
    if (has_t) {
        gl_draw(GL_PITCH, 4, 0, C_OFF);
        cv_text(24, 0, &FONT_S, fm_hz(tg), C_MID);
        cv_text(24 + text_w(&FONT_S, fm_hz(tg)) + 4, 0, &FONT_S, "Hz", C_MID);
        gl_draw(GL_TOL, 130, 0, C_OFF);
        cv_text(150, 0, &FONT_S, fm_u(tol), C_MID);
        cv_text(150 + text_w(&FONT_S, fm_u(tol)) + 4, 0, &FONT_S, "ct", C_MID);
    }
    st_end();
}

#endif
