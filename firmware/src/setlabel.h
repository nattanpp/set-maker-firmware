/* SPDX-License-Identifier: GPL-3.0-only */
/* The label: the seven fields Set-maker's site writes for every set (Quotes, Fixed, Risked, Given, Chosen, Pays,
 * Remainder), word for word, from a set made by setlogic.h. The site's own Et() is the reference; the wording is checked
 * against it by tests/setlogic_check.py. Numbers are written the way the site writes them (en-US commas, singular and
 * plural, the same roundings). "." stands for the site's middle dot in the footer, since the screen font is ASCII. */
#ifndef SETLABEL_H
#define SETLABEL_H
#include "setlogic.h"

typedef struct { char *p; uint16_t n, cap; } lb_t;

static void lb_c(lb_t *b, char c) { if ((uint16_t)(b->n + 1u) < b->cap) { b->p[b->n++] = c; b->p[b->n] = 0; } }
static void lb_s(lb_t *b, const char *s) { while (*s) lb_c(b, *s++); }
static void lb_u(lb_t *b, uint32_t v)           /* 12,345 */
{
    char t[12];
    int n = 0, i;
    if (!v) t[n++] = '0';
    while (v) { t[n++] = (char)('0' + v % 10u); v /= 10u; }
    for (i = n - 1; i >= 0; i--) { lb_c(b, t[i]); if (i > 0 && i % 3 == 0) lb_c(b, ','); }
}
static void lb_n(lb_t *b, uint32_t v, const char *one, const char *many)   /* 1 ring, 2 rings */
{
    lb_u(b, v); lb_c(b, ' '); lb_s(b, v == 1u ? one : many);
}
static void lb_start(lb_t *b, char *p, uint16_t cap) { b->p = p; b->n = 0; b->cap = cap; p[0] = 0; }

/* the site writes a pitch with one decimal ("1,866.4 Hz"); JavaScript rounds the decimal it holds, halves upward.
 * Pitches are in millihertz here. */
static uint32_t sm_tenths(uint32_t mhz) { return (mhz + 50u) / 100u; }
static void lb_hz(lb_t *b, uint32_t mhz)        /* 1,866.4 Hz */
{
    uint32_t t = sm_tenths(mhz);
    lb_u(b, t / 10u); lb_c(b, '.'); lb_c(b, (char)('0' + t % 10u)); lb_s(b, " Hz");
}

/* ---- names (the site's own words) */
static const char *const SM_WAY_NAME[WAYS] = {"Control", "Correction", "Gathering", "Ordering"};
static const char *const SM_REG_NAME[4] = {"low", "mid", "high", "very high"};
static const char *const SM_DEC_NAME[3] = {"short", "medium", "long"};
static const char *const SM_OVT_NAME[3] = {"simple", "layered", "rich"};
static const char *const SM_SEC_NAME[4] = {"bass", "tenor", "alto", "treble"};
static const char *const SM_SCALE_NAME[4] = {"", "major", "pentatonic", "whole tone"};

/* "origin (a cast set, synthetic); register (low, mid); ..." */
static void lb_boundary(lb_t *b, const sm_gat_t *g)
{
    uint32_t i, n, any = 0;
    const char *const *nm;
    struct { uint8_t m; uint8_t cnt; const char *head; const char *const *names; } c[5];
    static const char *const LAY[2] = {"a cast set", "synthetic"};
    c[0].m = g->layers; c[0].cnt = 2; c[0].head = "origin"; c[0].names = LAY;
    c[1].m = g->reg; c[1].cnt = 4; c[1].head = "register"; c[1].names = SM_REG_NAME;
    c[2].m = g->dec; c[2].cnt = 3; c[2].head = "ring length"; c[2].names = SM_DEC_NAME;
    c[3].m = g->ovt; c[3].cnt = 3; c[3].head = "overtones"; c[3].names = SM_OVT_NAME;
    c[4].m = g->sec; c[4].cnt = 4; c[4].head = "carillon section"; c[4].names = SM_SEC_NAME;
    for (i = 0; i < 5; i++) {
        uint32_t k, first = 1;
        if (!c[i].m) continue;
        if (any) lb_s(b, "; ");
        any = 1;
        lb_s(b, c[i].head); lb_s(b, " (");
        nm = c[i].names;
        for (k = 0, n = 0; k < c[i].cnt; k++) {
            if (!(c[i].m >> k & 1u)) continue;
            if (!first) lb_s(b, ", ");
            first = 0; n++;
            lb_s(b, nm[k]);
        }
        lb_c(b, ')');
    }
    if (!any) lb_s(b, "no boundary selected");
}

/* "5 from S1 (Measured) and 7 from SYN (Synthetic)" */
static void lb_quotes(lb_t *b, uint32_t nm, uint32_t ns)
{
    if (nm) { lb_u(b, nm); lb_s(b, " from S1 (Measured)"); }
    if (nm && ns) lb_s(b, " and ");
    if (ns) { lb_u(b, ns); lb_s(b, " from SYN (Synthetic)"); }
}
/* "5 Measured and 7 Synthetic" */
static void lb_kinds(lb_t *b, uint32_t nm, uint32_t ns)
{
    if (nm) { lb_u(b, nm); lb_s(b, " Measured"); }
    if (nm && ns) lb_s(b, " and ");
    if (ns) { lb_u(b, ns); lb_s(b, " Synthetic"); }
}

typedef struct {
    char title[48], summary[96], headline[400];
    char quotes[320], fixed[360], risked[220], given[96], chosen[64], pays[300], remainder[220], footer[72];
    uint16_t kept, left;
} sm_label;

/* what the site says on every label, whatever the set (the "Common to all four labels" block) */
#define SM_COMMON_QUOTES "The collection in play holds 200 rings: 60 from a cast set, 140 synthetic."
#define SM_COMMON_FIXED "The four ways, the label structure, and the pitch rule (strongest partial between 200 and 2000 Hz)."
#define SM_COMMON_RISKED "Bells ring with several partials at once; measurements are judged by one pitch rule, and playback varies across speakers."
#define SM_COMMON_GIVEN "Measurements made by other people, credited under Sources, plus synthetic bells generated from measured partials."
#define SM_COMMON_CHOSEN "Which source entered the collection, the pitch rule, and keeping all state in memory with nothing saved or sent."
#define SM_COMMON_PAYS "The site pays too. Scope: it builds one way of holding a set together, agreement on a measure. Precision: a ring is a record of a bell, not the bell. Dependence: only what others published or allowed, and all 200 rings rest on one carillon."
#define SM_COMMON_REMAINDER "13 sources left out (listed on Sources) and ways of making a set not built."

static void sm_label_build(sm_label *L, const sm_res *R, const sm_all_t *a)
{
    uint32_t way = R->way, g = R->nset, v = SM_N - g, i, nm = 0, ns = 0, tm = 0, ts = 0, pe = 0, nsyn;
    int32_t spread = R->spread;
    lb_t b;

    for (i = 0; i < R->nset; i++) {
        const rs_ring *r = &RS_RINGS[R->set[i]];
        if (r->flags & 1u) ns++; else nm++;
        if (r->flags & 2u) pe++;
    }
    for (i = 0; i < R->ntray; i++) { if (RS_RINGS[R->tray[i]].flags & 1u) ts++; else tm++; }
    nsyn = ns;

    L->kept = (uint16_t)g; L->left = (uint16_t)v;

    /* title and summary */
    lb_start(&b, L->title, sizeof L->title);
    lb_n(&b, g, "ring", "rings"); lb_s(&b, ", made by "); lb_s(&b, SM_WAY_NAME[way]);
    lb_start(&b, L->summary, sizeof L->summary);
    lb_u(&b, g); lb_s(&b, " of "); lb_n(&b, SM_N, "ring", "rings"); lb_s(&b, " kept. "); lb_u(&b, v); lb_s(&b, " left out.");
    if (nsyn) {
        if (g == 1u) lb_s(&b, " It is synthetic.");
        else { lb_c(&b, ' '); lb_u(&b, nsyn); lb_s(&b, " of the "); lb_u(&b, g); lb_s(&b, nsyn == 1u ? " is synthetic." : " are synthetic."); }
    }

    /* headline */
    lb_start(&b, L->headline, sizeof L->headline);
    if (way == WAY_CONTROL) {
        lb_s(&b, "Kept "); lb_n(&b, g, "ring", "rings"); lb_s(&b, " within +/- "); lb_u(&b, a->ctl.tol);
        lb_s(&b, a->ctl.tol == 1u ? " cent" : " cents"); lb_s(&b, " of "); lb_hz(&b, a->ctl.target_mhz);
        lb_s(&b, ", where 100 cents (one semitone) is the musical step, leaving "); lb_n(&b, v, "ring", "rings"); lb_s(&b, " out.");
    } else if (way == WAY_CORRECTION) {
        if (g == 0u && R->nlost > 0u) {
            lb_s(&b, "Over-cutting sent all "); lb_n(&b, R->nlost, "ring", "rings"); lb_s(&b, " past +/- "); lb_u(&b, a->cor.tol);
            lb_s(&b, " cents of "); lb_hz(&b, a->cor.target_mhz);
            lb_s(&b, ", where 100 cents (one semitone) is the musical step, leaving nothing in the set.");
        } else if (g > 0u && R->all_band) {
            lb_s(&b, "Tuned "); lb_n(&b, g, "ring", "rings"); lb_s(&b, " from a +/- "); lb_u(&b, a->cor.range);
            lb_s(&b, "-cent range to within +/- "); lb_u(&b, a->cor.tol); lb_s(&b, " cents of "); lb_hz(&b, a->cor.target_mhz);
            lb_s(&b, ", where 100 cents (one semitone) is the musical step, in "); lb_n(&b, R->ncuts, "cut", "cuts");
            lb_s(&b, ", leaving "); lb_n(&b, v, "ring", "rings"); lb_s(&b, " out.");
        } else {
            lb_s(&b, "Selected "); lb_n(&b, g, "ring", "rings"); lb_s(&b, " within +/- "); lb_u(&b, a->cor.range);
            lb_s(&b, " cents of "); lb_hz(&b, a->cor.target_mhz); lb_s(&b, " ("); lb_u(&b, R->nband);
            lb_s(&b, " inside +/- "); lb_u(&b, a->cor.tol);
            lb_s(&b, " cents, where 100 cents (one semitone) is the musical step) after "); lb_n(&b, R->ncuts, "cut", "cuts");
            lb_s(&b, ", leaving "); lb_n(&b, v, "ring", "rings"); lb_s(&b, " out.");
        }
    } else if (way == WAY_GATHERING) {
        lb_s(&b, "Accepted "); lb_n(&b, g, "ring", "rings"); lb_s(&b, " inside the chosen boundary spanning "); lb_u(&b, (uint32_t)spread);
        lb_s(&b, " cents, where 100 cents (one semitone) is the musical step, leaving "); lb_n(&b, v, "ring", "rings"); lb_s(&b, " out.");
    } else {
        const sm_ord_t *o = &a->ord;
        const char *dir = o->sort_by == 1u ? (o->desc ? "long to short" : "short to long")
                        : o->sort_by == 2u ? (o->desc ? "rich to simple" : "simple to rich")
                        : (o->desc ? "high to low" : "low to high");
        const char *kind = o->sort_by == 1u ? "decay order" : o->sort_by == 2u ? "partial richness order" : "pitch order";
        lb_s(&b, "Lined up "); lb_n(&b, g, "ring", "rings"); lb_s(&b, " in "); lb_s(&b, kind); lb_s(&b, " ("); lb_s(&b, dir);
        lb_s(&b, "), leaving out "); lb_n(&b, v, "ring", "rings");
        if (o->sort_by == 0u) {
            lb_s(&b, " and marking "); lb_n(&b, R->ngaps, "gap", "gaps"); lb_s(&b, " wider than "); lb_u(&b, o->gap);
            lb_s(&b, " cents (duplicate width "); lb_u(&b, o->width);
            lb_s(&b, " cents, where 100 cents (one semitone) is the musical step).");
        } else {
            lb_s(&b, " (duplicate width "); lb_u(&b, o->width); lb_s(&b, " cents).");
        }
    }

    /* Quotes */
    lb_start(&b, L->quotes, sizeof L->quotes);
    if (g == 0u) lb_s(&b, "No rings fall inside the current rule.");
    else {
        lb_quotes(&b, nm, ns);
        if (way == WAY_GATHERING) { lb_s(&b, ", gathered by "); lb_boundary(&b, &a->gat); }
        lb_c(&b, '.');
    }

    /* Fixed */
    lb_start(&b, L->fixed, sizeof L->fixed);
    if (way == WAY_CONTROL) {
        lb_s(&b, "Target held at "); lb_hz(&b, a->ctl.target_mhz); lb_s(&b, " with a tolerance of +/- "); lb_u(&b, a->ctl.tol); lb_s(&b, " cents.");
    } else if (way == WAY_CORRECTION) {
        lb_s(&b, "Target held at "); lb_hz(&b, a->cor.target_mhz); lb_s(&b, " (+/- "); lb_u(&b, a->cor.tol);
        lb_s(&b, " cents) across a +/- "); lb_u(&b, a->cor.range); lb_s(&b, "-cent selection range with one-way cuts.");
    } else if (way == WAY_GATHERING) {
        lb_s(&b, "Boundary fixed by "); lb_boundary(&b, &a->gat); lb_s(&b, ", with no pitch target.");
    } else {
        static const uint8_t MAXN[5] = {0, 8, 12, 20, 40};
        const sm_ord_t *o = &a->ord;
        const char *dir = o->sort_by == 1u ? (o->desc ? "long to short" : "short to long")
                        : o->sort_by == 2u ? (o->desc ? "rich to simple" : "simple to rich")
                        : (o->desc ? "high to low" : "low to high");
        uint32_t any = 0;
        lb_s(&b, o->sort_by == 1u ? "Decay ladder" : o->sort_by == 2u ? "Partials ladder" : "Pitch ladder");
        lb_s(&b, " ordered "); lb_s(&b, dir);
#define PART(cond, ...) if (cond) { lb_s(&b, any ? ", " : " ("); any = 1; __VA_ARGS__; }
        PART(o->scale, lb_s(&b, SM_SCALE_NAME[o->scale & 3u]); lb_s(&b, " scale"))
        PART(o->origin, lb_s(&b, o->origin == 1u ? "measured" : "synthetic"); lb_s(&b, " bells only"))
        PART(o->reg, lb_s(&b, SM_REG_NAME[(o->reg - 1u) & 3u]); lb_s(&b, " register"))
        PART(o->dec, lb_s(&b, SM_DEC_NAME[(o->dec - 1u) % 3u]); lb_s(&b, " decay"))
        PART(MAXN[o->max_idx % 5u], lb_u(&b, MAXN[o->max_idx % 5u]); lb_s(&b, " evenly spaced steps"))
#undef PART
        if (any) lb_c(&b, ')');
        lb_s(&b, ", with a "); lb_u(&b, o->width); lb_s(&b, "-cent duplicate width");
        if (o->sort_by == 0u) { lb_s(&b, " and a "); lb_u(&b, o->gap); lb_s(&b, "-cent gap threshold"); }
        lb_c(&b, '.');
    }

    /* Risked */
    lb_start(&b, L->risked, sizeof L->risked);
    if (g == 0u) lb_s(&b, "No rings pass the current threshold.");
    else if (g == 1u) { lb_s(&b, "Single ring kept ("); lb_kinds(&b, nm, ns); lb_s(&b, "). A set of one agrees with itself. It is a set because of what it leaves out."); }
    else { lb_s(&b, "Kept rings span "); lb_u(&b, (uint32_t)spread); lb_s(&b, " cents across "); lb_kinds(&b, nm, ns); lb_c(&b, '.'); }
    if (pe) { lb_c(&b, ' '); lb_n(&b, pe, "ring has", "rings have"); lb_s(&b, " no partial between 200 and 2000 Hz, so the strongest partial overall is used."); }

    /* Given and Chosen */
    lb_start(&b, L->given, sizeof L->given);
    lb_s(&b, "All "); lb_n(&b, SM_N, "ring", "rings"); lb_s(&b, " rest on Lurie Carillon, spanning ");
    lb_u(&b, RS_OCT_X10 / 10u); lb_c(&b, '.'); lb_u(&b, RS_OCT_X10 % 10u); lb_s(&b, " octaves.");
    lb_start(&b, L->chosen, sizeof L->chosen);
    lb_s(&b, "Drawn from all "); lb_n(&b, SM_N, "ring", "rings"); lb_s(&b, " in play.");

    /* Pays */
    lb_start(&b, L->pays, sizeof L->pays);
    lb_s(&b, "Leaves out "); lb_u(&b, v); lb_s(&b, " of "); lb_n(&b, SM_N, "ring", "rings"); lb_s(&b, " (");
    lb_s(&b, SM_PCT[v]); lb_c(&b, ')');
    if (way == WAY_CONTROL) {
        lb_s(&b, " to keep pitch inside +/- "); lb_u(&b, a->ctl.tol); lb_s(&b, a->ctl.tol == 1u ? " cent." : " cents.");
    } else if (way == WAY_CORRECTION) {
        if (R->nlost > 0u) {
            lb_s(&b, ", risking irreversible cuts ("); lb_n(&b, R->ncuts, "cut", "cuts"); lb_s(&b, " taken; ");
            lb_n(&b, R->nlost, "ring", "rings"); lb_s(&b, " moved past the tolerance band).");
        } else {
            lb_s(&b, ", spending "); lb_n(&b, R->ncuts, "cut", "cuts"); lb_s(&b, " altering "); lb_n(&b, g, "ring", "rings");
            lb_s(&b, " irreversibly toward one target.");
        }
    } else if (way == WAY_GATHERING) {
        lb_s(&b, " and gives up pitch agreement: ");
        if (g == 1u) lb_s(&b, "1 kept ring spans 0 cents");
        else { lb_s(&b, "kept rings spread "); lb_u(&b, (uint32_t)spread); lb_s(&b, " cents"); }
        lb_c(&b, '.');
    } else {
        lb_s(&b, ", keeping "); lb_n(&b, g, "ring", "rings"); lb_s(&b, " in order and showing "); lb_n(&b, R->ngaps, "gap", "gaps"); lb_c(&b, '.');
    }

    /* Remainder: who was left out, then how far past the boundary */
    lb_start(&b, L->remainder, sizeof L->remainder);
    if (!(way == WAY_ORDERING && v == 0u)) {
        if (!R->ntray) lb_s(&b, "Left out 0: no rings left out.");
        else {
            lb_s(&b, "Left out "); lb_u(&b, R->ntray); lb_s(&b, ": ");
            if (tm) { lb_u(&b, tm); lb_s(&b, " from S1"); }
            if (tm && ts) lb_s(&b, ", ");
            if (ts) { lb_u(&b, ts); lb_s(&b, " synthetic"); }
            lb_c(&b, '.');
        }
        lb_c(&b, ' ');
    }
    if (way == WAY_GATHERING) lb_s(&b, "The boundary is the one you drew.");
    else if (way == WAY_ORDERING) lb_s(&b, "No boundary. Nothing is left out.");
    else if (R->ntray == 0u) lb_s(&b, "No rings lie beyond the boundary.");
    else {                                       /* the nearest and the farthest ring beyond the edge, in whole cents */
        int32_t edge = (int32_t)(way == WAY_CONTROL ? a->ctl.tol : a->cor.range) * CQ, near = 0, far = 0;
        int have = 0;
        for (i = 0; i < R->ntray; i++) {
            int32_t d = sm_abs(R->tray_off[i]) - edge;
            if (d > 0) {
                if (!have || d < near) near = d;
                if (!have || d > far) far = d;
                have = 1;
            }
        }
        lb_s(&b, "Nearest left out: "); lb_u(&b, (uint32_t)(have ? sm_round_c(near) : 0)); lb_s(&b, " cents beyond the boundary. Farthest: ");
        lb_u(&b, (uint32_t)(have ? sm_round_c(far) : 0)); lb_s(&b, " cents.");
    }

    /* footer */
    lb_start(&b, L->footer, sizeof L->footer);
    lb_s(&b, "Collection "); lb_u(&b, SM_N); lb_s(&b, " | Set "); lb_u(&b, g); lb_s(&b, " | Left out "); lb_u(&b, v);
}

#endif
