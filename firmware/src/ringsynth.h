/* SPDX-License-Identifier: GPL-3.0-only */
/* The ring voice: a bell as a sum of up to 8 sine partials, each with its own decay, played from a table made by
 * tools/rings2c.py (firmware/gen/rings_data.h). Integers only (the chip has no FPU), no 64-bit division, no hardware:
 * dinghy.c uses it on the FM-1, tests/ringsynth_test.c uses it on a computer.
 *
 *   main loop                         audio interrupt (every 256 frames at 44.1 kHz)
 *   rs_post                  -- queue --> rs_audio(): events first, then one block of every voice
 *
 * Pitch is the given: a ring sounds at the pitch it was measured at (a Correction cut moves it by a ratio the event
 * carries), never transposed by a key. What is worked is the tone: how many partials are heard, how long they ring, how
 * loud, whether a let-go key damps it. Level, decay and the partials heard are captured when the ring starts.
 * Voices share a budget of partials (RS_PBUDGET): a new ring that does not fit takes the oldest voices' places, so the
 * audio interrupt's time is bounded whatever is played. Amplitude is kept in Q30 per partial and moved down once per block
 * by its loss (Q24), then ramped linearly across the block, so even a 30 s partial decays smoothly. */
#ifndef RINGSYNTH_H
#define RINGSYNTH_H
#include <stdint.h>
#include "rings_data.h"

#ifndef RS_NV
#define RS_NV 24u                               /* voices */
#endif
#ifndef RS_PBUDGET
#define RS_PBUDGET 64u                          /* partials sounding at once, all voices together (the most; see rs_budget) */
#endif
#define RS_BLOCK_MAX 256u                       /* frames in a block (the platform's) */
#define RS_QN 32u                               /* events the main loop can queue between two blocks */
#define RS_NYQ_INIT 1803886264u                 /* 0.42 x 2^32: a partial above this is not played */
#define RS_A_FLOOR 131072u                      /* Q30: under this (-78 dB) a partial counts as gone */

typedef struct {
    uint8_t type;                               /* 1 on, 2 off (by tag), 3 all off */
    uint8_t vel, ring, heard, dscale, damp, cut;
    uint16_t tag;                               /* who struck it: a key's ring + 1, or the track's number x 256 + the ring + 1 */
    uint32_t ratio;                             /* Q16: 65536 plays the ring as measured; a Correction cut moves it */
} rs_ev;

typedef struct {
    uint32_t step[RS_NP], ph[RS_NP], a[RS_NP], loss[RS_NP];
    uint32_t age;
    uint16_t tag;
    uint8_t live, released, fade, has_pend, damp, pc;
    rs_ev pend;
} rs_voice;

static volatile uint32_t rs_budget = RS_PBUDGET;   /* the budget in force: the app lowers it when a block takes too long */
static rs_voice rs_v[RS_NV];
static rs_ev rs_q[RS_QN];
static volatile uint32_t rs_qw, rs_qr;
static uint32_t rs_age;

/* the sine: a full cycle over 2^32 -> -32767..32767 (a refined parabola, ~0.1 %; the same as dinghy.c's) */
static int32_t rs_sine(uint32_t ph)
{
    int32_t x = (int32_t)ph >> 16, ax = x < 0 ? -x : x, y, ay;
    y = (x * (32768 - ax)) >> 13;
    ay = y < 0 ? -y : y;
    y += ((((y * ay) >> 15) - y) * 7373) >> 15;
    return y > 32767 ? 32767 : y < -32767 ? -32767 : y;
}

/* decay scale 0..4: the loss times 4, 2, 1, 1/2, 1/4 (a shorter or longer ring) */
static uint32_t rs_scale_loss(uint32_t loss, uint32_t ds)
{
    uint32_t l = ds == 0u ? loss << 2 : ds == 1u ? loss << 1 : ds == 2u ? loss : ds == 3u ? loss >> 1 : loss >> 2;
    return l < 1u ? 1u : l > 16777216u ? 16777216u : l;
}

/* a cut ring rings a little shorter: its partials' decay times are x (1 - 0.018 k), the loss 1 / that, Q16 */
static const uint32_t RS_CUTF[6] = {65536u, 66737u, 67984u, 69278u, 70620u, 72018u};

static uint32_t rs_need(const rs_ev *e)         /* how many partials this event will sound */
{
    const rs_ring *r = &RS_RINGS[e->ring < RS_NRINGS ? e->ring : 0u];
    uint32_t p, n = 0, np = e->heard < 1u ? 1u : e->heard > RS_NP ? RS_NP : e->heard;
    for (p = 0; p < np; p++)
        if (r->p[p].inc && (((uint64_t)r->p[p].inc * e->ratio) >> 16) < RS_NYQ_INIT) n++;
    return n;
}

static void rs_init_voice(rs_voice *v, const rs_ev *e)
{
    const rs_ring *r = &RS_RINGS[e->ring < RS_NRINGS ? e->ring : 0u];
    uint32_t p, np = e->heard < 1u ? 1u : e->heard > RS_NP ? RS_NP : e->heard, pc = 0;
    uint32_t vel = e->vel > 127u ? 127u : e->vel, cf = RS_CUTF[e->cut > 5u ? 5u : e->cut];
    for (p = 0; p < RS_NP; p++) {
        uint64_t st = ((uint64_t)r->p[p].inc * e->ratio) >> 16;    /* (64 bits: above the sample rate it would wrap round
                                                 * to a lower, aliased pitch if it were cut to 32 first) */
        uint32_t l = rs_scale_loss(r->p[p].loss, e->dscale);
        v->ph[p] = 0;
        v->step[p] = (p < np && r->p[p].inc && st < RS_NYQ_INIT) ? (uint32_t)st : 0u;
        v->a[p] = (p < np && v->step[p]) ? (((uint32_t)r->p[p].amp << 15) >> 7) * vel : 0u;   /* Q30 x velocity / 127 */
        if (v->a[p]) pc++;
        l = (uint32_t)(((uint64_t)l * cf) >> 16);
        v->loss[p] = l < 1u ? 1u : l > 16777216u ? 16777216u : l;
    }
    v->pc = (uint8_t)pc;
    v->tag = e->tag;
    v->damp = e->damp;
    v->released = 0;
    v->fade = 0;
    v->has_pend = 0;
    v->age = ++rs_age;
    v->live = 1;
}

static void rs_start(const rs_ev *e)
{
    uint32_t i, g, need = rs_need(e), total, oldest, pick = RS_NV, best = 0xFFFFFFFFu;
    for (i = 0; i < RS_NV; i++)                 /* the same ring again: the old one makes way */
        if (rs_v[i].live && !rs_v[i].fade && rs_v[i].tag == e->tag) { rs_v[i].fade = 1; rs_v[i].has_pend = 0; }
    for (g = 0; g < RS_NV; g++) {               /* too many partials for the budget: the oldest voices make way */
        uint32_t age_min = 0xFFFFFFFFu;
        total = 0; oldest = RS_NV;
        for (i = 0; i < RS_NV; i++)
            if (rs_v[i].live && !rs_v[i].fade) {
                total += rs_v[i].pc;
                if (rs_v[i].age < age_min) { age_min = rs_v[i].age; oldest = i; }
            }
        if (total + need <= rs_budget || oldest == RS_NV) break;
        rs_v[oldest].fade = 1; rs_v[oldest].has_pend = 0;
    }
    for (i = 0; i < RS_NV; i++)
        if (!rs_v[i].live) { rs_init_voice(&rs_v[i], e); return; }
    for (i = 0; i < RS_NV; i++) {               /* every voice is busy: a fading one, else the oldest, hands over */
        uint32_t score = rs_v[i].fade && !rs_v[i].has_pend ? rs_v[i].age : 0x7FFFFFFFu + rs_v[i].age;
        if (score < best) { best = score; pick = i; }
    }
    if (pick == RS_NV) return;
    rs_v[pick].pend = *e;                       /* the old one fades out over this block, the new one starts next */
    rs_v[pick].has_pend = 1;
    rs_v[pick].fade = 1;
}

static void rs_drain(void)
{
    while (rs_qr != rs_qw) {
        rs_ev e = rs_q[rs_qr % RS_QN];
        uint32_t i;
        rs_qr++;
        if (e.type == 1u) rs_start(&e);
        else if (e.type == 2u) {
            for (i = 0; i < RS_NV; i++)
                if (rs_v[i].live && rs_v[i].tag == e.tag && !rs_v[i].fade) rs_v[i].released = 1;
        } else if (e.type == 3u) {
            for (i = 0; i < RS_NV; i++)
                if (rs_v[i].live) { rs_v[i].fade = 1; rs_v[i].has_pend = 0; }
        }
    }
}

/* main loop: queue an event (the interrupt reads it at its next block; RS_QN deep, the oldest lost if it never runs) */
static void rs_post(uint32_t type, uint32_t tag, uint32_t vel, uint32_t ring, uint32_t ratio_q16, uint32_t heard,
                    uint32_t dscale, uint32_t damp, uint32_t cut)
{
    rs_ev *e = &rs_q[rs_qw % RS_QN];
    e->type = (uint8_t)type; e->tag = (uint16_t)tag; e->vel = (uint8_t)vel; e->ring = (uint8_t)ring;
    e->heard = (uint8_t)heard; e->dscale = (uint8_t)dscale; e->damp = (uint8_t)damp; e->cut = (uint8_t)cut;
    e->ratio = ratio_q16;
#ifdef RING_PUBLISH
    RING_PUBLISH();                             /* (the compiler may not move the stores above past the counter) */
#endif
    rs_qw = rs_qw + 1u;                         /* (after the fields: the interrupt sees whole events) */
}

static uint32_t rs_alive(void)                  /* bit v: voice v still rings (for a "quiet" test) */
{
    uint32_t i, m = 0;
    for (i = 0; i < RS_NV; i++)
        if (rs_v[i].live) m |= 1u << i;
    return m;
}

static uint32_t rs_partials(void)               /* partials sounding now (for the screen) */
{
    uint32_t i, n = 0;
    for (i = 0; i < RS_NV; i++)
        if (rs_v[i].live && !rs_v[i].fade) n += rs_v[i].pc;
    return n;
}

/* One block, from the audio interrupt: add the voices to mix[0..n-1] (mono, Q15 at full scale; no clipping here). */
static void rs_audio(int32_t *mix, uint32_t n)
{
    uint32_t vi, p, i;
    if (n > RS_BLOCK_MAX) n = RS_BLOCK_MAX;
    rs_drain();
    for (vi = 0; vi < RS_NV; vi++) {
        rs_voice *v = &rs_v[vi];
        uint32_t any = 0, pc = 0;
        if (!v->live) continue;
        for (p = 0; p < RS_NP; p++) {
            uint32_t a0 = v->a[p], a1;
            if (!a0) continue;
            if (v->fade) a1 = 0;
            else {
                uint32_t le = v->loss[p];
                if (v->released && v->damp) {   /* a key let go damps the bell: ~0.2 s */
                    le = (le << 2) + 524288u;
                    if (le > 16777216u) le = 16777216u;
                }
                a1 = a0 - (uint32_t)(((uint64_t)a0 * le) >> 24);
            }
            if (n) {
                int32_t cur = (int32_t)a0, da = ((int32_t)a1 - (int32_t)a0) / (int32_t)n;
                uint32_t ph = v->ph[p], st = v->step[p];
                for (i = 0; i < n; i++) {
                    ph += st;
                    mix[i] += (rs_sine(ph) * (cur >> 15)) >> 15;
                    cur += da;
                }
                v->ph[p] = ph;
            }
            v->a[p] = a1;
            if (a1 >= RS_A_FLOOR) { any = 1; pc++; }
        }
        v->pc = (uint8_t)pc;
        if (v->fade) {
            v->live = 0;
            v->fade = 0;
            if (v->has_pend) rs_init_voice(v, &v->pend);
        } else if (!any) {
            v->live = 0;
        }
    }
}
#endif
