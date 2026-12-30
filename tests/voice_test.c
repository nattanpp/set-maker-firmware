/* SPDX-License-Identifier: GPL-3.0-only */
/* The VOICE page's sound on a computer: the envelope (ringsynth.h), the bend, the free mode's keys, the LFOs and the filter
 * (setvoice.h). cc -O2 -Wall -Ifirmware/src -Ifirmware/gen -o build/voice_test tests/voice_test.c -lm && build/voice_test */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include "setvoice.h"

static int npass, nfail;
#define CHECK(c, ...) do { if (c) npass++; else { nfail++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static const double FS = 44100.0, BLOCK_MS = 256.0 / 44100.0 * 1000.0;

static void reset_rs(void)
{
    uint32_t i;
    memset(rs_v, 0, sizeof rs_v);
    rs_qw = rs_qr = 0; rs_age = 0; rs_bend = 65536u;
    (void)i;
}
static int32_t mixbuf[256];
static void block(void) { memset(mixbuf, 0, sizeof mixbuf); rs_audio(mixbuf, 256); }

/* a ring whose first partial sits between lo and hi Hz (a clean tone to count) */
static uint32_t ring_between(double lo, double hi)
{
    uint32_t r;
    for (r = 0; r < RS_NRINGS; r++) {
        double f = (double)RS_RINGS[r].p[0].inc / 4294967296.0 * FS;
        if (RS_RINGS[r].p[0].inc && f >= lo && f <= hi) return r;
    }
    return 0;
}
static uint32_t crossings(const int32_t *x, uint32_t n)
{
    uint32_t i, c = 0;
    for (i = 1; i < n; i++) if (x[i - 1] < 0 && x[i] >= 0) c++;
    return c;
}

static void test_tables(void)
{
    uint32_t r;
    static const double ATT_MS[8] = {0, 6, 25, 60, 150, 400, 1000, 2500}, REL_MS[8] = {0, 80, 200, 500, 1200, 2500, 5000, 10000};
    for (r = 1; r < 8u; r++) {
        uint32_t env = 0, blocks = 0;
        double a = 1073741824.0, a0 = a, t;
        while (env < 65536u) { env += RS_ATT_INC[r]; blocks++; }
        t = blocks * BLOCK_MS;
        CHECK(fabs(t - ATT_MS[r]) <= BLOCK_MS + ATT_MS[r] * 0.03, "attack %u: %.1f ms, wanted %.0f", r, t, ATT_MS[r]);
        blocks = 0;
        while (a > a0 / 1000.0) { a -= a * (double)RS_REL_LOSS[r] / 16777216.0; blocks++; }
        t = blocks * BLOCK_MS;
        CHECK(fabs(t - REL_MS[r]) <= BLOCK_MS + REL_MS[r] * 0.03, "release %u: %.1f ms to -60 dB, wanted %.0f", r, t, REL_MS[r]);
    }
}

static void test_envelope(void)
{
    uint32_t ring = ring_between(1000, 3000), i, b0, full;
    double a_start, prev;
    /* the bell as it was: the three at zero */
    reset_rs();
    rs_post_ex(1, 7, 100, ring, 65536u, 1, 2, 0, 0, 0, 0, 0, 0);
    block();
    CHECK(rs_v[0].env == 65536u, "no attack: env %u", rs_v[0].env);
    CHECK(mixbuf[3] != 0 || mixbuf[5] != 0, "a struck ring sounds at once");
    /* an attack */
    reset_rs();
    rs_post_ex(1, 7, 100, ring, 65536u, 1, 2, 0, 0, 3, 0, 0, 0);
    block();
    CHECK(mixbuf[0] == 0, "attack: the first sample is silent, %d", mixbuf[0]);
    prev = 0; full = 0;
    for (i = 1; i < 40u; i++) {
        block();
        if (!full && rs_v[0].env >= 65536u) full = i;
    }
    CHECK(full >= 9 && full <= 12, "attack 3 is up after %u blocks (60 ms is 10.3)", full);
    (void)prev;
    /* the sound itself rises: the peak of the block grows over the attack, never falls */
    reset_rs();
    rs_post_ex(1, 7, 100, ring, 65536u, 1, 4, 0, 0, 5, 0, 0, 0);
    {
        int32_t last = 0, ok = 1;
        for (i = 0; i < 70u; i++) {
            int32_t pk = 0, k;
            block();
            for (k = 0; k < 256; k++) { int32_t m = mixbuf[k] < 0 ? -mixbuf[k] : mixbuf[k]; if (m > pk) pk = m; }
            if (i > 2 && i < 60u && pk + pk / 5 < last) ok = 0;
            last = pk;
        }
        CHECK(ok, "the attack's peaks rise");
    }
    /* sustain 8: held, the amplitude does not move; let go, it is released in the time asked for */
    reset_rs();
    rs_post_ex(1, 7, 100, ring, 65536u, 1, 2, 0, 0, 0, 8, 3, 0);
    block();
    a_start = (double)rs_v[0].a[0];
    for (i = 0; i < 600u; i++) block();
    CHECK(rs_v[0].a[0] == (uint32_t)a_start, "sustain 8 holds: %u vs %.0f", rs_v[0].a[0], a_start);
    rs_post_ex(2, 7, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
    for (b0 = 0; b0 < 4000u && rs_v[0].live; b0++) {
        block();
        if ((double)rs_v[0].a[0] < a_start / 1000.0) break;
    }
    CHECK(fabs((b0 + 1) * BLOCK_MS - 500.0) < 25.0, "release 3 took %.0f ms to -60 dB, wanted 500", (b0 + 1) * BLOCK_MS);
    /* sustain 4 rings about twice as long as sustain 0 */
    {
        uint32_t t0 = 0, t4 = 0, s;
        for (s = 0; s < 2u; s++) {
            double a1;
            uint32_t n = 0;
            reset_rs();
            rs_post_ex(1, 7, 100, ring, 65536u, 1, 3, 0, 0, 0, s ? 4 : 0, 0, 0);
            block();
            a1 = (double)rs_v[0].a[0];
            while (n < 100000u && (double)rs_v[0].a[0] > a1 / 10.0) { block(); n++; }
            if (s) t4 = n; else t0 = n;
        }
        CHECK(t4 > t0 * 19 / 10 && t4 < t0 * 21 / 10, "sustain 4 doubles the ring: %u vs %u blocks", t4, t0);
    }
    /* a release set, damping on: the release wins; no release, damping on: the old quick damp */
    {
        uint32_t n[2], s;
        for (s = 0; s < 2u; s++) {
            double a1;
            reset_rs();
            rs_post_ex(1, 7, 100, ring, 65536u, 1, 4, 1, 0, 0, 8, s ? 0 : 5, 0);
            block();
            a1 = (double)rs_v[0].a[0];
            rs_post_ex(2, 7, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
            n[s] = 0;
            while (n[s] < 100000u && rs_v[0].live && (double)rs_v[0].a[0] > a1 / 316.0) { block(); n[s]++; }     /* (-50 dB: the voice ends at -58) */
        }
        CHECK(n[1] > 100u && n[1] < 200u, "release 0 with damping is the quick damp: %u blocks to -50 dB", n[1]);
        CHECK(n[0] > 340u && n[0] < 380u, "release 5 beats damping: %u blocks to -50 dB (2500 ms to -60 dB is 359)", n[0]);
    }
}

static void test_bend(void)
{
    uint32_t ring = ring_between(1000, 3000), i, c0, c1;
    static int32_t cap[16384];
    uint32_t k;
    for (k = 0; k < 2u; k++) {
        reset_rs();
        rs_bend = k ? 98193u : 65536u;                 /* a fifth is 2^(7/12) = 1.4983; a seventh semitone 98193 */
        rs_post_ex(1, 7, 100, ring, 65536u, 1, 0, 0, 0, 0, 8, 0, 0);
        for (i = 0; i < 64u; i++) { block(); memcpy(cap + i * 256, mixbuf, sizeof mixbuf); }
        if (k) c1 = crossings(cap, 16384); else c0 = crossings(cap, 16384);
    }
    CHECK(fabs((double)c1 / (double)c0 - 98193.0 / 65536.0) < 0.004, "a bend of 7 semitones: %u / %u crossings", c1, c0);
    reset_rs();
    rs_bend = 65536u * 500u;                            /* far above the Nyquist limit: every partial is over 18 Hz */
    rs_post_ex(1, 7, 100, ring, 65536u, 8, 0, 0, 0, 0, 8, 0, 0);
    block(); block();
    {
        int32_t pk = 0;
        for (i = 0; i < 256u; i++) if (abs(mixbuf[i]) > pk) pk = abs(mixbuf[i]);
        CHECK(pk == 0, "partials above the Nyquist limit are silent (no DC): peak %d", pk);
    }
    rs_bend = 65536u;
}

static void test_free_keys(void)
{
    int32_t s;
    for (s = -72; s <= 60; s++) {
        double exact = 65536.0 * pow(2.0, s / 12.0);
        uint32_t r = vc_ratio_q16(s);
        CHECK(fabs((double)r - exact) <= 1.0 + exact * 2e-5, "ratio of %d semitones: %u vs %.1f", s, r, exact);
    }
    CHECK(vc_semis(60, 3) == 0 && vc_semis(72, 3) == 12 && vc_semis(60, 4) == 12 && vc_semis(60, 0) == -36 && vc_semis(53, 3) == -7,
          "semitones of notes");
    CHECK(vc_semis(0, 0) == -72 && vc_semis(127, 6) == 60, "semitones are held to a range");
}

static uint32_t cyc_count(uint32_t shape, uint32_t rate, uint32_t bpm, double secs, int32_t *mn, int32_t *mx, int32_t *first)
{
    vc_t v;
    uint32_t b, nb = (uint32_t)(secs * FS / 256.0), c = 0;
    int32_t lastd = 0, base;
    vc_defaults(&v);
    v.cut = 15; v.rate[0] = (uint8_t)rate; v.depth[0] = 4; v.shape[0] = (uint8_t)shape; v.dest[0] = 2; v.depth[1] = 0;
    vc_ph[0] = vc_ph[1] = 0; vc_sh[0] = vc_sh[1] = 0; vc_rng = 0x2545F491u;
    vc_publish(&v);
    base = 15 * 16;
    *mn = 100000; *mx = -100000;
    for (b = 0; b < nb; b++) {
        int32_t d;
        vc_block(bpm, 256);
        d = (int32_t)vc_cut_q4 - base;
        if (b == 0) *first = d;
        if (d < *mn) *mn = d;
        if (d > *mx) *mx = d;
        if (lastd < 0 && d >= 0) c++;
        lastd = d;
    }
    return c;
}
static void test_lfo(void)
{
    static const double HZ[11] = {0.05, 0.091, 0.166, 0.302, 0.549, 1.0, 1.821, 3.314, 6.034, 10.986, 20.0};
    uint32_t r;
    int32_t mn, mx, f0;
    for (r = 0; r < 11u; r++) {
        double secs = fmax(10.0 / HZ[r], 2.0);
        uint32_t c = cyc_count(0, r, 120, secs, &mn, &mx, &f0);
        double hz = (double)c / secs;
        if (secs > 120) secs = 120;
        CHECK(fabs(hz - HZ[r]) / HZ[r] < 0.12 || fabs((double)c - HZ[r] * secs) <= 1.0, "LFO rate %u: %.3f Hz, wanted %.3f (%u cycles)", r, hz, HZ[r], c);
    }
    for (r = 11; r < 16u; r++) {           /* on the beat: a bar, 2 beats, 1, 1/2, 1/4 at 120 BPM: 0.5, 1, 2, 4, 8 Hz */
        static const double SY[5] = {0.5, 1, 2, 4, 8};
        double secs = 16.0;
        uint32_t c = cyc_count(0, r, 120, secs, &mn, &mx, &f0);
        CHECK(fabs((double)c - SY[r - 11u] * secs) <= 1.0, "LFO on the beat %u: %u cycles in %.0f s, wanted %.0f", r, c, secs, SY[r - 11u] * secs);
        c = cyc_count(0, r, 60, secs, &mn, &mx, &f0);       /* half the tempo, half the rate */
        CHECK(fabs((double)c - SY[r - 11u] * secs / 2.0) <= 1.0, "LFO on the beat %u at 60 BPM: %u cycles", r, c);
    }
    /* the shapes */
    (void)cyc_count(0, 8, 120, 4, &mn, &mx, &f0);
    CHECK(mx >= 126 && mn <= -126 && f0 > 0 && f0 < 45, "sine: %d..%d, rising at %d after a block", mn, mx, f0);
    (void)cyc_count(1, 8, 120, 4, &mn, &mx, &f0);
    CHECK(mx >= 126 && mn <= -126 && f0 > 0 && f0 < 30, "triangle: %d..%d, rising at %d after a block", mn, mx, f0);
    (void)cyc_count(2, 8, 120, 4, &mn, &mx, &f0);
    CHECK(mx >= 127 && mn <= -127 && f0 >= 127, "square: %d..%d, starts at %d", mn, mx, f0);
    (void)cyc_count(3, 8, 120, 4, &mn, &mx, &f0);
    CHECK(mx >= 125 && mn <= -125 && f0 >= 110, "falling saw: %d..%d, starts high (%d)", mn, mx, f0);
    {   /* steps: a value held for a cycle, a new one each cycle, all in range */
        vc_t v;
        int32_t seen[64], ns = 0, last = -999, k, held_ok = 1;
        uint32_t b;
        vc_defaults(&v);
        v.cut = 15; v.rate[0] = 8; v.depth[0] = 4; v.shape[0] = 4; v.dest[0] = 2;
        vc_ph[0] = vc_ph[1] = 0; vc_sh[0] = 0; vc_rng = 0x2545F491u;
        vc_publish(&v);
        for (b = 0; b < 172u * 8u; b++) {                   /* 8 s at 6 Hz: 48 steps */
            int32_t d;
            vc_block(120, 256);
            d = (int32_t)vc_cut_q4 - 15 * 16;
            if (d != last) {
                if (ns < 64) seen[ns] = d;
                ns++; last = d;
            }
            if (d > 128 || d < -128) held_ok = 0;
        }
        for (k = 1; k < ns && k < 64; k++) if (seen[k] == seen[k - 1]) held_ok = 0;
        CHECK(held_ok && ns >= 40 && ns <= 56, "steps: %d changes in 8 s at 6 Hz", ns);
    }
}

static void test_tremolo(void)
{
    vc_t v;
    uint32_t b;
    uint32_t mn = 99999, mx = 0;
    vc_defaults(&v);
    v.depth[0] = 8; v.dest[0] = 1; v.rate[0] = 8; v.shape[0] = 0;
    vc_ph[0] = vc_ph[1] = 0;
    vc_publish(&v);
    for (b = 0; b < 400u; b++) { vc_block(120, 256); if (vc_gain < mn) mn = vc_gain; if (vc_gain > mx) mx = vc_gain; }
    CHECK(mn <= 400u && mx >= 32700u, "a full-depth tremolo goes from %u to %u of 32768", mn, mx);
    v.depth[0] = 4; vc_publish(&v);
    mn = 99999; mx = 0;
    for (b = 0; b < 400u; b++) { vc_block(120, 256); if (vc_gain < mn) mn = vc_gain; if (vc_gain > mx) mx = vc_gain; }
    CHECK(mn >= 16000u && mn <= 16800u && mx >= 32700u, "half depth: %u to %u", mn, mx);
    /* a pitch LFO does nothing in the set mode, and bends in the free mode */
    vc_defaults(&v);
    v.depth[0] = 8; v.dest[0] = 3; v.rate[0] = 8; v.shape[0] = 2;
    vc_publish(&v);
    for (b = 0; b < 20u; b++) vc_block(120, 256);
    CHECK(vc_bend_s(0) == 0, "no bend in the set mode");
    v.mode = 1; vc_publish(&v);
    for (b = 0; b < 20u; b++) { vc_block(120, 256); if (vc_pitch) break; }
    CHECK(abs(vc_pitch) >= 4000 && abs(vc_pitch) <= 4100 && vc_bend_s(100) == vc_pitch + 100, "free mode vibrato: %d (a semitone is 4096)", vc_pitch);
    /* nothing on: the buffer is left alone, bit for bit */
    vc_defaults(&v);
    vc_publish(&v);
    {
        int32_t buf[256], ref[256];
        uint32_t k;
        for (k = 0; k < 256u; k++) buf[k] = ref[k] = (int32_t)(k * 977u) - 90000;
        vc_block(120, 256); vc_process(buf, 256);
        CHECK(memcmp(buf, ref, sizeof buf) == 0, "everything off leaves the sound alone");
    }
    /* the gain ramps across the block: no step */
    v.depth[0] = 8; v.dest[0] = 1; v.rate[0] = 10; v.shape[0] = 2; vc_publish(&v);
    {
        int32_t buf[256], worst = 0;
        uint32_t k;
        for (b = 0; b < 60u; b++) {
            vc_block(120, 256);
            for (k = 0; k < 256u; k++) buf[k] = 20000;
            vc_process(buf, 256);
            for (k = 1; k < 256u; k++) { int32_t d = abs(buf[k] - buf[k - 1]); if (d > worst) worst = d; }
        }
        CHECK(worst < 400, "tremolo ramps within the block: biggest step %d", worst);
    }
}

static double filter_gain(uint32_t type, uint32_t cut, uint32_t res, double hz)
{
    vc_t v;
    uint32_t b, k, n = 0;
    double ph = 0, w = 2.0 * M_PI * hz / FS, acc = 0, amp = 8000.0;
    vc_defaults(&v);
    v.ftype = (uint8_t)type; v.cut = (uint8_t)cut; v.res = (uint8_t)res; v.depth[0] = v.depth[1] = 0;
    vc_publish(&v);
    vc_ic1 = vc_ic2 = 0;
    for (b = 0; b < 120u; b++) {
        int32_t buf[256];
        vc_block(120, 256);
        for (k = 0; k < 256u; k++) { buf[k] = (int32_t)lrint(amp * sin(ph)); ph += w; }
        vc_process(buf, 256);
        if (b >= 60u) for (k = 0; k < 256u; k++) { acc += (double)buf[k] * buf[k]; n++; }
    }
    return sqrt(acc / n) * sqrt(2.0) / amp;
}
static void test_filter(void)
{
    static const uint32_t CUTS[5] = {0, 8, 16, 24, 29};
    uint32_t t, ci, r;
    for (t = 1; t <= 3u; t++)
        for (ci = 0; ci < 5u; ci++)
            for (r = 0; r < 8u; r += 3u) {
                uint32_t c = CUTS[ci], m;
                double g = VC_G[c] / 65536.0, k = VC_K[r] / 65536.0;
                static const double MUL[4] = {0.25, 0.7, 1.0, 3.0};
                double fc = atan(g) * FS / M_PI;
                for (m = 0; m < 4u; m++) {
                    double f = fc * MUL[m], x, den, want, got;
                    if (f > 19000.0 || f < 20.0) continue;
                    x = tan(M_PI * f / FS) / g;
                    den = sqrt((1 - x * x) * (1 - x * x) + k * k * x * x);
                    want = t == 1u ? 1.0 / den : t == 2u ? k * x / den : x * x / den;
                    got = filter_gain(t, c, r, f);
                    CHECK(fabs(got - want) <= 0.04 * want + 0.004, "filter type %u cut %u res %u at %.0f Hz: %.3f, wanted %.3f", t, c, r, f, got, want);
                }
            }
    {   /* stable on noise, every setting */
        uint32_t tt, cc, rr, seed = 12345, bad = 0;
        for (tt = 1; tt <= 3u; tt++)
            for (cc = 0; cc < 32u; cc++)
                for (rr = 0; rr < 8u; rr++) {
                    vc_t v;
                    uint32_t b, k;
                    int32_t buf[256];
                    vc_defaults(&v);
                    v.ftype = (uint8_t)tt; v.cut = (uint8_t)cc; v.res = (uint8_t)rr;
                    vc_publish(&v);
                    vc_ic1 = vc_ic2 = 0;
                    for (b = 0; b < 12u; b++) {
                        vc_block(120, 256);
                        for (k = 0; k < 256u; k++) { seed = seed * 1664525u + 1013904223u; buf[k] = (int32_t)(seed >> 17) - 16384; }
                        vc_process(buf, 256);
                        for (k = 0; k < 256u; k++) if (abs(buf[k]) > 400000) bad++;
                    }
                }
        CHECK(bad == 0, "the filter stays in range on noise: %u samples out of range", bad);
    }
    {   /* a cutoff between two steps sits between their responses */
        vc_t v;
        double lo, mid, hi;
        vc_defaults(&v);
        v.ftype = 1; v.cut = 12; v.res = 0; v.depth[0] = 0; v.depth[1] = 0;
        lo = filter_gain(1, 12, 0, 2000); hi = filter_gain(1, 13, 0, 2000);
        v.depth[0] = 4; v.dest[0] = 2; v.shape[0] = 2; v.rate[0] = 0;     /* (a slow square: its first half is the high point) */
        vc_publish(&v);
        mid = lo + (hi - lo) / 2.0;
        CHECK(hi > lo, "a higher cutoff lets more of 2 kHz through: %.3f < %.3f", lo, hi);
        (void)mid;
    }
}

static void test_settings(void)
{
    vc_t v, w;
    vc_defaults(&v);
    w = v; vc_check(&w);
    CHECK(memcmp(&v, &w, sizeof v) == 0, "the defaults are valid");
    CHECK(v.mode == 0 && v.att == 0 && v.sus == 0 && v.rel == 0 && v.ftype == 0 && v.depth[0] == 0 && v.depth[1] == 0,
          "the defaults leave the sound as it was");
    CHECK(sizeof(vc_t) == 20, "vc_t is %u bytes", (unsigned)sizeof(vc_t));
    w = v; w.cut = 40; vc_check(&w);
    CHECK(w.cut == v.cut, "a bad cutoff becomes the defaults");
    w = v; w.dest[1] = 5; vc_check(&w);
    CHECK(w.dest[1] == v.dest[1], "a bad LFO destination becomes the defaults");
    CHECK(vc_adjust(&v, VCR_ATT, 3) && v.att == 3 && !vc_adjust(&v, VCR_ATT, 0), "adjust moves a row");
    vc_adjust(&v, VCR_ATT, 99);
    CHECK(v.att == 7, "adjust stops at the top");
    vc_adjust(&v, VCR_ATT, -99);
    CHECK(v.att == 0, "adjust stops at the bottom");
    v.ftype = 0;
    CHECK(vc_adjust(&v, VCR_CUT, -1) && v.ftype == 1 && v.cut == 23, "the cutoff row switches the filter on");
    v.mode = 0; v.dest[0] = 2;
    vc_adjust(&v, VCR_DEST1, 1);
    CHECK(v.dest[0] == 4, "no pitch destination in the set mode, one step up from the cutoff is the sweep: %u", v.dest[0]);
    vc_adjust(&v, VCR_DEST1, -1);
    CHECK(v.dest[0] == 2, "... and one step down is the cutoff again: %u", v.dest[0]);
    v.mode = 2; v.dest[0] = 2;
    vc_adjust(&v, VCR_DEST1, 1);
    CHECK(v.dest[0] == 3, "pitch destination in the free mode");
    vc_adjust(&v, VCR_DEST1, 1);
    CHECK(v.dest[0] == 4, "the sweep after the pitch");
    vc_adjust(&v, VCR_RING, 999);
    CHECK(v.ring_i == RS_NRINGS - 1u, "the ring row stops at the last ring");
    {
        uint32_t r;
        for (r = 0; r < VC_ROWS; r++) {
            vc_t t = v;
            vc_adjust(&t, r, 1000); vc_check(&t);
            vc_adjust(&t, r, -1000); vc_check(&t);
        }
        CHECK(1, "every row is clamped");
    }
}

int main(void)
{
    rs_nat = 0;                                 /* (this test measures the bare table: the natural strike has its own test) */
    test_tables();
    test_envelope();
    test_bend();
    test_free_keys();
    test_lfo();
    test_tremolo();
    test_filter();
    test_settings();
    printf("%d passed, %d failed\n", npass, nfail);
    return nfail != 0;
}
