/* SPDX-License-Identifier: GPL-3.0-only */
/* Checks the effects of the FX page (firmware/src/setfx.h) on a computer: with everything off the sound is untouched, the
 * boundary leaves out what it says (and is 6 dB down at its own pitch), drive keeps the level inside the ceiling, the echo
 * comes back when the tempo says, the room dies away and never grows, nothing leaves the 16-bit range, and no effect moves
 * a pitch (a sine in is a sine at the same pitch out). No platform; exits 1 if anything fails.
 *
 *   cc -O2 -Wall -Ifirmware/src -o build/setfx_test tests/setfx_test.c -lm && build/setfx_test
 * (libm is the test's own: the firmware itself uses no float.) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "setfx.h"

static unsigned fails, passes;
static void check(const char *name, int ok, const char *detail)
{
    if (ok) { passes++; printf("  ok    %s", name); if (*detail) printf("  (%s)", detail); printf("\n"); }
    else { fails++; printf("  FAIL  %s  (%s)\n", name, detail); }
}
#define CK(name, cond, ...) do { char d_[200]; snprintf(d_, sizeof d_, "" __VA_ARGS__); check(name, (cond), d_); } while (0)

/* what the app does to one sample, as dinghy.c's app_audio does */
static int32_t chain(int32_t s)
{
    int32_t y = fx_ceiling(fx_pre(s));
    y += fx_post(y);
    return y > 32767 ? 32767 : y < -32767 ? -32767 : y;
}
static void setup(const fx_t *f, uint32_t bpm)
{
    fx_flush = 1;
    fx_publish(f);
    fx_ph = 0; fx_ew = 0; fx_hold = fx_wprev = 0;
    fx_block(bpm);                              /* (empties the lines) */
}

/* the level of one frequency in a block, as the amplitude of a sine (Goertzel, in doubles: the test's own) */
static double level(const int32_t *x, uint32_t n, double hz)
{
    double w = 2.0 * M_PI * hz / 44100.0, c = 2.0 * cos(w), s0, s1 = 0, s2 = 0;
    uint32_t i;
    for (i = 0; i < n; i++) { s0 = (double)x[i] + c * s1 - s2; s2 = s1; s1 = s0; }
    return 2.0 * sqrt(s1 * s1 + s2 * s2 - c * s1 * s2) / (double)n;
}
static double power(const int32_t *x, uint32_t n)
{
    double p = 0; uint32_t i;
    for (i = 0; i < n; i++) p += (double)x[i] * (double)x[i];
    return p / (double)n;
}
#define NB 44100u
static int32_t buf[NB];
static void sine_through(double hz, double amp, fx_t *f, uint32_t bpm)
{
    uint32_t i;
    setup(f, bpm);
    for (i = 0; i < NB; i++) buf[i] = chain((int32_t)(amp * sin(2.0 * M_PI * hz * (double)i / 44100.0)));
}
static double gain_at(double hz, fx_t *f)       /* of the boundary alone: the settled level in over the level out */
{
    sine_through(hz, 8000.0, f, 120);
    return level(buf + 22050, 16384, hz) / 8000.0;
}

int main(void)
{
    fx_t f;
    uint32_t i;
    double g;

    printf("everything off: the sound as it was\n");
    fx_defaults(&f);
    {
        uint32_t same = 1;
        setup(&f, 120);
        for (i = 0; i < 20000u; i++) {
            int32_t x = (int32_t)(60000.0 * sin(0.37 * (double)i) * sin(0.0011 * (double)i));
            int32_t y = x > 65535 ? 65535 : x < -65535 ? -65535 : x;
            if (chain(y) != soft(y)) same = 0;
        }
        CK("each sample is soft(x), as before FX", same);
        CK("fx_active is 0", !fx_active(&f));
    }
    f.bnd_mode = 1; f.echo_mix = 5; f.room_mix = 5; f.drive = 4; f.bypass = 1;
    {
        uint32_t same = 1;
        setup(&f, 120);
        for (i = 0; i < 20000u; i++) {
            int32_t x = (int32_t)(30000.0 * sin(0.21 * (double)i));
            if (chain(x) != soft(x)) same = 0;
        }
        CK("bypass: every effect out, the sound as it was", same);
        CK("bypass: fx_active is 0", !fx_active(&f));
    }

    printf("boundary\n");
    fx_defaults(&f); f.bnd_mode = 1; f.bnd_step = 15;      /* 1165 Hz, leaves out above */
    CK("1165 Hz is in the table at step 15", FX_BND_HZ[15] == 1165u);
    g = gain_at(1165.0, &f);
    CK("leaves out above: 6 dB down at its own pitch", g > 0.45 && g < 0.56, "%.3f of 0.5", g);
    g = gain_at(120.0, &f);
    CK("leaves out above: a pitch well below goes through", g > 0.97 && g < 1.03, "%.3f", g);
    g = gain_at(9000.0, &f);
    CK("leaves out above: three octaves above, 30 dB or more down", g < 0.03, "%.4f", g);
    f.bnd_mode = 2;
    g = gain_at(1165.0, &f);
    CK("leaves out below: 6 dB down at its own pitch", g > 0.45 && g < 0.56, "%.3f of 0.5", g);
    g = gain_at(9000.0, &f);
    CK("leaves out below: a pitch well above goes through (within 2 dB)", g > 0.79 && g < 1.03, "%.3f", g);
    g = gain_at(14000.0, &f);
    CK("leaves out below: far above, within 2 dB (a one-pole high-pass at these rates is a little low at the top)", g > 0.79 && g < 1.03, "%.3f", g);
    g = gain_at(140.0, &f);
    CK("leaves out below: three octaves below, 30 dB or more down", g < 0.03, "%.4f", g);
    {
        uint32_t ok = 1;
        for (i = 0; i < 32u; i++) {             /* the table's coefficients come from its pitches */
            double k = 4096.0 * (1.0 - exp(-2.0 * M_PI * (double)FX_BND_HZ[i] / 44100.0));
            if (fabs(k - (double)FX_BND_K[i]) > 1.0) ok = 0;
            if (i && FX_BND_HZ[i] <= FX_BND_HZ[i - 1u]) ok = 0;
            {                                   /* a high-pass pole that is 3 dB down at its pitch */
                double w = 2.0 * M_PI * (double)FX_BND_HZ[i] / 44100.0, b = 1.0 - (double)FX_BND_KH[i] / 4096.0;
                double num = b * sqrt(2.0 - 2.0 * cos(w)), den = sqrt(1.0 - 2.0 * b * cos(w) + b * b);
                if (fabs(num / den - 0.7071) > 0.01) ok = 0;
            }
        }
        CK("the 32 pitches rise, and each coefficient is its pitch's (low-pass and high-pass)", ok);
    }

    {
        double first;
        fx_defaults(&f); f.bnd_mode = 1; f.bnd_step = 20;
        setup(&f, 120);
        for (i = 0; i < 4000u; i++) (void)chain((int32_t)(30000.0 * sin(0.05 * (double)i)));
        f.bnd_mode = 0; fx_publish(&f); fx_block(120);
        for (i = 0; i < 100u; i++) (void)chain(0);
        f.bnd_mode = 2; f.bnd_step = 20; fx_publish(&f); fx_block(120);
        first = fabs((double)chain(0));
        CK("the boundary coming on starts from silence (no click from what it held)", first < 2.0, "first sample %.0f", first);
    }

    printf("drive\n");
    fx_defaults(&f);
    {
        double prev = 0;
        uint32_t d, ok = 1, rising = 1;
        for (d = 0; d < 8u; d++) {
            double pk = 0, p;
            f.drive = (uint8_t)d;
            sine_through(440.0, 30000.0, &f, 120);
            for (i = 22050; i < NB; i++) { double a = fabs((double)buf[i]); if (a > pk) pk = a; }
            if (pk > 32767.0) ok = 0;
            sine_through(440.0, 3000.0, &f, 120);
            p = sqrt(power(buf + 22050, 16384));
            if (d && p < prev - 1.0) rising = 0;
            prev = p;
        }
        CK("never past the ceiling at any drive", ok);
        CK("a quiet sine is more present as the drive rises (level brought back, not boosted)", rising);
        CK("at the most, a quiet sine is under 4 x as loud as without drive", prev < 4.0 * 3000.0 / 1.4143, "rms %.0f", prev);
        f.drive = 7;
        sine_through(440.0, 3000.0, &f, 120);
        {
            double a1 = level(buf + 22050, 16384, 440.0), a3 = level(buf + 22050, 16384, 1320.0);
            CK("drive adds harmonics of the same pitch (the 3rd at 1320 Hz)", a3 > 0.01 * a1, "3rd at %.3f of the 1st", a3 / a1);
        }
        f.drive = 0;
        sine_through(440.0, 3000.0, &f, 120);
        CK("drive 0 adds almost none", level(buf + 22050, 16384, 1320.0) < 0.01 * level(buf + 22050, 16384, 440.0));
    }

    printf("echo\n");
    fx_defaults(&f); f.echo_mix = 8; f.echo_time = 2; f.echo_fb = 0;
    {
        uint32_t at = 0, n = 0; int32_t pk = 0;
        setup(&f, 120);
        for (i = 0; i < NB; i++) { buf[i] = chain(i < 8u ? 20000 : 0); }
        for (i = 100; i < NB; i++) if (abs(buf[i]) > pk) { pk = abs(buf[i]); at = i; }
        n = at;
        CK("one repeat, 250 ms later at 120 BPM (a sixteenth is 125 ms)", n > 11025u - 30u && n < 11025u + 30u, "%u frames (%.1f ms)", n, (double)n * 1000.0 / 44100.0);
        CK("echo ms matches what the page will say", fx_echo_ms(120, 2) == 250u, "%u", fx_echo_ms(120, 2));
    }
    f.echo_fb = 5;
    {
        int32_t pk1 = 0, pk2 = 0, pk3 = 0;
        setup(&f, 120);
        for (i = 0; i < NB; i++) buf[i] = chain(i < 8u ? 20000 : 0);
        for (i = 10000; i < 12100u; i++) if (abs(buf[i]) > pk1) pk1 = abs(buf[i]);
        for (i = 21000; i < 23200u; i++) if (abs(buf[i]) > pk2) pk2 = abs(buf[i]);
        for (i = 32000; i < 34300u; i++) if (abs(buf[i]) > pk3) pk3 = abs(buf[i]);
        CK("with repeats, each one comes back softer", pk1 > pk2 && pk2 > pk3 && pk3 > 0, "%d, %d, %d", pk1, pk2, pk3);
    }
    {
        uint32_t t;
        for (t = 1; t <= 4u; t++) {
            uint32_t bpm = 60, ms = fx_echo_ms(bpm, t);
            if (t == 1u) CK("the longest the line holds is 371 ms", fx_echo_ms(60, 4) == 371u && fx_echo_ms(40, 4) == 371u, "%u", fx_echo_ms(60, 4));
            (void)ms; (void)bpm;
        }
        CK("120 BPM: 125, 250, 371, 371 ms", fx_echo_ms(120, 1) == 125u && fx_echo_ms(120, 2) == 250u && fx_echo_ms(120, 3) == 371u && fx_echo_ms(120, 4) == 371u);
        CK("a quicker tempo is a shorter echo", fx_echo_ms(240, 2) < fx_echo_ms(120, 2) && fx_echo_ms(120, 2) < fx_echo_ms(60, 2));
    }

    printf("room\n");
    fx_defaults(&f); f.room_mix = 8;
    {
        uint32_t s;
        double prev_tail = 0;
        for (s = 0; s < 9u; s += 4u) {
            double tail;
            f.room_size = (uint8_t)s;
            setup(&f, 120);
            for (i = 0; i < NB; i++) buf[i] = chain(i < 8u ? 20000 : 0);
            tail = power(buf + 30000, 12000);
            if (s == 0) { CK("a small room has died away by 0.7 s", tail < 100.0, "power %.1f", tail); }
            if (s == 8) { CK("a large room rings longer than a small one", tail > prev_tail, "%.1f vs %.1f", tail, prev_tail); }
            if (s == 0) prev_tail = tail;
        }
        CK("the room has something to say at all (it is heard after the impulse)", power(buf + 400, 4000) > 1000.0, "%.0f", power(buf + 400, 4000));
    }
    {
        double worst = 0;
        double hz;
        f.room_size = 8;
        for (hz = 100.0; hz < 9000.0; hz *= 1.37) {
            double pk = 0;
            sine_through(hz, 12000.0, &f, 120);
            for (i = 22050; i < NB; i++) { double a = fabs((double)buf[i]); if (a > pk) pk = a; }
            if (pk > worst) worst = pk;
        }
        CK("the largest room on a steady sine at any pitch stays under 2.2 x the input", worst < 2.2 * 12000.0, "peak %.0f of 12000", worst);
    }
    {
        int32_t pk = 0; uint32_t seed = 12345;
        fx_defaults(&f); f.bnd_mode = 2; f.bnd_step = 4; f.drive = 7; f.echo_mix = 8; f.echo_fb = 8; f.room_mix = 8; f.room_size = 8;
        setup(&f, 120);
        for (i = 0; i < NB * 4u; i++) {
            int32_t y;
            seed = seed * 1664525u + 1013904223u;
            y = chain((int32_t)((seed >> 16) & 0x1FFFFu) - 65536);
            if (abs(y) > pk) pk = abs(y);
        }
        CK("every effect at its most, on full-scale noise for 4 s: inside 16 bits", pk <= 32767, "peak %d", pk);
        {
            double p1, p3;
            for (i = 0; i < NB; i++) buf[i] = chain(0);
            p1 = power(buf, NB);
            for (i = 0; i < NB * 2u; i++) buf[i % NB] = chain(0);
            p3 = power(buf, NB);
            CK("and when the sound stops, it dies away (repeats at the most: slowly, but it goes)", p3 < p1 * 0.6, "power %.0f then %.0f", p1, p3);
        }
        f.echo_fb = 4; f.drive = 0;
        setup(&f, 120);
        for (i = 0; i < NB * 2u; i++) buf[i % NB] = chain((int32_t)((seed = seed * 1664525u + 1013904223u) >> 17) - 16384);
        for (i = 0; i < NB * 6u; i++) buf[i % NB] = chain(0);
        CK("at middle settings it is silent 6 s after the sound stops", power(buf, NB) < 4.0, "power %.2f", power(buf, NB));
    }

    printf("pitch is never moved\n");
    {
        static const double HZ[5] = {262.0, 523.0, 880.0, 1760.0, 3520.0};
        uint32_t k, ok = 1;
        double worst = 1;
        fx_defaults(&f); f.bnd_mode = 1; f.bnd_step = 24; f.drive = 2; f.echo_mix = 6; f.echo_fb = 4; f.room_mix = 6; f.room_size = 6;
        for (k = 0; k < 5u; k++) {
            double at, tot, share;
            sine_through(HZ[k], 6000.0, &f, 120);
            at = level(buf + 20000, 20000, HZ[k]);
            tot = sqrt(power(buf + 20000, 20000) * 2.0);
            share = at / tot;
            if (share < worst) worst = share;
            if (share < 0.95) ok = 0;
        }
        CK("a sine through every effect is still that sine (95 % or more of its level at the same pitch)", ok, "worst %.3f", worst);
    }

    printf("settings\n");
    fx_defaults(&f);
    CK("the defaults are all off", !f.bnd_mode && !f.drive && !f.echo_mix && !f.room_mix && !f.bypass);
    CK("a pitch turn with the boundary off switches it on, leaving out above", fx_adjust(&f, FXR_PITCH, 1) && f.bnd_mode == 1u && f.bnd_step == 25u);
    CK("the boundary row steps off, above, below and stops there", (fx_adjust(&f, FXR_MODE, 1), f.bnd_mode == 2u) && !fx_adjust(&f, FXR_MODE, 1) && f.bnd_mode == 2u);
    CK("rows stop at their ends", (fx_adjust(&f, FXR_DRIVE, 99), f.drive == 7u) && (fx_adjust(&f, FXR_DRIVE, -99), f.drive == 0u) && (fx_adjust(&f, FXR_TIME, -9), f.echo_time == 1u) && (fx_adjust(&f, FXR_TIME, 9), f.echo_time == 4u));
    CK("a turn that moves nothing says so", !fx_adjust(&f, FXR_DRIVE, -1) && !fx_adjust(&f, FXR_ROOM, 0));
    {
        fx_t bad = f;
        bad.echo_time = 0; fx_check(&bad);
        CK("a time of 0 from flash becomes the defaults", bad.echo_time == 2u && !bad.bnd_mode);
        bad = f; bad.bnd_step = 40; fx_check(&bad);
        CK("a pitch past 31 from flash becomes the defaults", bad.bnd_step == 24u);
        bad = f; fx_check(&bad);
        CK("good settings are left alone", bad.echo_time == f.echo_time && bad.bnd_mode == f.bnd_mode);
    }
    CK("fx_t is 9 bytes", sizeof(fx_t) == 9u, "%u", (unsigned)sizeof(fx_t));
    CK("RAM of the lines is 22 KB or less", (sizeof fx_eb + sizeof fx_c0 + sizeof fx_c1 + sizeof fx_c2 + sizeof fx_c3 + sizeof fx_a0 + sizeof fx_a1) <= 22600u,
       "%u bytes", (unsigned)(sizeof fx_eb + sizeof fx_c0 + sizeof fx_c1 + sizeof fx_c2 + sizeof fx_c3 + sizeof fx_a0 + sizeof fx_a1));

    printf("\n%u passed, %u failed\n", passes, fails);
    return fails ? 1 : 0;
}
