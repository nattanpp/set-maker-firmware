/* SPDX-License-Identifier: GPL-3.0-only */
/* Draws the pictures of firmware/src/setviz.h for a list of cases and writes every pixel (RGB565, little endian) to one
 * file, so tests/viz_parity.py can compare them with tools/ringviz.js; with a second argument it also writes PPM files.
 *
 *   cc -O2 -Wall -Ifirmware/src -Ifirmware/gen -o build/viz_test tests/viz_test.c
 *   build/viz_test build/viz_c.bin [build/viz]
 *
 * The cases are in tests/viz_cases.txt, one a line:  bowl RING W H | vib RING HEARD S | fade RING HEARD DSCALE W H |
 * spec W H then partial lines "mhz a" ending with "frame" (a spectrum is drawn after each frame). */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "setviz.h"

static uint16_t buf[240 * 240];
static FILE *out;
static void put(uint32_t w, uint32_t h)
{
    uint32_t hdr[2] = {w, h};
    fwrite(hdr, 4, 2, out);
    fwrite(buf, 2, w * h, out);
}
static void ppm(const char *base, unsigned n, const char *name, uint32_t w, uint32_t h)
{
    char fn[200];
    FILE *f;
    uint32_t i;
    snprintf(fn, sizeof fn, "%s-%02u-%s.ppm", base, n, name);
    f = fopen(fn, "wb");
    if (!f) return;
    fprintf(f, "P6\n%u %u\n255\n", w, h);
    for (i = 0; i < w * h; i++) {
        uint16_t c = buf[i];
        fputc((c >> 11 & 31u) * 255u / 31u, f); fputc((c >> 5 & 63u) * 255u / 63u, f); fputc((c & 31u) * 255u / 31u, f);
    }
    fclose(f);
}

int main(int argc, char **argv)
{
    char line[256], what[16];
    FILE *cases = fopen("tests/viz_cases.txt", "r");
    vz_pool P = vz_pool_of();
    static vz_spec sp;
    static vz_fade fd;
    vz_bowl bw;
    vz_vib vb;
    unsigned n = 0, spec_w = 0, spec_h = 0;
    if (!cases || argc < 2 || !(out = fopen(argv[1], "wb"))) { fprintf(stderr, "usage: viz_test OUT.bin [PPMBASE]  (run from the repository root)\n"); return 1; }
    while (fgets(line, sizeof line, cases)) {
        unsigned a = 0, b = 0, c = 0, d = 0, e = 0, x, y;
        if (line[0] == '#' || sscanf(line, "%15s", what) != 1) continue;
        if (!strcmp(what, "bowl")) {
            sscanf(line, "%*s %u %u %u", &a, &b, &c);
            vz_bowl_make(&bw, &RS_RINGS[a], &P, (int32_t)b, (int32_t)c);
            for (y = 0; y < c; y++) for (x = 0; x < b; x++) buf[y * b + x] = vz_bowl_px(&bw, (int32_t)x, (int32_t)y);
            put(b, c); if (argc > 2) ppm(argv[2], n, "bowl", b, c);
            printf("bowl ring %u: width %d%% of the widest, depth %d%%, R %d Hd %d wall %d\n", a, bw.wp, bw.dp, bw.R, bw.Hd, bw.wall);
        } else if (!strcmp(what, "vib")) {
            sscanf(line, "%*s %u %u %u", &a, &b, &c);
            vz_vib_make(&vb, &RS_RINGS[a], b, (int32_t)c);
            for (y = 0; y < c; y++) for (x = 0; x < c; x++) buf[y * c + x] = vz_vib_px(&vb, (int32_t)x, (int32_t)y);
            put(c, c); if (argc > 2) ppm(argv[2], n, "vib", c, c);
        } else if (!strcmp(what, "fade")) {
            sscanf(line, "%*s %u %u %u %u %u", &a, &b, &c, &d, &e);
            vz_fade_make(&fd, &RS_RINGS[a], b, c, (int32_t)d, (int32_t)e);
            for (y = 0; y < e; y++) for (x = 0; x < (unsigned)fd.w; x++) buf[y * fd.w + x] = vz_fade_px(&fd, (int32_t)x, (int32_t)y);
            put((uint32_t)fd.w, e); if (argc > 2) ppm(argv[2], n, "fade", (uint32_t)fd.w, e);
        } else if (!strcmp(what, "spec")) {
            sscanf(line, "%*s %u %u", &spec_w, &spec_h);
            vz_spec_init(&sp, (int32_t)spec_w, (int32_t)spec_h);
            vz_spec_begin(&sp);
            continue;
        } else if (!strcmp(what, "part")) {
            sscanf(line, "%*s %u %u", &a, &b);
            vz_spec_add(&sp, a, b);
            continue;
        } else if (!strcmp(what, "frame")) {
            vz_spec_end(&sp);
            for (y = 0; y < spec_h; y++) for (x = 0; x < spec_w; x++) buf[y * spec_w + x] = vz_spec_px(&sp, (int32_t)x, (int32_t)y);
            put(spec_w, spec_h); if (argc > 2) ppm(argv[2], n, "spec", spec_w, spec_h);
            vz_spec_begin(&sp);
        } else continue;
        n++;
    }
    fclose(out);
    printf("%u pictures\n", n);
    return 0;
}
