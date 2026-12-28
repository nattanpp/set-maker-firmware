/* SPDX-License-Identifier: GPL-3.0-only */
/* The beat between two rings: what a bell maker hears when two bells do not quite agree. Two partials a few hertz apart
 * swell and fade together at the difference of their pitches. A ring has eight partials, so two rings have 64 pairs; the
 * beat that is heard is that of the loudest pair that lies within BT_MAX_MHZ of each other (loudest: the product of the
 * two amplitudes, each partial at least an eighth as loud as its ring's loudest). Integers only; the pitch map and the
 * keyboard show it for a pinned ring, tests/beat_test.c checks it against a floating-point calculation of the same rule.
 * Include after rings_data.h. */
#ifndef SETBEAT_H
#define SETBEAT_H
#include <stdint.h>

#define BT_MAX_MHZ 20000u                       /* a difference of more than 20 Hz is a rough sound, not a beat */
#define BT_NYQ_MHZ 20000000u                    /* (partials above 20 kHz are not counted) */

/* a partial's pitch in millihertz when its ring is played at ratio r (Q16: 65536 as measured; a Correction cut moves it) */
static uint32_t bt_part_mhz(uint32_t inc, uint32_t r)
{
    uint64_t step = ((uint64_t)inc * r) >> 16;
    return (uint32_t)((step * 44100000u) >> 32);
}

/* 1 and the beat in millihertz if the two rings beat; 0 if no pair of their partials lies within BT_MAX_MHZ.
 * A ring against itself, or two rings with a partial in common, give 0 mHz (a beat too slow to hear). */
static int bt_beat(const rs_ring *a, uint32_t ra, const rs_ring *b, uint32_t rb, uint32_t *mhz)
{
    uint32_t fa[RS_NP], fb[RS_NP], ma = 0, mb = 0, i, j, best = 0, bd = 0;
    int found = 0;
    for (i = 0; i < RS_NP; i++) {
        if (a->p[i].amp > ma) ma = a->p[i].amp;
        if (b->p[i].amp > mb) mb = b->p[i].amp;
        fa[i] = a->p[i].inc ? bt_part_mhz(a->p[i].inc, ra) : 0u;
        fb[i] = b->p[i].inc ? bt_part_mhz(b->p[i].inc, rb) : 0u;
    }
    for (i = 0; i < RS_NP; i++) {
        if (!fa[i] || fa[i] >= BT_NYQ_MHZ || (uint32_t)a->p[i].amp * 8u < ma) continue;
        for (j = 0; j < RS_NP; j++) {
            uint32_t d, pr;
            if (!fb[j] || fb[j] >= BT_NYQ_MHZ || (uint32_t)b->p[j].amp * 8u < mb) continue;
            d = fa[i] > fb[j] ? fa[i] - fb[j] : fb[j] - fa[i];
            if (d > BT_MAX_MHZ) continue;
            pr = (uint32_t)a->p[i].amp * (uint32_t)b->p[j].amp;
            if (!found || pr > best || (pr == best && d < bd)) { found = 1; best = pr; bd = d; }
        }
    }
    if (found) *mhz = bd;
    return found;
}

#endif
