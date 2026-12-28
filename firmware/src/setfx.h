/* SPDX-License-Identifier: GPL-3.0-only */
/* FX: the effects of SET-MAKER on the FM-1. Integers only (no float, no 64-bit division), nothing of the platform:
 * dinghy.c calls fx_pre(), fx_ceiling() and fx_post() for every sample of the audio block, tests/setfx_test.c runs them on
 * a computer.
 *
 * The idea, in the device's terms. Pitch is given: a ring is never transposed, so none of these moves a pitch (no chorus,
 * no vibrato, no pitch shift). They work on what the ring leaves out or leaves behind:
 *   BOUNDARY  a filter that leaves out everything above, or below, a pitch you choose (two poles, 12 dB an octave, 6 dB
 *             down at the pitch itself): the way's boundary, heard.
 *   DRIVE     push the sound into the soft ceiling (the saturation the device always had), then bring the level back.
 *   ECHO      what a ring leaves behind: it comes back after a number of sixteenth notes at the tempo, softer each time.
 *   ROOM      a small room around the rings: four combs and two allpass filters.
 * Echo and Room run at half the rate (22.05 kHz), so they are a little dark above 11 kHz, which suits bells. The chain is
 * boundary, drive, the soft ceiling, then echo and room added to the sound. RAM: 22 KB (echo 16 KB, room 6 KB), 9 bytes of
 * settings in set_t. With every effect off the sound is exactly what it was before FX existed. */
#ifndef SETFX_H
#define SETFX_H
#include <stdint.h>

/* a gentle saturation: a chord of rings at full level bends instead of clipping (x in Q15, 1.5 and over is the ceiling) */
static int32_t soft(int32_t x)
{
    uint32_t a = x < 0 ? (uint32_t)-x : (uint32_t)x, t, c, y;
    if (a >= 49152u) y = 32767u;
    else {
        t = (a * a) >> 15;                      /* a^2 */
        c = (t * a) >> 15;                      /* a^3 */
        y = a - ((c * 4855u) >> 15);            /* a - a^3 / 6.75: flat at 1.5 */
    }
    return x < 0 ? -(int32_t)y : (int32_t)y;
}

typedef struct {
    uint8_t bnd_mode;                           /* 0 off, 1 leaves out above (low-pass), 2 leaves out below (high-pass) */
    uint8_t bnd_step;                           /* 0..31: the boundary's pitch, 100 Hz to 16 kHz */
    uint8_t drive;                              /* 0..7 */
    uint8_t echo_mix, echo_time, echo_fb;       /* 0..8; 1..4 sixteenth notes; 0..8 */
    uint8_t room_mix, room_size;                /* 0..8 */
    uint8_t bypass;                             /* 1: every effect out, the sound as it was */
} fx_t;
enum { FX_ROWS = 8 };                           /* the settings, in the order of fx_adjust's rows */
enum { FXR_MODE, FXR_PITCH, FXR_DRIVE, FXR_ECHO, FXR_TIME, FXR_REPEATS, FXR_ROOM, FXR_SIZE };

/* pitch of the boundary: 100 Hz * 160^(i/31); the pole's coefficient 1 - exp(-2 pi f / 44100) in Q12 */
static const uint16_t FX_BND_HZ[32] = {100, 118, 139, 163, 192, 227, 267, 315, 371, 436, 514, 605, 713, 840, 989, 1165, 1373, 1617,
                                       1905, 2243, 2642, 3113, 3666, 4318, 5086, 5991, 7057, 8312, 9791, 11532, 13584, 16000};
static const uint16_t FX_BND_K[32] = {58, 68, 80, 94, 111, 130, 153, 180, 211, 247, 289, 339, 396, 462, 539, 627, 728, 843, 973,
                                      1121, 1285, 1467, 1667, 1882, 2112, 2352, 2597, 2843, 3081, 3304, 3505, 3677};
/* the same for leaving out below: 1 - low-pass is a high-pass, but at these rates its corner sits higher, so it has its own */
static const uint16_t FX_BND_KH[32] = {57, 67, 79, 92, 108, 126, 147, 172, 201, 233, 270, 312, 361, 415, 475, 542, 616, 697, 783,
                                       875, 971, 1070, 1170, 1270, 1367, 1459, 1545, 1622, 1689, 1746, 1791, 1826};
static const uint16_t FX_DRIVE[8] = {256, 320, 384, 512, 640, 768, 1024, 1536};              /* gain before the ceiling, Q8 */
static const uint16_t FX_MAKE[8] = {256, 232, 212, 184, 164, 148, 128, 104};                 /* gain after it, Q8 (about 1 / sqrt(drive)) */
static const uint16_t FX_ECHO_FB[9] = {0, 6554, 11469, 16384, 20480, 23757, 26214, 28180, 29491};   /* 0 .. 0.9, Q15 */
static const uint16_t FX_ROOM_FB[9] = {22282, 23593, 24904, 26214, 27525, 28508, 29491, 30146, 30802};   /* 0.68 .. 0.94, Q15 */

#define FX_EN 8192u                             /* the echo's line, in samples at 22.05 kHz: 371 ms (any length will do: 6144 saves 4 KB) */
#define FX_CN0 557u
#define FX_CN1 593u
#define FX_CN2 641u
#define FX_CN3 677u
#define FX_AN0 225u
#define FX_AN1 341u

static volatile fx_t fx_live;                   /* what the audio interrupt reads: the main loop writes it (fx_publish) */
static volatile uint32_t fx_flush;              /* 1: the lines are emptied at the next block (an effect has just come on) */
static volatile uint32_t fx_flush_b;            /* 1: the boundary's two poles are emptied (it has just come on, or changed side) */

static int32_t fx_y1, fx_y2;                    /* the boundary's two poles */
static int16_t fx_eb[FX_EN];
static int16_t fx_c0[FX_CN0], fx_c1[FX_CN1], fx_c2[FX_CN2], fx_c3[FX_CN3], fx_a0[FX_AN0], fx_a1[FX_AN1];
static uint32_t fx_ew, fx_ed = 2756u;           /* echo: write position, delay in samples at 22.05 kHz */
static uint32_t fx_ci[4], fx_ai[2];
static int32_t fx_cl[4], fx_el, fx_hold, fx_wprev, fx_ph;

static void fx_defaults(fx_t *f)
{
    f->bnd_mode = 0; f->bnd_step = 24; f->drive = 0;
    f->echo_mix = 0; f->echo_time = 2; f->echo_fb = 3;
    f->room_mix = 0; f->room_size = 5;
    f->bypass = 0;
}
static void fx_check(fx_t *f)                   /* settings from flash that cannot be right become the defaults */
{
    if (f->bnd_mode > 2u || f->bnd_step > 31u || f->drive > 7u || f->echo_mix > 8u || f->echo_time < 1u || f->echo_time > 4u
        || f->echo_fb > 8u || f->room_mix > 8u || f->room_size > 8u || f->bypass > 1u) fx_defaults(f);
}
/* are any of them working? (the LED) */
static uint32_t fx_active(const fx_t *f) { return !f->bypass && (f->bnd_mode || f->drive || f->echo_mix || f->room_mix); }

/* a row of the FX page changed by d steps (rows as the FXR_ names); 1 if anything moved. The pitch row is the one the
 * knob turns: with the boundary off it switches it on, leaving out what is above. */
static uint32_t fx_adjust(fx_t *f, uint32_t row, int32_t d)
{
    static const uint8_t LO[FX_ROWS] = {0, 0, 0, 0, 1, 0, 0, 0}, HI[FX_ROWS] = {2, 31, 7, 8, 4, 8, 8, 8};
    uint8_t *p[FX_ROWS];
    int32_t v;
    uint32_t moved = 0;
    p[0] = &f->bnd_mode; p[1] = &f->bnd_step; p[2] = &f->drive; p[3] = &f->echo_mix; p[4] = &f->echo_time;
    p[5] = &f->echo_fb; p[6] = &f->room_mix; p[7] = &f->room_size;
    if (row >= FX_ROWS || !d) return 0;
    if (row == FXR_PITCH && !f->bnd_mode) { f->bnd_mode = 1; moved = 1; }
    v = (int32_t)*p[row] + d;
    v = v < (int32_t)LO[row] ? (int32_t)LO[row] : v > (int32_t)HI[row] ? (int32_t)HI[row] : v;
    if (v != (int32_t)*p[row]) { *p[row] = (uint8_t)v; moved = 1; }
    return moved;
}

/* the main loop hands its settings to the interrupt; an effect that has just come on starts from silence */
static void fx_publish(const fx_t *f)
{
    if ((f->echo_mix && !fx_live.echo_mix) || (f->room_mix && !fx_live.room_mix) || (fx_live.bypass && !f->bypass)) fx_flush = 1;
    if (f->bnd_mode != fx_live.bnd_mode) fx_flush_b = 1;
    fx_live.bnd_mode = f->bnd_mode; fx_live.bnd_step = f->bnd_step; fx_live.drive = f->drive;
    fx_live.echo_mix = f->echo_mix; fx_live.echo_time = f->echo_time; fx_live.echo_fb = f->echo_fb;
    fx_live.room_mix = f->room_mix; fx_live.room_size = f->room_size; fx_live.bypass = f->bypass;
}

/* the echo's delay now, in milliseconds (what the page shows): a sixteenth is 15000 / bpm ms; the line holds 371 ms */
static uint32_t fx_echo_ms(uint32_t bpm, uint32_t sixteenths)
{
    uint32_t d, t = sixteenths < 1u ? 1u : sixteenths > 4u ? 4u : sixteenths;
    if (bpm < 40u) bpm = 40u;
    if (bpm > 240u) bpm = 240u;
    d = t * (330750u / bpm);
    d = d > FX_EN - 4u ? FX_EN - 4u : d < 4u ? 4u : d;
    return (d * 1000u + 11025u) / 22050u;
}

/* once a block (interrupt): empty the lines if asked, and fit the echo to the tempo (a sixteenth is 330750 / bpm samples
 * at 22.05 kHz; the longest the line can hold is 371 ms, so at a slow tempo the long times are shortened to it) */
static void fx_block(uint32_t bpm)
{
    uint32_t t = fx_live.echo_time, d;
    if (fx_flush_b) { fx_flush_b = 0; fx_y1 = fx_y2 = 0; }
    if (fx_flush) {
        uint32_t i;
        fx_flush = 0;
        for (i = 0; i < FX_EN; i++) fx_eb[i] = 0;
        for (i = 0; i < FX_CN0; i++) fx_c0[i] = 0;
        for (i = 0; i < FX_CN1; i++) fx_c1[i] = 0;
        for (i = 0; i < FX_CN2; i++) fx_c2[i] = 0;
        for (i = 0; i < FX_CN3; i++) fx_c3[i] = 0;
        for (i = 0; i < FX_AN0; i++) fx_a0[i] = 0;
        for (i = 0; i < FX_AN1; i++) fx_a1[i] = 0;
        fx_cl[0] = fx_cl[1] = fx_cl[2] = fx_cl[3] = fx_el = fx_wprev = 0;
        fx_y1 = fx_y2 = 0;
    }
    if (bpm < 40u) bpm = 40u;
    if (bpm > 240u) bpm = 240u;
    if (t < 1u) t = 1u;
    if (t > 4u) t = 4u;
    d = t * (330750u / bpm);
    fx_ed = d > FX_EN - 4u ? FX_EN - 4u : d < 4u ? 4u : d;
}

/* one sample before the ceiling (the boundary, then the drive); x is the mix after the master gain, up to about +-123000 */
static int32_t fx_pre(int32_t x)
{
    if (fx_live.bypass) return x;
    if (fx_live.bnd_mode) {
        if (fx_live.bnd_mode == 1u) {           /* leaves out above: two poles of low-pass */
            int32_t k = (int32_t)FX_BND_K[fx_live.bnd_step & 31u];
            fx_y1 += ((x - fx_y1) * k) >> 12;
            fx_y2 += ((fx_y1 - fx_y2) * k) >> 12;
            x = fx_y2;
        } else {                                /* leaves out below: the same two poles, taken away from the sound */
            int32_t k = (int32_t)FX_BND_KH[fx_live.bnd_step & 31u], h;
            fx_y1 += ((x - fx_y1) * k) >> 12;
            h = x - fx_y1;
            fx_y2 += ((h - fx_y2) * k) >> 12;
            x = h - fx_y2;
        }
    }
    if (fx_live.drive) x = (x * (int32_t)FX_DRIVE[fx_live.drive & 7u]) >> 8;
    return x;
}

/* the soft ceiling, and after the drive the level brought back */
static int32_t fx_ceiling(int32_t x)
{
    int32_t y = soft(x);
    if (!fx_live.bypass && fx_live.drive) y = (y * (int32_t)FX_MAKE[fx_live.drive & 7u]) >> 8;
    return y;
}

static int32_t fx_c16(int32_t v) { return v > 32767 ? 32767 : v < -32767 ? -32767 : v; }

/* one comb of the room: its line, its position, its filter in the loop */
static int32_t fx_comb(int16_t *buf, uint32_t n, uint32_t *pos, int32_t *lp, int32_t in, int32_t fb)
{
    int32_t y = buf[*pos];
    *lp += ((y - *lp) * 19660) / 32768;         /* the loop darkens as it goes round */
    buf[*pos] = (int16_t)fx_c16(in + (*lp * fb) / 32768);   /* (divided, not shifted: it rounds toward zero, so a tail ends in silence) */
    if (++*pos >= n) *pos = 0;
    return y;
}
static int32_t fx_allpass(int16_t *buf, uint32_t n, uint32_t *pos, int32_t s)
{
    int32_t b = buf[*pos], o = b - s;
    buf[*pos] = (int16_t)fx_c16(s + b / 2);
    if (++*pos >= n) *pos = 0;
    return o;
}

/* one sample after the ceiling (x within +-32767): what echo and room add to it. Every second sample the two halves of the
 * pair are averaged and fed to the two effects; what they return is spread over the pair (a little late, never early). */
static int32_t fx_post(int32_t x)
{
    int32_t in, d, w, e, r, out;
    uint32_t rp;
    if (fx_live.bypass || (!fx_live.echo_mix && !fx_live.room_mix)) return 0;
    if (!fx_ph) { fx_hold = x; fx_ph = 1; return fx_wprev; }
    fx_ph = 0;
    in = (fx_hold + x) >> 1;
    rp = fx_ew + FX_EN - fx_ed;
    if (rp >= FX_EN) rp -= FX_EN;
    d = fx_eb[rp];                                                      /* echo: what comes back now */
    fx_el += ((d - fx_el) * 20000) / 32768;                             /* each time round a little darker */
    fx_eb[fx_ew] = (int16_t)soft(in + (fx_el * (int32_t)FX_ECHO_FB[fx_live.echo_fb % 9u]) / 32768);
    if (++fx_ew >= FX_EN) fx_ew = 0;
    e = d;
    {                                           /* room: four combs side by side, two allpass filters after them */
        int32_t fb = (int32_t)FX_ROOM_FB[fx_live.room_size % 9u], s;
        int32_t ri = (in * (32768 - fb)) >> 16;                         /* the input scaled by half of what the loop gives back */
        s = fx_comb(fx_c0, FX_CN0, &fx_ci[0], &fx_cl[0], ri, fb);
        s += fx_comb(fx_c1, FX_CN1, &fx_ci[1], &fx_cl[1], ri, fb);
        s += fx_comb(fx_c2, FX_CN2, &fx_ci[2], &fx_cl[2], ri, fb);
        s += fx_comb(fx_c3, FX_CN3, &fx_ci[3], &fx_cl[3], ri, fb);
        s = fx_allpass(fx_a0, FX_AN0, &fx_ai[0], s);
        r = fx_allpass(fx_a1, FX_AN1, &fx_ai[1], s);
    }
    w = (e * (int32_t)(fx_live.echo_mix % 9u) + r * (int32_t)(fx_live.room_mix % 9u)) >> 3;
    out = (fx_wprev + w) >> 1;
    fx_wprev = w;
    return fx_c16(out);
}

#endif
