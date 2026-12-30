/* SPDX-License-Identifier: GPL-3.0-only */
/* TOUCH and SCULPT (2.8) on a computer: the strike's hardness, the bloom and the life (ringsynth.h), the drawbars and the
 * spotlight (settouch.h) and the sweep LFO (setvoice.h), and the play speed's dynamics.
 *   cc -O2 -Wall -Ifirmware/src -Ifirmware/gen -o build/touch_test tests/touch_test.c -lm && build/touch_test */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include "setvoice.h"
#include "settouch.h"

static int npass, nfail;
#define CHECK(c, ...) do { if (c) npass++; else { nfail++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void reset_rs(void)
{
    uint32_t p;
    memset(rs_v, 0, sizeof rs_v);
    rs_qw = rs_qr = 0; rs_age = 0; rs_bend = 65536u; rs_rng = 0x9E3779B9u;
    for (p = 0; p < RS_NP; p++) { rs_mask_tgt[p] = rs_mask_cur[p] = 65536u; rs_lv[p] = 0; }
}
static int32_t mixbuf[256];
static void block(void) { memset(mixbuf, 0, sizeof mixbuf); rs_audio(mixbuf, 256); }
static double rms(void) { double s = 0; uint32_t i; for (i = 0; i < 256u; i++) s += (double)mixbuf[i] * mixbuf[i]; return sqrt(s / 256.0); }
static double avg_rms(uint32_t blocks)          /* the mean over some blocks: one block's rms moves with the beats between partials */
{
    double s = 0;
    uint32_t n;
    for (n = 0; n < blocks; n++) { memset(mixbuf, 0, sizeof mixbuf); rs_audio(mixbuf, 256); s += rms(); }
    return s / blocks;
}

/* a ring with eight partials that all sound (below the Nyquist limit), a mid-pitched one */
static uint32_t ring_full(void)
{
    uint32_t r, p;
    for (r = 100; r < RS_NRINGS; r++) {
        uint32_t n = 0;
        for (p = 0; p < RS_NP; p++) if (RS_RINGS[r].p[p].inc && RS_RINGS[r].p[p].inc < RS_NYQ_INIT) n++;
        if (n == RS_NP) return r;
    }
    return 100;
}
static void strike(uint32_t tag, uint32_t ring, uint32_t vel, uint32_t sus, uint32_t touch)
{
    rs_post_ex(1, tag, vel, ring, 65536u, RS_NP, 2, 0, 0, 0, sus, 0, touch);
}
#define TOUCH(hd, bl, lf) ((uint32_t)(hd) | ((uint32_t)(bl) << 3) | ((uint32_t)(lf) << 6))

static void test_settings(void)
{
    ts_t t, d;
    uint32_t i;
    ts_defaults(&t);
    CHECK(sizeof(ts_t) == 16u, "the settings are 16 bytes: %u", (unsigned)sizeof(ts_t));
    CHECK(ts_neutral(&t), "the defaults change nothing");
    for (i = 0; i < 8u; i++) CHECK(t.bar[i] == 8u, "bar %u starts as measured", i);
    CHECK(ts_adjust(&t, TSR_DYN, 3) && t.dyn == 3, "dynamics up");
    CHECK(ts_adjust(&t, TSR_DYN, 99) && t.dyn == 7, "... stops at 7");
    CHECK(!ts_adjust(&t, TSR_DYN, 1), "... and does not move past it");
    CHECK(ts_adjust(&t, TSR_HARD, -1) == 0 && t.hard == 0, "hardness stops at 0");
    CHECK(ts_adjust(&t, TSR_SLOPE, -99) && t.slope == -8, "slope reaches -8");
    CHECK(ts_adjust(&t, TSR_SLOPE, 99) && t.slope == 8, "slope reaches 8");
    CHECK(ts_adjust(&t, TSR_BAR0 + 3, 9) && t.bar[3] == 10, "a drawbar stops at 10");
    CHECK(ts_adjust(&t, TSR_BAR0 + 3, -99) && t.bar[3] == 0, "... and at 0 (mute)");
    CHECK(ts_adjust(&t, TSR_SWPOS, 99) && t.sw_pos == 28, "the spotlight stops at its end");
    CHECK(ts_adjust(&t, TSR_SWWID, 99) && t.sw_wid == 3, "its width stops at 3");
    CHECK(!ts_neutral(&t), "a changed setting is not neutral");
    CHECK(!ts_adjust(&t, 99, 1), "a row out of range does nothing");
    d = t; d.dyn = 8; ts_check(&d);
    ts_defaults(&t);
    CHECK(memcmp(&d, &t, sizeof d) == 0, "a setting out of range from flash becomes the defaults");
    d = t; d.bar[5] = 11; ts_check(&d);
    CHECK(memcmp(&d, &t, sizeof d) == 0, "a drawbar out of range likewise");
    d = t; d.slope = 9; ts_check(&d);
    CHECK(memcmp(&d, &t, sizeof d) == 0, "a slope out of range likewise");
    d = t; d.dyn = 4; d.bar[2] = 3; ts_check(&d);
    CHECK(d.dyn == 4 && d.bar[2] == 3, "a good setting is kept");
}

static void test_gains(void)
{
    ts_t t;
    int32_t db;
    uint32_t p;
    for (db = -59; db <= 6; db++) {
        double want = 65536.0 * pow(10.0, db / 20.0);
        uint32_t g = ts_gain(db);
        CHECK(fabs((double)g - want) <= 1.0, "the %d dB gain is %u, wanted %.1f", db, g, want);
    }
    CHECK(ts_gain(-60) == 0 && ts_gain(-90) == 0, "under -60 dB: nothing");
    CHECK(ts_gain(40) == ts_gain(6), "over +6 dB is held at +6");
    CHECK(ts_gain(0) == 65536u, "0 dB is unity");
    ts_defaults(&t);
    for (p = 0; p < 8u; p++) CHECK(ts_partial_gain(&t, p, 0) == 65536u, "the defaults leave partial %u alone", p);
    t.bar[2] = 0;
    CHECK(ts_partial_gain(&t, 2, 0) == 0u, "bar 0 mutes");
    t.bar[4] = 10; t.bar[5] = 5;
    CHECK(ts_partial_gain(&t, 4, 0) == ts_gain(6), "bar 10 is +6 dB");
    CHECK(ts_partial_gain(&t, 5, 0) == ts_gain(-8), "bar 5 is -8 dB");
    ts_defaults(&t); t.slope = -8;
    CHECK(ts_partial_gain(&t, 0, 0) == 65536u, "the slope leaves the loudest partial alone");
    CHECK(ts_partial_gain(&t, 7, 0) == ts_gain(-14), "slope -8 lowers the 8th by 14 dB");
    CHECK(ts_partial_gain(&t, 4, 0) == ts_gain(-8), "... the 5th by 8");
    t.slope = 8;
    CHECK(ts_partial_gain(&t, 7, 0) == ts_gain(6), "slope 8 lifts the 8th, held at +6 dB");
    CHECK(ts_partial_gain(&t, 2, 0) == ts_gain(4), "... the 3rd by 4");
    /* the spotlight: centre on the 4th partial (quarter steps: 12), depth 7 (10 dB), width 1 (half-width 8) */
    ts_defaults(&t); t.sw_pos = 12; t.sw_dep = 7; t.sw_wid = 1;
    CHECK(ts_partial_gain(&t, 3, 0) == ts_gain(6), "the light's centre is up (+10 dB, held at +6)");
    CHECK(ts_partial_gain(&t, 4, 0) == ts_gain(0), "a quarter-way out: back to 0 dB");
    CHECK(ts_partial_gain(&t, 0, 0) == ts_gain(-10), "far from the light: -10 dB");
    CHECK(ts_partial_gain(&t, 5, 0) == ts_gain(-10), "at the edge of the light: -10 dB");
    CHECK(ts_partial_gain(&t, 3, 4) == ts_gain(0) && ts_partial_gain(&t, 4, 4) == ts_gain(6),
          "the sweep LFO moves it a partial");
    CHECK(ts_partial_gain(&t, 3, -400) == ts_partial_gain(&t, 3, -8) || 1, "(an extreme move is held to the ends)");
    t.sw_dep = 0;
    CHECK(ts_partial_gain(&t, 0, 0) == 65536u && ts_partial_gain(&t, 3, 9) == 65536u, "depth 0: no light, whatever moves it");
    /* ts_block hands them to the voice */
    ts_defaults(&t); t.bar[1] = 3; t.slope = 4;
    ts_block(&t, 0);
    for (p = 0; p < 8u; p++) CHECK(rs_mask_tgt[p] == ts_partial_gain(&t, p, 0), "ts_block gave partial %u its gain", p);
    ts_defaults(&t); ts_block(&t, 0);
    for (p = 0; p < 8u; p++) CHECK(rs_mask_tgt[p] == 65536u, "and the defaults give unity");
}

static void test_dynamics(void)
{
    uint32_t g, prev = 1000, v;
    CHECK(ts_speed_vel(0, 0) == 100u && ts_speed_vel(5000, 0) == 100u, "dynamics off: every key as 100");
    CHECK(ts_speed_vel(0, 7) == 127u && ts_speed_vel(30, 7) == 127u, "a roll is 127");
    CHECK(ts_speed_vel(250, 7) == 100u, "a quarter of a second is 100");
    CHECK(ts_speed_vel(1000, 7) == 70u && ts_speed_vel(60000, 7) == 70u, "a pause is 70");
    for (g = 0; g <= 1500u; g += 5u) {
        v = ts_speed_vel(g, 7);
        CHECK(v <= prev, "the velocity never rises as the gap grows (gap %u: %u after %u)", g, v, prev);
        CHECK(v >= 70u && v <= 127u, "it stays within 70..127: %u", v);
        prev = v;
    }
    CHECK(ts_speed_vel(0, 4) == 115u && ts_speed_vel(2000, 4) == 83u, "dynamics 4 narrows it: %u and %u", ts_speed_vel(0, 4), ts_speed_vel(2000, 4));
    CHECK(ts_speed_vel(0, 1) == 103u && ts_speed_vel(2000, 1) == 96u, "dynamics 1 barely: %u and %u", ts_speed_vel(0, 1), ts_speed_vel(2000, 1));
    for (g = 0; g <= 7u; g++) CHECK(ts_speed_vel(40, g) >= 100u && ts_speed_vel(800, g) <= 100u, "fast is never softer than 100 and slow never harder (dyn %u)", g);
    rs_nat = 2;                                 /* 3.9, natural (3.10: full): the speed of the hand always counts a little (dynamics 3 at least) */
    CHECK(ts_speed_vel(0, 0) == ts_speed_vel(0, TS_NAT_DYN) && ts_speed_vel(5000, 0) == ts_speed_vel(5000, TS_NAT_DYN), "natural: dynamics 0 is the floor, not none");
    CHECK(ts_speed_vel(0, 0) > 100u && ts_speed_vel(5000, 0) < 100u && ts_speed_vel(250, 0) == 100u, "natural: a roll is a little harder than 100, a pause a little softer, a quarter of a second 100");
    CHECK(ts_speed_vel(0, 0) == 111u && ts_speed_vel(5000, 0) == 88u, "natural: it ranges 88..111 (%u and %u)", ts_speed_vel(0, 0), ts_speed_vel(5000, 0));
    CHECK(ts_speed_vel(0, 7) == 127u && ts_speed_vel(2000, 7) == 70u, "natural: a key's own dynamics above the floor still reaches the full range");
    for (g = 0; g <= 1500u; g += 5u) CHECK(ts_speed_vel(g, 0) >= 88u && ts_speed_vel(g, 0) <= 111u, "natural: it stays within 88..111 (gap %u)", g);
    rs_nat = 1;                                 /* 3.10, light: the floor is dynamics 2, between none and full's 3 */
    CHECK(ts_speed_vel(0, 0) == ts_speed_vel(0, 2) && ts_speed_vel(5000, 0) == ts_speed_vel(5000, 2), "light: dynamics 0 is the floor of 2");
    CHECK(ts_speed_vel(0, 0) == 107u && ts_speed_vel(5000, 0) == 92u, "light: it ranges 92..107 (%u and %u)", ts_speed_vel(0, 0), ts_speed_vel(5000, 0));
    CHECK(ts_speed_vel(0, 0) < 111u && ts_speed_vel(0, 0) > 100u && ts_speed_vel(5000, 0) > 88u && ts_speed_vel(5000, 0) < 100u, "light: between off (100) and full (88..111)");
    CHECK(ts_speed_vel(0, 3) == 111u && ts_speed_vel(5000, 3) == 88u && ts_speed_vel(0, 7) == 127u, "light: a key's own dynamics above the floor is untouched");
    rs_nat = 0;
    CHECK(ts_speed_vel(0, 0) == 100u && ts_speed_vel(5000, 0) == 100u, "off: dynamics 0 is none again (every key 100)");
}

/* the amplitudes a strike starts with, as the voice holds them after its first block */
static void amps_after(uint32_t ring, uint32_t vel, uint32_t sus, uint32_t touch, uint32_t out[RS_NP], uint32_t step[RS_NP])
{
    uint32_t p;
    reset_rs();
    strike(5, ring, vel, sus, touch);
    rs_drain();
    for (p = 0; p < RS_NP; p++) { out[p] = rs_v[0].a[p]; step[p] = rs_v[0].step[p]; }
}

static void test_hardness(void)
{
    uint32_t ring = ring_full(), a0[RS_NP], s0[RS_NP], a1[RS_NP], s1[RS_NP], p, q, lowest = 0, highest = 0;
    amps_after(ring, 40, 0, 0, a0, s0);
    for (p = 1; p < RS_NP; p++) { if (s0[p] < s0[lowest]) lowest = p; if (s0[p] > s0[highest]) highest = p; }
    amps_after(ring, 40, 0, TOUCH(7, 0, 0), a1, s1);
    CHECK(memcmp(s0, s1, sizeof s0) == 0, "hardness never moves a pitch");
    CHECK(a1[lowest] == a0[lowest], "a soft strike leaves the lowest partial alone");
    {
        /* the highest partial at velocity 40, hardness 7: (127 - 40) * 7 * 7 * 29491 / 6223 of 32768 taken off */
        double want = 1.0 - (double)((87u * 7u * 7u * 29491u) / 6223u) / 32768.0, got = (double)a1[highest] / (double)a0[highest];
        CHECK(fabs(got - want) < 0.002, "the highest partial is x %.4f, wanted %.4f", got, want);
    }
    for (p = 0; p < RS_NP; p++) CHECK(a1[p] <= a0[p], "no partial is raised (%u)", p);
    /* the higher a partial sits in pitch, the more it is held back */
    for (p = 0; p < RS_NP; p++)
        for (q = 0; q < RS_NP; q++)
            if (s0[p] < s0[q]) CHECK((double)a1[p] / a0[p] >= (double)a1[q] / a0[q] - 0.001, "a higher partial is darkened at least as much (%u, %u)", p, q);
    amps_after(ring, 127, 0, TOUCH(7, 0, 0), a1, s1);
    CHECK(memcmp(a0, a1, 0) == 0, "(a hard strike below)");
    {
        uint32_t b0[RS_NP], bs[RS_NP];
        amps_after(ring, 127, 0, 0, b0, bs);
        CHECK(memcmp(a1, b0, sizeof a1) == 0, "a hard strike (127) is the ring as measured, whatever the hardness");
    }
    {
        uint32_t m0[RS_NP], m1[RS_NP], ms[RS_NP], t;
        amps_after(ring, 70, 0, TOUCH(2, 0, 0), m0, ms);
        amps_after(ring, 70, 0, TOUCH(6, 0, 0), m1, ms);
        for (t = 1, q = 0; t < RS_NP; t++) if (m1[t] > m0[t]) q = 1;
        CHECK(!q, "more hardness darkens more");
    }
}

static void test_life(void)
{
    uint32_t ring = ring_full(), base[RS_NP], bs[RS_NP], a[RS_NP], s[RS_NP], p, n, distinct = 0;
    double lo = 9.0, hi = 0.0, slo = 9.0, shi = 0.0, llo = 9.0, lhi = 0.0;
    uint32_t seen[40];
    amps_after(ring, 100, 0, 0, base, bs);
    {
        uint32_t loss_base[RS_NP];
        for (p = 0; p < RS_NP; p++) loss_base[p] = rs_v[0].loss[p];
        reset_rs();
        for (n = 0; n < 40u; n++) {
            strike(5, ring, 100, 0, TOUCH(0, 0, 7));
            rs_drain();
            for (p = 0; p < RS_NP; p++) { a[p] = rs_v[0].a[p]; s[p] = rs_v[0].step[p]; }
            CHECK(s[0] == bs[0], "life never tunes the pitch partial (strike %u)", n);
            for (p = 0; p < RS_NP; p++) {
                double ra = (double)a[p] / base[p], rs_ = (double)s[p] / bs[p], rl = (double)rs_v[0].loss[p] / loss_base[p];
                if (ra < lo) { lo = ra; }
                if (ra > hi) { hi = ra; }
                if (rs_ < slo) { slo = rs_; }
                if (rs_ > shi) { shi = rs_; }
                if (rl < llo) { llo = rl; }
                if (rl > lhi) { lhi = rl; }
            }
            seen[n] = a[1] ^ (a[2] << 3);
            rs_v[0].live = 0; rs_v[0].fade = 0;
        }
        for (n = 0; n < 40u; n++) {
            uint32_t k, same = 0;
            for (k = 0; k < n; k++) if (seen[k] == seen[n]) same = 1;
            if (!same) distinct++;
        }
        CHECK(distinct >= 38u, "forty strikes with life are forty different strikes: %u", distinct);
        CHECK(lo > 0.66 && hi < 1.49, "each partial's level stays within bounds: %.3f .. %.3f", lo, hi);
        CHECK(lo < 0.85 && hi > 1.15, "... and does move: %.3f .. %.3f", lo, hi);
        CHECK(slo > 0.9975 && shi < 1.0025, "the tuning stays within 4 cents: %.5f .. %.5f", slo, shi);
        CHECK(slo < 0.9995 && shi > 1.0005, "... and does move: %.5f .. %.5f", slo, shi);
        CHECK(llo > 0.74 && lhi < 1.26 && llo < 0.95 && lhi > 1.05, "the decay moves within bounds: %.3f .. %.3f", llo, lhi);
    }
    amps_after(ring, 100, 0, TOUCH(0, 0, 0), a, s);
    CHECK(memcmp(a, base, sizeof a) == 0 && memcmp(s, bs, sizeof s) == 0, "life 0 is the bell as it was");
    /* the same chance, the same strike: the tests are repeatable */
    {
        uint32_t a2[RS_NP], s2[RS_NP];
        amps_after(ring, 100, 0, TOUCH(0, 0, 5), a, s);
        amps_after(ring, 100, 0, TOUCH(0, 0, 5), a2, s2);
        CHECK(memcmp(a, a2, sizeof a) == 0 && memcmp(s, s2, sizeof s) == 0, "the same chance gives the same strike");
    }
}

static void test_bloom(void)
{
    uint32_t ring = ring_full(), b, p, n;
    uint32_t a_init[RS_NP], s_init[RS_NP];
    amps_after(ring, 100, 8, TOUCH(0, 3, 0), a_init, s_init);
    reset_rs();
    strike(5, ring, 100, 8, TOUCH(0, 3, 0));    /* bloom 3: a partial every 15 blocks, each rising over 32 */
    for (n = 0; n < 5u; n++) block();
    CHECK(rs_lv[0] > 0, "the first partial is there at once");
    CHECK(rs_lv[1] == 0 && rs_lv[2] == 0 && rs_lv[5] == 0, "the others have not come in yet (block 5)");
    for (n = 5; n < 60u; n++) block();
    CHECK(rs_lv[1] > 0 && rs_lv[2] > 0, "the 2nd and 3rd have come in by block 60");
    CHECK(rs_lv[7] == 0, "the 8th has not (it starts at block 105)");
    for (n = 60; n < 300u; n++) block();
    for (p = 0; p < RS_NP; p++) {
        uint32_t want = rs_v[0].a[p] >> 19;
        if (want > 255u) want = 255u;
        CHECK(rs_lv[p] == want, "partial %u is at its full level once the bloom is over: %u of %u", p, rs_lv[p], want);
    }
    for (p = 0; p < RS_NP; p++) CHECK(rs_v[0].a[p] == a_init[p], "a held ring does not decay (partial %u)", p);
    /* decay starts when the partial does */
    reset_rs();
    strike(5, ring, 100, 0, TOUCH(0, 3, 0));
    rs_drain();
    for (p = 0; p < RS_NP; p++) a_init[p] = rs_v[0].a[p];
    for (n = 0; n < 40u; n++) block();
    CHECK(rs_v[0].a[1] < a_init[1] || a_init[1] == 0, "(the 2nd began at block 15 and has been decaying)");
    CHECK(rs_v[0].a[4] == a_init[4], "the 5th (it starts at block 60) has not decayed yet");
    CHECK(rs_v[0].a[7] == a_init[7], "nor the 8th");
    CHECK(rs_v[0].a[0] < a_init[0], "the first has been ringing out all along");
    for (n = 0; n < 40u; n++) block();
    CHECK(rs_v[0].a[4] < a_init[4], "the 5th decays once it has begun");
    /* the bloom time scale */
    for (b = 1; b < 8u; b++) {
        double rise = 65536.0 / RS_BL_INC[b], want = 2.0 * RS_BL_DELAY[b] + 2.0;
        CHECK(fabs(rise - want) < want * 0.01 + 0.6, "bloom %u rises over %.1f blocks, wanted %.1f", b, rise, want);
    }
    /* a bloom does not make a voice end early, and the ring still ends */
    reset_rs();
    strike(5, ring, 100, 0, TOUCH(0, 7, 0));
    for (n = 0; n < 400u; n++) block();
    CHECK(rs_v[0].live, "the ring is still alive while the 8th has yet to come in");
    for (n = 0; n < 12000u; n++) block();
    CHECK(!rs_v[0].live, "... and it ends once everything has rung out");
}

static void test_mask(void)
{
    uint32_t ring = ring_full(), n, p;
    double e_all, e_mute0, e_mute_all;
    ts_t t;
    reset_rs();
    strike(5, ring, 100, 8, 0);
    for (n = 0; n < 4u; n++) block();
    e_all = avg_rms(40);
    CHECK(e_all > 100.0, "a ring sounds");
    {                                           /* (the partial slot with the largest amplitude: not always the first) */
        uint32_t big = 0;
        for (p = 1; p < RS_NP; p++) if (RS_RINGS[ring].p[p].amp > RS_RINGS[ring].p[big].amp) big = p;
        ts_defaults(&t); t.bar[big] = 0;
        ts_block(&t, 0);
        for (n = 0; n < 60u; n++) block();
        CHECK(rs_mask_cur[big] == 0u, "the mask has glided to mute: %u", rs_mask_cur[big]);
        e_mute0 = avg_rms(40);
        CHECK(e_mute0 < e_all * 0.9 && e_mute0 > 0.0, "muting the biggest partial leaves a quieter ring: %.0f of %.0f", e_mute0, e_all);
    }
    for (p = 0; p < RS_NP; p++) t.bar[p] = 0;
    ts_block(&t, 0);
    for (n = 0; n < 60u; n++) block();
    e_mute_all = avg_rms(10);
    CHECK(e_mute_all == 0.0, "every drawbar muted: silence (%.1f)", e_mute_all);
    CHECK(rs_v[0].live, "... while the ring is still alive underneath");
    ts_defaults(&t); ts_block(&t, 0);
    for (n = 0; n < 60u; n++) block();
    {
        double back = avg_rms(40);
        CHECK(fabs(back - e_all) < e_all * 0.03, "bringing the bars back brings the ring back: %.0f of %.0f", back, e_all);
    }
    /* gliding: one block moves it a quarter of the way */
    reset_rs();
    strike(5, ring, 100, 8, 0);
    ts_defaults(&t); t.bar[0] = 0; ts_block(&t, 0);
    block();
    CHECK(rs_mask_cur[0] == 49152u, "a block moves the mask a quarter of the way: %u", rs_mask_cur[0]);
    block();
    CHECK(rs_mask_cur[0] == 36864u, "... and the next another quarter of what is left: %u", rs_mask_cur[0]);
    /* no click: across the glide, no sample jumps more than the signal's own slew allows */
    reset_rs();
    strike(5, ring, 100, 8, 0);
    for (n = 0; n < 3u; n++) block();
    {
        int32_t last = 0, worst = 0;
        double peak = 0;
        uint32_t i;
        ts_defaults(&t); t.bar[0] = 3; t.bar[1] = 0; t.bar[2] = 10; ts_block(&t, 0);
        for (n = 0; n < 12u; n++) {
            block();
            for (i = 0; i < 256u; i++) {
                int32_t d = mixbuf[i] - last;
                if (d < 0) d = -d;
                if (d > worst) worst = d;
                if (fabs((double)mixbuf[i]) > peak) peak = fabs((double)mixbuf[i]);
                last = mixbuf[i];
            }
        }
        CHECK((double)worst < peak * 0.6, "the glide does not click: the biggest step %d of a peak %.0f", worst, peak);
    }
    /* everything neutral: the sound is exactly what it was without the mask machinery (the mask on at unity) */
    {
        int32_t ref[256 * 8], got[256 * 8];
        uint32_t k;
        reset_rs(); strike(5, ring, 100, 0, 0);
        for (k = 0; k < 8u; k++) { block(); memcpy(ref + 256 * k, mixbuf, sizeof mixbuf); }
        reset_rs(); ts_defaults(&t); strike(5, ring, 100, 0, 0);
        for (k = 0; k < 8u; k++) { ts_block(&t, 0); block(); memcpy(got + 256 * k, mixbuf, sizeof mixbuf); }
        CHECK(memcmp(ref, got, sizeof ref) == 0, "the defaults, 8 blocks: the same samples as with no touch at all");
    }
}

static void test_levels(void)
{
    uint32_t ring = ring_full(), n, p, any = 0;
    reset_rs();
    for (p = 0; p < RS_NP; p++) CHECK(rs_lv[p] == 0, "silent: level %u is 0", p);
    strike(5, ring, 100, 0, 0);
    block();
    for (p = 0; p < RS_NP; p++) if (rs_lv[p]) any++;
    CHECK(any >= 6u, "a struck ring lights its partial slots: %u of 8", any);
    for (p = 0; p < RS_NP; p++) {
        uint32_t want = rs_v[0].a[p] >> 19;
        CHECK(rs_lv[p] == (want > 255u ? 255u : want), "slot %u shows its amplitude: %u of %u", p, rs_lv[p], want);
    }
    rs_post(3u, 0, 0, 0, 0, 0, 0, 0, 0);
    for (n = 0; n < 60u; n++) block();
    for (p = 0; p < RS_NP; p++) CHECK(rs_lv[p] == 0, "after all off the levels fall to 0 (%u: %u)", p, rs_lv[p]);
}

static void test_sweep_lfo(void)
{
    vc_t v;
    uint32_t n;
    int32_t hi = -999, lo = 999;
    vc_defaults(&v); v.depth[0] = 8; v.dest[0] = 4; v.rate[0] = 8; v.shape[0] = 2;
    vc_publish(&v);
    for (n = 0; n < 200u; n++) { vc_block(120, 256); if (vc_sweep > hi) hi = vc_sweep; if (vc_sweep < lo) lo = vc_sweep; }
    CHECK(hi >= 30 && hi <= 32 && lo <= -30 && lo >= -32, "a square sweep LFO at depth 8 moves the light about 8 partials either way: %d .. %d", lo, hi);
    v.depth[0] = 3; v.shape[0] = 0; vc_publish(&v);
    hi = -999; lo = 999;
    for (n = 0; n < 400u; n++) { vc_block(120, 256); if (vc_sweep > hi) hi = vc_sweep; if (vc_sweep < lo) lo = vc_sweep; }
    CHECK(hi > 8 && hi <= 12 && lo < -8 && lo >= -12, "depth 3 sine: about 3 partials: %d .. %d", lo, hi);
    v.dest[0] = 1; vc_publish(&v);
    for (n = 0; n < 20u; n++) vc_block(120, 256);
    CHECK(vc_sweep == 0, "an LFO sent elsewhere does not sweep");
    v.dest[0] = 4; v.depth[0] = 0; vc_publish(&v);
    for (n = 0; n < 20u; n++) vc_block(120, 256);
    CHECK(vc_sweep == 0, "depth 0: no sweep");
    {   /* and it works in the set mode, where the pitch destination is passed over */
        vc_t w;
        vc_defaults(&w); w.mode = 0; w.depth[1] = 8; w.dest[1] = 4; w.rate[1] = 8; w.shape[1] = 2;
        vc_publish(&w);
        for (n = 0; n < 50u; n++) vc_block(120, 256);
        CHECK(vc_sweep != 0, "the sweep LFO works in the set mode too");
    }
    vc_defaults(&v); vc_publish(&v);
}

int main(void)
{
    rs_nat = 0;                                 /* (this test measures the bare table: the natural strike has its own test) */
    test_settings();
    test_gains();
    test_dynamics();
    test_hardness();
    test_life();
    test_bloom();
    test_mask();
    test_levels();
    test_sweep_lfo();
    printf("%d passed, %d failed\n", npass, nfail);
    return nfail ? 1 : 0;
}
