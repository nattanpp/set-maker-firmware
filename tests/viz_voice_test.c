/* SPDX-License-Identifier: GPL-3.0-only */
/* The live partials of the ring voice (what firmware/src/setviz.h's spectrum reads): strike a ring, run BLOCKS blocks, print each
 * partial's pitch (millihertz) and amplitude (Q30). tests/viz_parity.py compares them with ringPartialsAt() in tools/ringviz.js.
 *   viz_voice_test RING HEARD DSCALE BLOCKS */
#include <stdio.h>
#include <stdlib.h>
#include "setviz.h"
int main(int argc, char **argv)
{
    rs_nat = 0;                                 /* (this test measures the bare table: the natural strike has its own test) */
    int32_t mix[RS_BLOCK_MAX * 2];
    uint32_t ring, heard, ds, blocks, b, p;
    if (argc < 5) return 1;
    ring = (uint32_t)atoi(argv[1]); heard = (uint32_t)atoi(argv[2]); ds = (uint32_t)atoi(argv[3]); blocks = (uint32_t)atoi(argv[4]);
    rs_post(1u, 1u, 100u, ring, 65536u, heard, ds, 0u, 0u);
    for (b = 0; b < blocks; b++) rs_audio(mix, RS_BLOCK_MAX);
    for (p = 0; p < RS_NP && p < heard; p++)
        if (rs_v[0].step[p]) printf("%u %u\n", (unsigned)(((uint64_t)rs_v[0].step[p] * 44100000u) >> 32), (unsigned)rs_v[0].a[p]);
    return 0;
}
