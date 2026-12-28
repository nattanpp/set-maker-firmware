/* SPDX-License-Identifier: GPL-3.0-only */
/* The four ways of making a set, as Set-maker's site makes them, in integers only (the chip has no FPU, no libgcc, no
 * 64-bit division). Everything here is a port of the site's own functions, checked against them on 400+ settings by
 * tests/setlogic_check.py:
 *
 *   Control     keep the rings whose pitch is within a tolerance of a target; leave out the rest, untouched
 *   Correction  leave extra: each ring in range of the target can be cut, one way, up to 5 times; a ring cut past the
 *               tolerance is lost; the set is what is not lost
 *   Gathering   draw a boundary (origin, register, ring length, overtones, section); keep what falls inside
 *   Ordering    keep everything that passes the filters, in a ladder; duplicates and gaps are what the order carries
 *
 * Pitch is held in millihertz, as the site has it. Cents are Q12 (1 cent = 4096): a pitch becomes cents with sm_lg()
 * (a 1025 entry table, error under 0.0003 cent) and a cut becomes a pitch with sm_shift_mhz(). The functions only read
 * the ring table (gen/rings_data.h), so this file builds on a computer as it does on the chip. */
#ifndef SETLOGIC_H
#define SETLOGIC_H
#include <stdint.h>
#include "rings_data.h"
#include "sm_tables.h"

#define SM_N RS_NRINGS
#define CQ 4096                                 /* one cent, Q12 */
#define SM_OCT_CQ 4915200                       /* one octave, Q12 cents */
enum { WAY_CONTROL, WAY_CORRECTION, WAY_GATHERING, WAY_ORDERING, WAYS };

/* ---- the settings of each way */
typedef struct { uint32_t target_mhz; uint16_t tol; } sm_ctl_t;                         /* tol 0..300 cents */
typedef struct { uint32_t target_mhz; uint16_t tol, range; uint8_t cut[SM_N]; } sm_cor_t; /* tol 5..200, range 40..400 */
typedef struct { uint8_t layers, reg, dec, ovt, sec; } sm_gat_t;                        /* chip masks (see sm_gathering) */
typedef struct { uint8_t sort_by, desc, origin, reg, dec, scale, dup, max_idx; uint16_t width, gap; } sm_ord_t;
typedef struct { sm_ctl_t ctl; sm_cor_t cor; sm_gat_t gat; sm_ord_t ord; } sm_all_t;

/* ---- what a way made */
typedef struct {
    uint8_t set[SM_N], tray[SM_N];              /* ring numbers, in the order the site lists them */
    uint8_t set_cut[SM_N], tray_cut[SM_N];      /* Correction: how many cuts a member has taken (0 for the other ways) */
    int32_t set_off[SM_N], tray_off[SM_N];      /* Control, Correction: each member's cents from the target, Q12 (cut pitch for a cut ring) */
    uint16_t nset, ntray;
    int16_t spread;                             /* Gathering, Control, Correction: the set's span in cents (Fe) */
    uint16_t ngaps, ncuts, nlost, nband;        /* Ordering: gaps. Correction: cuts taken, rings lost, rings in tune */
    uint8_t all_band, any_cut, max_cut, way;
    uint32_t gap_cents_sum;                     /* (for the tests) */
} sm_res;

/* Correction's per-ring detail (what the next "cut all" needs) */
typedef struct { uint8_t ring, cut, lost, within; int32_t signed_q; } sm_ent;
typedef struct { sm_ent e[SM_N]; uint16_t n; } sm_ents;

static int32_t sm_rlg[SM_N];                    /* each ring's pitch in Q12 cents (log2 x 1200 x 4096) */

/* ---- numbers */
static uint32_t sm_clz(uint32_t x)
{
    uint32_t n = 0;
    if (!x) return 32;
    if (!(x & 0xFFFF0000u)) { n += 16; x <<= 16; }
    if (!(x & 0xFF000000u)) { n += 8; x <<= 8; }
    if (!(x & 0xF0000000u)) { n += 4; x <<= 4; }
    if (!(x & 0xC0000000u)) { n += 2; x <<= 2; }
    if (!(x & 0x80000000u)) n += 1;
    return n;
}

/* 1200 x 4096 x log2(x), x a pitch in millihertz (any x >= 1) */
static int32_t sm_lg(uint32_t x)
{
    uint32_t e, m, idx, fr, l;
    if (!x) return 0;
    e = 31u - sm_clz(x);
    m = x << (31u - e);                         /* 1.xxx in Q31 */
    idx = (m >> 21) & 1023u;
    fr = (m >> 1) & 0xFFFFFu;                   /* the next 20 bits: where between two table entries */
    l = SM_L2[idx] + (uint32_t)(((uint64_t)(SM_L2[idx + 1u] - SM_L2[idx]) * fr) >> 20);
    return (int32_t)(e * (uint32_t)SM_OCT_CQ + (uint32_t)(((uint64_t)l * (uint32_t)SM_OCT_CQ) >> 28));
}

/* a * b / c, rounded (the product in 64 bits, the division bit by bit: no libgcc) */
static uint32_t sm_mdiv(uint32_t a, uint32_t b, uint32_t c)
{
    uint64_t n = (uint64_t)a * b + (c >> 1);
    uint32_t q = 0, r = 0;
    int i;
    for (i = 63; i >= 0; i--) {
        r = (r << 1) | (uint32_t)((n >> i) & 1u);
        q <<= 1;
        if (r >= c) { r -= c; q |= 1u; }
    }
    return q;
}

/* x millihertz moved by c (Q12 cents), in 1/16 millihertz */
static uint32_t sm_shift16(uint32_t mhz, int32_t c)
{
    int32_t oct = c / SM_OCT_CQ, rem = c % SM_OCT_CQ;
    uint32_t f30, idx, fr, E;
    uint64_t P;
    if (rem < 0) { rem += SM_OCT_CQ; oct--; }
    f30 = (uint32_t)(((uint64_t)(uint32_t)rem * 938249922369ull) >> 32);   /* rem / 4915200 octave, Q30 (2^62 / 4915200) */
    idx = f30 >> 20; fr = f30 & 0xFFFFFu;
    E = SM_E2[idx] + (uint32_t)(((uint64_t)(SM_E2[idx + 1u] - SM_E2[idx]) * fr + (1u << 19)) >> 20);   /* 2^frac, Q28 */
    E -= (uint32_t)((((uint64_t)E * 984u) >> 32) * (((uint64_t)fr * ((1u << 20) - fr)) >> 20) >> 20);   /* (the chord lies above the curve) */
    P = (uint64_t)mhz * E;                      /* mHz x 2^28 */
    if (oct >= 0) P <<= (uint32_t)oct; else P >>= (uint32_t)(-oct);
    return (uint32_t)(P >> 24);
}

/* the pitch a cut makes of a ring, as the site rounds it: to 0.01 Hz, never under 20 Hz */
static uint32_t sm_shift_mhz(uint32_t mhz, int32_t c)
{
    uint32_t q = sm_shift16(mhz, c), chz = (q + 80u) / 160u;
    return chz < 2000u ? 20000u : chz * 10u;
}

static uint32_t sm_isqrt64(uint64_t n)          /* floor(sqrt(n)), bit by bit */
{
    uint64_t r = 0, b = (uint64_t)1 << 62;
    while (b > n) b >>= 2;
    while (b) {
        if (n >= r + b) { n -= r + b; r = (r >> 1) + b; } else r >>= 1;
        b >>= 2;
    }
    return (uint32_t)r;
}

static int32_t sm_abs(int32_t v) { return v < 0 ? -v : v; }
static int32_t sm_round_c(int32_t q) { return (q + CQ / 2) >> 12; }   /* Math.round of a Q12 cents value (half up) */

static void sm_init(void)
{
    uint32_t i;
    for (i = 0; i < SM_N; i++) sm_rlg[i] = sm_lg(RS_RINGS[i].mhz);
}

/* ---- the way a ring is sorted into the site's classes */
static uint32_t sm_class_reg(uint32_t i)        /* 0 low <600 Hz, 1 mid, 2 high <1800, 3 very high */
{
    uint32_t m = RS_RINGS[i].mhz;
    return m < 600000u ? 0u : m < 1200000u ? 1u : m < 1800000u ? 2u : 3u;
}
static uint32_t sm_class_dec(uint32_t i)        /* 0 short <3.5 s, 1 medium <8, 2 long */
{
    uint32_t d = RS_RINGS[i].decay_cs;
    return d < 350u ? 0u : d < 800u ? 1u : 2u;
}
static uint32_t sm_class_ovt(uint32_t i)        /* 0 simple <20 partials, 1 layered <40, 2 rich */
{
    uint32_t t = RS_RINGS[i].total;
    return t < 20u ? 0u : t < 40u ? 1u : 2u;
}
static int32_t sm_class_sec(uint32_t i)         /* 0 bass <15, 1 tenor <30, 2 alto <45, 3 treble; -1 none */
{
    uint32_t b = RS_RINGS[i].bell;
    return b == 255u ? -1 : b < 15u ? 0 : b < 30u ? 1 : b < 45u ? 2 : 3;
}
static int sm_synth(uint32_t i) { return RS_RINGS[i].flags & 1u; }

/* the set's span in cents: the site's Fe (rounded) */
static int32_t sm_span(const uint8_t *ix, uint32_t n)
{
    uint32_t k;
    int32_t lo, hi;
    if (n < 2u) return 0;
    lo = hi = sm_rlg[ix[0]];
    for (k = 1; k < n; k++) {
        if (sm_rlg[ix[k]] < lo) lo = sm_rlg[ix[k]];
        if (sm_rlg[ix[k]] > hi) hi = sm_rlg[ix[k]];
    }
    return sm_round_c(hi - lo);
}

static void sm_res_clear(sm_res *R, uint32_t way)
{
    uint32_t i;
    for (i = 0; i < sizeof *R; i++) ((uint8_t *)R)[i] = 0;
    R->way = (uint8_t)way;
}
static void sm_add_set(sm_res *R, uint32_t i, uint32_t cut, int32_t off)
{
    R->set[R->nset] = (uint8_t)i; R->set_cut[R->nset] = (uint8_t)cut;
    R->set_off[R->nset++] = off;
}
static void sm_add_tray(sm_res *R, uint32_t i, uint32_t cut, int32_t off)
{
    R->tray[R->ntray] = (uint8_t)i; R->tray_cut[R->ntray] = (uint8_t)cut;
    R->tray_off[R->ntray++] = off;
}

/* ---- Control: |cents from the target| <= tolerance */
static void sm_control(const sm_ctl_t *s, sm_res *R)
{
    int32_t t = sm_lg(s->target_mhz), tol = (int32_t)s->tol * CQ;
    uint32_t i;
    sm_res_clear(R, WAY_CONTROL);
    for (i = 0; i < SM_N; i++) {
        if (sm_abs(sm_rlg[i] - t) <= tol) sm_add_set(R, i, 0, sm_rlg[i] - t); else sm_add_tray(R, i, 0, sm_rlg[i] - t);
    }
    R->spread = (int16_t)sm_span(R->set, R->nset);
}

/* the default target: the ring pitch with the most neighbours within the tolerance (ties: the lower mean offset, then
 * the lower pitch), the site's Dt */
static uint32_t sm_default_target(uint32_t tol)
{
    uint32_t best = RS_RINGS[0].mhz, i, j;
    int32_t bn = -1, bs = 0, t = (int32_t)tol * CQ;
    for (i = 0; i < SM_N; i++) {
        int32_t n = 0, sum = 0, cmp;
        for (j = 0; j < SM_N; j++) {
            int32_t d = sm_abs(sm_rlg[j] - sm_rlg[i]);
            if (d <= t) { n++; sum += d; }
        }
        if (bn < 0) cmp = 1;                    /* (the site starts at the first ring with count -1 and mean infinity) */
        else if (n != bn) cmp = n > bn ? 1 : 0;
        else {                                  /* equal counts: the lower mean offset (sum / n), then the lower pitch */
            int64_t a = (int64_t)sum * bn, b = (int64_t)bs * n;
            cmp = a < b ? 1 : a > b ? 0 : (RS_RINGS[i].mhz < best ? 1 : 0);
        }
        if (cmp) { bn = n; bs = sum; best = RS_RINGS[i].mhz; }
    }
    return best;
}

/* ---- Correction: the five cuts of a ring (the site's We), in Q12 cents, each cut larger than the last, all one way */
static int sm_series(uint32_t h, int32_t r, uint32_t tol, int32_t p[6])
{
    uint32_t s8 = h & 255u, c8 = (h >> 8) & 255u, l8 = (h >> 16) & 255u;
    int32_t o = sm_abs(r), a, u = (int32_t)(tol < 1u ? 1u : tol) * CQ, d = o + u, f[6], n, e, k;
    a = o < CQ / 2 ? ((h & 1u) == 0u ? 1 : -1) : (r >= 0 ? 1 : -1);
    f[0] = 0;
    if (o <= u) {                               /* already inside the tolerance */
        int32_t t = (int32_t)sm_mdiv((uint32_t)d, 72u, 100u);
        e = s8 < 51u ? 1 : s8 < 141u ? 2 : s8 < 217u ? 3 : 4;
        if (t < CQ) t = CQ;
        for (n = 1; n <= 5; n++) {
            if (n < e) f[n] = (int32_t)sm_mdiv((uint32_t)t, (uint32_t)n, (uint32_t)e);
            else f[n] = d + 10 * CQ + (int32_t)sm_mdiv(c8, 14u * CQ, 255u)
                        + (n - e) * (14 * CQ + (int32_t)sm_mdiv(l8, 8u * CQ, 255u));
        }
    } else {                                    /* outside: the cuts walk it toward the band, some overshoot */
        int32_t tc, nn, rr, last, a2;
        if (o * 10 <= u * 22) e = s8 < 159u ? 1 : 2;
        else if (o * 10 <= u * 45) e = s8 < 166u ? 2 : 3;
        else e = s8 < 57u ? 2 : s8 < 204u ? 3 : 4;
        tc = c8 < 108u ? 0 : c8 < 204u ? 1 : 2;
        nn = e + 1 + tc;
        rr = o - u;
        if (rr < CQ / 2) rr = CQ / 2;
        last = nn - 1 < 5 ? nn - 1 : 5;
        a2 = last - e + 1;
        for (k = 1; k <= 5; k++) {
            if (k < e) {
                f[k] = (int32_t)sm_mdiv(sm_mdiv((uint32_t)rr, (uint32_t)k, (uint32_t)e), 82u * 255u + 12u * l8, 25500u);
            } else if (k <= last) {
                if (a2 == 1) {
                    int32_t m = (int32_t)sm_mdiv((uint32_t)u, 35u, 100u), dl;
                    if (m > 4 * CQ) m = 4 * CQ;
                    dl = (int32_t)sm_mdiv((uint32_t)sm_abs(2 * (int32_t)l8 - 255), (uint32_t)m, 510u);
                    f[k] = (int32_t)l8 * 2 >= 255 ? o + dl : o - dl;
                } else {
                    int32_t lo = o - (int32_t)sm_mdiv((uint32_t)u, 38u, 100u), hi = o + (int32_t)sm_mdiv((uint32_t)u, 58u, 100u);
                    f[k] = lo + (int32_t)sm_mdiv((uint32_t)(k - e), (uint32_t)(hi - lo), (uint32_t)(a2 - 1));
                }
            } else {
                f[k] = d + 11 * CQ + (int32_t)sm_mdiv(l8, 13u * CQ, 255u)
                       + (k - nn) * (15 * CQ + (int32_t)sm_mdiv(c8, 9u * CQ, 255u));
            }
        }
    }
    for (k = 0; k <= 5; k++) p[k] = a * f[k];
    for (k = 1; k <= 5; k++) {                  /* each cut at least 1.5 cents past the last, in the same direction */
        if (a == 1 && p[k] <= p[k - 1]) p[k] = p[k - 1] + 6144;
        else if (a == -1 && p[k] >= p[k - 1]) p[k] = p[k - 1] - 6144;
    }
    return a;
}

/* Correction: who is in range, what each cut did, who was lost. ents (if given) gets the per-ring detail. */
static void sm_correction(const sm_cor_t *s, sm_res *R, sm_ents *ents)
{
    int32_t t = sm_lg(s->target_mhz), tol = (int32_t)s->tol * CQ, rng = (int32_t)s->range * CQ;
    uint32_t i, k;
    int32_t lo = 0, hi = 0;
    sm_res_clear(R, WAY_CORRECTION);
    if (ents) ents->n = 0;
    for (i = 0; i < SM_N; i++) {
        int32_t p[6], dir, cur, sq;
        uint32_t l, lost_at = 0, cur_mhz = RS_RINGS[i].mhz;
        int lost, within;
        if (sm_abs(sm_rlg[i] - t) > rng) { sm_add_tray(R, i, 0, sm_rlg[i] - t); continue; }
        dir = sm_series(RS_RINGS[i].idhash, t - sm_rlg[i], s->tol, p);
        l = s->cut[i] > 5u ? 5u : s->cut[i];
        for (k = 1; k <= l && !lost_at; k++) {  /* the first cut that leaves the band the wrong way loses the ring */
            int32_t n = sm_lg(sm_shift_mhz(RS_RINGS[i].mhz, p[k])) - t;
            if ((dir == 1 && n > tol) || (dir == -1 && n < -tol)) lost_at = k;
        }
        if (l) cur_mhz = sm_shift_mhz(RS_RINGS[i].mhz, p[l]);
        cur = sm_lg(cur_mhz);
        sq = cur - t;
        lost = lost_at != 0;
        within = !lost && sm_abs(sq) <= tol;
        if (ents) {
            sm_ent *e = &ents->e[ents->n++];
            e->ring = (uint8_t)i; e->cut = (uint8_t)l; e->lost = (uint8_t)lost; e->within = (uint8_t)within; e->signed_q = sq;
        }
        R->ncuts = (uint16_t)(R->ncuts + l);
        if (l > R->max_cut) R->max_cut = (uint8_t)l;
        if (lost) { R->nlost++; sm_add_tray(R, i, l, sq); }
        else {
            if (within) R->nband++;
            if (!R->nset || cur < lo) lo = cur;
            if (!R->nset || cur > hi) hi = cur;
            sm_add_set(R, i, l, sq);
        }
    }
    R->any_cut = R->ncuts > 0u;
    R->all_band = R->nset > 0u && R->nband == R->nset;
    R->spread = (int16_t)(R->nset < 2u ? 0 : sm_round_c(hi - lo));   /* (the cut pitches, not the originals) */
}

/* "cut all": one more cut for the rings still out of tune (or for every ring still standing if none is), the site's Ge */
static void sm_cut_all(sm_cor_t *s, const sm_ents *en)
{
    uint32_t k, any_out = 0, any = 0;
    for (k = 0; k < en->n; k++) {
        const sm_ent *e = &en->e[k];
        if (!e->lost && e->cut < 5u) { any = 1; if (!e->within) any_out = 1; }
    }
    if (!any) return;
    for (k = 0; k < en->n; k++) {
        const sm_ent *e = &en->e[k];
        if (e->lost || e->cut >= 5u) continue;
        if (any_out && e->within) continue;
        s->cut[e->ring] = (uint8_t)(e->cut + 1u);
    }
}

/* the default: the tightest window of a fifth of the rings, its geometric middle as the target, the range just wide
 * enough for it, the default tolerance, and one "cut all" (the site's Ot, with Ve) */
static void sm_default_correction(sm_cor_t *s)
{
    uint8_t ix[SM_N];
    uint32_t i, j, w = (SM_N + 4u) / 5u, best = 0;
    int32_t bestspan = 0x7FFFFFFF, span;
    uint64_t prod;
    sm_ents en;
    sm_res R;
    for (i = 0; i < SM_N; i++) ix[i] = (uint8_t)i;
    for (i = 1; i < SM_N; i++) {                /* (stable, by pitch) */
        uint8_t v = ix[i];
        for (j = i; j > 0 && RS_RINGS[ix[j - 1]].mhz > RS_RINGS[v].mhz; j--) ix[j] = ix[j - 1];
        ix[j] = v;
    }
    for (i = 0; i + w <= SM_N; i++) {
        span = sm_rlg[ix[i + w - 1]] - sm_rlg[ix[i]];
        if (span < bestspan) { bestspan = span; best = i; }
    }
    prod = (uint64_t)RS_RINGS[ix[best]].mhz * RS_RINGS[ix[best + w - 1]].mhz;
    s->target_mhz = ((sm_isqrt64(prod) + 5u) / 10u) * 10u;
    {
        int32_t half10 = (bestspan + 81919) / 81920 * 10;   /* ceil((span / 2) / 10) * 10 */
        s->range = (uint16_t)(half10 < 40 ? 40 : half10 > 400 ? 400 : half10);
    }
    s->tol = 15;
    for (i = 0; i < SM_N; i++) s->cut[i] = 0;
    sm_correction(s, &R, &en);
    sm_cut_all(s, &en);
}

/* ---- Gathering: chips are masks; a ring passes when it passes every category that has a chip on (or when none has) */
#define GAT_SET 1u
#define GAT_SYN 2u
static void sm_gathering(const sm_gat_t *s, sm_res *R)
{
    uint32_t i, any = s->layers | s->reg | s->dec | s->ovt | s->sec;
    sm_res_clear(R, WAY_GATHERING);
    for (i = 0; i < SM_N; i++) {
        int ok = 0;                             /* (no chip on, no boundary: the site keeps nothing) */
        if (any) {
            int32_t sec = sm_class_sec(i);
            ok = (!s->layers || (s->layers >> (sm_synth(i) ? 1u : 0u) & 1u))
              && (!s->reg || (s->reg >> sm_class_reg(i) & 1u))
              && (!s->dec || (s->dec >> sm_class_dec(i) & 1u))
              && (!s->ovt || (s->ovt >> sm_class_ovt(i) & 1u))
              && (!s->sec || (sec >= 0 && (s->sec >> sec & 1u)));
        }
        if (ok) sm_add_set(R, i, 0, 0); else sm_add_tray(R, i, 0, 0);
    }
    R->spread = (int16_t)sm_span(R->set, R->nset);
}

/* ---- Ordering */
static int sm_scale_ok(uint32_t mhz, uint32_t mode)   /* 0 all, 1 major, 2 pentatonic, 3 whole tone: within 38 cents of A440's 12-tone grid */
{
    static const uint16_t PC[4] = {0xFFFu, 0xAB5u, 0x295u, 0x555u};   /* bit n: pitch class n (C = 0) */
    int32_t c, s, pc;
    if (mode == 0u) return 1;
    c = sm_lg(mhz) - sm_lg(440000u);
    s = (c + 204800) / 409600;
    if (c + 204800 < 0 && (c + 204800) % 409600) s--;           /* floor: the nearest semitone to A */
    if (sm_abs(c - s * 409600) > 38 * CQ) return 0;
    pc = ((69 + s) % 12 + 12) % 12;
    return (PC[mode] >> pc) & 1;
}

/* order of two anchors: negative if a goes first (the site's comparator, times its direction) */
static int sm_ord_cmp(const sm_ord_t *s, uint32_t a, uint32_t b)
{
    int32_t h = s->desc ? -1 : 1, v;
    const rs_ring *x = &RS_RINGS[a], *y = &RS_RINGS[b];
    if (s->sort_by == 1u) {
        if (x->decay_cs == y->decay_cs) v = x->mhz < y->mhz ? -1 : x->mhz > y->mhz ? 1 : 0;
        else v = x->decay_cs < y->decay_cs ? -1 : 1;
    } else if (s->sort_by == 2u) {
        if (x->total == y->total) v = x->mhz < y->mhz ? -1 : x->mhz > y->mhz ? 1 : 0;
        else v = x->total < y->total ? -1 : 1;
    } else {
        if (x->mhz == y->mhz) v = x->decay_cs > y->decay_cs ? -1 : x->decay_cs < y->decay_cs ? 1 : 0;   /* (t - e) * h */
        else v = x->mhz < y->mhz ? -1 : 1;
    }
    return v * h;
}

static void sm_ordering(const sm_ord_t *s, sm_res *R)
{
    static const uint8_t MAXN[5] = {0, 8, 12, 20, 40};
    uint8_t f[SM_N], anc[SM_N], ord[SM_N], gs[SM_N + 1];
    uint32_t i, j, nf = 0, ng = 0, mx = MAXN[s->max_idx % 5u];
    sm_res_clear(R, WAY_ORDERING);
    for (i = 0; i < SM_N; i++) {                /* the filters: what fails them is left out first */
        int ok = (s->origin == 0u || (s->origin == 1u && !sm_synth(i)) || (s->origin == 2u && sm_synth(i)))
              && (s->reg == 0u || sm_class_reg(i) == s->reg - 1u)
              && (s->dec == 0u || sm_class_dec(i) == s->dec - 1u)
              && sm_scale_ok(RS_RINGS[i].mhz, s->scale);
        if (ok) f[nf++] = (uint8_t)i; else sm_add_tray(R, i, 0, 0);
    }
    if (!nf) return;
    for (i = 1; i < nf; i++) {                  /* by pitch, the longer decay first when the pitch is the same (stable) */
        uint8_t v = f[i];
        for (j = i; j > 0; j--) {
            const rs_ring *p = &RS_RINGS[f[j - 1]], *q = &RS_RINGS[v];
            int after = p->mhz == q->mhz ? q->decay_cs > p->decay_cs : p->mhz > q->mhz;
            if (!after) break;
            f[j] = f[j - 1];
        }
        f[j] = v;
    }
    for (i = 0; i < nf; i++) {                  /* groups: a ring within the duplicate width of the group's first joins it */
        int join = 0;
        if (ng) {
            const uint8_t first = f[gs[ng - 1]];
            join = s->width > 0u && (int32_t)(sm_rlg[f[i]] - sm_rlg[first]) <= (int32_t)s->width * CQ;
        }
        if (!join) gs[ng++] = (uint8_t)i;
    }
    gs[ng] = (uint8_t)nf;                       /* (nf <= 200 fits a byte) */
    for (i = 0; i < ng; i++) {                  /* the anchor of each group; the others go to the tray */
        uint32_t a = gs[i], b = gs[i + 1u], best = a;
        if (b - a > 1u && s->dup != 0u) {
            for (j = a + 1u; j < b; j++) {
                const rs_ring *x = &RS_RINGS[f[j]], *y = &RS_RINGS[f[best]];
                if (s->dup == 1u) {
                    int ex = !(x->flags & 1u), ey = !(y->flags & 1u);
                    if (ex > ey || (ex == ey && x->decay_cs > y->decay_cs)) best = j;
                } else if (x->decay_cs > y->decay_cs) best = j;
            }
        }
        anc[i] = f[best];
        for (j = a; j < b; j++) if (j != best) sm_add_tray(R, f[j], 0, 0);
    }
    for (i = 0; i < ng; i++) ord[i] = (uint8_t)i;
    for (i = 1; i < ng; i++) {                  /* the ladder's order (stable) */
        uint8_t v = ord[i];
        for (j = i; j > 0 && sm_ord_cmp(s, anc[v], anc[ord[j - 1]]) < 0; j--) ord[j] = ord[j - 1];
        ord[j] = v;
    }
    {
        uint8_t keep[SM_N];
        uint32_t nk = 0;
        for (i = 0; i < ng; i++) keep[i] = 1;
        if (mx > 0u && ng > mx) {               /* "bells": evenly spaced steps, round(t (n - 1) / (m - 1)) */
            for (i = 0; i < ng; i++) keep[i] = 0;
            if (mx == 1u) keep[0] = 1;
            else for (i = 0; i < mx; i++) keep[(2u * i * (ng - 1u) + (mx - 1u)) / (2u * (mx - 1u))] = 1;
        }
        for (i = 0; i < ng; i++) {
            if (keep[i]) { R->set[nk++] = anc[ord[i]]; }
            else sm_add_tray(R, anc[ord[i]], 0, 0);
        }
        R->nset = (uint16_t)nk;
    }
    if (s->sort_by == 0u) {                     /* gaps: the jump to the next step is wider than the gap size */
        for (i = 1; i < R->nset; i++) {
            int32_t d = sm_abs(sm_rlg[R->set[i]] - sm_rlg[R->set[i - 1u]]);
            if (d > (int32_t)s->gap * CQ) { R->ngaps++; R->gap_cents_sum += (uint32_t)sm_round_c(d); }
        }
    }
    R->spread = (int16_t)sm_span(R->set, R->nset);
}

/* ---- the defaults a fresh set-maker starts from (the site's kt) */
static void sm_defaults(sm_all_t *a)
{
    uint32_t i;
    a->ctl.target_mhz = sm_default_target(25u);
    a->ctl.tol = 25;
    sm_default_correction(&a->cor);
    a->gat.layers = GAT_SET; a->gat.reg = a->gat.dec = a->gat.ovt = a->gat.sec = 0;
    a->ord.sort_by = 0; a->ord.desc = 0; a->ord.origin = 0; a->ord.reg = 0; a->ord.dec = 0; a->ord.scale = 0;
    a->ord.dup = 0; a->ord.max_idx = 0; a->ord.width = 0; a->ord.gap = 150;
    (void)i;
}

static void sm_make(const sm_all_t *a, uint32_t way, sm_res *R)
{
    if (way == WAY_CONTROL) sm_control(&a->ctl, R);
    else if (way == WAY_CORRECTION) sm_correction(&a->cor, R, 0);
    else if (way == WAY_GATHERING) sm_gathering(&a->gat, R);
    else sm_ordering(&a->ord, R);
}

#endif
