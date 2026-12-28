/* SPDX-License-Identifier: GPL-3.0-only */
/* Makes the same 364 sets the site's own functions make (tests/setlogic_check.py has the other half) and prints a hash
 * of each: which rings, in which order, what was left out, and the whole label, word for word.
 *   cc -O2 -Ifirmware/src -Ifirmware/gen -o build/setlogic_test tests/setlogic_test.c && build/setlogic_test [show N]
 * The random numbers come from xorshift32 and are drawn in the same order the browser side draws them. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "setlabel.h"

static uint32_t rng = 20261227u;
static uint32_t nxt(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }
static uint32_t rnd(uint32_t n) { return nxt() % n; }

static const uint16_t TOLS_C[10] = {1, 3, 10, 15, 25, 40, 75, 100, 150, 300};
static const uint16_t TOLS_K[8] = {5, 8, 12, 15, 25, 50, 100, 200};
static const uint16_t RANGES[6] = {40, 80, 140, 200, 300, 400};
static const uint8_t WIDTHS[7] = {0, 0, 5, 10, 25, 50, 100};
static const char *const WAYN[4] = {"control", "correction", "gathering", "ordering"};

static char cano[6000];
static uint32_t fnv(const char *s) { uint32_t h = 0x811c9dc5u; while (*s) { h ^= (uint8_t)*s++; h *= 16777619u; } return h; }

static int cmp_u8(const void *a, const void *b) { return (int)*(const uint8_t *)a - (int)*(const uint8_t *)b; }

/* the canonical text of one made set (the browser writes the same text) */
static void canon(const sm_res *R, const sm_all_t *a)
{
    sm_label L;
    uint8_t tr[SM_N];
    uint32_t i, n = 0;
    char *o = cano;
    sm_label_build(&L, R, a);
    o += sprintf(o, "%s|", WAYN[R->way]);
    for (i = 0; i < R->nset; i++) o += sprintf(o, "%s%u", i ? "," : "", R->set[i]);
    memcpy(tr, R->tray, R->ntray);
    qsort(tr, R->ntray, 1, cmp_u8);
    o += sprintf(o, "|");
    for (i = 0; i < R->ntray; i++) o += sprintf(o, "%s%u", i ? "," : "", tr[i]);
    if (R->way == WAY_CORRECTION) o += sprintf(o, "|%d,%u,%u,%u,%u|", R->spread, R->ncuts, R->nlost, R->nband, R->all_band);
    else if (R->way == WAY_ORDERING) o += sprintf(o, "|%d,%u|", R->spread, R->ngaps);
    else o += sprintf(o, "|%d|", R->spread);
    (void)n;
    sprintf(o, "%s\n%s\n%s\n%s\n%s\n%s\n%s\n%s\n%s\n%s\n%s", L.title, L.summary, L.headline, L.quotes, L.fixed, L.risked,
            L.given, L.chosen, L.pays, L.remainder, L.footer);
}

int main(int argc, char **argv)
{
    int show = -1, idx = 0, c, i;
    sm_all_t a;
    sm_res R;
    sm_ents en;
    sm_init();
    sm_defaults(&a);
    if (argc > 2 && !strcmp(argv[1], "show")) show = atoi(argv[2]);
#define EMIT() do { canon(&R, &a); if (idx == show) printf("%s\n", cano); else if (show < 0) printf("%08x", fnv(cano)); idx++; } while (0)

    /* the four defaults */
    sm_control(&a.ctl, &R); EMIT();
    sm_correction(&a.cor, &R, 0); EMIT();
    sm_gathering(&a.gat, &R); EMIT();
    sm_ordering(&a.ord, &R); EMIT();

    for (c = 0; c < 80; c++) {                  /* Control */
        uint32_t kind = rnd(3), ri = rnd(200), hzc = 18000u + rnd(332001), ti = rnd(10);
        a.ctl.tol = TOLS_C[ti];
        a.ctl.target_mhz = kind == 0 ? RS_RINGS[ri].mhz : kind == 1 ? hzc * 10u : sm_default_target(25u);
        sm_control(&a.ctl, &R); EMIT();
    }
    for (c = 0; c < 100; c++) {                 /* Correction: a cut vector, then repeated "cut all" */
        uint32_t kind = rnd(3), ri = rnd(200), hzc = 18000u + rnd(332001), ti = rnd(8), rr = rnd(6), dens = rnd(4), n, k;
        uint8_t v[SM_N];
        sm_cor_t def;
        for (i = 0; i < SM_N; i++) { uint32_t x = rnd(4), y = rnd(6); v[i] = (uint8_t)(x < dens ? y : 0); }
        n = 1u + rnd(6);
        sm_default_correction(&def);
        a.cor.tol = TOLS_K[ti]; a.cor.range = RANGES[rr];
        a.cor.target_mhz = kind == 0 ? RS_RINGS[ri].mhz : kind == 1 ? hzc * 10u : def.target_mhz;
        for (i = 0; i < SM_N; i++) a.cor.cut[i] = c < 60 ? v[i] : 0;
        if (c >= 60) for (k = 0; k < n; k++) { sm_correction(&a.cor, &R, &en); sm_cut_all(&a.cor, &en); }
        sm_correction(&a.cor, &R, 0); EMIT();
    }
    sm_default_correction(&a.cor);              /* and the default itself, cut once more a few times */
    for (c = 0; c < 4; c++) { sm_correction(&a.cor, &R, &en); sm_cut_all(&a.cor, &en); sm_correction(&a.cor, &R, 0); EMIT(); }
    for (c = 0; c < 80; c++) {                  /* Gathering */
        static const uint8_t K[5] = {2, 4, 3, 3, 4};
        uint8_t *m[5];
        uint32_t j;
        m[0] = &a.gat.layers; m[1] = &a.gat.reg; m[2] = &a.gat.dec; m[3] = &a.gat.ovt; m[4] = &a.gat.sec;
        for (j = 0; j < 5; j++) { uint32_t z = rnd(2), v = rnd(1u << K[j]); *m[j] = (uint8_t)(z ? v : 0); }
        sm_gathering(&a.gat, &R); EMIT();
    }
    for (c = 0; c < 100; c++) {                 /* Ordering */
        a.ord.sort_by = (uint8_t)rnd(3); a.ord.desc = (uint8_t)rnd(2); a.ord.origin = (uint8_t)rnd(3);
        a.ord.reg = (uint8_t)rnd(5); a.ord.dec = (uint8_t)rnd(4); a.ord.scale = (uint8_t)rnd(4); a.ord.dup = (uint8_t)rnd(3);
        a.ord.max_idx = (uint8_t)rnd(5); a.ord.width = WIDTHS[rnd(7)]; a.ord.gap = (uint16_t)(50u + rnd(351));
        sm_ordering(&a.ord, &R); EMIT();
    }
    if (show < 0) printf("\n%d cases\n", idx);
    return 0;
}
