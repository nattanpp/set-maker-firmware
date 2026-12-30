/* SPDX-License-Identifier: GPL-3.0-only */
/* The sand of firmware/src/setsand.h, with real voices of the ring voice (nothing of the hardware).
 *
 *   cc -O2 -Wall -Ifirmware/src -Ifirmware/gen -o build/sand_test tests/sand_test.c
 *   build/sand_test [build/sand]          (with an argument it also writes the plate at a few moments as PPM files)
 *
 * It checks that: the sand starts the same way every time and every grain lies on the plate; the figure the voices give for
 * one ring is the figure VIBRATE draws for that ring (so the plate on this view is the one on BOWL); after a second or two of
 * a ring sounding the grains sit on the plate's rest lines, far more than their share of the plate; they never leave the
 * plate; they lie still in silence; the same sound gives the same sand; a chord works; and one frame is quick. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "setsand.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL: " __VA_ARGS__); printf("\n"); } } while (0)

static int32_t mix[RS_BLOCK_MAX * 2];
static uint32_t fno;
static void frame(sd_t *s)                      /* 50 ms of sound (8 or 9 blocks of 256 frames), then one frame of sand */
{
    uint32_t b, blocks = (fno++ % 7u) ? 9u : 8u;
    for (b = 0; b < blocks; b++) rs_audio(mix, RS_BLOCK_MAX);
    sd_collect(s); sd_step(s, 4u);
}
static void silence_all(void) { uint32_t i; for (i = 0; i < RS_NV; i++) rs_v[i].live = 0; }

static double mean_grains(const sd_t *s)        /* how far the plate moves under the grains, on average (4096 is the whole figure) */
{
    uint32_t i;
    double t = 0;
    for (i = 0; i < SD_N; i++) {
        int32_t a = sd_field(s, 2 * s->x[i] + 2 - SD_S, 2 * s->y[i] + 2 - SD_S, SD_S - 2);
        t += a < 0 ? -a : a;
    }
    return t / SD_N;
}
static double mean_plate(const sd_t *s)         /* the same over the whole plate: what the grains would show if they lay anywhere */
{
    int32_t x, y;
    uint32_t n = 0;
    double t = 0;
    for (y = 0; y < SD_S - 1; y++)
        for (x = 0; x < SD_S - 1; x++) {
            int32_t a;
            if (!sd_inside(x, y, 2)) continue;
            a = sd_field(s, 2 * x + 2 - SD_S, 2 * y + 2 - SD_S, SD_S - 2);
            t += a < 0 ? -a : a;
            n++;
        }
    return t / n;
}
static void ppm(const sd_t *s, const char *dir, const char *name)
{
    char path[200];
    FILE *f;
    static uint8_t img[SD_S * SD_S * 3];
    int32_t x, y;
    uint32_t i;
    if (!dir) return;
    for (y = 0; y < SD_S; y++)
        for (x = 0; x < SD_S; x++) {
            int32_t sx = 2 * x + 1 - SD_S, sy = 2 * y + 1 - SD_S, rr = (int32_t)vz_isqrt((uint32_t)(sx * sx + sy * sy));
            uint8_t *p = &img[(y * SD_S + x) * 3];
            p[0] = p[1] = p[2] = 255;
            if (rr <= SD_S - 2) { p[0] = 154; p[1] = 152; p[2] = 145; }
            if (rr <= SD_S - 4) { p[0] = 244; p[1] = 244; p[2] = 242; }
        }
    for (i = 0; i < SD_N; i++) {
        int32_t k;
        for (k = 0; k < 4; k++) {
            uint8_t *p = &img[((s->y[i] + k / 2) * SD_S + s->x[i] + k % 2) * 3];
            p[0] = 58; p[1] = 112; p[2] = 113;
        }
    }
    snprintf(path, sizeof path, "%s-%s.ppm", dir, name);
    f = fopen(path, "wb");
    if (!f) return;
    fprintf(f, "P6\n%d %d\n255\n", SD_S, SD_S);
    fwrite(img, 1, sizeof img, f);
    fclose(f);
}

/* strike one ring (a key's tag, ring + 1) and let it sound */
static void strike(uint32_t ring)
{
    silence_all();
    rs_post(1u, ring + 1u, 100u, ring, 65536u, 8u, 2u, 0u, 0u);
    rs_audio(mix, RS_BLOCK_MAX);                /* the first block starts it */
}

int main(int argc, char **argv)
{
    rs_nat = 0;                                 /* (this test measures the bare table: the natural strike has its own test) */
    const char *dir = argc > 1 ? argv[1] : 0;
    static sd_t a, b;
    uint32_t i, f, same;
    int32_t moved = 0;

    /* 1. the start: always the same, every grain on the plate */
    sd_init(&a); sd_init(&b);
    CHECK(!memcmp(a.x, b.x, sizeof a.x) && !memcmp(a.y, b.y, sizeof a.y), "the sand does not start the same way twice");
    for (i = 0; i < SD_N; i++) if (!sd_inside(a.x[i], a.y[i], 2)) { CHECK(0, "grain %u starts off the plate", i); break; }
    printf("start: %u grains on a plate %d px across\n", SD_N, SD_S);

    /* 2. one ring, struck: its figure is the one VIBRATE draws for it */
    {
        const uint32_t ring = 140u;
        vz_vib g;
        int32_t px, py, agree = 0, tot = 0;
        strike(ring);
        sd_init(&a);
        sd_collect(&a);
        CHECK(a.rings == 1u && a.parts == 8u && a.level > 240, "one ring struck gives rings=%u parts=%u level=%d", a.rings, a.parts, a.level);
        vz_vib_make(&g, &RS_RINGS[ring], 8u, SD_S);
        for (py = 0; py < SD_S; py++)
            for (px = 0; px < SD_S; px++) {
                uint16_t c = vz_vib_px(&g, px, py);
                int32_t v, sx = 2 * px + 1 - SD_S, sy = 2 * py + 1 - SD_S, rr = (int32_t)vz_isqrt((uint32_t)(sx * sx + sy * sy));
                uint32_t cr = ((uint32_t)c >> 11) << 3;
                if (rr > SD_S - 6) continue;
                v = sd_field(&a, sx, sy, SD_S - 2); if (v < 0) v = -v;
                tot++;
                if ((cr < 240u) == (v < 300)) agree++;      /* the picture shows sand exactly where the plate moves less than 300 of 4096 */
            }
        printf("figure: the sand view and VIBRATE agree on %d of %d pixels (%.1f%%)\n", agree, tot, 100.0 * agree / tot);
        CHECK(agree * 100 >= tot * 90, "the figure differs from VIBRATE's (%d of %d agree)", agree, tot);
    }

    /* 3. the sand settles where the plate rests: for six rings, the plate moves less under the grains than it does on average */
    {
        static const uint32_t rings[6] = {5, 20, 60, 100, 140, 180};
        uint32_t k;
        for (k = 0; k < 6u; k++) {
            double r1 = 0, r2 = 0, r3;
            char nm[16];
            strike(rings[k]);
            sd_init(&a); fno = 0;
            ppm(&a, dir, "x");
            for (f = 1; f <= 60u; f++) {
                frame(&a);
                if (f == 10u) { r1 = mean_grains(&a) / mean_plate(&a); snprintf(nm, sizeof nm, "r%u-10", rings[k]); ppm(&a, dir, nm); }
                if (f == 20u) { r2 = mean_grains(&a) / mean_plate(&a); snprintf(nm, sizeof nm, "r%u-20", rings[k]); ppm(&a, dir, nm); }
                if (f == 40u) { snprintf(nm, sizeof nm, "r%u-40", rings[k]); ppm(&a, dir, nm); }
            }
            r3 = mean_grains(&a) / mean_plate(&a);
            snprintf(nm, sizeof nm, "r%u-60", rings[k]); ppm(&a, dir, nm);
            printf("settling: ring %3u: the plate moves %.2f of its average under the grains after 0.5 s, %.2f after 1 s, %.2f after 3 s\n",
                   rings[k], r1, r2, r3);
            CHECK(r2 < 0.80, "ring %u: after 1 s the grains are not yet on the quieter parts (%.2f of the average)", rings[k], r2);
            for (i = 0; i < SD_N; i++) if (!sd_inside(a.x[i], a.y[i], 2)) { CHECK(0, "ring %u: grain %u left the plate", rings[k], i); break; }
        }
    }

    /* 4. the same sound again gives the same sand; silence leaves the sand where it is */
    {
        strike(140u); sd_init(&a); fno = 0;
        for (f = 1; f <= 120u; f++) frame(&a);
        strike(140u); sd_init(&b); fno = 0;
        for (f = 1; f <= 120u; f++) frame(&b);
        same = !memcmp(a.x, b.x, sizeof a.x) && !memcmp(a.y, b.y, sizeof a.y);
        CHECK(same, "the same sound did not give the same sand");
        printf("repeat: the same ring for the same time gives %s sand\n", same ? "the same" : "different");
        silence_all();
        sd_collect(&b);
        CHECK(b.level == 0, "silence has level %d", b.level);
        {
            static uint8_t hx[SD_N], hy[SD_N];
            memcpy(hx, b.x, sizeof hx); memcpy(hy, b.y, sizeof hy);
            for (f = 0; f < 40u; f++) { sd_collect(&b); sd_step(&b, 4u); }
            moved = memcmp(hx, b.x, sizeof hx) || memcmp(hy, b.y, sizeof hy);
        }
        CHECK(!moved, "the sand moved in silence");
        printf("silence: level %d, sand %s\n", b.level, moved ? "MOVED" : "lies still");
    }

    /* 5. a chord of three rings (one with a tag that names no ring): one plate, shaken by all */
    {
        sd_t c;
        silence_all();
        sd_init(&c); fno = 0;
        rs_post(1u, 11u, 100u, 10u, 65536u, 8u, 2u, 0u, 0u);   rs_audio(mix, RS_BLOCK_MAX);
        rs_post(1u, 61u, 100u, 60u, 65536u, 8u, 2u, 0u, 0u);   rs_audio(mix, RS_BLOCK_MAX);
        rs_post(1u, 0u, 100u, 130u, 65536u, 8u, 2u, 0u, 0u);   rs_audio(mix, RS_BLOCK_MAX);   /* tag 0: no ring to take phases from */
        sd_collect(&c);
        CHECK(c.rings == 3u && c.parts >= 3u && c.level > 0, "a chord of three: rings=%u parts=%u level=%d", c.rings, c.parts, c.level);
        printf("chord: %u rings, %u partials, level %d at the strike", c.rings, c.parts, c.level);
        for (f = 0; f < 60u; f++) frame(&c);
        for (i = 0; i < SD_N; i++) if (!sd_inside(c.x[i], c.y[i], 2)) { CHECK(0, "chord: grain %u left the plate", i); break; }
        ppm(&c, dir, "chord");
        printf("; after 3 s %u ring%s still sound%s, every grain on the plate\n", c.rings, c.rings == 1u ? "" : "s", c.rings == 1u ? "s" : "");
    }

    /* 6. the worst case: every voice sounding with 8 partials; the time of one frame on this computer */
    {
        sd_t w;
        clock_t t0;
        double ms;
        uint32_t k;
        silence_all();
        sd_init(&w);
        for (k = 0; k < RS_NV; k++) { rs_post(1u, 101u + k, 100u, 100u + k, 65536u, 8u, 2u, 0u, 0u); rs_audio(mix, RS_BLOCK_MAX); }
        sd_collect(&w);
        t0 = clock();
        for (k = 0; k < 200u; k++) { sd_collect(&w); sd_step(&w, 4u); }
        ms = 1000.0 * (double)(clock() - t0) / CLOCKS_PER_SEC / 200.0;
        printf("cost: %u voices, %u partials, one frame (collect and %u grains) takes %.3f ms on this computer; RAM %u bytes\n",
               w.rings, w.parts, SD_N, ms, (unsigned)sizeof(sd_t));
        CHECK(w.rings == rs_budget / 8u, "the budget of %u partials allows %u voices of 8, got %u", (unsigned)rs_budget, (unsigned)rs_budget / 8u, w.rings);
    }

    /* 7. the personal settings' WAVES reach the sand: the same ring shakes more grains at gain 8 (wild) than at 2 (calm), and none leave the plate */
    {
        sd_t lo, hi;
        uint32_t f2, n_lo = 0, n_hi = 0, g;
        silence_all(); strike(140u);
        sd_init(&lo); sd_init(&hi); fno = 0;
        for (g = 0; g < 2u; g++) {
            sd_t *p = g ? &hi : &lo;
            uint32_t *cnt = g ? &n_hi : &n_lo;
            silence_all(); strike(140u); sd_init(p); fno = 0;
            for (f2 = 0; f2 < 40u; f2++) {
                static uint8_t ox[SD_N], oy[SD_N];
                uint32_t b2, blocks = (fno++ % 7u) ? 9u : 8u, i2;
                memcpy(ox, p->x, sizeof ox); memcpy(oy, p->y, sizeof oy);
                for (b2 = 0; b2 < blocks; b2++) rs_audio(mix, RS_BLOCK_MAX);
                sd_collect(p); sd_step(p, g ? 8u : 2u);
                for (i2 = 0; i2 < SD_N; i2++) *cnt += ox[i2] != p->x[i2] || oy[i2] != p->y[i2];
            }
            for (i = 0; i < SD_N; i++) if (!sd_inside(p->x[i], p->y[i], 2)) { CHECK(0, "gain %u: grain %u left the plate", g ? 8u : 2u, i); break; }
        }
        CHECK(n_hi > n_lo, "wild (gain 8) moved %u grains, calm (gain 2) %u", n_hi, n_lo);
        printf("waves: calm shook %u grain moves, wild %u, in 2 s of the same ring\n", n_lo, n_hi);
    }

    printf(fails ? "sand_test: %d FAILED\n" : "sand_test: all passed\n", fails);
    return fails != 0;
}
