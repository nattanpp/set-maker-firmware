/* SPDX-License-Identifier: GPL-3.0-only */
/* The scope and the tuner.
 *
 * The scope shows what leaves the instrument: the audio interrupt keeps the last 46 ms of the output, one sample in four
 * (four averaged, so the high partials do not fold back), and the main loop draws 20 ms of it, 20 times a second, starting
 * where the wave rises through zero. The interrupt only stores a number a sample; nothing else runs there.
 *
 * The tuner reads a ring's pitch against the way's target (Control and Correction have one) or, when the way has none,
 * against the nearest note of equal temperament. The pitch is the ring's own, as it sounds now: a Correction cut moves it,
 * and the tuner shows that. Cents come from the same integer logarithm as the ways (setlogic.h): no float, no 64-bit
 * division. */
#ifndef SETSCOPE_H
#define SETSCOPE_H
#include "setviz.h"
#include "setlogic.h"
#include "setlabel.h"

#define SC_N 512u                               /* stored samples: one in four of the output (11,025 a second), 46 ms */
#define SC_W 224u                               /* the trace's width in pixels: one stored sample a pixel, 20 ms */
#define SC_H 64                                 /* and its height */
#define SC_SPAN 448u                            /* the part of the store the trace reads (the newest block and the oldest are left alone) */

static int16_t sc_buf[SC_N];
static volatile uint32_t sc_wp;                 /* how many were stored */
static int32_t sc_acc;
static uint32_t sc_cnt;

/* from the audio interrupt, one call a sample (s: the output, -32767..32767) */
static inline void sc_push(int32_t s)
{
    sc_acc += s;
    if (++sc_cnt == 4u) {
        sc_buf[sc_wp & (SC_N - 1u)] = (int16_t)(sc_acc >> 2);
        sc_wp++;
        sc_acc = 0; sc_cnt = 0;
    }
}

typedef struct {
    int8_t y[SC_W];                             /* the trace, -29..29 (0 is the middle) */
    int32_t peak;                               /* the largest sample in what was read, 0..32767 */
    int32_t db;                                 /* that, in dB under full scale (0 or less); -99 for silence */
    uint8_t locked;                             /* the trace starts at a rising zero crossing */
} sc_trace_t;

static void sc_read(sc_trace_t *t)
{
    uint32_t w = sc_wp, base = w - SC_SPAN, i, start = 0, found = 0;
    int32_t pk = 0, q;
    for (i = 0; i < SC_SPAN; i++) {
        int32_t v = sc_buf[(base + i) & (SC_N - 1u)];
        if (v < 0) v = -v;
        if (v > pk) pk = v;
    }
    t->peak = pk;
    q = pk < 1 ? 1 : pk;
    q = vz_dbq8(vz_log2((uint32_t)q) - vz_log2(32767u));
    t->db = pk < 32 ? -99 : (q >= 0 ? (q + 128) >> 8 : -((-q + 128) >> 8));
    /* the trigger: a rising zero crossing that is followed by a real swing (a third of the peak within 16 samples), so a wiggle
     * on the way does not take it */
    for (i = 1; i < SC_SPAN - SC_W && !found && pk >= 32; i++) {
        int32_t a = sc_buf[(base + i - 1u) & (SC_N - 1u)], b = sc_buf[(base + i) & (SC_N - 1u)];
        if (a < 0 && b >= 0) {
            uint32_t j;
            for (j = 0; j < 16u; j++) if (sc_buf[(base + i + j) & (SC_N - 1u)] * 3 >= pk) { start = i; found = 1; break; }
        }
    }
    t->locked = (uint8_t)found;
    if (!found) start = SC_SPAN - SC_W;     /* no trigger (a sound only just struck, or one with no crossing): run free on the newest samples */
    for (i = 0; i < SC_W; i++) {
        int32_t v = sc_buf[(base + start + i) & (SC_N - 1u)];
        t->y[i] = pk < 32 ? 0 : (int8_t)(v * 29 / pk);
    }
}

/* ---- the tuner */
static const char *const TN_NAME[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};

static int32_t tn_rdiv(int32_t a, int32_t b)    /* a / b rounded to the nearest (b > 0) */
{
    return a >= 0 ? (a + b / 2) / b : -((-a + b / 2) / b);
}
static int32_t tn_cents(uint32_t a_mhz, uint32_t b_mhz)   /* how far a is above b, in whole cents */
{
    return tn_rdiv(sm_lg(a_mhz) - sm_lg(b_mhz), CQ);
}
/* the nearest note of equal temperament (A4 = 440 Hz): its number as a semitone count from A4, and the cents off it (-50..50) */
static void tn_note(uint32_t mhz, int32_t *semi, int32_t *cents)
{
    int32_t c = tn_cents(mhz, 440000u), n = tn_rdiv(c, 100);
    *semi = n;
    *cents = c - 100 * n;
}
static void tn_name(lb_t *b, int32_t semi)      /* "A3", "C#4" */
{
    int32_t midi = 69 + semi;
    if (midi < 0) midi = 0;
    lb_s(b, TN_NAME[midi % 12]);
    lb_u(b, (uint32_t)(midi / 12 - 1 < 0 ? 0 : midi / 12 - 1));
}
static void tn_signed(lb_t *b, int32_t v)       /* +14, -3, 0 */
{
    if (v > 0) lb_c(b, '+');
    else if (v < 0) { lb_c(b, '-'); v = -v; }
    lb_u(b, (uint32_t)v);
}

/* the ring that sounds loudest now, from the voices: its number, its pitch as it sounds (the first partial) and its level */
typedef struct { int32_t ring; uint32_t mhz, a; } tn_src;
static uint32_t tn_loudest(tn_src *o)
{
    uint32_t i, any = 0;
    o->ring = -1; o->mhz = 0; o->a = 0;
    for (i = 0; i < RS_NV; i++) {
        const rs_voice *v = &rs_v[i];
        uint32_t r = v->tag & 255u;
        if (!v->live || v->fade || r < 1u || r > RS_NRINGS || !v->a[0] || !v->step[0]) continue;
        if (!any || v->a[0] > o->a) {
            o->ring = (int32_t)r - 1; o->a = v->a[0];
            o->mhz = (uint32_t)(((uint64_t)v->step[0] * 44100000u) >> 32);
            any = 1;
        }
    }
    return any;
}

#endif
