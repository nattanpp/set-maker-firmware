/* SPDX-License-Identifier: GPL-3.0-only */
/* Sand on a plate: what sounds now, as grains that settle where a round plate would rest.
 *
 * The plate is the one the VIBRATE picture draws (setviz.h): each partial takes one vibration mode of a free circular plate,
 * lowest partial to the lowest mode, weighted by its level over a 36 dB window, with the phase the ring's own id gives it.
 * Here the partials are the live ones, read from the voices, so a chord is one plate shaken by every ring that sounds, a
 * track's loops shake it too, and as the high partials fade the figure changes. Sand does what sand does on a plate: a
 * grain hops about wherever the plate moves under it, in proportion to how far, and stays where it does not move. Grains
 * leave the moving parts and pile up on the rest lines, and when the sound is gone they lie still.
 *
 * Integers only, no float and no 64-bit division. The grains move from the main loop (20 times a second), never from the audio
 * interrupt. The motion is deterministic: the same sound in the same order gives the same sand. It is drawn on the FM-1 only;
 * the site has no twin of it, unlike the four pictures of setviz.h. */
#ifndef SETSAND_H
#define SETSAND_H
#include "setviz.h"

#define SD_N 480u                               /* grains */
#define SD_S 104                                /* the plate's box, in pixels (the disc is a little less) */

typedef struct {
    int32_t A[8], B[8];                         /* the figure: per mode the two Q12 coefficients of cos and sin of the angle */
    int32_t level;                              /* 0 to 255: how hard the plate moves now (0 is silence) */
    uint32_t rings, parts;                      /* what sounds: voices, and partials among them */
    uint32_t rng;
    uint8_t ready;
    uint8_t x[SD_N], y[SD_N];                   /* a grain is 2 by 2 pixels, this is its top left corner in the box */
} sd_t;

static uint32_t sd_rand(sd_t *s)                /* xorshift32 */
{
    uint32_t r = s->rng;
    r ^= r << 13; r ^= r >> 17; r ^= r << 5;
    s->rng = r;
    return r;
}

static int32_t sd_inside(int32_t x, int32_t y, int32_t keep)   /* a grain at (x, y) lies on the plate, keep pixels from its rim */
{
    int32_t sx = 2 * x + 2 - SD_S, sy = 2 * y + 2 - SD_S, r = SD_S - 2 - 2 * keep;
    return x >= 0 && y >= 0 && x <= SD_S - 2 && y <= SD_S - 2 && sx * sx + sy * sy <= r * r;
}

static void sd_init(sd_t *s)                    /* the sand starts evenly spread, always the same way */
{
    uint32_t i;
    s->rng = 0x2545F491u;
    for (i = 0; i < SD_N; i++) {
        int32_t x, y;
        do { x = (int32_t)(sd_rand(s) % (uint32_t)(SD_S - 1)); y = (int32_t)(sd_rand(s) % (uint32_t)(SD_S - 1)); } while (!sd_inside(x, y, 2));
        s->x[i] = (uint8_t)x; s->y[i] = (uint8_t)y;
    }
    for (i = 0; i < 8; i++) s->A[i] = s->B[i] = 0;
    s->level = 0; s->rings = s->parts = 0;
    s->ready = 1;
}

/* read what sounds now and make the plate's figure from it. With nothing sounding the figure is kept and the level is 0. */
static void sd_collect(sd_t *s)
{
    uint32_t v, p, k, amax = 0, nr = 0, np = 0;
    int32_t A[8], B[8], big = 0, db, sh = 0;
    for (k = 0; k < 8u; k++) A[k] = B[k] = 0;
    for (v = 0; v < RS_NV; v++) {
        if (!rs_v[v].live) continue;
        for (p = 0; p < RS_NP; p++)
            if (rs_v[v].step[p] && rs_v[v].a[p] >= RS_A_FLOOR && rs_v[v].a[p] > amax) amax = rs_v[v].a[p];
    }
    if (!amax) { s->level = 0; s->rings = s->parts = 0; return; }
    db = vz_dbq8(vz_log2(amax) - 30 * 65536);                   /* the loudest partial, 0 dB being full scale */
    s->level = (db + 72 * 256) * 255 / (48 * 256);              /* -24 dB and up (a ring just struck) is 255, -72 dB is 0 */
    if (s->level < 0) s->level = 0;
    if (s->level > 255) s->level = 255;
    for (v = 0; v < RS_NV; v++) {
        uint32_t idx[RS_NP], nu = 0, j, ri = (uint32_t)(rs_v[v].tag & 255u);
        const rs_ring *r = 0;
        if (!rs_v[v].live) continue;
        for (p = 0; p < RS_NP; p++)
            if (rs_v[v].step[p] && rs_v[v].a[p] >= RS_A_FLOOR) idx[nu++] = p;
        if (!nu) continue;
        for (k = 1; k < nu; k++) {                               /* lowest partial first, as the picture takes them */
            uint32_t t = idx[k];
            for (j = k; j > 0 && rs_v[v].step[idx[j - 1u]] > rs_v[v].step[t]; j--) idx[j] = idx[j - 1u];
            idx[j] = t;
        }
        if (ri >= 1u && ri <= RS_NRINGS) r = &RS_RINGS[ri - 1u];   /* a key's or a track's ring: its own phases, so one ring's plate is the one on BOWL */
        nr++;
        for (k = 0; k < nu && k < 8u; k++) {
            uint32_t a = rs_v[v].a[idx[k]], ph;
            int32_t d = vz_dbq8(vz_log2(a) - vz_log2(amax)), w = 4096 + d * 4 / 9;
            if (w < 0) w = 0;
            ph = r ? ((r->idhash >> (4u * k)) ^ (r->idhash >> ((4u * k + 13u) & 31u))) & 15u
                   : ((rs_v[v].step[idx[k]] >> 20) ^ (k * 5u) ^ v) & 15u;
            A[k] += (w * rs_sine((ph << 28) + 0x40000000u)) >> 6;       /* Q21: 24 voices still fit in 32 bits */
            B[k] += (w * rs_sine(ph << 28)) >> 6;
            np++;
        }
    }
    s->rings = nr; s->parts = np;
    for (k = 0; k < 8u; k++) {
        int32_t a = A[k] < 0 ? -A[k] : A[k], b = B[k] < 0 ? -B[k] : B[k];
        if (a > big) big = a;
        if (b > big) big = b;
    }
    if (!big) return;
    while ((big >> sh) >= 4096) sh++;                           /* every coefficient under 4096, so the squares add up in 32 bits */
    {
        int32_t a32[8], b32[8];
        uint32_t n2 = 0, nrm;
        for (k = 0; k < 8u; k++) {
            a32[k] = A[k] >> sh; b32[k] = B[k] >> sh;
            n2 += (uint32_t)(a32[k] * a32[k]) + (uint32_t)(b32[k] * b32[k]);
        }
        nrm = vz_isqrt(n2);
        if (nrm < 1u) nrm = 1u;
        for (k = 0; k < 8u; k++) { s->A[k] = a32[k] * 4096 / (int32_t)nrm; s->B[k] = b32[k] * 4096 / (int32_t)nrm; }
    }
}

/* how far the plate moves at one point, 4096 being the strength of the figure as a whole: the same sum as vz_vib_px, with the
 * modes' two coefficients already added up over the voices. (sx, sy) are in half pixels from the centre, R2 the plate's radius. */
static int32_t sd_field(const sd_t *s, int32_t sx, int32_t sy, int32_t R2)
{
    int32_t rr = (int32_t)vz_isqrt((uint32_t)(sx * sx + sy * sy)), rq, zc, zs, k, v = 0, i;
    int32_t c[6], sn[6], rp[6];
    if (rr > R2) rr = R2;
    rq = rr * 4096 / R2;
    if (rr) { zc = sx * 32768 / rr; zs = sy * 32768 / rr; } else { zc = 32768; zs = 0; }
    c[0] = 32768; sn[0] = 0; rp[0] = 4096;
    for (i = 1; i < 6; i++) {
        c[i] = (c[i - 1] * zc - sn[i - 1] * zs) >> 15;
        sn[i] = (c[i - 1] * zs + sn[i - 1] * zc) >> 15;
        rp[i] = (rp[i - 1] * rq) >> 12;
    }
    for (k = 0; k < 8; k++) {
        int32_t m = VZ_MODE_M[k], cyc, cosr, rad, ang;
        if (!s->A[k] && !s->B[k]) continue;
        cyc = (((int32_t)VZ_MODE_N[k] * 4096 - 1188) * rq) >> 1;
        cosr = rs_sine(((uint32_t)cyc << 8) + 0x40000000u);
        rad = (rp[m] * cosr) >> 15;
        ang = (c[m] * s->A[k] - sn[m] * s->B[k]) >> 15;
        v += (rad * ang) >> 12;
    }
    return v;
}

/* one frame of sand. A grain may hop when the plate moves under it: the more it moves, and the louder it sounds, the likelier
 * the hop and the longer it is. It lands only if the plate moves less there, or not much more than here (the more it moves, the
 * more more it allows), so grains leave the parts that move, slide along into the parts that rest, and stay: a grain on a rest
 * line hardly ever hops, and where it does it comes back. */
static void sd_step(sd_t *s, uint32_t gain)
{
    uint32_t i;
    int32_t R2 = SD_S - 2;
    if (s->level <= 0) return;
    for (i = 0; i < SD_N; i++) {
        int32_t x = s->x[i], y = s->y[i], a, a1, mag, st, nx, ny, room;
        uint32_t r;
        a = sd_field(s, 2 * x + 2 - SD_S, 2 * y + 2 - SD_S, R2);
        if (a < 0) a = -a;
        if (a > 8191) a = 8191;
        mag = (a * s->level) >> 8;                              /* 0 to 8160 */
        mag = mag * (int32_t)gain >> 2;                         /* (gain, in quarters: 4 is as it was; the personal settings' WAVES: 2 calm, 6 strong, 8 wild) */
        r = sd_rand(s);
        if ((int32_t)(r & 4095u) >= (mag * mag) >> 8) continue; /* it stays where it is */
        st = 1 + (mag >> 7);
        if (st > 16) st = 16;
        nx = x + (int32_t)((((r >> 12) & 255u) * (uint32_t)(2 * st + 1)) >> 8) - st;
        ny = y + (int32_t)((((r >> 20) & 255u) * (uint32_t)(2 * st + 1)) >> 8) - st;
        if (!sd_inside(nx, ny, 2)) continue;                    /* it does not leave the plate */
        a1 = sd_field(s, 2 * nx + 2 - SD_S, 2 * ny + 2 - SD_S, R2);
        if (a1 < 0) a1 = -a1;
        room = (int32_t)(((r >> 4) & 255u) * (uint32_t)mag >> 9);
        if (a1 > a + room) continue;                            /* it would land where the plate moves more: it stays */
        s->x[i] = (uint8_t)nx; s->y[i] = (uint8_t)ny;
    }
}

#endif
