/* SPDX-License-Identifier: GPL-3.0-only */
/* Hearing a set. A list of the rings a way made (what the keys play), and the plans for playing sets together: Set-maker's
 * "Play this set", "Play as one" and the Exhibition's listening modes (concert, all as one, layered, in sequence, in
 * dialogue). A plan is a list of events (ring, time, loudness), made here with integers only and played by the main loop.
 * The timings and the ring picks are the site's own; what the FM-1 cannot do (pan, reverb, 40 rings at once) is left out
 * or thinned, and docs say where. */
#ifndef SETPLAY_H
#define SETPLAY_H
#include "setlabel.h"

/* ---- a list of rings: what the keys play */
typedef struct { uint8_t ring, cut; uint32_t mhz; } sp_mem;
typedef struct { sp_mem m[SM_N]; uint16_t n; } sp_list;

/* the pitch a Correction cut gives a ring (the site's cut ring), in millihertz */
static uint32_t sm_cut_mhz(const sm_cor_t *s, uint32_t ring, uint32_t cut)
{
    int32_t p[6];
    if (!cut) return RS_RINGS[ring].mhz;
    sm_series(RS_RINGS[ring].idhash, sm_lg(s->target_mhz) - sm_rlg[ring], s->tol, p);
    return sm_shift_mhz(RS_RINGS[ring].mhz, p[cut > 5u ? 5u : cut]);
}

/* the set (or the left-out rings) of a made result, sorted by pitch, lowest first. Ordering keeps its ladder's order. */
static void sp_make_list(sp_list *L, const sm_res *R, const sm_all_t *a, int left_out)
{
    const uint8_t *ix = left_out ? R->tray : R->set, *cu = left_out ? R->tray_cut : R->set_cut;
    uint32_t n = left_out ? R->ntray : R->nset, i, j;
    L->n = (uint16_t)n;
    for (i = 0; i < n; i++) {
        sp_mem m;
        m.ring = ix[i]; m.cut = cu[i];
        m.mhz = R->way == WAY_CORRECTION ? sm_cut_mhz(&a->cor, m.ring, m.cut) : RS_RINGS[m.ring].mhz;
        if (R->way == WAY_ORDERING && !left_out) { L->m[i] = m; continue; }
        for (j = i; j > 0 && L->m[j - 1u].mhz > m.mhz; j--) L->m[j] = L->m[j - 1u];
        L->m[j] = m;
    }
}

/* how far a member's pitch is from the ring as measured, Q16 (65536 = as measured) */
static uint32_t sp_ratio(const sp_mem *m)
{
    return m->cut ? sm_mdiv(m->mhz, 65536u, RS_RINGS[m->ring].mhz) : 65536u;
}

/* the site's j(): evenly spaced rings by pitch, n at most, lowest and highest included */
static uint32_t sp_pick(const sp_list *src, uint32_t nmax, sp_mem *out)
{
    sp_list s;
    uint32_t i, j, n = src->n;
    for (i = 0; i < n; i++) {                   /* by pitch, stable */
        sp_mem m = src->m[i];
        for (j = i; j > 0 && s.m[j - 1u].mhz > m.mhz; j--) s.m[j] = s.m[j - 1u];
        s.m[j] = m;
    }
    if (n <= nmax || nmax < 2u) { for (i = 0; i < n && (n <= nmax || i < 1u); i++) out[i] = s.m[i]; return n <= nmax ? n : 1u; }
    for (i = 0; i < nmax; i++) out[i] = s.m[(2u * i * (n - 1u) + (nmax - 1u)) / (2u * (nmax - 1u))];
    return nmax;
}

/* ---- a plan */
#define SP_MAX 224u
typedef struct { uint32_t t; uint32_t ratio; uint8_t ring, cut, vel, way, heard, mv; } sp_ev;   /* mv: 1..5 starts a movement */
typedef struct { sp_ev e[SP_MAX]; uint16_t n; uint32_t end_ms; uint8_t ways; } sp_plan;
enum { MODE_CONCERT, MODE_UNISON, MODE_LAYERED, MODE_SEQUENCE, MODE_DIALOGUE, MODES };
static const char *const SP_MODE_NAME[MODES] = {"Play concert", "Play all as one", "Layered", "In sequence", "In dialogue"};
static const char *const SP_MOVE_NAME[6] = {"", "I. Opening invocation", "II. Drawn toward centre", "III. Gathered voices",
                                            "IV. The rising peal", "V. Cathedral finale"};

static void sp_add(sp_plan *P, uint32_t t, const sp_mem *m, uint32_t vel, uint32_t way, uint32_t heard)
{
    sp_ev *e;
    if (P->n >= SP_MAX) return;
    e = &P->e[P->n++];
    e->t = t; e->ring = m->ring; e->cut = m->cut; e->ratio = sp_ratio(m); e->vel = (uint8_t)(vel > 127u ? 127u : vel);
    e->way = (uint8_t)way; e->heard = (uint8_t)heard; e->mv = 0;
    if (t + 1500u > P->end_ms) P->end_ms = t + 1500u;
}
static void sp_move(sp_plan *P, uint32_t t, uint32_t mv)   /* a movement starts: a marker, no sound */
{
    sp_ev *e;
    if (P->n >= SP_MAX) return;
    e = &P->e[P->n++];
    e->t = t; e->ratio = 0; e->ring = 0xFFu; e->cut = 0; e->vel = 0; e->way = 0; e->heard = 0; e->mv = (uint8_t)mv;
}
static uint32_t sp_g(uint32_t g1000) { return (g1000 * 127u + 500u) / 1000u; }      /* a gain of 0.xxx as a velocity */

/* how many partials each ring gets when many sound together (the voices share a budget) */
static uint32_t sp_heard(uint32_t want, uint32_t together)
{
    uint32_t cap = together <= 4u ? 8u : together <= 8u ? 6u : together <= 16u ? 4u : 2u;
    return want < cap ? want : cap;
}

static void sp_plan_clear(sp_plan *P) { P->n = 0; P->end_ms = 0; P->ways = 0; }

/* "Play this set": the rings in a row, 40 ms apart (Ordering: 320 ms, a step of its ladder) */
static void sp_plan_set(sp_plan *P, const sp_list *L, uint32_t way, uint32_t heard)
{
    uint32_t i, step = way == WAY_ORDERING ? 320u : 40u;
    sp_plan_clear(P);
    for (i = 0; i < L->n; i++) sp_add(P, i * step, &L->m[i], 100u, way, sp_heard(heard, L->n));
}
/* "Play as one": all together (as many as the voices allow, spread evenly over the pitches) */
static void sp_plan_one(sp_plan *P, const sp_list *L, uint32_t way, uint32_t heard)
{
    sp_mem pk[24];
    uint32_t i, n = sp_pick(L, 24u, pk);
    sp_plan_clear(P);
    for (i = 0; i < n; i++) sp_add(P, 0u, &pk[i], 100u, way, sp_heard(heard, n));
}

/* ---- the Exhibition's listening modes, over the four collected sets (L[way], empty for a way not made) */
static void sp_chord(sp_plan *P, uint32_t t, const sp_mem *r, uint32_t n, uint32_t roll_ms, uint32_t vel, const uint8_t *way, uint32_t heard)
{
    uint32_t i, h = sp_heard(heard, n);
    for (i = 0; i < n; i++) sp_add(P, t + (n > 1u ? i * roll_ms / (n - 1u) : 0u), &r[i], vel, way[i], h);
}

static void sp_plan_listen(sp_plan *P, const sp_list L[WAYS], uint32_t mode, uint32_t heard)
{
    uint32_t w, nw = 0, order[WAYS];
    sp_plan_clear(P);
    for (w = 0; w < WAYS; w++) if (L[w].n) { order[nw++] = w; P->ways |= (uint8_t)(1u << w); }
    if (!nw) return;

    if (mode == MODE_UNISON) {                  /* every set at once: the site's 48 rings, thinned to 24 for the voices */
        uint32_t per = 24u / nw, k, tot = 0;
        sp_mem pk[24];
        for (k = 0; k < nw; k++) { uint32_t n = sp_pick(&L[order[k]], per < 2u ? 2u : per, pk), i; tot += n; for (i = 0; i < n; i++) sp_add(P, 0u, &pk[i], 120u, order[k], 2u); }
        (void)tot;
    } else if (mode == MODE_LAYERED) {          /* a few rings of each, taking turns, 55 ms apart */
        sp_mem pk[WAYS][12];
        uint32_t per = 12u / nw, cnt[WAYS], mx = 0, k, i, t = 0;
        if (per < 2u) per = 2u;
        uint32_t tot = 0, g;
        for (k = 0; k < nw; k++) { cnt[k] = sp_pick(&L[order[k]], per, pk[k]); if (cnt[k] > mx) mx = cnt[k]; tot += cnt[k]; }
        g = 1450000u / (sm_isqrt64((uint64_t)(tot ? tot : 1u) * 1000000u));      /* min(0.9, 1.45 / sqrt(rings)) */
        if (g > 900u) g = 900u;
        for (i = 0; i < mx; i++)
            for (k = 0; k < nw; k++)
                if (i < cnt[k]) { sp_add(P, t, &pk[k][i], sp_g(g), order[k], 4u); t += 55u; }
    } else if (mode == MODE_SEQUENCE) {         /* one set after another: 10 rings each, 150 ms apart */
        sp_mem pk[10];
        uint32_t k, i, t = 0;
        for (k = 0; k < nw; k++) {
            uint32_t n = sp_pick(&L[order[k]], 10u, pk);
            for (i = 0; i < n; i++) sp_add(P, t + i * 150u, &pk[i], 108u, order[k], 4u);
            t += n * 150u + 680u;
        }
    } else if (mode == MODE_DIALOGUE) {         /* the sets answer each other: 7 rings each, 240 ms apart */
        sp_mem pk[WAYS][7];
        uint32_t cnt[WAYS], mx = 0, k, i, t = 0;
        for (k = 0; k < nw; k++) { cnt[k] = sp_pick(&L[order[k]], 7u, pk[k]); if (cnt[k] > mx) mx = cnt[k]; }
        for (i = 0; i < mx; i++)
            for (k = 0; k < nw; k++)
                if (i < cnt[k]) { sp_add(P, t, &pk[k][i], 112u, order[k], 4u); t += 240u; }
    } else {                                    /* the concert, in five movements */
        sp_list S[WAYS];                        /* each set by pitch */
        sp_mem all_lo;                          /* the lowest ring of all four sets */
        sp_mem f[24], e2[8], e3[12], e4[16], mid;
        uint8_t wy[40];
        uint32_t l = 0, i, k, n, have_lo = 0, d, tmp;
        static const uint16_t O2[7] = {480, 420, 580, 440, 480, 680, 820};
        for (w = 0; w < WAYS; w++) {
            uint32_t a, b;
            S[w].n = L[w].n;
            for (a = 0; a < L[w].n; a++) {
                sp_mem m = L[w].m[a];
                for (b = a; b > 0 && S[w].m[b - 1u].mhz > m.mhz; b--) S[w].m[b] = S[w].m[b - 1u];
                S[w].m[b] = m;
            }
            if (S[w].n && (!have_lo || S[w].m[0].mhz < all_lo.mhz)) { all_lo = S[w].m[0]; have_lo = 1; }
        }
        /* I. Opening invocation: two bells, then the control set (or the first set made) as a chord */
        d = S[WAY_CONTROL].n ? (uint32_t)WAY_CONTROL : order[0];
        n = sp_pick(&S[d], 4u, f);
        sp_move(P, l, 1u);
        if (n >= 2u) {
            sp_add(P, l, &f[0], sp_g(820u), d, 6u); l += 900u;
            sp_add(P, l, &f[n > 2u ? 2u : n - 1u], sp_g(850u), d, 6u); l += 960u;
        }
        {
            sp_mem ch[8];
            uint32_t m = sp_pick(&S[d], 8u, ch);
            for (i = 0; i < m; i++) wy[i] = (uint8_t)d;
            sp_chord(P, l, ch, m, 160u, sp_g(900u), wy, heard);
        }
        l += 3400u;
        /* II. Drawn toward centre: the correction set's rings, with the control set's middle ring answering */
        if (S[WAY_CORRECTION].n) {
            uint32_t has_mid = S[WAY_CONTROL].n > 0u;
            n = sp_pick(&S[WAY_CORRECTION], 7u, e2);
            if (has_mid) mid = S[WAY_CONTROL].m[S[WAY_CONTROL].n / 2u];
            sp_move(P, l, 2u);
            for (i = 0; i < n; i++) {
                sp_add(P, l, &e2[i], sp_g(720u + (n > 1u ? i * 180u / (n - 1u) : 0u)), WAY_CORRECTION, 6u);
                if (has_mid && (i == 0u || i == 3u || i == n - 1u)) sp_add(P, l, &mid, sp_g(620u), WAY_CONTROL, 6u);
                l += O2[i % 7u];
            }
            l += 780u;
        }
        /* III. Gathered voices: from the edges toward the middle, three voices at a time */
        if (S[WAY_GATHERING].n) {
            uint32_t half;
            n = sp_pick(&S[WAY_GATHERING], 10u, e3);
            half = (n + 1u) / 2u;
            sp_move(P, l, 3u);
            for (k = 0; k < half; k++) {
                const sp_mem *i1 = &e3[k], *a1 = &e3[k + 2u < n - 1u ? k + 2u : n - 1u], *o1 = &e3[n - 1u - k];
                uint32_t c = k == half / 2u;
                sp_add(P, l, i1, sp_g(c ? 840u : 760u), WAY_GATHERING, 6u);
                if (a1->ring != i1->ring && a1->ring != o1->ring) sp_add(P, l + 230u, a1, sp_g(660u), WAY_GATHERING, 6u);
                if (o1->ring != i1->ring) sp_add(P, l + 440u, o1, sp_g(c ? 780u : 680u), WAY_GATHERING, 6u);
                l += 900u;
            }
            l += 720u;
        }
        /* IV. The rising peal: the ordering set as a ladder, a held breath at every gap */
        if (S[WAY_ORDERING].n) {
            uint32_t prev;
            n = sp_pick(&S[WAY_ORDERING], 12u, e4);
            sp_move(P, l, 4u);
            prev = e4[0].mhz;
            for (i = 0; i < n; i++) {
                int32_t d_c = i > 0u ? sm_abs(sm_lg(e4[i].mhz) - sm_lg(prev)) : 0;
                uint32_t g = 680u + (n > 1u ? i * 220u / (n - 1u) : 110u);
                if (d_c > 180 * CQ) l += 220u;
                sp_add(P, l, &e4[i], sp_g(g), WAY_ORDERING, 6u);
                if (have_lo && (i == 0u || i == 6u)) sp_add(P, l, &all_lo, sp_g(580u), WAY_CONTROL, 6u);
                prev = e4[i].mhz;
                l += i + 3u >= n ? 400u : 285u;
            }
            if (n >= 4u) {
                static const uint8_t G[3] = {70, 64, 58};
                l += 200u;
                for (k = 0; k < 3u; k++) {
                    uint32_t at = k == 0u ? n - 2u : k == 1u ? n - 4u : n / 2u;
                    sp_add(P, l, &e4[at], sp_g(G[k] * 10u), WAY_ORDERING, 6u);
                    l += 440u;
                }
            }
            l += 680u;
        }
        /* V. Cathedral finale: the lowest ring, then a chord of every set */
        {
            sp_mem ch[24], pk[24];
            uint32_t h = 24u / nw, m = 0;
            if (h < 3u) h = 3u;
            for (k = 0; k < nw; k++) {
                uint32_t cnt = sp_pick(&S[order[k]], h, pk), q;
                for (q = 0; q < cnt && m < 24u; q++) { ch[m] = pk[q]; wy[m] = (uint8_t)order[k]; m++; }
            }
            tmp = l;
            sp_move(P, tmp, 5u);
            if (have_lo) sp_add(P, tmp, &all_lo, sp_g(860u), WAY_CONTROL, 6u);
            l += 420u;
            sp_chord(P, l, ch, m, 220u, sp_g(940u), wy, heard);
            if (l + 6600u > P->end_ms) P->end_ms = l + 6600u;
        }
    }
}

#endif
