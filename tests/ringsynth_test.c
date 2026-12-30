/* SPDX-License-Identifier: GPL-3.0-only */
/* Renders the ring voice (firmware/src/ringsynth.h) on a computer: no FM-1, no platform. tests/ringsynth_check.py runs
 * it and checks what comes out.
 *
 *   cc -O2 -Wall -Ifirmware/src -Ifirmware/gen -o build/ringsynth_test tests/ringsynth_test.c
 *   build/ringsynth_test OUT.raw SECONDS HEARD DSCALE DAMP on:RING:MS[:VEL[:RATIO[:CUT[:HARDNESS]]]] off:RING:MS ...
 *
 * RING is the ring's index in the table (0..199); the voice tag is RING + 1. RATIO is Q16 (65536 plays the ring as
 * measured). OUT.raw is mono 16-bit little-endian at 44.1 kHz, the blocks the chip would render (256 frames). Prints one
 * line: peak, the largest step between two samples, the blocks that ran, the voices still ringing, the most partials
 * that sounded at once. The ring is rendered exactly as measured; RS_NAT=2 in the environment renders the full natural strike (1 the light one). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ringsynth.h"

int main(int argc, char **argv)
{
    static int32_t mix[RS_BLOCK_MAX];
    int16_t out[RS_BLOCK_MAX];
    unsigned secs, heard, ds, damp, nev = 0, k, blocks, b, i, maxp = 0;
    struct { unsigned type, ring, ms, vel, ratio, cut, hd; } ev[96];
    FILE *f;
    int32_t peak = 0, maxstep = 0, prev = 0;
    if (argc < 6) { fprintf(stderr, "usage: see the top of this file\n"); return 2; }
    rs_nat = getenv("RS_NAT") ? (uint32_t)atoi(getenv("RS_NAT")) : 0u;     /* (the ring exactly as measured, unless RS_NAT asks for the natural strike: 1 light, 2 full) */
    f = fopen(argv[1], "wb");
    if (!f) { perror(argv[1]); return 1; }
    secs = (unsigned)atoi(argv[2]); heard = (unsigned)atoi(argv[3]);
    ds = (unsigned)atoi(argv[4]); damp = (unsigned)atoi(argv[5]);
    for (k = 6; k < (unsigned)argc && nev < 96; k++) {
        char kind[8];
        unsigned ring = 0, ms = 0, vel = 127, ratio = 65536, cut = 0, hd = 0;
        if (sscanf(argv[k], "%7[a-z]:%u:%u:%u:%u:%u:%u", kind, &ring, &ms, &vel, &ratio, &cut, &hd) >= 3) {
            ev[nev].type = !strcmp(kind, "on") ? 1u : !strcmp(kind, "off") ? 2u : 3u;
            ev[nev].ring = ring; ev[nev].ms = ms; ev[nev].vel = vel; ev[nev].ratio = ratio; ev[nev].cut = cut; ev[nev].hd = hd;
            nev++;
        }
    }
    blocks = secs * 44100u / RS_BLOCK_MAX;
    for (b = 0; b < blocks; b++) {
        uint32_t ms_now = b * RS_BLOCK_MAX * 1000u / 44100u, ms_next = (b + 1u) * RS_BLOCK_MAX * 1000u / 44100u;
        for (k = 0; k < nev; k++)               /* (events due in this block, as the main loop would post them) */
            if (ev[k].ms >= ms_now && ev[k].ms < ms_next)
                rs_post_ex(ev[k].type, ev[k].ring + 1u, ev[k].vel, ev[k].ring, ev[k].ratio, heard, ds, damp, ev[k].cut, 0u, 0u, 0u, ev[k].hd);
        memset(mix, 0, sizeof mix);
        rs_audio(mix, RS_BLOCK_MAX);
        if (rs_partials() > maxp) maxp = rs_partials();
        for (i = 0; i < RS_BLOCK_MAX; i++) {
            int32_t s = mix[i];
            s = s > 32767 ? 32767 : s < -32767 ? -32767 : s;
            out[i] = (int16_t)s;
            if (s > peak) peak = s;
            if (-s > peak) peak = -s;
            if (b || i) { int32_t d = s - prev; if (d < 0) d = -d; if (d > maxstep) maxstep = d; }
            prev = s;
        }
        fwrite(out, sizeof out[0], RS_BLOCK_MAX, f);
    }
    fclose(f);
    printf("peak %d maxstep %d blocks %u alive %u maxpartials %u\n", (int)peak, (int)maxstep, blocks,
           (unsigned)rs_alive(), maxp);
    return 0;
}
