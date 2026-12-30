/* SPDX-License-Identifier: GPL-3.0-only */
/* Two more pictures of what sounds now, for the TONE page (3.1.0; more motion in 3.2.0). Integers only, no 64-bit division, nothing from the chip.
 *
 *   WATERFALL  the live spectrum over time: the spectrum's own bars (8 octaves from 100 Hz, level over 66 dB) laid down one
 *              row at a time and scrolling away, 80 rows of 50 ms, so four seconds. A struck ring is a bright line that thins
 *              as its partials die; a chord is several lines side by side. ENV freezes it, as on the scope.
 *   ORBIT      a pitch wheel. One orbit for each octave (the outer is the highest) and round the orbit the pitch class, C at
 *              the top and a step of a semitone every 30 degrees. Each sounding partial is a dot where its pitch falls; the
 *              dot is larger and darker the louder it is, and it fades for about a second after the partial is gone. Partials
 *              of a bell that are not on a note of the scale fall between the labels, which is how an inharmonic ring looks.
 *
 * 3.2.0: the waterfall's older rows are dimmer (the picture fades as it scrolls away) and a strike is a small tick at both edges
 * of its row; the orbit has a slow arm that turns once in twelve seconds, and a struck ring sends a ripple out from its first
 * partial's place (setmotion.h keeps the ripples).
 *
 * What a picture reads is the voices' own partial data (rs_v), the way the spectrum and the sand do. The pictures' buffers
 * (about 10 KB) are in the pool, which is zero at boot, so they take nothing from the 96 KB of RAM. */
#ifndef SETLIVE_H
#define SETLIVE_H
#include <stdint.h>
#include "setviz.h"

/* ---- WATERFALL */
#define WF_W 224u                               /* columns (the spectrum's width) */
#define WF_H 80u                                /* rows: 50 ms each */
static uint8_t wf_rows[WF_H][WF_W / 2u] __attribute__((section(".pool")));   /* two 4-bit levels a byte; zero at boot */
static uint32_t wf_head, wf_ready, wf_last;
static uint16_t wf_pal[16] __attribute__((section(".pool")));
static uint8_t wf_mk[WF_H] __attribute__((section(".pool")));          /* 1: a ring was struck at this row */
static uint32_t wf_next;                        /* a ring was struck since the last row: the next row is marked */

static void wf_clear(void)
{
    uint32_t y, x;
    for (y = 0; y < WF_H; y++) { wf_mk[y] = 0; for (x = 0; x < WF_W / 2u; x++) wf_rows[y][x] = 0; }
    wf_head = 0;
    wf_next = 0;
    wf_ready = 1;
}
static void wf_palette(void)                    /* level 1..12 teal laid over paper, 13..15 on towards ink; 0 is nothing drawn */
{
    uint32_t i, l, t;
    wf_pal[0] = 0;
    for (i = 1; i < 16u; i++) {
        if (i <= 12u) {
            l = 28u + i * 18u;
            wf_pal[i] = VZ_PACK(VZ_MIX(VZ_TEAL_R, l), VZ_MIX(VZ_TEAL_G, l), VZ_MIX(VZ_TEAL_B, l));
        } else {
            t = i - 12u;                        /* 1, 2, 3 of 3 */
            wf_pal[i] = VZ_PACK(VZ_TEAL_R - (VZ_TEAL_R - VZ_INK) * t / 3u, VZ_TEAL_G - (VZ_TEAL_G - VZ_INK) * t / 3u,
                                VZ_TEAL_B - (VZ_TEAL_B - VZ_INK) * t / 3u);
        }
    }
}
/* the picture is on the screen now: a pause longer than a few frames (the view was not shown) starts it again, so the rows
 * never show a time that was not watched. A frozen picture keeps calling this, so it stays. */
static void wf_touch(uint32_t now_ms)
{
    if (!wf_ready || now_ms - wf_last > 400u) wf_clear();
    if (!wf_pal[15]) wf_palette();
    wf_last = now_ms;
}
/* one more row from a spectrum already read by vz_spec_voices */
static void wf_push(const vz_spec *s)
{
    uint32_t x;
    wf_head = (wf_head + 1u) % WF_H;
    wf_mk[wf_head] = (uint8_t)wf_next;
    wf_next = 0;
    for (x = 0; x + 1u < WF_W; x += 2u) {
        uint32_t a = ((uint32_t)s->cur[x] * 15u + 79u) / 80u;
        uint32_t b = ((uint32_t)s->cur[x + 1u] * 15u + 79u) / 80u;
        wf_rows[wf_head][x >> 1] = (uint8_t)(a | (b << 4));
    }
}
/* the brightness of a row as it ages (Q8, the newest 256, the oldest a little over half): the picture fades as it scrolls away */
static uint32_t wf_scale(uint32_t row) { return 256u - row * 11u / 8u; }
static uint32_t wf_marked(uint32_t row) { return wf_mk[(wf_head + WF_H - row) % WF_H]; }
/* the level (0..15) at a column of a row, the newest row being 0 */
static uint32_t wf_at(uint32_t row, uint32_t x)
{
    uint8_t v = wf_rows[(wf_head + WF_H - row) % WF_H][x >> 1];
    return (x & 1u) ? (uint32_t)(v >> 4) : (uint32_t)(v & 15u);
}

/* ---- ORBIT */
#define OB_B 96u                                /* steps round an orbit: eight to the semitone */
#define OB_O 8u                                 /* orbits: C2 to C10, one an octave */
#define OB_S 104                                /* the picture's box */
typedef struct { uint8_t c[OB_O][OB_B]; uint32_t rings, parts, level; } ob_t;
static ob_t ob_s __attribute__((section(".pool")));
static int16_t ob_sn[OB_B] __attribute__((section(".pool")));      /* sin and cos of each step, Q15 */
static int16_t ob_cs[OB_B] __attribute__((section(".pool")));
static uint32_t ob_ready;

static void ob_init(void)
{
    uint32_t o, b;
    for (b = 0; b < OB_B; b++) {                /* the whole circle is 2^32, 96 steps of 44739243 (the last step wraps by 32: exact enough) */
        uint32_t ph = b * 44739243u;
        ob_sn[b] = (int16_t)rs_sine(ph);
        ob_cs[b] = (int16_t)rs_sine(ph + 0x40000000u);
    }
    for (o = 0; o < OB_O; o++) for (b = 0; b < OB_B; b++) ob_s.c[o][b] = 0;
    ob_s.rings = ob_s.parts = ob_s.level = 0;
    ob_ready = 1;
}
static int32_t ob_radius(uint32_t o) { return 7 + (int32_t)(o * 5u); }          /* 7, 12, 17, 22, 27, 32, 37, 42 */

/* where a pitch (millihertz) falls: its orbit and its step round it */
static void ob_where(uint32_t mhz, uint32_t *orbit, uint32_t *bstep)
{
    int32_t lg = vz_log2(mhz) - vz_log2(16352u) + 341;              /* octaves above C0, Q16, and half a step so a note lands in its own */
    uint32_t oc;
    if (lg < 0) lg = 0;
    oc = (uint32_t)lg >> 16;
    oc = oc < 2u ? 0u : oc - 2u;
    if (oc >= OB_O) oc = OB_O - 1u;
    *orbit = oc;
    *bstep = (((uint32_t)lg & 0xFFFFu) * OB_B) >> 16;
}
/* one sounding partial: its pitch in millihertz and its amplitude in Q30 */
static void ob_add(ob_t *s, uint32_t mhz, uint32_t a)
{
    int32_t db, lv;
    uint32_t oc, bi;
    ob_where(mhz, &oc, &bi);
    db = vz_dbq8(vz_log2(a) - 30 * 65536);
    lv = ((db + 78 * 256) * 255) / (66 * 256);                       /* -78 dB to -12 dB, as the spectrum */
    if (lv < 1) lv = 1;
    if (lv > 255) lv = 255;
    if (s->c[oc][bi] < (uint8_t)lv) s->c[oc][bi] = (uint8_t)lv;
}
static void ob_step(ob_t *s)                    /* every 50 ms: what was there fades, what sounds is put back */
{
    uint32_t o, b, v, p, nr = 0, np = 0, amax = 0;
    if (!ob_ready) ob_init();
    for (o = 0; o < OB_O; o++)
        for (b = 0; b < OB_B; b++) {
            uint32_t c = s->c[o][b];
            if (c) { c = c - (c >> 3) - 1u; if ((int32_t)c < 0) c = 0; s->c[o][b] = (uint8_t)c; }
        }
    for (v = 0; v < RS_NV; v++) {
        uint32_t n = 0;
        if (!rs_v[v].live) continue;
        for (p = 0; p < RS_NP; p++) {
            uint32_t st = rs_v[v].step[p], a = rs_v[v].a[p];
            if (!st || a < RS_A_FLOOR) continue;
            ob_add(s, (uint32_t)(((uint64_t)st * 44100000u) >> 32), a);
            n++;
            if (a > amax) amax = a;
        }
        if (n) { nr++; np += n; }
    }
    s->rings = nr; s->parts = np; s->level = amax;
}
/* the dot of a level 1..255: its size in pixels (2 to 4), and its colour */
static uint32_t ob_size(uint32_t c) { return 2u + (c >= 90u) + (c >= 170u); }
static uint16_t ob_col(uint32_t c)
{
    uint32_t l;
    if (c >= 230u) return VZ_PACK(VZ_INK, VZ_INK, VZ_INK);
    l = 110u + c * 145u / 255u;
    return VZ_PACK(VZ_MIX(VZ_TEAL_R, l), VZ_MIX(VZ_TEAL_G, l), VZ_MIX(VZ_TEAL_B, l));
}

#endif
