/* SPDX-License-Identifier: GPL-3.0-only */
/* The ring voice: a bell as a sum of up to 8 sine partials, each with its own decay, played from a table made by
 * tools/rings2c.py (firmware/gen/rings_data.h). Integers only (the chip has no FPU), no 64-bit division, no hardware:
 * dinghy.c uses it on the FM-1, tests/ringsynth_test.c uses it on a computer.
 *
 *   main loop                         audio interrupt (every 256 frames at 44.1 kHz)
 *   rs_post                  -- queue --> rs_audio(): events first, then one block of every voice
 *
 * Pitch is the given: a ring sounds at the pitch it was measured at (a Correction cut moves it by a ratio the event
 * carries), never transposed by a key. What is worked is the tone: how many partials are heard, how long they ring, how
 * loud, whether a let-go key damps it. Level, decay and the partials heard are captured when the ring starts.
 * Voices share a budget of partials (RS_PBUDGET): a new ring that does not fit takes the oldest voices' places, so the
 * audio interrupt's time is bounded whatever is played. Amplitude is kept in Q30 per partial and moved down once per block
 * by its loss (Q24), then ramped linearly across the block, so even a 30 s partial decays smoothly.
 *
 * A key may also ask for an envelope (VOICE page): an attack (the ring rises over up to 2.5 s), a sustain (0 the bell as it
 * was, 8 it holds as long as the key is down) and a release (how it ends when the key is let go). All three zero is the bell
 * exactly as before, sample for sample. Loops and plans never ask for a sustain: nothing would let them go.
 * rs_bend scales every partial's step by a live factor (Q16, 65536 none): the free mode's pitch bend and vibrato. The
 * app keeps it at 65536 in the set mode, where pitch is given.
 *
 * 2.8, touch. A key may also ask for (event fields hd, bl, lf; all zero is the bell as it was):
 *   hardness  a soft strike (a low velocity) darkens the partials the higher they sit in pitch, a hard one (127) leaves the
 *             ring as measured; done once, when the ring starts.
 *   bloom     the partials come in one after another, the loudest (the ring's pitch) at once, each next one a step later; a
 *             partial's decay starts when it does. Needs a hold, or a long ring, to be heard.
 *   life      no two strikes alike: each partial's level, decay and (above the pitch partial, by up to 4 cents) tuning move a
 *             little, by chance, within bounds. The pitch partial is never tuned: pitch stays the given.
 * And for everything that sounds: rs_mask_tgt, the drawbars of SCULPT. Eight gains, one for each partial slot of a ring (the 1st is
 * the ring's pitch partial, the rest follow in the order its data lists them, roughly the strongest first), live: they move toward
 * the target a quarter of the way each block, so a turned knob glides. rs_lv gives the loudness of each slot, across every voice,
 * for the screen.
 *
 * 3.8, natural. A bell struck twice by a machine is the same bell twice, and its partials hold perfectly still: that is what makes
 * it sound robotic. With rs_nat on (2, full: the default on the FM-1) every strike gets three things, none of which moves a ring's pitch:
 *   chance   at least a life of RS_NAT_LIFE (see life above), and the whole strike a little louder or softer (up to 8 %);
 *   shimmer  every partial swells and fades slowly, as the two close tones of a real bell's partial beat: its own rate (0.35 to
 *            3.6 Hz, drawn from the ring's id so a bell keeps its character), depth (a tenth to two fifths; the pitch partial a
 *            quarter of that) and, each strike, its own starting phase. A gain per block from the blocks since the strike: no state;
 *   tick     the clapper: 12 ms of soft, dull noise as the strike lands, a quarter as loud as the ring's partials make it (4.1: it was as loud, and a click on a bell with little above its pitch).
 * rs_nat 0 is the ring exactly as measured, sample for sample (the tests that measure the table set it).
 *
 * 4.0, three steps (GLOBAL, the third card: NATURAL). rs_nat is 0 off, 1 light or 2 full. Light is the middle: the floors the strike
 * gets (life, hardness, the speed of the hand: settouch.h) are about half of full's, the whole strike varies by up to 4 % (full 8 %),
 * and the shimmer and the tick are half as loud. Everything that follows (the darkening, the energy kept) scales with those floors.
 *
 * 3.9, harder is brighter. A bell struck softly is darker as well as quieter: its higher partials fall faster than its low ones.
 * With rs_nat on, every strike gets at least a hardness of RS_NAT_HARD (see hardness above), and the darkening is measured from
 * the ring's own pitch partial, not from the lowest partial that sounds: a partial at or below the pitch is never held back, one
 * above it is held back the more the farther above it sits (steps of about half an octave) and the softer the strike. So the pitch
 * partial, which leads the ring (3.8), keeps its place at every strength. A hard strike (127) is the ring as measured. A darker
 * strike is not made quieter by it: what is held back is made up (every partial by the one gain that keeps the strike's energy,
 * at most x4, and no partial held back by more than 12 dB), so a ring is as loud as its velocity says, as before, and only its colour moves.
 *
 * 2.9, glide. An event may start away from its pitch (fields gs, gd: a speed 1..7 and the semitones it starts from, as the
 * `touch` word's bits 9..11 and 12..19) and slide to it, closing a part of the gap each block: from a half of it (speed 1, about
 * 30 ms to close most of it) down to a 128th (speed 7, about 1.7 s). The gap is a ratio, so the slide is even in pitch. The app asks for it in the free
 * mode only, where pitch moves; the set mode never does, and a voice with no glide runs exactly as it did. */
#ifndef RINGSYNTH_H
#define RINGSYNTH_H
#include <stdint.h>
#include "rings_data.h"

#ifndef RS_NV
#define RS_NV 24u                               /* voices */
#endif
#ifndef RS_PBUDGET
#define RS_PBUDGET 64u                          /* partials sounding at once, all voices together (the most; see rs_budget) */
#endif
#define RS_BLOCK_MAX 256u                       /* frames in a block (the platform's) */
#define RS_QN 32u                               /* events the main loop can queue between two blocks */
#define RS_NYQ_INIT 1803886264u                 /* 0.42 x 2^32: a partial above this is not played */
#define RS_A_FLOOR 131072u                      /* Q30: under this (-78 dB) a partial counts as gone */
#ifndef RS_NAT_DEFAULT
#define RS_NAT_DEFAULT 2u                       /* 3.8: the strikes are natural (4.0: 0 exactly as measured, 1 light, 2 full) */
#endif
#define RS_NAT_LIFE 3u                          /* the life every strike gets at least (full) */
#define RS_NAT_HARD 4u                          /* 3.9: the hardness every strike gets at least (full) */
static const uint8_t RS_NAT_LIFE_BY[3] = {0, 2, RS_NAT_LIFE};          /* 4.0: by rs_nat: off, light, full */
static const uint8_t RS_NAT_HARD_BY[3] = {0, 2, RS_NAT_HARD};
static const uint8_t RS_NAT_JIT_BY[3] = {0, 10, 20};                   /* the whole strike's loudness chance (x rs_rand: up to 4 %, 8 %) */
#define RS_NAT_GMAX 1024u                       /* 3.9: the most (Q8, x4) the strike's loudness is made up by what a soft strike held back */
#define RS_NAT_RMAX 24576u                      /* 3.9: the most (Q15, 0.75: 12 dB) a partial is held back */
#define RS_NAT_HK 10u                           /* 3.9: how hard a partial is held back (Q15) for each step of height, each step of velocity under 127, each step of hardness */
/* 3.9: a partial's height above the ring's pitch partial, as the number of these its frequency ratio (x16) is over: 1.13, 1.63, 2.38,
 * 3.38, 4.8, 6.8, 9.6 (0 for a partial at or below the pitch partial, up to 7) */
static const uint32_t RS_HT[7] = {18u, 26u, 38u, 54u, 77u, 109u, 154u};

/* the envelope's attack: the rise in Q16 a block (a block is 5.8 ms), for 0 (none), 6, 25, 60, 150, 400, 1000, 2500 ms */
static const uint32_t RS_ATT_INC[8] = {0u, 63406u, 15217u, 6341u, 2536u, 951u, 380u, 152u};
/* the release: the loss in Q24 a block that takes a ring 60 dB down in 80, 200, 500, 1200, 2500, 5000, 10000 ms (0: as before) */
static const uint32_t RS_REL_LOSS[8] = {0u, 6613961u, 3048021u, 1292974u, 551367u, 266956u, 134013u, 67141u};

/* the shimmer: the rate in Q16 cycles a block (a block is 5.8 ms) for 0.35, 0.41 ... 3.6 Hz, and the half depth in Q15 (0.10 to 0.42) */
static const uint32_t RS_SH_INC[16] = {133u, 156u, 182u, 212u, 248u, 290u, 338u, 395u, 462u, 539u, 630u, 736u, 859u, 1004u, 1172u, 1370u};
static const int32_t RS_SH_DEP[8] = {3277, 4588, 5898, 7209, 8847, 10486, 12124, 13763};

/* the bloom: blocks from one partial's start to the next (a block is 5.8 ms: 17 ms to 1.4 s), and the Q16 rise a block (twice that long) */
static const uint32_t RS_BL_DELAY[8] = {0u, 3u, 7u, 15u, 30u, 60u, 120u, 240u};
static const uint32_t RS_BL_INC[8] = {0u, 8192u, 4096u, 2048u, 1057u, 537u, 271u, 136u};

typedef struct {
    uint8_t type;                               /* 1 on, 2 off (by tag), 3 all off */
    uint8_t vel, ring, heard, dscale, damp, cut;
    uint8_t att, sus, rel;                      /* the envelope: attack 0..7, sustain 0..8, release 0..7 (all 0: the bell as it was) */
    uint8_t hd, bl, lf;                         /* touch: hardness 0..7, bloom 0..7, life 0..7 (all 0: the bell as it was) */
    uint8_t gs;                                 /* glide: 0 none, 1..7 slower (the free mode only: the app never asks for it in the set mode) */
    int8_t gd;                                  /* glide: the semitones the note starts away from its pitch */
    uint16_t tag;                               /* who struck it: a key's ring + 1, or the track's number x 256 + the ring + 1 */
    uint32_t ratio;                             /* Q16: 65536 plays the ring as measured; a Correction cut moves it */
} rs_ev;

typedef struct {
    uint32_t step[RS_NP], ph[RS_NP], a[RS_NP], loss[RS_NP];
    uint32_t age, env, att_inc;                 /* env: the attack's rise so far, Q16 (65536 once it is up) */
    uint16_t tag, hold;                         /* hold: blocks since the strike (stops at 65535), what the bloom runs on */
    uint8_t live, released, fade, has_pend, damp, pc, sus, rel, bl, gs, ring;     /* (ring: which ring it rings, for the screens: it sits in what the struct would pad) */
    uint8_t seed;                               /* natural: this strike's chance (the shimmer's starting phase); sits in the rest of that pad */
    int32_t gl;                                 /* glide: how far the pitch is from where it is going, as a ratio less 65536 (Q16); 0 once it has arrived */
    rs_ev pend;
} rs_voice;

static volatile uint32_t rs_budget = RS_PBUDGET;   /* the budget in force: the app lowers it when a block takes too long */
static rs_voice rs_v[RS_NV];
static rs_ev rs_q[RS_QN];
static volatile uint32_t rs_qw, rs_qr;
static uint32_t rs_age;
static volatile uint32_t rs_bend = 65536u;      /* every partial's step x this (Q16): the free mode's bend; 65536 leaves pitch as given */
static volatile uint32_t rs_mask_tgt[RS_NP] = {65536u, 65536u, 65536u, 65536u, 65536u, 65536u, 65536u, 65536u};   /* SCULPT's drawbars (Q16) */
static uint32_t rs_mask_cur[RS_NP] = {65536u, 65536u, 65536u, 65536u, 65536u, 65536u, 65536u, 65536u};          /* where they are now */
static volatile uint8_t rs_lv[RS_NP];           /* how loud each partial slot sounds now, over all voices (0..255), for the screen */
static uint32_t rs_rng = 0x9E3779B9u;           /* the life's chance */
static uint32_t rs_nat = RS_NAT_DEFAULT;        /* natural strikes: 0 off (the ring exactly as measured), 1 light, 2 full (4.0) */
static uint32_t rs_nl(void) { return rs_nat > 2u ? 2u : rs_nat; }
static uint32_t rs_tk_s = 0x2545F491u;          /* the tick's noise */
static int32_t rs_tk_lp;                        /* and its low-pass (a tick's colour: dull) */

/* 2^(semis / 12) in Q16 less 1.0, for the glide's start: up to four octaves either way */
static const uint32_t RS_SEMI[12] = {65536u, 69433u, 73562u, 77936u, 82570u, 87480u, 92682u, 98193u, 104032u, 110218u, 116772u, 123715u};
static int32_t rs_semi_delta(int32_t semis)
{
    int32_t oct = 0;
    uint32_t r;
    if (semis < -48) semis = -48;
    if (semis > 48) semis = 48;
    while (semis < 0) { semis += 12; oct--; }
    while (semis >= 12) { semis -= 12; oct++; }
    r = RS_SEMI[semis];
    r = oct >= 0 ? r << oct : r >> -oct;
    return (int32_t)r - 65536;
}

static int32_t rs_rand(void)                    /* -127..127 */
{
    rs_rng ^= rs_rng << 13; rs_rng ^= rs_rng >> 17; rs_rng ^= rs_rng << 5;
    return (int32_t)((rs_rng >> 9) % 255u) - 127;
}

/* the sine: a full cycle over 2^32 -> -32767..32767 (a refined parabola, ~0.1 %; the same as dinghy.c's) */
static int32_t rs_sine(uint32_t ph)
{
    int32_t x = (int32_t)ph >> 16, ax = x < 0 ? -x : x, y, ay;
    y = (x * (32768 - ax)) >> 13;
    ay = y < 0 ? -y : y;
    y += ((((y * ay) >> 15) - y) * 7373) >> 15;
    return y > 32767 ? 32767 : y < -32767 ? -32767 : y;
}

/* decay scale 0..4: the loss times 4, 2, 1, 1/2, 1/4 (a shorter or longer ring) */
static uint32_t rs_scale_loss(uint32_t loss, uint32_t ds)
{
    uint32_t l = ds == 0u ? loss << 2 : ds == 1u ? loss << 1 : ds == 2u ? loss : ds == 3u ? loss >> 1 : loss >> 2;
    return l < 1u ? 1u : l > 16777216u ? 16777216u : l;
}

/* a cut ring rings a little shorter: its partials' decay times are x (1 - 0.018 k), the loss 1 / that, Q16 */
static const uint32_t RS_CUTF[6] = {65536u, 66737u, 67984u, 69278u, 70620u, 72018u};

static uint32_t rs_need(const rs_ev *e)         /* how many partials this event will sound */
{
    const rs_ring *r = &RS_RINGS[e->ring < RS_NRINGS ? e->ring : 0u];
    uint32_t p, n = 0, np = e->heard < 1u ? 1u : e->heard > RS_NP ? RS_NP : e->heard;
    for (p = 0; p < np; p++)
        if (r->p[p].inc && (((uint64_t)r->p[p].inc * e->ratio) >> 16) < RS_NYQ_INIT) n++;
    return n;
}

static uint32_t rs_isqrt(uint32_t x)             /* the whole square root, bit by bit (no division) */
{
    uint32_t r = 0, b = 1u << 30;
    while (b > x) b >>= 2;
    while (b) {
        if (x >= r + b) { x -= r + b; r = (r >> 1) + b; }
        else r >>= 1;
        b >>= 2;
    }
    return r;
}

static void rs_init_voice(rs_voice *v, const rs_ev *e)
{
    const rs_ring *r = &RS_RINGS[e->ring < RS_NRINGS ? e->ring : 0u];
    uint32_t p, np = e->heard < 1u ? 1u : e->heard > RS_NP ? RS_NP : e->heard, pc = 0;
    uint32_t vel = e->vel > 127u ? 127u : e->vel, cf = RS_CUTF[e->cut > 5u ? 5u : e->cut], lfe, hn, nl = rs_nl();
    for (p = 0; p < RS_NP; p++) {
        uint64_t st = ((uint64_t)r->p[p].inc * e->ratio) >> 16;    /* (64 bits: above the sample rate it would wrap round
                                                 * to a lower, aliased pitch if it were cut to 32 first) */
        uint32_t l = rs_scale_loss(r->p[p].loss, e->dscale);
        v->ph[p] = 0;
        v->step[p] = (p < np && r->p[p].inc && st < RS_NYQ_INIT) ? (uint32_t)st : 0u;
        v->a[p] = (p < np && v->step[p]) ? (((uint32_t)r->p[p].amp << 15) >> 7) * vel : 0u;   /* Q30 x velocity / 127 */
        if (v->a[p]) pc++;
        l = (uint32_t)(((uint64_t)l * cf) >> 16);
        v->loss[p] = l < 1u ? 1u : l > 16777216u ? 16777216u : l;
    }
    hn = e->hd > 7u ? 7u : e->hd;
    if (nl && hn < RS_NAT_HARD_BY[nl]) hn = RS_NAT_HARD_BY[nl];      /* natural: a soft strike is always a darker one */
    if (hn && vel < 127u && pc > 1u && rs_nat && v->step[0]) {   /* natural: held back by height above the pitch partial (never the pitch partial itself) */
        uint64_t s0 = v->step[0], e0 = 0, e1 = 0;
        uint32_t q, g;
        for (p = 0; p < RS_NP; p++) e0 += (uint64_t)(v->a[p] >> 7) * (v->a[p] >> 7);
        for (p = 1; p < RS_NP; p++) {
            uint32_t rk = 0, red;
            if (!v->a[p]) continue;
            for (q = 0; q < 7u; q++)
                if ((uint64_t)v->step[p] * 16u > s0 * RS_HT[q]) rk++;
            red = (127u - vel) * rk * hn * RS_NAT_HK;   /* at vel 64, hardness 4: 2 steps up 0.15 (-1.4 dB), 4 steps up 0.31 (-3.2 dB) */
            if (red > RS_NAT_RMAX) red = RS_NAT_RMAX;
            v->a[p] = (uint32_t)(((uint64_t)v->a[p] * (32768u - red)) >> 15);
        }
        for (p = 0; p < RS_NP; p++) e1 += (uint64_t)(v->a[p] >> 7) * (v->a[p] >> 7);
        while (e0 >> 16) { e0 >>= 1; e1 >>= 1; }       /* (the strike's energy is kept: a darker strike is not a quieter one, so a ring's loudness follows the velocity as before) */
        if (e1) {
            g = rs_isqrt(((uint32_t)e0 << 16) / (uint32_t)e1);     /* Q8: 256 is none; the one that makes up what was held back */
            if (g > RS_NAT_GMAX) g = RS_NAT_GMAX;
            for (p = 0; p < RS_NP; p++) {
                uint64_t m = ((uint64_t)v->a[p] * g) >> 8;
                v->a[p] = m > 1073741824u ? 1073741824u : (uint32_t)m;      /* (never above what a full partial at 127 is) */
            }
        }
    } else if (e->hd && vel < 127u && pc > 1u) {   /* hardness: the softer the strike, the more the higher partials are held back */
        uint32_t hd = e->hd > 7u ? 7u : e->hd;
        for (p = 0; p < RS_NP; p++) {
            uint32_t q, rk = 0, red;
            if (!v->a[p]) continue;
            for (q = 0; q < RS_NP; q++)         /* (the partial's place in pitch among those that sound: 0 the lowest) */
                if (v->a[q] && v->step[q] < v->step[p]) rk++;
            rk = rk * 7u / (pc - 1u);
            red = ((127u - vel) * hd * rk * 29491u) / 6223u;      /* up to 0.9 (Q15) at the softest, the highest, the most */
            v->a[p] = (uint32_t)(((uint64_t)v->a[p] * (32768u - red)) >> 15);
        }
    }
    lfe = e->lf > 7u ? 7u : e->lf;
    if (nl && lfe < RS_NAT_LIFE_BY[nl]) lfe = RS_NAT_LIFE_BY[nl];     /* natural: no strike is left perfectly alike */
    if (lfe) {                                  /* life: each strike a little different */
        int32_t lf = (int32_t)lfe;
        for (p = 0; p < RS_NP; p++) {
            int32_t r1, r2, r3, j;
            uint32_t g, l;
            if (!v->a[p]) continue;
            r1 = rs_rand(); r2 = rs_rand(); r3 = rs_rand();
            j = (r1 * lf * 6) / 127;            /* tenths of a dB, up to 4.2 (x 1.48 up, x 0.67 down) */
            g = j >= 0 ? (uint32_t)(32768 + 377 * j) : 1073741824u / (uint32_t)(32768 - 377 * j);
            v->a[p] = (uint32_t)(((uint64_t)v->a[p] * g) >> 15);
            l = (uint32_t)(((uint64_t)v->loss[p] * (uint32_t)(32768 + r2 * lf * 9)) >> 15);
            v->loss[p] = l < 1u ? 1u : l > 16777216u ? 16777216u : l;
            if (p) {                            /* (never the pitch partial) up to 4 cents */
                uint64_t st = ((uint64_t)v->step[p] * (uint32_t)(65536 + (r3 * lf * 11) / 64)) >> 16;
                v->step[p] = st < RS_NYQ_INIT ? (uint32_t)st : 0u;
                if (!v->step[p]) v->a[p] = 0;
            }
        }
        pc = 0;
        for (p = 0; p < RS_NP; p++) if (v->a[p]) pc++;
    }
    v->seed = 0;
    if (rs_nat) {                               /* natural: the whole strike a little louder or softer (up to 8 %), and its chance for the shimmer */
        uint32_t vj = (uint32_t)(32768 + rs_rand() * (int32_t)RS_NAT_JIT_BY[nl]);
        for (p = 0; p < RS_NP; p++)
            if (v->a[p]) v->a[p] = (uint32_t)(((uint64_t)v->a[p] * vj) >> 15);
        v->seed = (uint8_t)(rs_rng >> 24);
    }
    v->pc = (uint8_t)pc;
    v->tag = e->tag;
    v->gs = e->gs > 7u ? 7u : e->gs;
    v->gl = v->gs ? rs_semi_delta(e->gd) : 0;
    v->bl = e->bl > 7u ? 7u : e->bl;
    v->hold = 0;
    v->damp = e->damp;
    v->sus = e->sus > 8u ? 8u : e->sus;
    v->rel = e->rel > 7u ? 7u : e->rel;
    v->att_inc = RS_ATT_INC[e->att > 7u ? 7u : e->att];
    v->env = v->att_inc ? 0u : 65536u;
    v->released = 0;
    v->fade = 0;
    v->has_pend = 0;
    v->ring = (uint8_t)(e->ring < RS_NRINGS ? e->ring : 0u);
    v->age = ++rs_age;
    v->live = 1;
}

static void rs_start(const rs_ev *e)
{
    uint32_t i, g, need = rs_need(e), total, oldest, pick = RS_NV, best = 0xFFFFFFFFu;
    for (i = 0; i < RS_NV; i++)                 /* the same ring again: the old one makes way */
        if (rs_v[i].live && !rs_v[i].fade && rs_v[i].tag == e->tag) { rs_v[i].fade = 1; rs_v[i].has_pend = 0; }
    for (g = 0; g < RS_NV; g++) {               /* too many partials for the budget: the oldest voices make way */
        uint32_t age_min = 0xFFFFFFFFu;
        total = 0; oldest = RS_NV;
        for (i = 0; i < RS_NV; i++)
            if (rs_v[i].live && !rs_v[i].fade) {
                total += rs_v[i].pc;
                if (rs_v[i].age < age_min) { age_min = rs_v[i].age; oldest = i; }
            }
        if (total + need <= rs_budget || oldest == RS_NV) break;
        rs_v[oldest].fade = 1; rs_v[oldest].has_pend = 0;
    }
    for (i = 0; i < RS_NV; i++)
        if (!rs_v[i].live) { rs_init_voice(&rs_v[i], e); return; }
    for (i = 0; i < RS_NV; i++) {               /* every voice is busy: a fading one, else the oldest, hands over */
        uint32_t score = rs_v[i].fade && !rs_v[i].has_pend ? rs_v[i].age : 0x7FFFFFFFu + rs_v[i].age;
        if (score < best) { best = score; pick = i; }
    }
    if (pick == RS_NV) return;
    rs_v[pick].pend = *e;                       /* the old one fades out over this block, the new one starts next */
    rs_v[pick].has_pend = 1;
    rs_v[pick].fade = 1;
}

static void rs_drain(void)
{
    while (rs_qr != rs_qw) {
        rs_ev e = rs_q[rs_qr % RS_QN];
        uint32_t i;
        rs_qr++;
        if (e.type == 1u) rs_start(&e);
        else if (e.type == 2u) {
            for (i = 0; i < RS_NV; i++)
                if (rs_v[i].live && rs_v[i].tag == e.tag && !rs_v[i].fade) rs_v[i].released = 1;
        } else if (e.type == 3u) {
            for (i = 0; i < RS_NV; i++)
                if (rs_v[i].live) { rs_v[i].fade = 1; rs_v[i].has_pend = 0; }
        }
    }
}

/* main loop: queue an event (the interrupt reads it at its next block; RS_QN deep, the oldest lost if it never runs) */
static void rs_post_ex(uint32_t type, uint32_t tag, uint32_t vel, uint32_t ring, uint32_t ratio_q16, uint32_t heard,
                       uint32_t dscale, uint32_t damp, uint32_t cut, uint32_t att, uint32_t sus, uint32_t rel, uint32_t touch)
{
    rs_ev *e = &rs_q[rs_qw % RS_QN];
    e->type = (uint8_t)type; e->tag = (uint16_t)tag; e->vel = (uint8_t)vel; e->ring = (uint8_t)ring;
    e->heard = (uint8_t)heard; e->dscale = (uint8_t)dscale; e->damp = (uint8_t)damp; e->cut = (uint8_t)cut;
    e->att = (uint8_t)att; e->sus = (uint8_t)sus; e->rel = (uint8_t)rel;
    e->hd = (uint8_t)(touch & 7u); e->bl = (uint8_t)((touch >> 3) & 7u); e->lf = (uint8_t)((touch >> 6) & 7u);   /* (touch: hardness | bloom << 3 | life << 6) */
    e->gs = (uint8_t)((touch >> 9) & 7u); e->gd = (int8_t)(uint8_t)((touch >> 12) & 255u);   /* (glide: speed << 9 | start semitones << 12) */
    e->ratio = ratio_q16;
#ifdef RING_PUBLISH
    RING_PUBLISH();                             /* (the compiler may not move the stores above past the counter) */
#endif
    rs_qw = rs_qw + 1u;                         /* (after the fields: the interrupt sees whole events) */
}
static void rs_post(uint32_t type, uint32_t tag, uint32_t vel, uint32_t ring, uint32_t ratio_q16, uint32_t heard,
                    uint32_t dscale, uint32_t damp, uint32_t cut)
{
    rs_post_ex(type, tag, vel, ring, ratio_q16, heard, dscale, damp, cut, 0u, 0u, 0u, 0u);     /* (the bell as it was) */
}

static uint32_t rs_alive(void)                  /* bit v: voice v still rings (for a "quiet" test) */
{
    uint32_t i, m = 0;
    for (i = 0; i < RS_NV; i++)
        if (rs_v[i].live) m |= 1u << i;
    return m;
}

/* how loud a ring sounds now: its loudest partial over the voices that ring it, 0 when none does (a partial counts as gone at 4, the
 * strongest strike is near 65535). The bowl page follows it, so a bowl stays while its ring can be heard and goes when it cannot. */
static uint32_t rs_ring_level(uint32_t ring)
{
    uint32_t i, p, m = 0;
    for (i = 0; i < RS_NV; i++) {
        if (!rs_v[i].live || rs_v[i].fade || rs_v[i].ring != ring) continue;
        for (p = 0; p < RS_NP; p++) if (rs_v[i].a[p] > m) m = rs_v[i].a[p];
    }
    m >>= 15;
    return m > 65535u ? 65535u : m;
}

static uint32_t rs_partials(void)               /* partials sounding now (for the screen) */
{
    uint32_t i, n = 0;
    for (i = 0; i < RS_NV; i++)
        if (rs_v[i].live && !rs_v[i].fade) n += rs_v[i].pc;
    return n;
}

/* natural: the shimmer's gain (Q16, about 1.0) of partial p of a voice at the start and the end of the block it is in */
static void rs_shimmer(const rs_voice *v, uint32_t p, uint32_t *g0, uint32_t *g1)
{
    uint32_t h = RS_RINGS[v->ring].idhash, hh = h * 0x9E3779B1u;
    uint32_t inc = RS_SH_INC[(h >> (p * 4u)) & 15u];
    int32_t dep = RS_SH_DEP[(hh >> (p * 3u + 7u)) & 7u];
    uint32_t t0 = ((uint32_t)v->hold * inc + (uint32_t)v->seed * 257u + p * 9363u) & 0xFFFFu, t1 = (t0 + inc) & 0xFFFFu;
    if (!p) dep >>= 2;                          /* the pitch partial is the ring's note: it only breathes */
    if (rs_nat == 1u) dep >>= 1;                /* (light: half as deep) */
    *g0 = (uint32_t)(65536 + ((rs_sine(t0 << 16) * dep) >> 14));
    *g1 = (uint32_t)(65536 + ((rs_sine(t1 << 16) * dep) >> 14));
}

/* natural: the clapper's tick, added for the first two blocks of a voice (about 12 ms): noise through a one-pole low pass, fading out
 * in a straight line, a quarter (light: an eighth) as loud as the sum of the voice's partials, the low pass an eighth of the way each sample
 * (4.1: the tick was louder and brighter, and on a bell with little above its pitch it was a click on top of the strike) */
static void rs_tick(const rs_voice *v, int32_t *mix, uint32_t n)
{
    uint32_t p, i, tot = 0, amp, top = v->hold ? 256u : 512u;
    int32_t y;
    for (p = 0; p < RS_NP; p++) tot += v->a[p] >> 15;
    amp = rs_nat == 1u ? tot >> 3 : tot >> 2;   /* (a quarter of the ring's own level at full, an eighth at light) */
    for (i = 0; i < n; i++) {
        rs_tk_s ^= rs_tk_s << 13; rs_tk_s ^= rs_tk_s >> 17; rs_tk_s ^= rs_tk_s << 5;
        rs_tk_lp += (((int32_t)rs_tk_s >> 16) - rs_tk_lp) >> 3;
        y = (rs_tk_lp * (int32_t)amp) >> 15;
        mix[i] += (y * (int32_t)(top - i)) >> 9;
    }
}

/* One block, from the audio interrupt: add the voices to mix[0..n-1] (mono, Q15 at full scale; no clipping here). */
static void rs_audio(int32_t *mix, uint32_t n)
{
    uint32_t vi, p, i, bend = rs_bend, mask_on = 0, m0[RS_NP], m1[RS_NP], lvn[RS_NP];
    if (n > RS_BLOCK_MAX) n = RS_BLOCK_MAX;
    rs_drain();
    for (p = 0; p < RS_NP; p++) {               /* the drawbars glide to where they were set: a quarter of the way each block */
        int32_t d = (int32_t)rs_mask_tgt[p] - (int32_t)rs_mask_cur[p];
        m0[p] = rs_mask_cur[p];
        m1[p] = (d >> 2) == 0 ? rs_mask_tgt[p] : (uint32_t)((int32_t)m0[p] + (d >> 2));
        rs_mask_cur[p] = m1[p];
        if (m0[p] != 65536u || m1[p] != 65536u) mask_on = 1;
        lvn[p] = 0;
    }
    for (vi = 0; vi < RS_NV; vi++) {
        rs_voice *v = &rs_v[vi];
        uint32_t any = 0, pc = 0, e0, e1;
        if (!v->live) continue;
        e0 = v->env; e1 = e0;
        if (e0 < 65536u) { e1 = e0 + v->att_inc; if (e1 > 65536u) e1 = 65536u; }      /* the attack rises a block's worth */
        if (rs_nat && v->hold < 2u && !v->fade && n) rs_tick(v, mix, n);
        for (p = 0; p < RS_NP; p++) {
            uint32_t a0 = v->a[p], a1, st = v->step[p], g0 = 65536u, g1 = 65536u, begun = 1;
            if (!a0) continue;
            if (v->gl && st) {                  /* the glide: still on its way from the last note's pitch */
                uint64_t s1 = ((uint64_t)st * (uint32_t)(65536 + v->gl)) >> 16;
                st = s1 < RS_NYQ_INIT ? (uint32_t)s1 : 0u;
            }
            if (v->bl && p) {                   /* the bloom: this partial comes in a little after the one before it */
                uint32_t s0 = p * RS_BL_DELAY[v->bl & 7u], h0 = v->hold, ii = RS_BL_INC[v->bl & 7u];
                g0 = h0 <= s0 ? 0u : (h0 - s0) * ii;
                g1 = h0 + 1u <= s0 ? 0u : (h0 + 1u - s0) * ii;
                if (g0 > 65536u) g0 = 65536u;
                if (g1 > 65536u) g1 = 65536u;
                begun = h0 >= s0;
            }
            if (v->fade) a1 = 0;
            else if (!begun) a1 = a0;           /* (it does not decay before it has begun) */
            else {
                uint32_t le = v->loss[p];
                if (v->released) {
                    if (v->rel) le = RS_REL_LOSS[v->rel & 7u];        /* a release asked for: the same for every partial */
                    else if (v->damp) {         /* a key let go damps the bell: ~0.2 s */
                        le = (le << 2) + 524288u;
                        if (le > 16777216u) le = 16777216u;
                    }
                } else if (v->sus)              /* held: the loss shrinks with the sustain, 8 holds it still */
                    le = v->sus >= 8u ? 0u : (uint32_t)(((uint64_t)le * (8u - v->sus)) >> 3);
                a1 = a0 - (uint32_t)(((uint64_t)a0 * le) >> 24);
            }
            if (bend != 65536u) {               /* the free mode's bend: above the Nyquist limit a partial is silent */
                uint64_t s2 = ((uint64_t)st * bend) >> 16;
                st = s2 < RS_NYQ_INIT ? (uint32_t)s2 : 0u;
            }
            if (n && st) {
                uint32_t f0 = e0, f1 = e1, x0, x1;
                if (g0 != 65536u || g1 != 65536u) { f0 = (uint32_t)(((uint64_t)f0 * g0) >> 16); f1 = (uint32_t)(((uint64_t)f1 * g1) >> 16); }
                if (rs_nat) { uint32_t s0, s1; rs_shimmer(v, p, &s0, &s1); f0 = (uint32_t)(((uint64_t)f0 * s0) >> 16); f1 = (uint32_t)(((uint64_t)f1 * s1) >> 16); }
                if (mask_on) { f0 = (uint32_t)(((uint64_t)f0 * m0[p]) >> 16); f1 = (uint32_t)(((uint64_t)f1 * m1[p]) >> 16); }
                x0 = f0 == 65536u ? a0 : (uint32_t)(((uint64_t)a0 * f0) >> 16);   /* the amplitude the block starts at ... */
                x1 = f1 == 65536u ? a1 : (uint32_t)(((uint64_t)a1 * f1) >> 16);   /* ... and ends at */
                if ((x1 >> 19) > lvn[p]) lvn[p] = (x1 >> 19) > 255u ? 255u : (x1 >> 19);
                if (x0 | x1) {                  /* (a muted partial costs nothing) */
                    int32_t cur = (int32_t)x0, da = ((int32_t)x1 - (int32_t)x0) / (int32_t)n;
                    uint32_t ph = v->ph[p];
                    for (i = 0; i < n; i++) {
                        ph += st;
                        mix[i] += (rs_sine(ph) * (cur >> 15)) >> 15;
                        cur += da;
                    }
                    v->ph[p] = ph;
                }
            }
            v->a[p] = a1;
            if (a1 >= RS_A_FLOOR) { any = 1; pc++; }
        }
        v->env = e1;
        if (v->gl) {                            /* the glide closes a part of the gap each block (never past it); at the end it is exactly there */
            int32_t d = v->gl, sp = d >> v->gs;
            if (!sp) sp = d > 0 ? 1 : -1;
            v->gl = d - sp;
        }
        if (v->hold < 65535u) v->hold++;
        v->pc = (uint8_t)pc;
        if (v->fade) {
            v->live = 0;
            v->fade = 0;
            if (v->has_pend) rs_init_voice(v, &v->pend);
        } else if (!any) {
            v->live = 0;
        }
    }
    for (p = 0; p < RS_NP; p++) {               /* the loudness the screen shows: up at once, down over a fifth of a second */
        uint32_t old = rs_lv[p];
        rs_lv[p] = (uint8_t)(lvn[p] >= old ? lvn[p] : old - (old >> 3) - (old ? 1u : 0u));
    }
}
#endif
