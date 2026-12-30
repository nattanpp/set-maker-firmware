/* SPDX-License-Identifier: GPL-3.0-only */
/* The bowl picture of the TONE page (EDIT, the second picture), alive (3.2.1). Drawn on the FM-1 only: the site has no twin of it, so
 * unlike setviz.h's still pictures it is not covered by the pixel parity test. What is still is the same as the site's: the sand of the
 * plate (tests/setui_test.c compares every pixel of it with vz_vib_px) and the bowl's width and depth (vz_bowl_make). Integers only, no
 * 64-bit arithmetic, no division in anything the audio interrupt runs; every step is one call from the main loop that draws a frame and
 * returns at once.
 *
 *   SIZE     when the ring changes the bowl grows or shrinks to the new one in about half a second, and the SIZE number runs with it.
 *   STRIKE   a ring is struck (a key, a track, MIDI: any strike of the ring shown): the rim of the bowl wobbles in and out and ripples
 *            run over the water in it, and drops of water are thrown up out of it (the harder the strike, the more and the higher).
 *            It all dies away over the ring's own decay time (the TIME under the picture, as DECAY sets it), as a square, so it is gone at
 *            the end and not left small. A low ring wobbles slower than a high one.
 *   REST     a bowl at rest is not still: the water in it rocks slowly.
 *   PLATE    the parts of the plate that move rise and fall, each partial's mode at its own slow rate (the higher the partial, the
 *            faster), a little faster and stronger while the ring sounds, with lines of equal height running over it. The sand lies
 *            where it lay. It is a picture drawn from
 *            the ring's numbers, as the site's is: not a simulation of the bowl.
 *
 *   STRIP    (3.2.2) under the picture, a row of small bowls, one for each ring of the set around the cursor (nine at most, each as
 *            wide as its own ring's bowl, the one shown marked). Each rings when its ring is struck, the same way, smaller, whether
 *            the strike came from a key, a track or the exhibition playing by itself. In the exhibition the row is the piece's own rings
 *            and the big bowl follows the last one struck.
 *
 * The plate's maps (ten bytes a pixel of a 96 by 96 square, 92 KB) are in the pool, which the 96 KB of RAM does not hold. */
#ifndef SETBOWL_H
#define SETBOWL_H
#include <stdint.h>

#define BW_W 128                                /* the bowl's canvas */
#define BW_H 72
#define BW_S 96                                 /* the plate's, a square */
#define BW_NM 8u                                /* modes (partials heard) */
#define BW_MS_MAX 12000u                        /* the longest a strike is shown, whatever the ring's decay */

static uint8_t bw_nod[BW_S * BW_S] __attribute__((section(".pool")));              /* the sand: 255 where it lies, 0 where the plate moves */
static uint8_t bw_cls[BW_S * BW_S] __attribute__((section(".pool")));              /* 0 outside the plate, 1 its edge, 2 the plate */
static int8_t bw_map[BW_NM][BW_S * BW_S] __attribute__((section(".pool")));        /* what each partial's mode does at each pixel, -127..127 */
static uint32_t bw_ring = 0xFFFFFFFFu;         /* the ring shown */
static uint32_t bw_pkey = 0xFFFFFFFFu;          /* the ring and the partials heard the maps were made for */
static uint32_t bw_last, bw_fade0, bw_pc;       /* the last frame, when the plate came up, a frame count */
static uint32_t bw_ph[BW_NM];                   /* each mode's phase (a turn is 2^32) */
static uint32_t bw_pi, bw_ps, bw_pw;            /* the phases of the water's slow rocking, the rim's wobble and the ripples */
static int32_t bw_n;                            /* modes in the maps */
static int32_t bw_R16, bw_H16, bw_tR16, bw_tH16;    /* the bowl's half width and depth as shown and as wanted, in sixteenths of a pixel */
static int32_t bw_yb, bw_wp, bw_wps = -1;       /* the bowl's lowest row, its width in percent (wanted, and as last written) */
static uint32_t bw_fs, bw_fw;                   /* the wobble's rate and the ripples' (millihertz) for the ring shown */

/* how long a strike is shown: the ring's decay as DECAY sets it (x0.25 to x4), between 0.6 s and 12 s */
static uint32_t bw_decay_ms(const rs_ring *r)
{
    uint32_t ms = (uint32_t)r->decay_cs * 10u * (1u << (set.dscale % 5u)) / 4u;
    return ms < 600u ? 600u : ms > BW_MS_MAX ? BW_MS_MAX : ms;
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

/* ---- the plate: the sand, and what each mode does at each pixel (the same sum as vz_vib_px, kept apart per mode) */
static void bw_plate_build(const vz_vib *g)
{
    int32_t x, y, S = g->S, R2 = S - 2, k, inv = g->n > 0 ? 128 * 65536 / g->norm : 0;
    bw_n = g->n;
    for (y = 0; y < S; y++)
        for (x = 0; x < S; x++) {
            uint32_t ix = (uint32_t)(y * S + x);
            int32_t sx = 2 * x + 1 - S, sy = 2 * y + 1 - S, rr = (int32_t)vz_isqrt((uint32_t)(sx * sx + sy * sy));
            int32_t rq, zc, zs, v = 0, vn, a, i, c[6], s[6], rp[6];
            bw_nod[ix] = 0;
            if (rr > R2) { bw_cls[ix] = 0; continue; }
            if (rr >= R2 - 1) { bw_cls[ix] = 1; continue; }
            bw_cls[ix] = 2;
            if (g->n < 1) continue;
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
                int32_t t = (((rad * ang) >> 15) * g->w[k]) >> 12, q;
                v += t;
                q = (t * inv) >> 16;            /* (the mode's part of the figure, in 1/32 of the figure's own strength) */
                bw_map[k][ix] = (int8_t)(q > 127 ? 127 : q < -127 ? -127 : q);
            }
            vn = v * 4096 / g->norm;
            a = vn < 0 ? -vn : vn;
            i = a >= 300 ? 0 : 255 - a * 255 / 300;
            bw_nod[ix] = (uint8_t)i;
        }
}
/* the colour of a pixel of sand and no motion: what vz_vib_px gives (the test compares them) */
static uint16_t bw_sand_px(uint32_t ix)
{
    uint32_t cl = bw_cls[ix], i = bw_nod[ix];
    if (cl == 0u) return 0;
    if (cl == 1u) return VZ_PACK(154, 152, 145);
    if (bw_n < 1) return VZ_PACK(244, 244, 242);
    return VZ_PACK(244 - 168 * i / 255, 244 - 105 * i / 255, 242 - 102 * i / 255);
}
/* the plate for one frame; amp 0..256 is how far the moving parts go */
static void bw_plate_frame(uint32_t amp)
{
    int32_t cs[BW_NM], k, x, y;
    for (k = 0; k < bw_n; k++) cs[k] = rs_sine(bw_ph[k]) >> 7;
    cv_begin(BW_S, BW_S, C_BG);
    for (y = 0; y < BW_S; y++)
        for (x = 0; x < BW_S; x++) {
            uint32_t ix = (uint32_t)(y * BW_S + x);
            int32_t sum = 0, u, t, pr, pg, pb, ln;
            if (!bw_cls[ix]) continue;
            if (bw_cls[ix] == 1u || bw_n < 1) { cv_pset(x, y, bw_sand_px(ix)); continue; }
            for (k = 0; k < bw_n; k++) sum += (int32_t)bw_map[k][ix] * cs[k];
            u = 128 + ((sum * (int32_t)amp) >> 14);                 /* (0 lightest .. 256 darkest) */
            u = u < 0 ? 0 : u > 256 ? 256 : u;
            pr = 255 + ((-62 * u) >> 8); pg = 255 + ((-34 * u) >> 8); pb = 252 + ((-30 * u) >> 8);        /* paper, and the same towards teal */
            ln = (int32_t)((u + 16) & 31); if (ln > 16) ln = 32 - ln;       /* the lines of equal height, every eighth of the way: they run over the plate as it moves */
            if (ln < 3 && u > 0 && u < 256) { ln = ((3 - ln) * 16 * (int32_t)amp) >> 8; pr -= ln; pg -= ln * 3 / 4; pb -= ln * 3 / 4; }   /* (and are not there while the plate is still) */
            t = (int32_t)bw_nod[ix]; t += t >> 7;                    /* the sand, over it */
            pr += ((int32_t)VZ_TEAL_R - pr) * t >> 8; pg += ((int32_t)VZ_TEAL_G - pg) * t >> 8; pb += ((int32_t)VZ_TEAL_B - pb) * t >> 8;
            cv_pset(x, y, VZ_PACK(pr, pg, pb));
        }
}

/* ---- the bowl in section, with water in it */
#define BW_ND 9u                                /* the most drops in the air */
static uint32_t bw_hash(uint32_t a) { a ^= a >> 16; a *= 0x45D9F3Bu; a ^= a >> 16; a *= 0x45D9F3Bu; a ^= a >> 16; return a; }
static void bw_bowl_frame(uint32_t env, uint32_t age, uint32_t T)
{
    static int16_t wo[2 * BW_H], wi[2 * BW_H], sf[BW_W];       /* outer and inner half width at two sub-rows a row; the water's surface at each column */
    int32_t R16 = bw_R16, H16 = bw_H16, wall = R16 / 8, cx16 = BW_W * 8, yb = bw_yb, cy16, Hi, Ri, A, wob, ys0, A1, A2, c1, c2, x, y, j;
    int32_t wr, wg, wb;
    if (wall < 16) wall = 16;
    cy16 = (yb + 1) * 16 - H16;                                 /* the rim */
    Hi = H16 - wall; Ri = R16 - wall;
    A = R16 / 9; if (A > 72) A = 72;                            /* the rim moves a ninth of the half width, four pixels and a half at most */
    wob = ((A * (int32_t)env) >> 8) * rs_sine(bw_ps) >> 15;
    for (j = 0; j < 2 * BW_H; j++) {                            /* the walls, at two heights a row */
        int32_t dy = j * 8 + 4 - cy16, k = H16 - dy, off;
        wo[j] = -1; wi[j] = 0;
        if (dy < 0 || dy >= H16) continue;
        off = wob * (k * k) / (H16 * H16);                      /* the rim moves most, the bottom not at all */
        wo[j] = (int16_t)(R16 * (int32_t)vz_isqrt((uint32_t)(H16 * H16 - dy * dy)) / H16 + off);
        if (dy < Hi && Ri > 0) wi[j] = (int16_t)(Ri * (int32_t)vz_isqrt((uint32_t)(Hi * Hi - dy * dy)) / Hi + off);
    }
    ys0 = cy16 + Hi * 45 / 100;                                 /* the water's level at rest */
    A1 = 18 + (((int32_t)env * 18) >> 8);                       /* a slow tilt, and ripples while the bowl rings */
    A2 = ((int32_t)env * 44) >> 8;
    c1 = rs_sine(bw_pi); c2 = rs_sine(bw_pw);
    for (x = 0; x < BW_W; x++) {
        int32_t t15 = (x * 16 + 8 - cx16) * 32768 / R16, s1, s2;
        t15 = t15 > 32767 ? 32767 : t15 < -32767 ? -32767 : t15;
        s1 = rs_sine((uint32_t)(t15 * 32768));
        s2 = rs_sine((uint32_t)t15 * 262144u + 0x40000000u);      /* (four ripples across the bowl) */
        sf[x] = (int16_t)(ys0 + ((A1 * ((s1 * c1) >> 15)) >> 15) + ((A2 * ((s2 * c2) >> 15)) >> 15));
    }
    wr = (int32_t)VZ_TEAL_R - (int32_t)((30u * env) >> 8); wg = (int32_t)VZ_TEAL_G - (int32_t)((27u * env) >> 8); wb = (int32_t)VZ_TEAL_B - (int32_t)((24u * env) >> 8);
    cv_begin(BW_W, BW_H, C_BG);
    for (y = 0; y < BW_H; y++) {
        if (y == yb + 1) { for (x = 0; x < BW_W; x++) cv_pset(x, y, VZ_PACK(212, 210, 202)); continue; }
        if (wo[2 * y] < 0 && wo[2 * y + 1] < 0) continue;
        for (x = 0; x < BW_W; x++) {
            int32_t ax = x * 16 + 8 - cx16, sw = 0, sc = 0, q, cr, cg, cb, wf, dd;
            if (ax < 0) ax = -ax;
            for (q = 0; q < 2; q++) {
                int32_t o = wo[2 * y + q], co, ci = 0;
                if (o < 0) continue;
                co = o - ax + 8; co = co < 0 ? 0 : co > 16 ? 16 : co;
                if (wi[2 * y + q] > 0) { ci = wi[2 * y + q] - ax + 8; ci = ci < 0 ? 0 : ci > 16 ? 16 : ci; if (ci > co) ci = co; }
                sw += co - ci; sc += ci;
            }
            if (!sw && !sc) continue;
            cr = 228; cg = 238; cb = 238;                       /* the cavity, and the water in it */
            if (sc) {
                wf = (y + 1) * 16 - sf[x]; wf = wf < 0 ? 0 : wf > 16 ? 16 : wf;
                cr += (190 - cr) * wf >> 4; cg += (220 - cg) * wf >> 4; cb += (222 - cb) * wf >> 4;
                dd = y * 16 + 8 - sf[x]; dd = dd < 0 ? -dd : dd;
                if (dd < 12) { int32_t lw = (12 - dd) * 6 / 12; cr += (110 - cr) * lw >> 3; cg += (162 - cg) * lw >> 3; cb += (164 - cb) * lw >> 3; }
            }
            cv_pset(x, y, VZ_PACK((sw * wr + sc * cr + (32 - sw - sc) * 255) >> 5, (sw * wg + sc * cg + (32 - sw - sc) * 255) >> 5,
                                  (sw * wb + sc * cb + (32 - sw - sc) * 255) >> 5));
        }
    }
    if (env && Ri > 0) {                                     /* the drops it throws up: each leaves the water at its own time and place, flies a high arc and falls back */
        uint32_t jd;
        for (jd = 0; jd < BW_ND; jd++) {
            uint32_t h = bw_hash(bw_struck[bw_ring] * 2654435761u + bw_ring + jd * 7919u), d = (h & 1023u) * (T * 30u / 100u) >> 10, F, q, e, u;
            int32_t Hh, x0, dx, rise, xc, yc;
            if (age < d) continue;
            q = (T - d) * 256u / T; e = q * q >> 8;             /* (how hard it still rang when this one left) */
            if (e < 56u) continue;
            F = 380u + e * 320u / 256u; if (F > T - d) F = T - d;
            if (F < 150u || age >= d + F) continue;
            u = (age - d) * 256u / F;
            Hh = 96 + (int32_t)(e * 26u * 16u / 256u);          /* the top of the arc: 6 to 32 pixels above the water */
            rise = (Hh * (int32_t)(u * (256u - u))) >> 14;
            x0 = cx16 + ((int32_t)(h >> 10 & 1023u) - 512) * (Ri * 7 / 10) / 512;
            dx = ((int32_t)(h >> 20 & 31u) - 16) * Hh / 64;     /* (it drifts to a side as it goes) */
            xc = (x0 + dx * (int32_t)u / 256) >> 4;
            if (xc < 0 || xc >= BW_W - 1) continue;
            if (rise < 16) continue;
            yc = (sf[xc] - rise) >> 4;
            if (yc < 0 || yc >= BW_H - 1) continue;
            cv_pset(xc, yc, VZ_PACK(70, 140, 142)); cv_pset(xc + 1, yc, VZ_PACK(70, 140, 142));
            cv_pset(xc, yc + 1, VZ_PACK(120, 176, 178)); cv_pset(xc + 1, yc + 1, VZ_PACK(120, 176, 178));
        }
    }
}

/* ---- the picture */
static void bw_readout(const rs_ring *r, int32_t wp)
{
    st_begin(144, 22);
    ui_ro(4, 2, GL_SIZE, fm_u((uint32_t)wp), "%", C_INK);
    ui_ro(84, 2, GL_TIME, fm_s1(r->decay_cs), "s", C_INK);
    ui_ro(164, 2, GL_PARTS, fm_u((uint32_t)ui_vb.n), 0, C_INK);
    st_end();
}
/* the page is drawn (a ring, a view or the partials heard changed): what to show is set, and the plate is made again if it must be */
static void bw_prepare(const rs_ring *r, uint32_t ring, uint32_t now)
{
    uint32_t key = ring | (uint32_t)set.heard << 8, stale = now - bw_last > 400u;
    int32_t span, q;
    vz_bowl_make(&ui_bw, r, &ui_pool, BW_W, BW_H);
    bw_tR16 = ui_bw.R * 16; bw_tH16 = ui_bw.Hd * 16; bw_yb = ui_bw.yb; bw_wp = ui_bw.wp;
    if (stale) { bw_R16 = bw_tR16; bw_H16 = bw_tH16; }          /* (the picture was not on show: it opens at the size, it does not grow to it) */
    vz_vib_make(&ui_vb, r, set.heard, BW_S);
    if (key != bw_pkey) { bw_plate_build(&ui_vb); bw_pkey = key; bw_fade0 = now; }
    else if (stale) bw_fade0 = now;
    bw_ring = ring;
    span = (vz_log2(ui_pool.pmax) - vz_log2(ui_pool.pmin)) >> 4;       /* the wobble goes from 1.0 to 1.9 Hz with the ring's pitch */
    q = span > 0 ? ((vz_log2(r->mhz ? r->mhz : 1u) - vz_log2(ui_pool.pmin)) >> 4) * 256 / span : 128;
    q = q < 0 ? 0 : q > 256 ? 256 : q;
    bw_fs = 1000u + (uint32_t)q * 900u / 256u;
    bw_fw = bw_fs * 17u / 10u;
    bw_last = now;
}
/* one frame: time moves on, the size goes a step, the bowl is drawn, and every other frame the plate. full: the readout as well */
static void bw_frame(const rs_ring *r, uint32_t now, uint32_t full)
{
    uint32_t dt = now - bw_last, T = bw_decay_ms(r), env = bw_env(now, T), k, rate, amp, ramp;
    int32_t d, wp;
    if (dt > 200u) dt = 200u;
    bw_last = now;
    d = bw_tR16 - bw_R16; bw_R16 += d * 3 / 8; if (d * 3 / 8 == 0) bw_R16 = bw_tR16;           /* (a third of the way a frame, and then it is there) */
    d = bw_tH16 - bw_H16; bw_H16 += d * 3 / 8; if (d * 3 / 8 == 0) bw_H16 = bw_tH16;
    bw_pi += (uint32_t)(250u * dt) * 4295u;                      /* 2^32 / 10^6 a millihertz-millisecond */
    bw_ps += (uint32_t)(bw_fs * dt) * 4295u;
    bw_pw += (uint32_t)(bw_fw * dt) * 4295u;
    rate = 256u + (env >> 1);
    for (k = 0; k < (uint32_t)bw_n; k++) bw_ph[k] += (uint32_t)(((280u + 130u * k) * rate >> 8) * dt) * 4295u;
    bw_bowl_frame(env, now - bw_struck[bw_ring], T);
    cv_blit(6, 48);
    if (full || !(bw_pc & 1u)) {
        ramp = now - bw_fade0; ramp = ramp >= 500u ? 256u : ramp * 256u / 500u;
        amp = (150u + (((256u - 150u) * env) >> 8)) * ramp >> 8;
        bw_plate_frame(amp);
        cv_blit(140, 44);
    }
    bw_pc++;
    wp = bw_R16 == bw_tR16 ? bw_wp : (bw_R16 * 100 + 464) / 928;        /* (928: the widest, 58 pixels, in sixteenths) */
    if (full || wp != bw_wps) { bw_readout(r, wp); bw_wps = wp; }
}

/* ---- the strip of small bowls (3.2.2) */
#define BW_SN 9u                                /* bowls in the strip at most */
#define BW_SW 232                               /* its canvas, at (4, 166), under the readout and above the hint row */
#define BW_SH 36
static uint8_t bw_xs[SM_N] __attribute__((section(".pool")));       /* the exhibition's piece: the rings it plays, lowest pitch first */
static uint32_t bw_xn;
static uint32_t bw_lmove;                       /* when the big bowl last moved to follow the ring struck last (bw_lring, setmotion.h) */

/* which bowls show: n rings, the cursor on one of them; the first shown and how many */
static void bw_win(uint32_t n, uint32_t cur, uint32_t *first, uint32_t *cnt)
{
    uint32_t f = 0;
    if (n > BW_SN) { f = cur > BW_SN / 2u ? cur - BW_SN / 2u : 0u; if (f > n - BW_SN) f = n - BW_SN; }
    *first = f; *cnt = n < BW_SN ? n : BW_SN;
}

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
/* the ring the big bowl shows in the exhibition: the one struck last, moved to at most every 1.2 s (the plate is made again at each move) */
static uint32_t bw_exh_ring(uint32_t now)
{
    uint32_t here = bw_xpos(bw_ring) != 0xFFFFFFFFu;
    if (bw_lring < RS_NRINGS && bw_lring != bw_ring && bw_xpos(bw_lring) != 0xFFFFFFFFu && (!here || now - bw_lmove >= 1200u)) return bw_lring;
    return here ? bw_ring : bw_xs[0];
}

/* one small bowl, drawn on the strip's canvas: cx the middle, gy the lowest row. The outline is the big bowl's, as an ellipse, its rim
 * wobbling by the strike; the water has a level that rocks, ripples when struck, and a drop or two thrown up. */
static void bw_mini(int32_t cx, int32_t gy, const rs_ring *r, uint32_t ring, uint32_t now, uint32_t mark)
{
    vz_bowl g;
    uint32_t T = bw_decay_ms(r), env = bw_env_of(ring, now, T), age = ring < RS_NRINGS ? now - bw_struck[ring] : 0u;
    int32_t R, H, d, hw, off, wob16, ws, x, sl, rim;
    uint16_t oc, wc;
    vz_bowl_make(&g, r, &ui_pool, BW_W, BW_H);
    R = 3 + g.R * 9 / 58; if (R > 12) R = 12;
    H = g.Hd * R / (g.R ? g.R : 1); if (H < 4) H = 4; if (H > 12) H = 12;
    rim = gy - H + 1;
    oc = mark ? C_ACT : mo_mix(C_OFF, C_ACT, env);
    wc = mo_mix(RGB(150, 190, 192), RGB(70, 140, 142), env);
    wob16 = (((1 + R / 5) * 16 * (int32_t)env) >> 8) * rs_sine(bw_ps) >> 15;
    ws = (H + 1) / 3 + 1;                                       /* the water's surface, in rows down from the rim */
    sl = rs_sine(bw_pi) * 3 >> 16;                              /* it rocks: a pixel up one side and down the other */
    for (d = 0; d < H; d++) {
        int32_t k = H - d;
        hw = R * (int32_t)vz_isqrt((uint32_t)(H * H - d * d)) / H;
        off = (wob16 * (k * k) / (H * H) + (wob16 < 0 ? -8 : 8)) / 16;
        if (d >= H - 1) { for (x = -hw; x <= hw; x++) cv_pset(cx + x + off, rim + d, oc); continue; }       /* the bottom */
        for (x = -hw + 1; x < hw; x++) {
            int32_t w = ws + (R ? sl * x / R : 0) + (env > 64u && ((x + (int32_t)(bw_pw >> 27)) & 3) == 0 ? 1 : 0);
            if (d >= w) cv_pset(cx + x + off, rim + d, wc);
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
            up = (int32_t)((a * (256u - a) >> 8) * (uint32_t)(3 + R / 2 + (int32_t)(env >> 7)) >> 6);   /* a parabola, apex 4 to 10 pixels */
            cv_rect(cx + dx, rim - 2 - up, 2, 2, mo_mix(RGB(120, 176, 178), RGB(70, 140, 142), env));
        }
    }
    if (mark) cv_rect(cx - R, gy + 3, 2 * R + 1, 2, C_ACT);      /* the one shown */
}

/* the strip: rings[0..n) are the set around the cursor (cur one of them); first..first+cnt are shown. one canvas, one blit */
static void bw_strip(const uint8_t *win, uint32_t first, uint32_t cnt, uint32_t n, uint32_t cur, uint32_t now)
{
    uint32_t i;
    int32_t x0 = 12 + (int32_t)(BW_SN - cnt) * 13;
    cv_begin(BW_SW, BW_SH, C_BG);
    for (i = 0; i < cnt; i++) {
        uint32_t ring = win[i];
        if (ring < RS_NRINGS) bw_mini(x0 + (int32_t)i * 26, 27, &RS_RINGS[ring], ring, now, first + i == cur);
    }
    cv_rect(0, 34, BW_SW, 1, C_BAR);                             /* where the window is among all of them */
    if (n > cnt) { int32_t a = (int32_t)(first * (uint32_t)BW_SW / n), w = (int32_t)(cnt * (uint32_t)BW_SW / n); cv_rect(a, 34, w < 3 ? 3 : w, 1, C_OFF); }
    cv_blit(4, 166);
}

#endif
