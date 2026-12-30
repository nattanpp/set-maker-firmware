/* SPDX-License-Identifier: GPL-3.0-only */
/* The bowl picture of the TONE page (EDIT, the second picture): a pool of water, and a bowl in it for every ring that sounds (3.6). Drawn on the
 * FM-1 only: the site has no twin of it, so unlike setviz.h's still pictures it is not covered by the pixel parity test (the SIZE readout's
 * number is: vz_bowl_make). Integers only, no 64-bit arithmetic, no division in anything the audio interrupt runs; every step is one call
 * from the main loop that draws a frame and returns at once.
 *
 *   POOL     the main picture: the water, seen from above, 224 by 116 pixels across the page. It is simulated: a height for each of its 112
 *            by 58 places (shown twice as large), each step a little of the average of its four neighbours, less what it was, a little less
 *            every time (the ripple tank of every small graphics demo), run 40 times a second. The walls give the waves back. It is still
 *            until a ring sounds, and it is one body of water for all of them: every ring that sounds pushes it, so the ripples of the
 *            rings cross and meet.
 *   BOWLS    in the pool, standing along its lower edge, a bowl for each ring that sounds (eight at most). A ring struck is a bowl that
 *            grows there, beside the others, in the order they were struck; it sits there ringing (its rim wobbles, its water rocks,
 *            drops leave it) and when the ring has died away it shrinks out and the others close up. Only the rings that sound are
 *            shown. A bowl is as wide as its own ring's (vz_bowl_make, scaled), and if they are too many for the pool they are all scaled
 *            down.
 *   STRIKE   a ring struck drops a splash on the water above its bowl, and while it rings two places there are pushed up and down, each at
 *            the rate of one of its partials (so the pattern is the ring's own: a low ring long slow ripples, a bright one short quick
 *            ones), as strongly as the ring still rings. It dies away over the ring's own decay time (as DECAY sets it), as a square, so it is
 *            gone at the end and not left small.
 *   REST     with nothing sounding the pool is flat and empty, and nothing moves. When the water has died away (nothing sounds
 *            and nothing in it is higher than a few units) the simulation stops and costs nothing.
 *
 * Under the pool, the SIZE, the time and the partials of the ring under the cursor (the title says which).
 * The water's two heights (two bytes a place of 112 by 58, 26 KB) and the bowls' state are in the pool of memory, which the 96 KB of RAM does not hold. */
#ifndef SETBOWL_H
#define SETBOWL_H
#include <stdint.h>

#define BW_W 128                                /* the size vz_bowl_make makes a bowl for: the SIZE readout, and the pool's bowls are scaled from it */
#define BW_H 72
#define BW_PW 112                               /* the pool, in places (each is 2 by 2 pixels) */
#define BW_PH 58
#define BW_MS_MAX 12000u                        /* the longest a strike is shown, whatever the ring's decay */
#define BW_NS 8u                                /* the most bowls in the pool */
#define BW_SW 224                               /* the pool's canvas, at (8, 44): the bowls are drawn on it, over the water */
#define BW_SH 116
#define BW_GY 110                               /* the row the bowls stand on */
#define BW_FIT 212                              /* the width the bowls have, side by side */
#ifndef BW_POOL
#ifdef DINGHY_WEB
#define BW_POOL                                 /* (the browser's module: plain zero memory costs it no bytes) */
#else
#define BW_POOL __attribute__((section(".pool")))
#endif
#endif

typedef struct {
    uint32_t t0, seq, ph[2];                    /* the strike the water has been given, when the bowl came (the strike's time), the phases of the two places pushed */
    int32_t f;                                  /* 0 to 256: how much of its size the bowl has (it grows and shrinks out) */
    int16_t cx16;                               /* where it stands in the pool, in sixteenths of a pixel (INT16_MIN: not placed yet) */
    uint16_t fq[2], pa[2];                      /* the rates (millihertz) and the strengths (of 256) of the two places pushed */
    uint16_t pk, lp;                            /* the loudest the ring was since it was struck, and how loud it was at the last frame (rs_ring_level) */
    uint8_t ring, R, H, st, rd, hd, pq;         /* st: 0 free, 1 sounding, 2 leaving; R and H its size when whole, rd and hd as drawn; pq the pitch played, 0 (55 Hz) to 255 (7 kHz) */
} bw_slot;

static int16_t bw_wa[BW_PW * BW_PH] BW_POOL;                /* the water's height at each place: this step and the one before (bw_flip says which is which) */
static int16_t bw_wb[BW_PW * BW_PH] BW_POOL;
static bw_slot bw_sl[BW_NS] BW_POOL;
static uint32_t bw_ring = 0xFFFFFFFFu;          /* the ring the title and the readout are for */
static uint32_t bw_last, bw_scan, bw_wt;        /* the last frame, the time up to which strikes have been looked at, the time of the water's last step */
static uint32_t bw_pi, bw_ps, bw_pw;            /* the phases of the bowls' slow rocking, their rims' wobble and their ripples */
static int32_t bw_mx, bw_wp;                    /* the highest the water was at the last step (above or below the flat); the SIZE of the ring under the cursor */
static uint8_t bw_slow BW_POOL, bw_skip BW_POOL, bw_odd BW_POOL;        /* the frame-time guard: steps taken away from the three a frame may take (0..2), 1 when every other frame is not drawn, which of the two it is */
static uint16_t bw_cost BW_POOL;                        /* how long the frames take, ms x 8 (an average over the last four) */
static uint8_t bw_flip, bw_live, bw_shown;      /* which of the two heights is this step's; 1 while the water moves; 1 while the pool has a bowl in it */

/* how long a strike is shown: the ring's decay as DECAY sets it (x0.25 to x4), between 0.6 s and 12 s */
static uint32_t bw_decay_ms(const rs_ring *r)
{
    uint32_t ms = (uint32_t)r->decay_cs * 10u * (1u << (set.dscale % 5u)) / 4u;
    return ms < 600u ? 600u : ms > BW_MS_MAX ? BW_MS_MAX : ms;
}
/* STAY (the personal settings) for the pictures that show a strike by its age: short is 3/4 of the time, long and hold 3/2 (the bowls follow the real level instead) */
static uint32_t bw_stay_ms(uint32_t ms)
{
    uint32_t s = PL_STAY(set.pool);
    return s == 1u ? ms * 3u / 4u : s >= 2u ? ms * 3u / 2u : ms;
}
/* the strike's strength now, 256 at the strike and 0 at the end, as a square; 0 for a ring not struck (or struck longer ago than t) */
static uint32_t bw_env_of(uint32_t ring, uint32_t now, uint32_t t)
{
    uint32_t e, q, t0 = ring < RS_NRINGS ? bw_struck[ring] : 0u;
    if (!t0) return 0;
    e = now - t0;
    if (e >= t) return 0;
    q = (t - e) * 256u / t;
    return q * q >> 8;
}
static uint32_t bw_env(uint32_t now, uint32_t t) { return bw_env_of(bw_ring, now, t); }
/* a bowl's strength from how loud its ring really sounds, 256 at the strike's peak and 0 when the ring is BW_FADE_DB (40 dB) down:
 * the bowl is there while the ring can be heard (a held note, a sustained one, a long ring) and goes when it cannot. A strike
 * is given 120 ms to start (the sound is made a block after the strike is posted), and a short ping keeps its bowl for half a second. */
#define BW_FADE_DB 40
static uint32_t bw_level(bw_slot *s, uint32_t now)
{
    uint32_t lv = rs_ring_level(s->ring), age = now - bw_struck[s->ring], stay = PL_STAY(set.pool);     /* (STAY: 0 auto 40 dB, 1 short 30 dB, 2 long 60 dB, 3 until cleared) */
    int32_t e, d;
    if (lv > s->lp) s->pk = (uint16_t)lv;                      /* (it only ever goes up on a strike: a louder voice came) */
    s->lp = (uint16_t)lv;
    if (lv && s->pk) {
        d = vz_dbq8(vz_log2(lv) - vz_log2(s->pk));
        e = 256 + (stay == 1u ? d / 30 : stay == 2u ? d / 60 : d / BW_FADE_DB);     /* (dB x 256 over 40 dB: a bowl is at 0 when the ring is 40 dB down) */
        e = e < 0 ? 0 : e > 256 ? 256 : e;
        if (stay == 3u && e < 48) e = 48;                                  /* (it stays, a small one, until it is cleared) */
        return e < 64 && age < 500u ? 64u : (uint32_t)e;                 /* (a short ping still has its bowl for half a second) */
    }
    return age < 120u ? 256u : age < 500u ? 64u : stay == 3u ? 48u : 0u;
}

static uint32_t bw_hash(uint32_t a) { a ^= a >> 16; a *= 0x45D9F3Bu; a ^= a >> 16; a *= 0x45D9F3Bu; a ^= a >> 16; return a; }

/* ---- the frame-time guard (3.7): a frame that takes too long (the water steps and the drawing) makes the next ones cheaper, and cheaper still when it goes on:
 * under 14 ms a frame the water takes up to three steps, over 22 ms two, over 35 ms one, and over 60 ms the pool is also drawn every other frame while it moves.
 * It recovers the same way when the frames are quick again (the two limits apart keep it from flapping). The cost is read from the clock, in ms. */
static void bw_guard(uint32_t ms)
{
    uint32_t c = (uint32_t)bw_cost, avg;
    c = c - (c >> 2) + ms * 2u;
    bw_cost = (uint16_t)(c > 65535u ? 65535u : c);
    avg = c / 8u;
    if (avg > 60u) { bw_slow = 2; bw_skip = 1; }
    else if (avg > 35u) { bw_slow = 2; bw_skip = 0; }
    else if (avg > 22u) { bw_slow = 1; bw_skip = 0; }
    else if (avg < 14u) { bw_slow = 0; bw_skip = 0; }
}
static uint32_t bw_due(uint32_t now, uint32_t wt, uint32_t *wt_out)     /* the steps due since wt (25 ms each), at most 3 less bw_slow; a late frame does not catch up */
{
    uint32_t steps = (now - wt) / 25u, cap = 3u - bw_slow;
    if (steps > cap) { steps = cap; *wt_out = now; } else *wt_out = wt + steps * 25u;
    return steps;
}

/* ---- the water, seen from above */
static void bw_wclear(void)                     /* still water */
{
    uint32_t i;
    for (i = 0; i < (uint32_t)(BW_PW * BW_PH); i++) bw_wa[i] = bw_wb[i] = 0;
    bw_live = 0; bw_mx = 0;
}
static int16_t *bw_cur(void) { return bw_flip ? bw_wb : bw_wa; }      /* this step's heights */

/* the partials of a ring that are heard (the pitch partial and those below set.heard): their amplitude and their increment, up to eight */
static uint32_t bw_heard(const rs_ring *r, uint32_t *amp, uint32_t *inc)
{
    uint32_t k, n = 0;
    for (k = 0; k < RS_NP && n < 8u; k++)
        if (r->p[k].inc && (k == 0u || k < set.heard)) { amp[n] = r->p[k].amp; inc[n] = r->p[k].inc; n++; }
    return n;
}
/* the note as it is played, for the water: where its pitch lies between 55 Hz and 7 kHz (0 to 255, over the octaves). A ring's own pitch, moved by the
 * ratio the key struck it at (a free-mode key, a correction) when a voice of that ring sounds: its pitch partial's step against the ring's. */
static uint32_t bw_voice_step(uint32_t ring)
{
    uint32_t i, best = 0, age = 0;
    for (i = 0; i < RS_NV; i++)
        if (rs_v[i].live && !rs_v[i].fade && rs_v[i].ring == ring && rs_v[i].step[0] && rs_v[i].age >= age) { age = rs_v[i].age; best = rs_v[i].step[0]; }
    return best;
}
static uint32_t bw_pq(const rs_ring *r, uint32_t ring)
{
    int32_t P = vz_log2(r->mhz ? r->mhz : 1u), lo = vz_log2(55000u), hi = vz_log2(7040000u), q;
    uint32_t st = bw_voice_step(ring);
    if (st && r->p[0].inc) P += vz_log2(st) - vz_log2(r->p[0].inc);
    q = (P - lo) * 256 / (hi - lo);
    return q < 0 ? 0u : q > 255 ? 255u : (uint32_t)q;
}
/* how fast the water is pushed above a bowl (millihertz): from 0.7 Hz for the lowest note to 5.7 Hz for the highest, so a low note makes long slow waves
 * and a high one short quick ripples (the waves travel at one speed); the second place a little faster, by how far up its partial lies */
static void bw_retune(bw_slot *s)
{
    const rs_ring *r = &RS_RINGS[s->ring];
    uint32_t amp[8], inc[8], n = bw_heard(r, amp, inc), j, base;
    s->pq = (uint8_t)bw_pq(r, s->ring);
    base = 700u + (uint32_t)s->pq * 5000u / 255u;
    for (j = 0; j < 2u; j++) {
        uint32_t rr = n && inc[0] ? inc[j < n ? j : 0u] * 256u / inc[0] : 256u, fr;
        if (rr < 256u) rr = 256u;
        if (rr > 2048u) rr = 2048u;
        fr = base + base * (rr - 256u) / 1536u;
        s->fq[j] = (uint16_t)(fr > 6500u ? 6500u : fr);
    }
}

/* a smooth bump of water, sig places wide, amp high (a negative amp is a dip), at (cx, cy) */
static void bw_bump(int16_t *c, int32_t cx, int32_t cy, int32_t sig, int32_t amp)
{
    int32_t dx, dy, s2 = sig * sig;
    for (dy = -sig; dy <= sig; dy++)
        for (dx = -sig; dx <= sig; dx++) {
            int32_t r2 = dx * dx + dy * dy, x = cx + dx, y = cy + dy, q, v, ix, t;
            if (r2 >= s2 || x < 1 || y < 1 || x >= BW_PW - 1 || y >= BW_PH - 1) continue;
            ix = y * BW_PW + x;
            q = (s2 - r2) * 256 / s2;
            v = (((q * q) >> 8) * amp) >> 8;
            t = c[ix] + v;
            c[ix] = (int16_t)(t > 30000 ? 30000 : t < -30000 ? -30000 : t);
        }
}

/* where a bowl's water is, in places: the column above it, and the row of the splash (above its rim: it falls from the bowl) */
static int32_t bw_cell(const bw_slot *s)
{
    int32_t x = (int32_t)s->cx16 >> 5;
    return x < 4 ? 4 : x > BW_PW - 5 ? BW_PW - 5 : x;
}
static int32_t bw_srow(const bw_slot *s)
{
    int32_t y = (BW_GY - (int32_t)s->H) / 2 - 3;
    return y < 6 ? 6 : y > BW_PH - 8 ? BW_PH - 8 : y;
}
/* a strike: a splash on the water above the bowl, as high as the ring rang, with a smaller one to each side */
static void bw_seed(const bw_slot *s, uint32_t env)
{
    int32_t a = (int32_t)(520u * env >> 8) * (int32_t)PL_WV[PL_WAVES(set.pool)] >> 2, x = bw_cell(s), y = bw_srow(s), sg = 6 - (int32_t)s->pq * 4 / 255;     /* (a low note's splash is broad, a high note's small; WAVES: calm 1/2, normal, strong 3/2, wild 2) */
    int16_t *c = bw_cur();
    bw_bump(c, x, y, sg, a);
    bw_bump(c, x - 7, y + 3, sg - 1, a / 3);
    bw_bump(c, x + 7, y + 3, sg - 1, a / 3);
    bw_live = 1;
}
/* one push of the two places above a bowl while its ring rings (every step, 25 ms); each of the n bowls that ring pushes 2/(n+1) as hard, so that many do not fill the pool */
static void bw_drive(bw_slot *s, uint32_t env, uint32_t n)
{
    int16_t *c = bw_cur();
    int32_t x0 = bw_cell(s), y0 = bw_srow(s), j;
    for (j = 0; j < 2; j++) {
        int32_t x = x0 + (j ? ((s->ring & 1u) ? 7 : -7) : 0), y = y0 + (j ? 3 : 0), t, ix;
        uint32_t a;
        if (!s->pa[j]) continue;
        if (x < 2) x = 2; else if (x > BW_PW - 3) x = BW_PW - 3;          /* (never on a wall: a wall's height is not stepped, so what is written there stays) */
        s->ph[j] += (uint32_t)s->fq[j] * 25u * 4295u;
        a = 380u * env / 256u * s->pa[j] / 256u * 2u / (n + 1u) * PL_WV[PL_WAVES(set.pool)] >> 2;
        ix = y * BW_PW + x;
        t = c[ix] + ((rs_sine(s->ph[j]) * (int32_t)a) >> 15);
        c[ix] = (int16_t)(t > 30000 ? 30000 : t < -30000 ? -30000 : t);
    }
}

/* one step of the water: this step's heights make the next, which are written over the one before. The walls (the outer places) stay at 0 and give the waves back */
static void bw_step(int32_t damp, uint32_t soft)
{
    const int16_t *c = bw_cur();
    int16_t *p = bw_flip ? bw_wa : bw_wb;
    uint32_t x, y, mx = 0, sd = bw_wt * 40503u;
    for (y = 1; y < BW_PH - 1; y++)
        for (x = 1; x < BW_PW - 1; x++) {
            uint32_t ix = y * BW_PW + x, ab, rd = soft ? ((ix * 2654435761u) ^ sd) >> 20 : 4095u;
            int32_t n = ((3 * (c[ix - 1] + c[ix + 1] + c[ix - BW_PW] + c[ix + BW_PW])) >> 3) + (c[ix] >> 1) - p[ix];     /* (the wave's speed squared is 3/8: below the 1/2 where the finest ripples would never die) */
            n -= n >= 0 ? (n * damp + (int32_t)rd) >> 12 : -((-n * damp + (int32_t)rd) >> 12);     /* (a little less each time: while a ring rings the part that is not a whole unit is rounded at random, so the small ripples live; when all is silent it is rounded up, so the water comes to rest) */
            if (n > 30000) n = 30000; else if (n < -30000) n = -30000;
            p[ix] = (int16_t)n;
            ab = (uint32_t)(n < 0 ? -n : n);
            if (ab > mx) mx = ab;
        }
    bw_flip ^= 1u;
    bw_mx = (int32_t)mx;
}

/* the water as a picture, each place two pixels across: the height and the slope of the surface (light from the upper left) lift it towards white and press it towards teal. Flat water is one colour. */
static const uint8_t BW_LOOK[3][9] = {{208, 233, 233, 58, 126, 130, 255, 255, 252},      /* teal (the first look) */
                                      {232, 232, 228, 36, 38, 40, 255, 255, 255},        /* ink: black and white */
                                      {236, 222, 190, 150, 104, 58, 255, 250, 232}};      /* sand */
static void bw_pool_draw(void)
{
    const int16_t *c = bw_cur();
    int32_t x, y;
    const uint8_t *lk = BW_LOOK[PL_LOOK(set.pool) % 3u];             /* flat, dark and light water as red, green, blue */
    cv_begin(2 * BW_PW, 2 * BW_PH, VZ_PACK(lk[0], lk[1], lk[2]));
    if (bw_live)
        for (y = 1; y < BW_PH - 1; y++)
            for (x = 1; x < BW_PW - 1; x++) {
                uint32_t ix = (uint32_t)(y * BW_PW + x);
                int32_t u = 128 + (c[ix] >> 6) - ((((int32_t)c[ix + 1] - c[ix - 1]) + ((int32_t)c[ix + BW_PW] - c[ix - BW_PW])) * 3 >> 3), w;
                uint16_t k;
                if (u == 128) continue;
                u = u < 0 ? 0 : u > 255 ? 255 : u;
                if (u < 128) k = VZ_PACK(lk[3] + (((lk[0] - lk[3]) * u) >> 7), lk[4] + (((lk[1] - lk[4]) * u) >> 7), lk[5] + (((lk[2] - lk[5]) * u) >> 7));
                else { w = u - 128; k = VZ_PACK(lk[0] + (((lk[6] - lk[0]) * w) >> 7), lk[1] + (((lk[7] - lk[1]) * w) >> 7), lk[2] + (((lk[8] - lk[2]) * w) >> 7)); }
                cv_rect(2 * x, 2 * y, 2, 2, k);
            }
    cv_rect(0, 0, 2 * BW_PW, 2, VZ_PACK(154, 152, 145));                    /* the walls */
    cv_rect(0, 2 * BW_PH - 2, 2 * BW_PW, 2, VZ_PACK(154, 152, 145));
    cv_rect(0, 0, 2, 2 * BW_PH, VZ_PACK(154, 152, 145));
    cv_rect(2 * BW_PW - 2, 0, 2, 2 * BW_PH, VZ_PACK(154, 152, 145));
}

/* ---- the bowls: one for each ring that sounds */
static bw_slot *bw_find(uint32_t ring)            /* the bowl of a ring (in the pool, leaving or not), or 0 */
{
    uint32_t i;
    for (i = 0; i < BW_NS; i++) if (bw_sl[i].st && bw_sl[i].ring == ring) return &bw_sl[i];
    return 0;
}
static bw_slot *bw_take(void)                     /* a place for a bowl: a free one, else the one whose bowl came first */
{
    uint32_t i, o = 0;
    for (i = 0; i < BW_NS; i++) {
        if (!bw_sl[i].st) return &bw_sl[i];
        if (bw_sl[i].seq < bw_sl[o].seq) o = i;
    }
    return &bw_sl[o];
}
/* a ring's bowl: its size from the same bowl the site draws, scaled to 26..52 pixels of half width, and the rates and strengths of its two places pushed */
static void bw_slot_set(bw_slot *s, uint32_t ring, uint32_t seq, int32_t f)
{
    const rs_ring *r = &RS_RINGS[ring];
    vz_bowl g;
    uint32_t amp[8], inc[8], n = bw_heard(r, amp, inc), j;
    int32_t R, H;
    if (!n) { amp[0] = inc[0] = 1u; n = 1u; }
    vz_bowl_make(&g, r, &ui_pool, BW_W, BW_H);
    R = 26 + g.R * 26 / 58; if (R > 52) R = 52;
    H = g.Hd * R / (g.R ? g.R : 1); if (H < 20) H = 20; if (H > 46) H = 46;
    s->ring = (uint8_t)ring; s->R = (uint8_t)R; s->H = (uint8_t)H; s->seq = seq; s->t0 = 0; s->f = f; s->st = 1; s->cx16 = INT16_MIN;
    s->ph[0] = s->ph[1] = 0; s->pk = s->lp = 0;
    for (j = 0; j < 2u; j++) {
        uint32_t pa = amp[0] ? amp[j < n ? j : 0u] * 256u / amp[0] : 256u;
        if (pa > 256u) pa = 256u;
        if (pa < 96u) pa = 96u;
        s->pa[j] = (uint16_t)(j < n ? pa : 0u);                  /* (a ring with one partial pushes one place) */
    }
    bw_retune(s);
}
/* where each bowl stands: in the order they came, side by side with a gap, the row in the middle of the pool; all scaled down together if they would not fit. A bowl goes to its place a third of the way a frame. */
static void bw_layout(void)
{
    uint8_t ord[BW_NS];
    uint32_t n = 0, i, j;
    int32_t W = 0, fit = 256, gap = 6, x;
    for (i = 0; i < BW_NS; i++) if (bw_sl[i].st) ord[n++] = (uint8_t)i;
    if (!n) return;
    for (i = 1; i < n; i++) { uint8_t t = ord[i]; for (j = i; j > 0 && bw_sl[ord[j - 1u]].seq > bw_sl[t].seq; j--) ord[j] = ord[j - 1u]; ord[j] = t; }
    for (i = 0; i < n; i++) { bw_slot *s = &bw_sl[ord[i]]; s->rd = (uint8_t)((s->R * s->f) >> 8); s->hd = (uint8_t)((s->H * s->f) >> 8); W += 2 * s->rd + 1; }
    W += gap * (int32_t)(n - 1u);
    if (W > BW_FIT) {
        fit = BW_FIT * 256 / W; gap = gap * fit >> 8; W = gap * (int32_t)(n - 1u);
        for (i = 0; i < n; i++) { bw_slot *s = &bw_sl[ord[i]]; s->rd = (uint8_t)(s->rd * fit >> 8); s->hd = (uint8_t)(s->hd * fit >> 8); W += 2 * s->rd + 1; }
    }
    x = (BW_SW - W) / 2;
    for (i = 0; i < n; i++) {
        bw_slot *s = &bw_sl[ord[i]];
        int32_t t16 = (x + s->rd) * 16, d;
        if (s->cx16 == INT16_MIN) s->cx16 = (int16_t)t16;
        else { d = t16 - s->cx16; s->cx16 = (int16_t)(s->cx16 + d * 3 / 8); if (d * 3 / 8 == 0) s->cx16 = (int16_t)t16; }
        x += 2 * s->rd + 1 + gap;
    }
}
/* the rings struck since the last frame get a bowl, a bowl whose ring has died away starts to leave, one struck again comes back, and the bowls grow and shrink (300 ms).
 * env[i] is each bowl's strength now; *Tm the longest decay of the rings that sound. Returns how many are sounding. */
static uint32_t bw_track(uint32_t now, uint32_t dt, uint32_t *env, uint32_t *Tm)
{
    uint32_t i, n = 0, st = dt * 256u / 300u;
    for (i = 0; i < RS_NRINGS; i++) {
        uint32_t t = bw_struck[i];
        if (t > bw_scan && t <= now && !bw_find(i)) bw_slot_set(bw_take(), i, t, 0);
    }
    for (i = 0; i < BW_NS; i++) {
        bw_slot *s = &bw_sl[i];
        uint32_t T, e;
        env[i] = 0;
        if (!s->st) continue;
        T = bw_decay_ms(&RS_RINGS[s->ring]); e = bw_level(s, now); env[i] = e;
        if (e) s->st = 1; else if (s->st == 1) s->st = 2;
        if (s->st == 1) { s->f += (int32_t)st; if (s->f > 256) s->f = 256; n++; if (T > *Tm) *Tm = T; }
        else { s->f -= (int32_t)st; if (s->f <= 0) { s->f = 0; s->st = 0; } }
    }
    return n;
}
/* every bell played, forgotten: no bowl, still water, and no ring counted as struck (the pictures that follow strikes start again). The sound is stopped by the caller. */
static void bw_clear(void)
{
    uint32_t i;
    for (i = 0; i < BW_NS; i++) bw_sl[i].st = 0;
    for (i = 0; i < RS_NRINGS; i++) bw_struck[i] = 0;
    bw_wclear();
    bw_shown = 0;
    bw_scan = bw_last;
}
/* a page drawn after a while away: the rings that sound now are in the pool, whole, and the water is still (it takes up again from the next strike) */
static void bw_rebuild(uint32_t now)
{
    uint32_t i;
    for (i = 0; i < BW_NS; i++) bw_sl[i].st = 0;
    bw_wclear();
    for (i = 0; i < RS_NRINGS; i++) {
        uint32_t t = bw_struck[i];
        uint32_t lv = t ? rs_ring_level(i) : 0u;
        if (lv || (t && PL_STAY(set.pool) == 3u)) {                  /* (STAY until cleared: a bowl stays through a visit to another page) */
            bw_slot *s = bw_take();
            uint32_t down = (256u - bw_env_of(i, now, bw_decay_ms(&RS_RINGS[i]))) / 48u;      /* (how far down it is: the strike's age says, 48 of 256 to the octave) */
            if (s->st && s->seq > t) continue;                  /* (the places are all taken, and the bowl in this one came later) */
            bw_slot_set(s, i, t, 256);
            s->t0 = t;                                          /* (it has been struck already: no splash) */
            s->lp = (uint16_t)lv;
            s->pk = (uint16_t)(down > 15u ? 65535u : ((uint32_t)lv << down) > 65535u ? 65535u : lv << down);
        }
    }
    bw_scan = now;
}

/* the water for one frame: new strikes give their splashes, then the steps that are due (a step is 25 ms, three at most), each with the pushes of the rings that sound */
static void bw_water(uint32_t now, const uint32_t *env, uint32_t Tm, uint32_t wasl)
{
    uint32_t i, steps, any = 0;
    int32_t damp;
    for (i = 0; i < BW_NS; i++) {
        bw_slot *s = &bw_sl[i];
        if (s->st != 1u || !env[i]) continue;
        any++;
        if (bw_struck[s->ring] != s->t0) { s->t0 = bw_struck[s->ring]; bw_retune(s); bw_seed(s, env[i]); }      /* (a new strike: the pitch it was struck at) */
    }
    if (!wasl && bw_live) bw_wt = now;
    if (!bw_live) return;
    steps = bw_due(now, bw_wt, &bw_wt);
    damp = (int32_t)(204800u / Tm); damp = damp < 24 ? 24 : damp > 400 ? 400 : damp;
    while (steps--) {
        if (any) for (i = 0; i < BW_NS; i++) if (bw_sl[i].st == 1u && env[i]) bw_drive(&bw_sl[i], env[i], any);
        bw_step(damp, any);
    }
    if (!any && bw_mx < 14) bw_wclear();                  /* every ring is silent and the water has settled: it stops */
}

/* one bowl, drawn on the pool's canvas: cx the middle, gy the lowest row, R and H its half width and depth. The outline is the bowl's, as an
 * ellipse, its rim wobbling by the strike; the water has a level that rocks, ripples when struck, and a drop or two thrown up. */
static void bw_bowl(int32_t cx, int32_t gy, int32_t R, int32_t H, uint32_t ring, uint32_t env, uint32_t age)
{
    int32_t d, hw, off, wob16, ws, x, sl, rim;
    uint16_t oc, wc, bc = VZ_PACK(244, 242, 236);              /* (the bowl's own colour inside: the ripples do not show through it) */
    rim = gy - H + 1;
    oc = mo_mix(C_OFF, C_ACT, env);
    wc = mo_mix(mo_mix(C_BG, C_ACC, 150), C_ACC, env);          /* (the look's colours: light water, then the accent as the ring sounds) */
    wob16 = (((1 + R / 5) * 16 * (int32_t)env) >> 8) * rs_sine(bw_ps) >> 15;
    ws = (H + 1) / 3 + 1;                                       /* the water's surface, in rows down from the rim */
    sl = (rs_sine(bw_pi) * 3 >> 16) * (int32_t)env >> 8;        /* it rocks while the ring rings: a pixel up one side and down the other */
    for (d = 0; d < H; d++) {
        int32_t k = H - d;
        hw = R * (int32_t)vz_isqrt((uint32_t)(H * H - d * d)) / H;
        off = (wob16 * (k * k) / (H * H) + (wob16 < 0 ? -8 : 8)) / 16;
        if (d >= H - 1) { for (x = -hw; x <= hw; x++) cv_pset(cx + x + off, rim + d, oc); continue; }       /* the bottom */
        for (x = -hw + 1; x < hw; x++) {
            int32_t w = ws + (R ? sl * x / R : 0) + (env > 64u && ((x + (int32_t)(bw_pw >> 27)) & 3) == 0 ? 1 : 0);
            cv_pset(cx + x + off, rim + d, d >= w ? wc : bc);
        }
        cv_pset(cx - hw + off, rim + d, oc); cv_pset(cx + hw + off, rim + d, oc);
    }
    if (env > 40u && age < 1400u) {                              /* drops: one, two when the strike is hard, thrown up and falling */
        uint32_t n = env > 150u ? 2u : 1u, i;
        for (i = 0; i < n; i++) {
            uint32_t h = bw_hash(ring * 977u + i * 131u + bw_struck[ring]), fl = 420u + (h & 255u), a;
            int32_t dx = (int32_t)((h >> 8) % (uint32_t)(R > 2 ? R : 3)) - R / 2, up;
            if (age >= fl) continue;
            a = age * 256u / fl;                                  /* 0..256 across the flight */
            up = (int32_t)((a * (256u - a) >> 8) * (uint32_t)(3 + R / 2 + (int32_t)(env >> 7)) >> 6);   /* a parabola, apex 4 to 12 pixels */
            cv_rect(cx + dx, rim - 2 - up, 2, 2, mo_mix(mo_mix(C_BG, C_ACC, 190), C_ACC, env));
        }
    }
}
static void bw_bowls(uint32_t now, const uint32_t *env)         /* the bowls, each on a ledge, over the water */
{
    uint32_t i;
    for (i = 0; i < BW_NS; i++) {
        const bw_slot *s = &bw_sl[i];
        int32_t cx = (s->cx16 + 8) >> 4;
        if (!s->st || s->rd < 2u || s->hd < 2u) continue;
        cv_rect(cx - s->rd - 3, BW_GY + 1, 2 * s->rd + 7, 2, VZ_PACK(154, 152, 145));          /* (the wall's colour) */
        bw_bowl(cx, BW_GY, s->rd, s->hd, s->ring, env[i], now - bw_struck[s->ring]);
    }
}
static void bw_readout(const rs_ring *r)
{
    uint32_t amp[8], inc[8];
    st_begin(178, 22);
    ui_ro(4, 2, GL_SIZE, fm_u((uint32_t)bw_wp), "%", C_INK);
    ui_ro(84, 2, GL_TIME, fm_s1(r->decay_cs), "s", C_INK);
    ui_ro(164, 2, GL_PARTS, fm_u(bw_heard(r, amp, inc)), 0, C_INK);
    st_end();
}
/* the page is drawn (a ring, a view or the partials heard changed): the ring for the title and the readout is set; after a while away the bowls are made again from what sounds */
static void bw_prepare(const rs_ring *r, uint32_t ring, uint32_t now)
{
    uint32_t stale = now - bw_last > 400u;
    vz_bowl_make(&ui_bw, r, &ui_pool, BW_W, BW_H);
    bw_wp = ui_bw.wp;
    if (stale) { bw_rebuild(now); bw_cost = 0; bw_slow = 0; bw_skip = 0; }          /* (a page back after a while: the guard starts from fast frames) */
    bw_ring = ring;
    bw_last = now;
}
/* one frame: time moves on, the bowls come and go, the water takes its steps, and the pool, with its bowls, is drawn. full: the readout as well, and everything */
static void bw_frame(const rs_ring *r, uint32_t now, uint32_t full)
{
    uint32_t dt = now - bw_last, env[BW_NS], Tm = 3000u, wasl = bw_live, n, i, draw;
    if (dt > 200u) dt = 200u;
    bw_last = now;
    bw_pi += (uint32_t)(250u * dt) * 4295u;                      /* 2^32 / 10^6 a millihertz-millisecond */
    bw_ps += (uint32_t)(1400u * dt) * 4295u;
    bw_pw += (uint32_t)(2400u * dt) * 4295u;
    bw_track(now, dt, env, &Tm);
    bw_layout();
    bw_water(now, env, Tm, wasl);
    bw_scan = now;
    for (i = 0, n = 0; i < BW_NS; i++) if (bw_sl[i].st) n++;
    draw = full || !bw_skip || !bw_live || !wasl || (bw_odd ^= 1u);      /* (slow: every other frame while the water moves, never the first, the last or a whole page) */
    if (draw && (full || bw_live || wasl || n || bw_shown)) {     /* (the pool is drawn while the water moves or a bowl is in it, and once more as the last of either stops) */
        bw_pool_draw();
        bw_bowls(now, env);
        cv_blit(8, 44);
    }
    if (bw_live || wasl) bw_guard(fm1_ms - now);                   /* (what this frame took) */
    bw_shown = n ? 1u : 0u;
    if (full) bw_readout(r);
}

/* ---- the exhibition (3.2.2): the piece's own rings; the title and the readout follow the ring struck last */
static uint8_t bw_xs[SM_N] __attribute__((section(".pool")));       /* the exhibition's piece: the rings it plays, lowest pitch first */
static uint32_t bw_xn;
static uint32_t bw_lmove;                       /* when the title last moved to follow the ring struck last (bw_lring, setmotion.h) */

/* the exhibition's piece: the rings of a plan, each once, lowest pitch first (by_pitch is the app's order of all the rings) */
static void bw_exh_set(const sp_plan *P)
{
    uint32_t seen[(RS_NRINGS + 31u) / 32u], i;
    for (i = 0; i < sizeof seen / sizeof seen[0]; i++) seen[i] = 0;
    for (i = 0; i < P->n; i++) if (P->e[i].ring < RS_NRINGS) seen[P->e[i].ring >> 5] |= 1u << (P->e[i].ring & 31u);
    bw_xn = 0;
    for (i = 0; i < SM_N && bw_xn < SM_N; i++) { uint32_t r = by_pitch[i]; if (r < RS_NRINGS && (seen[r >> 5] >> (r & 31u) & 1u)) bw_xs[bw_xn++] = (uint8_t)r; }
    bw_lring = 0xFFFFFFFFu; bw_lmove = 0;
}
static uint32_t bw_xpos(uint32_t ring)           /* a ring's place in the piece's row (0xFFFFFFFF if it is not in it) */
{
    uint32_t i;
    for (i = 0; i < bw_xn; i++) if (bw_xs[i] == ring) return i;
    return 0xFFFFFFFFu;
}
/* the ring the title and the readout are for in the exhibition: the one struck last, moved to at most every 1.2 s (the page is drawn again at each move) */
static uint32_t bw_exh_ring(uint32_t now)
{
    uint32_t here = bw_xpos(bw_ring) != 0xFFFFFFFFu;
    if (bw_lring < RS_NRINGS && bw_lring != bw_ring && bw_xpos(bw_lring) != 0xFFFFFFFFu && (!here || now - bw_lmove >= 1200u)) return bw_lring;
    return here ? bw_ring : bw_xs[0];
}


#endif
