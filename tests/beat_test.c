/* SPDX-License-Identifier: GPL-3.0-only */
/* The beat between two rings (firmware/src/setbeat.h), against a floating-point calculation of the same rule, for all 40,000
 * ordered pairs of the 200 rings, at the rings as measured and with one of them cut. Also: two made-up rings with one partial
 * each, 3 Hz apart, beat at 3 Hz; a ring against itself does not beat; the beat is the same whichever ring is first.
 *   cc -O2 -Wall -Ifirmware/src -Ifirmware/gen -o build/beat_test tests/beat_test.c -lm && build/beat_test */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "rings_data.h"
#include "setbeat.h"

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; if (fails < 20) { printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); } } } while (0)

/* the same rule in doubles: the loudest pair within 20 Hz, each partial at least an eighth as loud as its ring's loudest */
static int ref_beat(const rs_ring *a, double ra, const rs_ring *b, double rb, double *hz, double *margin)
{
    double fa[RS_NP], fb[RS_NP];
    uint32_t ma = 0, mb = 0, i, j, best = 0;
    int found = 0;
    double bd = 0;
    *margin = 1e9;
    for (i = 0; i < RS_NP; i++) {
        if (a->p[i].amp > ma) ma = a->p[i].amp;
        if (b->p[i].amp > mb) mb = b->p[i].amp;
        fa[i] = a->p[i].inc ? a->p[i].inc * ra / 65536.0 * 44100.0 / 4294967296.0 : 0;
        fb[i] = b->p[i].inc ? b->p[i].inc * rb / 65536.0 * 44100.0 / 4294967296.0 : 0;
    }
    for (i = 0; i < RS_NP; i++) {
        if (!fa[i] || fa[i] >= 20000.0 || a->p[i].amp * 8u < ma) continue;
        for (j = 0; j < RS_NP; j++) {
            double d;
            uint32_t pr;
            if (!fb[j] || fb[j] >= 20000.0 || b->p[j].amp * 8u < mb) continue;
            d = fabs(fa[i] - fb[j]);
            if (fabs(d - 20.0) < *margin) *margin = fabs(d - 20.0);
            if (d > 20.0) continue;
            pr = (uint32_t)a->p[i].amp * b->p[j].amp;
            if (!found || pr > best || (pr == best && d < bd)) { found = 1; best = pr; bd = d; }
        }
    }
    *hz = bd;
    return found;
}

static rs_ring one(double hz)
{
    rs_ring r;
    memset(&r, 0, sizeof r);
    r.mhz = (uint32_t)(hz * 1000.0 + 0.5);
    r.p[0].inc = (uint32_t)(hz / 44100.0 * 4294967296.0 + 0.5);
    r.p[0].amp = 30000;
    r.total = 1;
    return r;
}

int main(void)
{
    uint32_t a, b, pairs = 0, beating = 0, k;
    double worst = 0;
    static const uint32_t CUT[3] = {65536u, 66052u, 65020u};    /* as measured, 13.7 cents sharp, 13.7 cents flat */
    for (k = 0; k < 3; k++)
        for (a = 0; a < RS_NRINGS; a++)
            for (b = 0; b < RS_NRINGS; b++) {
                uint32_t m = 0;
                double hz, margin;
                int got = bt_beat(&RS_RINGS[a], CUT[k], &RS_RINGS[b], 65536u, &m);
                int want = ref_beat(&RS_RINGS[a], CUT[k], &RS_RINGS[b], 65536.0, &hz, &margin);
                pairs++;
                if (got) beating++;
                if (margin < 0.01) continue;            /* (a pair 10 mHz from the 20 Hz limit may fall either side) */
                CHECK(got == want, "rings %u,%u cut %u: beat %d, floating point %d", a, b, k, got, want);
                if (got && want) {
                    double e = fabs(m / 1000.0 - hz);
                    if (e > worst) worst = e;
                    CHECK(e < 0.004, "rings %u,%u cut %u: %u mHz, floating point %.3f Hz", a, b, k, m, hz);
                }
            }
    printf("beat: %u ordered pairs checked, %u of them beat (within 20 Hz), worst difference from floating point %.4f Hz\n", pairs, beating, worst);

    for (a = 0; a < RS_NRINGS; a++) {                   /* a ring against itself: a beat too slow to hear */
        uint32_t m = 99;
        CHECK(bt_beat(&RS_RINGS[a], 65536u, &RS_RINGS[a], 65536u, &m) && m == 0u, "ring %u against itself", a);
    }
    for (a = 0; a < RS_NRINGS; a += 7)                  /* the same whichever is first */
        for (b = 0; b < RS_NRINGS; b += 5) {
            uint32_t m1 = 0, m2 = 0;
            int g1 = bt_beat(&RS_RINGS[a], 65536u, &RS_RINGS[b], 65536u, &m1), g2 = bt_beat(&RS_RINGS[b], 65536u, &RS_RINGS[a], 65536u, &m2);
            CHECK(g1 == g2 && (!g1 || m1 == m2), "rings %u,%u: the order changes the beat", a, b);
        }
    {                                                   /* made-up rings: one partial each */
        rs_ring x = one(440.0), y = one(443.0), z = one(470.0), w = one(440.0);
        uint32_t m = 0;
        CHECK(bt_beat(&x, 65536u, &y, 65536u, &m) && m > 2995u && m < 3005u, "440 and 443 Hz: %u mHz", m);
        CHECK(!bt_beat(&x, 65536u, &z, 65536u, &m), "440 and 470 Hz do not beat");
        CHECK(bt_beat(&x, 65536u, &w, 65536u, &m) && m < 3u, "440 and 440 Hz: %u mHz", m);
        CHECK(bt_beat(&x, 66052u, &w, 65536u, &m) && m > 3455u && m < 3475u, "440 Hz cut 13.7 cents sharp against 440 Hz: %u mHz", m);
    }
    printf("beat_test: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
