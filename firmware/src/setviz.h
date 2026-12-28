/* SPDX-License-Identifier: GPL-3.0-only */
/* Pictures made from a ring, with integers only: the same method runs in C here and in JavaScript on the site
 * (tools/ringviz.js), and tests/viz_parity.py checks that both draw the same pixels.
 *
 *   BOWL      a bowl in section. Width comes from the ring's pitch, depth from its decay time. Nothing else is drawn from
 *             anything else, so the picture can be read back: a low ring is a wide bowl, a long ring a deep one.
 *   VIBRATE   how a round plate would move in the ring's partials. Each partial heard takes one vibration mode of a free
 *             circular plate (m nodal diameters, n nodal circles), lowest partial to the lowest mode, weighted by its level
 *             over a 36 dB window. Sand collects where the surface does not move. It is drawn in the style of a Chladni
 *             figure from the ring's own numbers; it is not a simulation of the bowl.
 *   FADE      the partials of the ring over its decay time, one row each, lowest at the bottom; a pixel's brightness is the
 *             partial's level, 0 dB down to -60 dB under the strongest one at the start.
 *   SPECTRUM  what sounds now: the live partials of the voices on a pitch axis of 8 octaves from 100 Hz, level over 66 dB,
 *             a peak that falls slowly.
 *
 * A picture is a shader: a make function turns a ring into a few numbers, a px function gives the colour (RGB565) of one
 * pixel. No float, no 64-bit division, no hardware. Sizes up to 240 pixels are exact in C; JavaScript is exact at any size. */
#ifndef SETVIZ_H
#define SETVIZ_H
#include <stdint.h>
#include "ringsynth.h"                          /* rs_ring, RS_RINGS, rs_sine, rs_scale_loss, the voices */

#define VZ_MAXW 240u
#define VZ_PACK(r, g, b) ((uint16_t)((((uint32_t)(r) >> 3) << 11) | (((uint32_t)(g) >> 2) << 5) | ((uint32_t)(b) >> 3)))

/* palette, 8 bits a channel: the site's own. Ink #151515 on paper #ffffff, teal #4c8b8c for what is kept or sounding, #9a9891 for
 * what rests, #d4d2ca for a rule, a tint of teal (#e4eeee) for a cavity. A pixel of 0 is "not drawn": the page's paper shows. */
#define VZ_TEAL_R 76u
#define VZ_TEAL_G 139u
#define VZ_TEAL_B 140u
#define VZ_INK 21u
#define VZ_MIX(c, l) (255u - (255u - (c)) * (uint32_t)(l) / 255u)   /* colour c laid over paper at l of 255 */

static uint32_t vz_clz(uint32_t x)              /* x != 0 */
{
    uint32_t n = 0;
    if (!(x >> 16)) { n += 16u; x <<= 16; }
    if (!(x >> 24)) { n += 8u; x <<= 8; }
    if (!(x >> 28)) { n += 4u; x <<= 4; }
    if (!(x >> 30)) { n += 2u; x <<= 2; }
    if (!(x >> 31)) n += 1u;
    return n;
}

static uint32_t vz_isqrt(uint32_t n)            /* floor(sqrt(n)) */
{
    uint32_t r = 0, b = 1u << 30;
    while (b > n) b >>= 2;
    while (b) {
        if (n >= r + b) { n -= r + b; r = (r >> 1) + b; } else r >>= 1;
        b >>= 2;
    }
    return r;
}

/* log2(x) in Q16 octaves (65536 = one octave), 17 table entries and a straight line between them: within 0.002 octave */
static const uint16_t VZ_L2[17] = {0, 5732, 11136, 16248, 21098, 25711, 30109, 34312, 38336, 42196, 45904, 49472, 52911, 56229, 59434, 62534, 65535};
static int32_t vz_log2(uint32_t x)
{
    uint32_t e, m, i, f, a, b;
    if (!x) x = 1u;
    e = 31u - vz_clz(x);
    m = (x << (31u - e)) & 0x7FFFFFFFu;         /* the bits after the leading one */
    i = m >> 27;                                /* 4 bits: the table entry */
    f = (m >> 11) & 0xFFFFu;                    /* the next 16: where between two entries */
    a = VZ_L2[i];
    b = i == 15u ? 65536u : VZ_L2[i + 1u];
    return (int32_t)(e * 65536u + a + (((b - a) * f) >> 16));
}
/* decibels x 256 from a Q16-octave difference (6.0206 dB an octave): ((d >> 4) * 1541) >> 12 */
static int32_t vz_dbq8(int32_t d) { return ((d >> 4) * 1541) >> 12; }

/* ---- what the pool looks like: the lowest and highest pitch, the shortest and longest decay (the bowls share one scale) */
typedef struct { uint32_t pmin, pmax, dmin, dmax; } vz_pool;
static vz_pool vz_pool_of(void)
{
    vz_pool P;
    uint32_t i;
    P.pmin = P.dmin = 0xFFFFFFFFu; P.pmax = P.dmax = 0;
    for (i = 0; i < RS_NRINGS; i++) {
        const rs_ring *r = &RS_RINGS[i];
        if (r->mhz < P.pmin) P.pmin = r->mhz;
        if (r->mhz > P.pmax) P.pmax = r->mhz;
        if (r->decay_cs < P.dmin) P.dmin = r->decay_cs;
        if (r->decay_cs > P.dmax) P.dmax = r->decay_cs;
    }
    return P;
}

/* ===================================================================== BOWL */
typedef struct {
    int32_t w, h, cx4, R, Hd, wall, yb;         /* canvas, centre x (x4), half width, depth, wall, the lowest row of the bowl */
    int32_t wp, dp;                             /* width as a percent of the widest, depth as a percent of the pool's range */
} vz_bowl;

static void vz_bowl_make(vz_bowl *g, const rs_ring *r, const vz_pool *P, int32_t w, int32_t h)
{
    int32_t mg = h / 12, half, R, Hd, wall, yb, asp;
    uint32_t q, fw;
    int32_t span, td;
    if (mg < 1) mg = 1;
    q = (P->pmin << 12) / (r->mhz ? r->mhz : 1u);        /* the plate rule: width ~ 1 / sqrt(pitch) */
    if (q > 4096u) q = 4096u;
    fw = vz_isqrt(q << 12);                              /* Q12, 4096 = the widest (the lowest ring in the pool) */
    half = w / 2 - mg;
    R = (half * (int32_t)fw) >> 12;
    if (R < 4) R = 4;
    span = (vz_log2(P->dmax) - vz_log2(P->dmin)) >> 4;
    td = span > 0 ? ((vz_log2(r->decay_cs ? r->decay_cs : 1u) - vz_log2(P->dmin)) >> 4) * 4096 / span : 2048;
    if (td < 0) td = 0;
    if (td > 4096) td = 4096;
    asp = 1229 + ((td * 2662) >> 12);                    /* depth / half width: 0.30 for the shortest decay, 0.95 for the longest */
    Hd = (R * asp) >> 12;
    yb = h - 1 - mg;
    if (Hd > yb - mg) Hd = yb - mg;
    wall = R / 8;
    if (wall < 1) wall = 1;
    if (Hd < wall + 2) Hd = wall + 2;
    g->w = w; g->h = h; g->cx4 = 2 * w; g->R = R; g->Hd = Hd; g->wall = wall; g->yb = yb;
    g->wp = (int32_t)(fw * 100u >> 12);
    g->dp = (td * 100) >> 12;
}

static uint16_t vz_bowl_px(const vz_bowl *g, int32_t x, int32_t y)
{
    int32_t i, j, nw = 0, nc = 0, cy4 = 4 * (g->yb + 1 - g->Hd);
    int64_t Ao = (int64_t)(4 * g->Hd) * (4 * g->Hd), Bo = (int64_t)(4 * g->R) * (4 * g->R), Co = Ao * Bo;
    int64_t Ai = (int64_t)(4 * (g->Hd - g->wall)) * (4 * (g->Hd - g->wall)), Bi = (int64_t)(4 * (g->R - g->wall)) * (4 * (g->R - g->wall)), Ci = Ai * Bi;
    uint32_t r, gg, b;
    if (y == g->yb + 1) return VZ_PACK(212, 210, 202);
    for (j = 0; j < 2; j++)
        for (i = 0; i < 2; i++) {
            int64_t dx = (int64_t)(4 * x + 1 + 2 * i) - g->cx4, dy = (int64_t)(4 * y + 1 + 2 * j) - cy4;
            if (dy < 0) continue;
            if (dx * dx * Ao + dy * dy * Bo > Co) continue;
            if (dx * dx * Ai + dy * dy * Bi <= Ci) nc++; else nw++;
        }
    {
        uint32_t no = 4u - (uint32_t)nw - (uint32_t)nc;          /* (the four sub-samples: wall, cavity, outside) */
        r = ((uint32_t)nw * VZ_TEAL_R + (uint32_t)nc * 228u + no * 255u) >> 2;
        gg = ((uint32_t)nw * VZ_TEAL_G + (uint32_t)nc * 238u + no * 255u) >> 2;
        b = ((uint32_t)nw * VZ_TEAL_B + (uint32_t)nc * 238u + no * 255u) >> 2;
    }
    return VZ_PACK(r, gg, b);
}

/* ================================================================= VIBRATE */
typedef struct { int32_t S, n, norm; int32_t m[8], nn[8], w[8], cph[8], sph[8]; } vz_vib;
static const uint8_t VZ_MODE_M[8] = {2, 0, 3, 1, 4, 2, 5, 3};     /* nodal diameters, as a free circular plate orders its modes */
static const uint8_t VZ_MODE_N[8] = {0, 1, 0, 1, 0, 1, 0, 1};    /* nodal circles */

static void vz_vib_make(vz_vib *g, const rs_ring *r, uint32_t heard, int32_t S)
{
    uint32_t idx[8], k, j, nu = 0, amax = 1, s2 = 0;
    if (heard > RS_NP) heard = RS_NP;
    for (k = 0; k < heard; k++) if (r->p[k].inc) idx[nu++] = k;
    for (k = 1; k < nu; k++) {                  /* lowest partial first (a stable insertion) */
        uint32_t t = idx[k];
        for (j = k; j > 0 && r->p[idx[j - 1u]].inc > r->p[t].inc; j--) idx[j] = idx[j - 1u];
        idx[j] = t;
    }
    for (k = 0; k < nu; k++) { uint32_t a = r->p[idx[k]].amp; if (a > amax) amax = a; }
    g->S = S; g->n = (int32_t)nu;
    for (k = 0; k < nu; k++) {
        uint32_t a = r->p[idx[k]].amp ? r->p[idx[k]].amp : 1u, ph = ((r->idhash >> (4u * k)) ^ (r->idhash >> ((4u * k + 13u) & 31u))) & 15u;
        int32_t db = vz_dbq8(vz_log2(a) - vz_log2(amax)), w = 4096 + db * 4 / 9;
        if (w < 0) w = 0;
        g->m[k] = VZ_MODE_M[k]; g->nn[k] = VZ_MODE_N[k]; g->w[k] = w;
        g->cph[k] = rs_sine((ph << 28) + 0x40000000u);
        g->sph[k] = rs_sine(ph << 28);
        s2 += (uint32_t)w * (uint32_t)w;
    }
    g->norm = (int32_t)vz_isqrt(s2);
    if (g->norm < 1) g->norm = 1;
}

static uint16_t vz_vib_px(const vz_vib *g, int32_t x, int32_t y)
{
    int32_t sx = 2 * x + 1 - g->S, sy = 2 * y + 1 - g->S, R2 = g->S - 2, rr, rq, zc, zs, k, v = 0, vn, T = 300, a, i;
    int32_t c[6], s[6], rp[6];
    uint32_t cr, cg, cb;
    rr = (int32_t)vz_isqrt((uint32_t)(sx * sx + sy * sy));
    if (rr > R2) return 0;
    if (rr >= R2 - 1) return VZ_PACK(154, 152, 145);
    if (g->n < 1) return VZ_PACK(244, 244, 242);
    rq = rr * 4096 / R2;
    if (rr) { zc = sx * 32768 / rr; zs = sy * 32768 / rr; } else { zc = 32768; zs = 0; }
    c[0] = 32768; s[0] = 0; rp[0] = 4096;
    for (i = 1; i < 6; i++) {
        c[i] = (c[i - 1] * zc - s[i - 1] * zs) >> 15;
        s[i] = (c[i - 1] * zs + s[i - 1] * zc) >> 15;
        rp[i] = (rp[i - 1] * rq) >> 12;
    }
    for (k = 0; k < g->n; k++) {
        int32_t m = g->m[k], cyc = ((g->nn[k] * 4096 - 1188) * rq) >> 1;
        int32_t cosr = rs_sine(((uint32_t)cyc << 8) + 0x40000000u);
        int32_t rad = (rp[m] * cosr) >> 15, ang = (c[m] * g->cph[k] - s[m] * g->sph[k]) >> 15;
        v += (((rad * ang) >> 15) * g->w[k]) >> 12;
    }
    vn = v * 4096 / g->norm;
    a = vn < 0 ? -vn : vn;
    i = a >= T ? 0 : 255 - a * 255 / T;
    cr = (uint32_t)(244 - 168 * i / 255);                      /* pale paper where the plate moves, teal where the sand lies */
    cg = (uint32_t)(244 - 105 * i / 255);
    cb = (uint32_t)(242 - 102 * i / 255);
    return VZ_PACK(cr, cg, cb);
}

/* ===================================================================== FADE */
typedef struct {
    int32_t w, h, n;                            /* canvas, rows */
    uint8_t kind[8];                            /* 0 the pitch partial, 1 heard, 2 not heard */
    uint32_t blocks;                            /* the ring's own decay time in 256-frame blocks */
    uint8_t lev[8][VZ_MAXW];                    /* brightness per row and column */
} vz_fade;

static void vz_fade_make(vz_fade *g, const rs_ring *r, uint32_t heard, uint32_t dscale, int32_t w, int32_t h)
{
    uint32_t idx[8], k, j, nu = 0, amax = 1, x, b, A, loss, B;
    if (w > (int32_t)VZ_MAXW) w = (int32_t)VZ_MAXW;
    for (k = 0; k < RS_NP; k++) if (r->p[k].inc) idx[nu++] = k;
    for (k = 1; k < nu; k++) {
        uint32_t t = idx[k];
        for (j = k; j > 0 && r->p[idx[j - 1u]].inc > r->p[t].inc; j--) idx[j] = idx[j - 1u];
        idx[j] = t;
    }
    for (k = 0; k < nu; k++) { uint32_t a = r->p[idx[k]].amp; if (a > amax) amax = a; }
    B = (uint32_t)r->decay_cs * 17227u / 10000u;
    if (B < 1u) B = 1u;
    g->w = w; g->h = h; g->n = (int32_t)nu; g->blocks = B;
    for (k = 0; k < nu; k++) {
        const rs_part *p = &r->p[idx[k]];
        g->kind[k] = idx[k] == 0u ? 0u : idx[k] < heard ? 1u : 2u;     /* (the pitch partial is always heard) */
        A = (uint32_t)p->amp << 9;
        loss = rs_scale_loss(p->loss, dscale);
        for (x = 0, b = 0; x < (uint32_t)w; x++) {
            uint32_t target = x * B / (uint32_t)w;
            int32_t lv = 0;
            while (b < target) { A -= (uint32_t)(((uint64_t)A * loss) >> 24); b++; }
            if (A) {
                int32_t db = vz_dbq8(vz_log2(A) - vz_log2(amax << 9));
                lv = 255 + db * 255 / 15360;
                if (lv < 0) lv = 0;
                if (lv > 255) lv = 255;
            }
            g->lev[k][x] = (uint8_t)lv;
        }
    }
}

static uint16_t vz_fade_px(const vz_fade *g, int32_t x, int32_t y)
{
    int32_t rh = g->n ? g->h / g->n : g->h, fb = g->h - 1 - y, row, l;
    uint32_t cr, cg, cb;
    if (!g->n || x < 0 || x >= g->w || fb < 0) return 0;
    row = fb / rh;
    if (row >= g->n) return 0;
    if (rh >= 3 && fb % rh == rh - 1) return 0;            /* a dark line between rows */
    l = g->lev[row][x];
    if (g->kind[row] == 0u) { cr = VZ_INK; cg = VZ_INK; cb = VZ_INK; }
    else if (g->kind[row] == 1u) { cr = VZ_TEAL_R; cg = VZ_TEAL_G; cb = VZ_TEAL_B; }
    else { cr = 154; cg = 152; cb = 145; }
    return VZ_PACK(VZ_MIX(cr, l), VZ_MIX(cg, l), VZ_MIX(cb, l));
}

/* ================================================================ SPECTRUM */
typedef struct { int32_t w, h; uint8_t cur[VZ_MAXW], pk[VZ_MAXW]; } vz_spec;

static void vz_spec_init(vz_spec *s, int32_t w, int32_t h)
{
    uint32_t i;
    if (w > (int32_t)VZ_MAXW) w = (int32_t)VZ_MAXW;
    s->w = w; s->h = h;
    for (i = 0; i < VZ_MAXW; i++) s->cur[i] = s->pk[i] = 0;
}
static void vz_spec_begin(vz_spec *s) { uint32_t i; for (i = 0; i < VZ_MAXW; i++) s->cur[i] = 0; }
/* one sounding partial: its pitch in millihertz and its amplitude in Q30 (2^30 is full scale) */
static void vz_spec_add(vz_spec *s, uint32_t mhz, uint32_t a)
{
    int32_t lg = vz_log2(mhz < 100000u ? 100000u : mhz) - vz_log2(100000u), x, db, hp, k;
    if (a < 1u) return;
    x = (int32_t)(((uint32_t)lg * (uint32_t)s->w) >> 19);       /* 8 octaves across */
    if (x >= s->w) x = s->w - 1;
    db = vz_dbq8(vz_log2(a) - 30 * 65536);
    hp = ((db + 78 * 256) * s->h) / (66 * 256);
    if (hp < 0) hp = 0;
    if (hp > s->h) hp = s->h;
    for (k = 0; k < 2; k++)
        if (x + k < s->w && s->cur[x + k] < (uint8_t)hp) s->cur[x + k] = (uint8_t)hp;
}
static void vz_spec_end(vz_spec *s)             /* the peak keeps its height and falls a pixel a frame */
{
    uint32_t i;
    for (i = 0; i < VZ_MAXW; i++) {
        if (s->cur[i] >= s->pk[i]) s->pk[i] = s->cur[i];
        else if (s->pk[i]) s->pk[i]--;
    }
}
/* the live voices of the ring voice, read from the main loop (they are being changed by the audio interrupt: a value
 * may be a block old, which is fine for a picture) */
static void vz_spec_voices(vz_spec *s)
{
    uint32_t v, p;
    vz_spec_begin(s);
    for (v = 0; v < RS_NV; v++) {
        if (!rs_v[v].live) continue;
        for (p = 0; p < RS_NP; p++) {
            uint32_t st = rs_v[v].step[p], a = rs_v[v].a[p];
            if (!st || a < RS_A_FLOOR) continue;
            vz_spec_add(s, (uint32_t)(((uint64_t)st * 44100000u) >> 32), a);
        }
    }
    vz_spec_end(s);
}
/* the colour of a spectrum pixel: the bar (teal, deeper near the top), the peak (ink), nothing elsewhere */
static uint16_t vz_spec_px(const vz_spec *s, int32_t x, int32_t y)
{
    int32_t up = s->h - 1 - y;
    if (x < 0 || x >= s->w || up < 0) return 0;
    if (up == (int32_t)s->pk[x] && s->pk[x] > 0) return VZ_PACK(VZ_INK, VZ_INK, VZ_INK);
    if (up < (int32_t)s->cur[x]) {
        uint32_t l = 160u + (uint32_t)up * 95u / (uint32_t)s->h;
        return VZ_PACK(VZ_MIX(VZ_TEAL_R, l), VZ_MIX(VZ_TEAL_G, l), VZ_MIX(VZ_TEAL_B, l));
    }
    return 0;
}

#endif
