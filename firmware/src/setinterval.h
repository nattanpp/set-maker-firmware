/* SPDX-License-Identifier: GPL-3.0-only */
/* The interval between two pitches, said the way a player says it: the octaves in it, and the simple ratio (3:2, 5:4, ...) if one
 * is within 12 cents. Pure arithmetic; the pitch map and the keyboard show it for a pinned ring, tests/chord_test.c checks it. */
#ifndef SETINTERVAL_H
#define SETINTERVAL_H
#include <stdint.h>

/* an interval in cents: the octaves in it, what is left, and the nearest simple ratio if one is within 12 cents ("3:2"), else 0:0 */
typedef struct { uint32_t oct, rem, num, den; } ch_iv;
static ch_iv ch_interval(int32_t cents)
{
    static const struct { uint16_t c, n, d; } R[] = {{0, 1, 1}, {112, 16, 15}, {204, 9, 8}, {316, 6, 5}, {386, 5, 4}, {498, 4, 3}, {583, 7, 5},
                                                     {702, 3, 2}, {814, 8, 5}, {884, 5, 3}, {1018, 9, 5}, {1088, 15, 8}, {1200, 2, 1}};
    ch_iv v;
    uint32_t a = (uint32_t)(cents < 0 ? -cents : cents), i, best = 0, bd = 0xFFFFu;
    v.oct = a / 1200u; v.rem = a % 1200u; v.num = v.den = 0;
    for (i = 0; i < sizeof R / sizeof R[0]; i++) {
        uint32_t d = v.rem > R[i].c ? v.rem - R[i].c : R[i].c - v.rem;
        if (d < bd) { bd = d; best = i; }
    }
    if (bd <= 12u) {
        v.num = R[best].n; v.den = R[best].d;
        if (v.den == 1u && v.num == 2u) { v.oct++; v.rem = 0; v.num = 1; v.den = 1; }   /* (a full octave is the next octave's unison) */
    }
    return v;
}

#endif
