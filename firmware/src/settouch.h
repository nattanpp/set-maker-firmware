/* SPDX-License-Identifier: GPL-3.0-only */
/* TOUCH and SCULPT (2.8): how a key is struck, and eight drawbars for the partials of every ring. Integers only (no float, no
 * 64-bit division), nothing of the platform: dinghy.c calls ts_block() from the audio interrupt and ts_speed_vel() from the key
 * scan, tests/touch_test.c runs them on a computer.
 *
 * The FM-1's keys are switches: they feel no velocity and no pressure. So touch is what a player can do on them.
 *   DYNAMICS  how fast you play: a key struck soon after the one before is loud and hard, one after a pause soft and dark
 *             (only the FM-1's own keys: a MIDI key or the SMK-37's brings its own velocity).
 *   HARDNESS  what a soft strike does: the higher a partial sits in pitch, the more a low velocity holds it back.
 *   BLOOM     the partials come in one after another, the loudest first (a bowed bell, with a held key).
 *   LIFE      no two strikes alike (level, decay and, above the pitch partial, a few cents of tuning).
 *   DRAWBARS  eight gains, one for each partial slot of a ring: the 1st is the ring's own pitch, the rest follow in the order the
 *             ring's data lists them, roughly the strongest first. Level 8 is the ring as measured, 0 mutes, 10 is 6 dB up. Live: a
 *             ringing bell changes as the bar moves.
 *   SLOPE     tilts the bars: positive lifts the weaker partials, negative lets the loudest stand alone.
 *   SWEEP     a spotlight over the partials (its place, how hard it lights, how wide); an LFO can move it.
 * Pitch stays the given: the drawbars and the spotlight move levels only, and life never tunes the pitch partial.
 * RAM: 16 bytes of settings and about 100 of state. All at their defaults, the sound is what 2.7 made, sample for sample. */
#ifndef SETTOUCH_H
#define SETTOUCH_H
#include <stdint.h>
#include "ringsynth.h"

typedef struct {
    uint8_t dyn, hard, bloom, life;             /* 0..7 each; 0 is off (every key as 100, nothing darkened, no bloom, no life) */
    uint8_t bar[8];                             /* the drawbars 0..10 (slot 0 the ring's pitch partial): 0 mute, 8 as measured (0 dB), 10 up 6 dB */
    int8_t slope;                               /* -8..8 */
    uint8_t sw_pos, sw_dep, sw_wid;             /* the spotlight: its place 0..28 (quarter partials), how hard 0..7, how wide 0..3 */
} ts_t;
enum { TS_ROWS = 16 };                          /* TOUCH's four rows (0..3), SCULPT's eight bars (4..11) and four macros (12..15) */
enum { TSR_DYN, TSR_HARD, TSR_BLOOM, TSR_LIFE, TSR_BAR0, TSR_BAR7 = TSR_BAR0 + 7, TSR_SLOPE, TSR_SWPOS, TSR_SWDEP, TSR_SWWID };

static void ts_defaults(ts_t *t)
{
    uint32_t i;
    for (i = 0; i < sizeof *t; i++) ((uint8_t *)t)[i] = 0;
    for (i = 0; i < 8u; i++) t->bar[i] = 8u;
    t->sw_pos = 8u; t->sw_dep = 0; t->sw_wid = 1u;
}
static void ts_check(ts_t *t)                   /* settings from flash that cannot be right become the defaults */
{
    uint32_t i, bad = t->dyn > 7u || t->hard > 7u || t->bloom > 7u || t->life > 7u || t->slope < -8 || t->slope > 8
                      || t->sw_pos > 28u || t->sw_dep > 7u || t->sw_wid > 3u;
    for (i = 0; i < 8u; i++) bad |= t->bar[i] > 10u;
    if (bad) ts_defaults(t);
}
static uint32_t ts_neutral(const ts_t *t)       /* nothing here changes the sound */
{
    uint32_t i, n = !t->dyn && !t->hard && !t->bloom && !t->life && !t->slope && !t->sw_dep;
    for (i = 0; i < 8u; i++) if (t->bar[i] != 8u) n = 0;
    return n;
}

/* a row changed by d steps; 1 if anything moved */
static uint32_t ts_adjust(ts_t *t, uint32_t row, int32_t d)
{
    int32_t lo = 0, hi, x, cur;
    uint8_t *u = 0;
    if (row >= TS_ROWS || !d) return 0;
    if (row == TSR_SLOPE) { cur = t->slope; lo = -8; hi = 8; }
    else {
        if (row == TSR_DYN) { u = &t->dyn; hi = 7; }
        else if (row == TSR_HARD) { u = &t->hard; hi = 7; }
        else if (row == TSR_BLOOM) { u = &t->bloom; hi = 7; }
        else if (row == TSR_LIFE) { u = &t->life; hi = 7; }
        else if (row >= TSR_BAR0 && row <= TSR_BAR7) { u = &t->bar[row - TSR_BAR0]; hi = 10; }
        else if (row == TSR_SWPOS) { u = &t->sw_pos; hi = 28; }
        else if (row == TSR_SWDEP) { u = &t->sw_dep; hi = 7; }
        else { u = &t->sw_wid; hi = 3; }
        cur = *u;
    }
    x = cur + d;
    x = x < lo ? lo : x > hi ? hi : x;
    if (x == cur) return 0;
    if (row == TSR_SLOPE) t->slope = (int8_t)x; else *u = (uint8_t)x;
    return 1;
}

/* ---- the drawbars' gains: 1 dB steps from -60 to +6, Q16 */
static const uint32_t TS_DB[67] = {
    66u, 74u, 83u, 93u, 104u, 117u, 131u, 147u, 165u, 185u,
    207u, 233u, 261u, 293u, 328u, 369u, 414u, 464u, 521u, 584u,
    655u, 735u, 825u, 926u, 1039u, 1165u, 1308u, 1467u, 1646u, 1847u,
    2072u, 2325u, 2609u, 2927u, 3285u, 3685u, 4135u, 4640u, 5206u, 5841u,
    6554u, 7353u, 8250u, 9257u, 10387u, 11654u, 13076u, 14672u, 16462u, 18471u,
    20724u, 23253u, 26090u, 29274u, 32846u, 36854u, 41350u, 46396u, 52057u, 58409u,
    65536u, 73533u, 82505u, 92572u, 103868u, 116541u, 130762u
};
static const int8_t TS_BAR_DB[11] = {-90, -30, -21, -15, -11, -8, -5, -3, 0, 3, 6};   /* a bar's level in dB (0 mutes) */
static uint32_t ts_gain(int32_t db)
{
    return db <= -60 ? 0u : TS_DB[(db > 6 ? 6 : db) + 60];
}

/* one partial's gain, Q16, for the settings and the sweep LFO's move (quarter partials): the bar, the slope and the spotlight */
static uint32_t ts_partial_gain(const ts_t *t, uint32_t p, int32_t lfo)
{
    int32_t db, d, hw, dep;
    if (t->bar[p & 7u] == 0u) return 0u;
    db = TS_BAR_DB[t->bar[p & 7u] % 11u] + ((int32_t)t->slope * (int32_t)p) / 4;
    dep = (int32_t)t->sw_dep * 3 / 2;
    if (dep) {
        int32_t pos = (int32_t)t->sw_pos + lfo;
        pos = pos < -8 ? -8 : pos > 36 ? 36 : pos;
        d = 4 * (int32_t)p - pos;
        d = d < 0 ? -d : d;
        hw = ((int32_t)t->sw_wid + 1) * 4;
        db += -dep + (d < hw ? (2 * dep * (hw - d)) / hw : 0);
    }
    return ts_gain(db);
}

/* once a block, from the audio interrupt: hand the drawbars to the voice (ringsynth.h glides to them) */
static void ts_block(const ts_t *t, int32_t lfo)
{
    uint32_t p;
    for (p = 0; p < RS_NP; p++) rs_mask_tgt[p] = ts_partial_gain(t, p, lfo);
}

/* ---- dynamics: the velocity of a key from how soon it follows the one before (ms). The table is the full range (dynamics 7):
 * 127 at a roll, 100 at a quarter of a second, 70 after a second; less dynamics narrows it toward 100. */
static const uint16_t TS_GAP[8] = {30, 60, 100, 160, 250, 400, 650, 1000};
static const uint8_t TS_VEL[8] = {127, 122, 115, 108, 100, 90, 80, 70};
#define TS_NAT_DYN 3u                           /* 3.9: with natural strikes on (full), the dynamics every key gets at least */
static const uint8_t TS_NAT_DYN_BY[3] = {0, 2, TS_NAT_DYN};     /* 3.10: by rs_nat: off, light, full */
static uint32_t ts_speed_vel(uint32_t gap_ms, uint32_t dyn)
{
    int32_t v7, i;
    if (rs_nat && dyn < TS_NAT_DYN_BY[rs_nl()]) dyn = TS_NAT_DYN_BY[rs_nl()];   /* natural: the speed of the hand always counts a little */
    if (!dyn) return 100u;
    if (gap_ms <= TS_GAP[0]) v7 = TS_VEL[0];
    else if (gap_ms >= TS_GAP[7]) v7 = TS_VEL[7];
    else {
        for (i = 1; gap_ms > TS_GAP[i]; i++) {}
        v7 = (int32_t)TS_VEL[i - 1] + ((int32_t)TS_VEL[i] - (int32_t)TS_VEL[i - 1]) * (int32_t)(gap_ms - TS_GAP[i - 1]) / (int32_t)(TS_GAP[i] - TS_GAP[i - 1]);
    }
    return (uint32_t)(100 + ((v7 - 100) * (int32_t)(dyn > 7u ? 7u : dyn)) / 7);
}
#endif
