/* SPDX-License-Identifier: GPL-3.0-only */
/* Motion for the FM-1's screen (3.2.0): slow, small, and only a few pixels at a time. Integers only, no division by a variable,
 * nothing from the chip but the screen calls the rest of the app already makes (lcd_fill, the strips of gfx.c).
 *
 *   RIPPLE    a ring is struck: a spot of teal runs out along the rule under the tab bar from where that ring sits on the pitch
 *             strip, and fades in under a second. Up to four at once. It shows on every page.
 *   WIPE      from one page to another (and from one picture of the TONE page to the next): the old page is rubbed out from the
 *             left by a thin teal edge, in six steps of 22 ms, and the new page is drawn.
 *   BELL      the start-up: three rings go out from the bell while the bar fills.
 *   SHUTTER   the standby: the screen shuts from top and bottom to a thin line, and the standby page comes.
 *   the orbit's ripple (a struck ring's first partial) and the waterfall's strike mark are kept here and drawn by setui.h.
 *
 * The strikes are read from the voices' own event queue (rs_q), not from the places that post them, so a key, a track, the arp
 * and MIDI all show the same. Every step is one call from the main loop that does a little and returns: nothing waits. */
#ifndef SETMOTION_H
#define SETMOTION_H
#include <stdint.h>

/* a colour a part of the way to another (t 0..256); RGB565 as the RGB() macro makes it */
static uint16_t mo_mix(uint16_t a, uint16_t b, uint32_t t)
{
    uint32_t ar = a >> 11, ag = (a >> 5) & 63u, ab = a & 31u;
    uint32_t br = b >> 11, bg = (b >> 5) & 63u, bb = b & 31u;
    uint32_t r = (ar * (256u - t) + br * t) >> 8, g = (ag * (256u - t) + bg * t) >> 8, bl = (ab * (256u - t) + bb * t) >> 8;
    return (uint16_t)(r << 11 | g << 5 | bl);
}
static void mo_circle(int32_t cx, int32_t cy, int32_t r, uint16_t c)      /* a ring of one pixel, in the open strip */
{
    int32_t x = r, y = 0, e = 1 - r;
    if (r < 1) { cv_pset(cx, cy, c); return; }
    while (x >= y) {
        cv_pset(cx + x, cy + y, c); cv_pset(cx - x, cy + y, c); cv_pset(cx + x, cy - y, c); cv_pset(cx - x, cy - y, c);
        cv_pset(cx + y, cy + x, c); cv_pset(cx - y, cy + x, c); cv_pset(cx + y, cy - x, c); cv_pset(cx - y, cy - x, c);
        y++;
        if (e <= 0) e += 2 * y + 1; else { x--; e += 2 * (y - x) + 1; }
    }
}

/* ---- the strikes */
#define MO_RIP 4u                               /* ripples along the rule at once */
#define MO_RIP_MS 900u
#define MO_ORP 3u                               /* ripples on the orbit at once */
#define MO_ORP_MS 800u
static uint32_t mo_qr;                          /* the events of rs_q read so far */
static uint32_t mo_rx[MO_RIP], mo_rt[MO_RIP], mo_ron[MO_RIP];
static uint32_t mo_rlast, mo_rfinal;
static uint32_t mo_ob[MO_ORP], mo_obt[MO_ORP], mo_obon[MO_ORP];   /* the orbit's ripples: orbit x 256 + step, the start, in use */
static uint32_t bw_lring = 0xFFFFFFFFu;          /* the ring struck last (the exhibition's bowl follows it: setbowl.h) */
static uint32_t bw_struck[RS_NRINGS] __attribute__((section(".pool")));      /* when each ring was last struck, in ms (0: not since the start): the bowl picture (setbowl.h) rings from it, whichever ring it shows now */

static void mo_strike(uint32_t ring, uint32_t ratio, uint32_t now)
{
    uint32_t i, k = 0, old = 0xFFFFFFFFu, x = 120u;
    if (ring < RS_NRINGS) { bw_struck[ring] = now ? now : 1u; bw_lring = ring; }
    if (ring < SM_N) x = 4u + (uint32_t)chart_x[ring];
    for (i = 0; i < MO_RIP; i++) {              /* a free place, else the oldest ripple's */
        if (!mo_ron[i]) { k = i; break; }
        if (mo_rt[i] < old) { old = mo_rt[i]; k = i; }
    }
    mo_rx[k] = x; mo_rt[k] = now; mo_ron[k] = 1;
    if (ring < RS_NRINGS && RS_RINGS[ring].p[0].inc) {          /* the orbit: where the ring's first partial falls */
        uint64_t st = ((uint64_t)RS_RINGS[ring].p[0].inc * ratio) >> 16;
        if (st && st < RS_NYQ_INIT) {
            uint32_t mhz = (uint32_t)((st * 44100000u) >> 32), o, b;
            ob_where(mhz, &o, &b);
            old = 0xFFFFFFFFu; k = 0;
            for (i = 0; i < MO_ORP; i++) {
                if (!mo_obon[i]) { k = i; break; }
                if (mo_obt[i] < old) { old = mo_obt[i]; k = i; }
            }
            mo_ob[k] = o * 256u + b; mo_obt[k] = now; mo_obon[k] = 1;
        }
    }
    wf_next = 1;                                /* (the waterfall's next row carries a mark) */
}
static void mo_poll(uint32_t now)               /* every pass of the main loop: the strikes posted since the last */
{
    uint32_t w = rs_qw;
    if (w - mo_qr > RS_QN) mo_qr = w - RS_QN;
    while (mo_qr != w) {
        const rs_ev *e = &rs_q[mo_qr % RS_QN];
        mo_qr++;
        if (e->type == 1u) mo_strike(e->ring, e->ratio, now);
    }
}

/* ---- the ripple along the rule under the tab bar (rows 21 to 23 of the screen; the rule itself is row 22, x 4 to 235) */
static uint32_t mo_rip_live(uint32_t x, uint32_t now)       /* how lit the rule is at this x, 0..255 */
{
    uint32_t i, v = 0;
    for (i = 0; i < MO_RIP; i++) {
        uint32_t e, r, d, q, m;
        if (!mo_ron[i]) continue;
        e = now - mo_rt[i];
        if (e >= MO_RIP_MS) continue;
        r = e * 260u / MO_RIP_MS;
        d = x > mo_rx[i] ? x - mo_rx[i] : mo_rx[i] - x;
        q = d > r ? d - r : r - d;
        if (q >= 12u) continue;
        m = (12u - q) * 255u / 12u * (MO_RIP_MS - e) / MO_RIP_MS;
        if (m > v) v = m;
    }
    return v;
}
/* returns 1 when it drew (so the caller knows the strip may have changed) */
static uint32_t mo_ripple_tick(uint32_t now)
{
    uint32_t i, x, live = 0;
    for (i = 0; i < MO_RIP; i++)
        if (mo_ron[i]) { if (now - mo_rt[i] >= MO_RIP_MS) mo_ron[i] = 0; else live = 1; }
    if (!live && !mo_rfinal) return 0;
    if (now - mo_rlast < 33u) return 0;
    mo_rlast = now;
    mo_rfinal = live;                           /* one more plain frame when the last one has gone, so the rule is as it was */
    cv_begin(240, 3, C_BG);
    for (x = 4; x < 236u; x++) {
        uint32_t v = mo_rip_live(x, now);
        cv_pset((int32_t)x, 1, mo_mix(C_BAR, C_ACT, v));
        if (v > 20u) { cv_pset((int32_t)x, 0, mo_mix(C_BG, C_ACC, v / 2u)); cv_pset((int32_t)x, 2, mo_mix(C_BG, C_ACC, v / 2u)); }
    }
    cv_blit(0, 21);
    return 1;
}

/* ---- the page wipe */
#define MO_WIPE_STEPS 6u
#define MO_WIPE_MS 22u
static uint32_t mo_key = 0xFFFFFFFFu, mo_wipe, mo_wi, mo_wt;
static uint32_t mo_page_key(void) { return (uint32_t)ui_page * 16u + (ui_page == PG_TONE ? ui_tone_view : 0u); }
static void mo_wipe_step(uint32_t i)            /* the old page rubbed out from the left, 40 columns a step, a teal edge going in front */
{
    uint32_t x0 = i * 40u, fx = x0 > 2u ? x0 - 2u : 0u;
    lcd_fill(fx, 24, x0 + 40u - fx, 198, C_BG);
    if (i + 1u < MO_WIPE_STEPS) lcd_fill(x0 + 38u, 24, 2, 198, C_ACC);
}
/* the page is about to be drawn again: starts a wipe if it is another page; returns 1 while the wipe runs (draw nothing else) */
static uint32_t mo_wipe_run(uint32_t now, uint32_t clear)
{
    if (!mo_wipe) {
        if (!clear || mo_key == 0xFFFFFFFFu || mo_key == mo_page_key()) return 0;
        mo_wipe = 1; mo_wi = 0; mo_wt = now - MO_WIPE_MS;
    }
    if (now - mo_wt >= MO_WIPE_MS) {
        mo_wt = now;
        if (mo_wi < MO_WIPE_STEPS) mo_wipe_step(mo_wi++);
        else mo_wipe = 0;
    }
    return mo_wipe;
}

/* ---- the start-up bell: three rings go out from it, one every 450 ms, each living 1350 ms */
static void ui_splash_bell(uint32_t ms)
{
    uint32_t k;
    st_begin(40, 72);
    for (k = 0; k < 3u; k++) {
        uint32_t t0 = k * 450u, age;
        if (ms < t0) continue;
        age = ms - t0;
        if (age >= 1350u) continue;
        mo_circle(120, 32, 31 + (int32_t)(age * 100u / 1350u), mo_mix(C_ACC, C_BG, age * 256u / 1350u));
        if (age < 700u) mo_circle(120, 32, 32 + (int32_t)(age * 100u / 1350u), mo_mix(C_ACC, C_BG, age * 256u / 1350u));
    }
    gl_draw_s(GL_TONE, 88, 4, C_ACT, 4);
    st_end();
}

/* ---- the standby's shutter: 8 steps of 14 rows from top and bottom, then a thin line, then the standby page */
#define SB_STEPS 10u
#define SB_MS 40u
static void ui_standby_step(uint32_t i)         /* 1 to 10 */
{
    if (i <= 8u) {
        uint32_t t = i * 14u, y0 = i == 1u ? 0u : t - 15u;
        lcd_fill(0, y0, 240, t - y0, C_NIGHT);                       /* the top, with the last edge rubbed out */
        lcd_fill(0, 240u - t, 240, t - y0, C_NIGHT);                 /* the bottom */
        lcd_fill(20, t - 1u, 200, 1, C_ACC);
        lcd_fill(20, 240u - t, 200, 1, C_ACC);
    } else if (i == 9u) {
        lcd_fill(0, 112, 240, 16, C_NIGHT);
        lcd_fill(40, 119, 160, 2, C_ACC);
    } else {
        ui_standby();
    }
}

#endif
