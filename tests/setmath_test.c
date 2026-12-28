/* SPDX-License-Identifier: GPL-3.0-only */
/* Prints sm_lg() and sm_shift_mhz() for 20000 random inputs, for tests/setlogic_check.py to compare with real
 * floating-point maths. cc -O2 -Ifirmware/src -Ifirmware/gen -o build/setmath_test tests/setmath_test.c */
#include <stdio.h>
#include "setlogic.h"
static uint32_t rng = 777u;
static uint32_t nxt(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }
int main(void)
{
    int i;
    for (i = 0; i < 20000; i++) {
        uint32_t mhz = 20000u + nxt() % 3980001u;              /* 20 Hz .. 4 kHz */
        int32_t c = (int32_t)(nxt() % (2400u * CQ * 2u)) - 2400 * CQ;   /* -2400 .. +2400 cents */
        printf("%u %d %d %u\n", mhz, sm_lg(mhz), c, sm_shift_mhz(mhz, c));
    }
    return 0;
}
