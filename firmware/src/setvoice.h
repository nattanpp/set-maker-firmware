/* SPDX-License-Identifier: GPL-3.0-only */
/* VOICE: what shapes a ring once it is struck, and the free mode. Integers only (no float, no 64-bit division), nothing of
 * the platform: dinghy.c calls vc_block() and vc_process() from the audio interrupt, tests/voice_test.c runs them on a computer.
 *
 * The idea, in the device's terms. The rings keep the pitch they were measured at: the sets, the loops and the exhibition
 * never move it. What is new is how a ring is played.
 *   ENVELOPE  a key can ask for an attack, a sustain and a release (ringsynth.h does it, per voice). The bell as it was is all
 *             three at zero.
 *   FILTER    one resonant filter after the voices: low-pass, band-pass or high-pass, its cutoff on the boundary's pitch scale
 *             (100 Hz to 16 kHz), eight steps of resonance.
 *   LFO       two, each with a rate (free, or on the beat), a depth, a shape (sine, triangle, square, falling saw, steps) and
 *             a place to send it: the level (a tremolo), the cutoff, the sweep (2.8: where the sculpt's spotlight stands), or, in the free
 *             mode only, the pitch (a vibrato).
 *   FREE      the one place pitch moves. The keys play one ring you choose, a semitone apart, in the octave you choose; MIDI
 *             pitch bend, the SMK-37's wheel and the vibrato bend it. In the set mode (the default) pitch is given: the bend and
 *             the vibrato are not applied, whatever the settings say.
 * RAM: about 200 bytes. With the filter off, no LFO sent to the level and no bend, the sound is exactly what it was before. */
#ifndef SETVOICE_H
#define SETVOICE_H
#include <stdint.h>
#include "ringsynth.h"

typedef struct {
    uint8_t mode;                               /* 0 SET (pitch is given), 1..3 FREE: the bend reaching 2, 7 or 12 semitones */
    uint8_t ring_i;                             /* FREE: the ring the keys play, 0..199 from the lowest to the highest */
    uint8_t oct;                                /* FREE: the keys' octave, 0..6; 3 is the middle: MIDI note 60 plays the ring as measured */
    uint8_t att, sus, rel;                      /* the envelope: attack 0..7, sustain 0..8, release 0..7 */
    uint8_t ftype, cut, res;                    /* the filter: 0 off, 1 low-pass, 2 band-pass, 3 high-pass; cutoff 0..31; resonance 0..7 */
    uint8_t rate[2], depth[2], shape[2], dest[2];   /* the LFOs: rate 0..15 (0..10 free, 11..15 a bar, 2, 1, 1/2, 1/4 beats),
                                                 * depth 0..8, shape 0..4, dest 0 none, 1 level, 2 cutoff, 3 pitch (free mode), 4 sweep */
    uint8_t pad[3];
} vc_t;
enum { VC_ROWS = 16 };                          /* the rows of the VOICE page (0..7) and the LFO page (8..15), in vc_adjust's order */
enum { VCR_MODE, VCR_RING, VCR_ATT, VCR_SUS, VCR_REL, VCR_TYPE, VCR_CUT, VCR_RES,
       VCR_RATE1, VCR_DEPTH1, VCR_SHAPE1, VCR_DEST1, VCR_RATE2, VCR_DEPTH2, VCR_SHAPE2, VCR_DEST2 };

static const uint8_t VC_BEND[4] = {0, 2, 7, 12};   /* semitones at the end of the wheel, by mode */

static void vc_defaults(vc_t *v)
{
    uint32_t i;
    for (i = 0; i < sizeof *v; i++) ((uint8_t *)v)[i] = 0;
    v->ring_i = 100; v->oct = 3;
    v->cut = 24; v->res = 2;
    for (i = 0; i < 2u; i++) { v->rate[i] = 5u + 2u * i; v->depth[i] = 0; v->shape[i] = 0; v->dest[i] = i ? 2u : 1u; }
}
static void vc_check(vc_t *v)                   /* settings from flash that cannot be right become the defaults */
{
    uint32_t i, bad = v->mode > 3u || v->ring_i >= RS_NRINGS || v->oct > 6u || v->att > 7u || v->sus > 8u || v->rel > 7u
                      || v->ftype > 3u || v->cut > 31u || v->res > 7u;
    for (i = 0; i < 2u; i++) bad |= v->rate[i] > 15u || v->depth[i] > 8u || v->shape[i] > 4u || v->dest[i] > 4u;
    if (bad) vc_defaults(v);
}

/* a row of the VOICE or LFO page changed by d steps; 1 if anything moved. The cutoff row with the filter off switches it on
 * (low-pass), as the effects' pitch row does for the boundary. */
static uint32_t vc_adjust(vc_t *v, uint32_t row, int32_t d)
{
    uint8_t *p[VC_ROWS];
    int32_t lo, hi, x;
    uint32_t moved = 0;
    static const uint8_t HI[VC_ROWS] = {3, RS_NRINGS - 1, 7, 8, 7, 3, 31, 7, 15, 8, 4, 4, 15, 8, 4, 4};
    p[0] = &v->mode; p[1] = &v->ring_i; p[2] = &v->att; p[3] = &v->sus; p[4] = &v->rel; p[5] = &v->ftype; p[6] = &v->cut; p[7] = &v->res;
    p[8] = &v->rate[0]; p[9] = &v->depth[0]; p[10] = &v->shape[0]; p[11] = &v->dest[0];
    p[12] = &v->rate[1]; p[13] = &v->depth[1]; p[14] = &v->shape[1]; p[15] = &v->dest[1];
    if (row >= VC_ROWS || !d) return 0;
    if (row == VCR_CUT && !v->ftype) { v->ftype = 1; moved = 1; }
    lo = 0; hi = HI[row];
    x = (int32_t)*p[row] + d;
    x = x < lo ? lo : x > hi ? hi : x;
    if ((row == VCR_DEST1 || row == VCR_DEST2) && !v->mode && x == 3) x = d > 0 ? 4 : 2;   /* (no vibrato where pitch is given: it is passed over) */
    if (x != (int32_t)*p[row]) { *p[row] = (uint8_t)x; moved = 1; }
    return moved;
}

/* ---- the free mode's keys */
static const uint32_t VC_SEMI[12] = {65536u, 69433u, 73562u, 77936u, 82570u, 87480u, 92682u, 98193u, 104032u, 110218u, 116772u, 123715u};
/* the semitones a note is from the ring as measured: MIDI note 60 in the middle octave; the FM-1's keys are notes 53..79 */
static int32_t vc_semis(uint32_t note, uint32_t oct)
{
    int32_t s = (int32_t)note - 60 + 12 * ((int32_t)(oct > 6u ? 3u : oct) - 3);
    return s < -72 ? -72 : s > 60 ? 60 : s;
}
static uint32_t vc_ratio_q16(int32_t semis)     /* 2^(semis / 12) in Q16, the ring's pitch scale for the event */
{
    int32_t oct = 0;
    uint32_t r;
    while (semis < 0) { semis += 12; oct--; }
    while (semis >= 12) { semis -= 12; oct++; }
    r = VC_SEMI[semis];
    return oct >= 0 ? r << oct : r >> -oct;
}

/* ---- the audio interrupt's side */
static volatile vc_t vc_live;                   /* what the interrupt reads: the main loop writes it (vc_publish) */
static volatile uint32_t vc_flush;              /* 1: the filter's state is emptied at the next block */
static uint32_t vc_ph[2], vc_rng = 0x2545F491u; /* the LFOs' phases; the steps' random numbers */
static int32_t vc_sh[2];                        /* the LFOs' step shape: the value held */
static int32_t vc_ic1, vc_ic2;                  /* the filter's two states */
static uint32_t vc_a1, vc_a2, vc_a3, vc_k;      /* its coefficients for this block (Q16) */
static uint32_t vc_gain = 32768u, vc_gain0 = 32768u;   /* the level LFOs' gain this block and the one before (Q15) */
static int32_t vc_pitch;                        /* the pitch LFOs' bend this block, in 1/4096 semitone (free mode only) */
static int32_t vc_sweep;                        /* the sweep LFOs' move this block, in quarter partials (SCULPT's spotlight) */
static uint32_t vc_cut_q4;                      /* the cutoff this block, in sixteenths of a step */

/* the cutoff's pitch, 100 Hz * 160^(i/31): the filter's g = tan(pi f / 44100) in Q16, and its resonance's k = 1 / Q in Q16 */
static const uint32_t VC_G[32] = {467, 551, 649, 761, 896, 1060, 1247, 1471, 1732, 2036, 2401, 2826, 3332, 3926, 4625, 5451, 6431, 7583, 8949,
                                  10562, 12482, 14777, 17515, 20820, 24841, 29802, 36035, 44082, 54920, 70450, 95159, 142526};
static const uint32_t VC_K[8] = {92668, 65536, 45875, 32768, 22938, 16384, 9830, 5243};
/* the LFOs' rates: phase added each block (a block is 256 samples at 44.1 kHz): 0.05 Hz * 400^(i/10), i = 0..10 */
static const uint32_t VC_LFO_INC[11] = {1246612u, 2269537u, 4131838u, 7522276u, 13694786u, 24932236u, 45390737u, 82636751u, 150445511u,
                                        273895712u, 498644729u};
#define VC_SYNC_K 415537u                       /* the phase a block adds at one cycle a beat, per beat a minute */

static uint32_t vc_inc(uint32_t rate, uint32_t bpm)
{
    uint32_t base;
    if (rate < 11u) return VC_LFO_INC[rate];
    if (bpm < 40u) bpm = 40u;
    if (bpm > 240u) bpm = 240u;
    base = bpm * VC_SYNC_K;
    switch (rate - 11u) {
    case 0: return base >> 2;                   /* a cycle a bar of four beats */
    case 1: return base >> 1;                   /* two beats */
    case 2: return base;                        /* one beat */
    case 3: return base << 1;                   /* an eighth */
    default: return base << 2;                  /* a sixteenth */
    }
}

static int32_t vc_lfo(uint32_t i, uint32_t shape, uint32_t wrapped)    /* -32767..32767; i is the LFO, wrapped: its phase just came round */
{
    uint32_t ph = vc_ph[i];
    int32_t x;
    switch (shape) {
    case 0: return rs_sine(ph);
    case 1:                                     /* triangle: rising from zero */
        x = (int32_t)(((ph + 0x40000000u) >> 16) & 0xFFFFu) - 32768;
        x = 32768 - 2 * (x < 0 ? -x : x);
        return x > 32767 ? 32767 : x;
    case 2: return ph < 0x80000000u ? 32767 : -32767;
    case 3: x = 32767 - (int32_t)(ph >> 16); return x < -32767 ? -32767 : x;       /* a saw, falling */
    default:                                    /* steps: a new value each cycle */
        if (wrapped) {
            vc_rng ^= vc_rng << 13; vc_rng ^= vc_rng >> 17; vc_rng ^= vc_rng << 5;
            vc_sh[i] = (int32_t)(vc_rng >> 16) - 32768;
            if (vc_sh[i] < -32767) vc_sh[i] = -32767;
        }
        return vc_sh[i];
    }
}

/* once a block (interrupt): move the LFOs on, find what they send, and set the filter for this block. bpm is the tempo (the
 * LFOs on the beat follow it); n the frames in the block. */
static void vc_block(uint32_t bpm, uint32_t n)
{
    uint32_t i, ft = vc_live.ftype, free_mode = vc_live.mode != 0u;
    int32_t cut = (int32_t)vc_live.cut * 16;
    uint32_t gain = 32768u;
    int32_t pitch = 0, sweep = 0;
    if (vc_flush) { vc_flush = 0; vc_ic1 = vc_ic2 = 0; }
    if (n > RS_BLOCK_MAX) n = RS_BLOCK_MAX;
    for (i = 0; i < 2u; i++) {
        uint32_t d = vc_live.depth[i], dest = vc_live.dest[i], old = vc_ph[i], inc = (vc_inc(vc_live.rate[i] & 15u, bpm) >> 8) * n;
        int32_t v;
        vc_ph[i] = old + inc;
        v = vc_lfo(i, vc_live.shape[i], vc_ph[i] < old);
        if (!d) continue;
        if (dest == 1u) {                       /* the level: a tremolo, down to nothing at full depth and the lowest point */
            uint32_t u = (uint32_t)(v + 32767), dip = (u * d) >> 4;
            gain = (gain * (32768u - dip)) >> 15;
        } else if (dest == 2u) cut += (v * (int32_t)d) >> 10;
        else if (dest == 3u && free_mode) pitch += (v * (int32_t)d) >> 6;      /* up to a semitone either way */
        else if (dest == 4u) sweep += (v * (int32_t)d * 4) >> 15;               /* up to 8 partials either way */
    }
    vc_gain0 = vc_gain;
    vc_gain = gain;
    vc_pitch = pitch;
    vc_sweep = sweep;
    cut = cut < 0 ? 0 : cut > 31 * 16 ? 31 * 16 : cut;
    vc_cut_q4 = (uint32_t)cut;
    if (ft) {                                   /* the filter's coefficients: a TPT state variable filter */
        uint32_t idx = vc_cut_q4 >> 4, f = vc_cut_q4 & 15u, g, k = VC_K[vc_live.res & 7u], dd;
        if (idx >= 31u) { idx = 31u; f = 0; }
        g = idx < 31u ? VC_G[idx] + (((VC_G[idx + 1u] - VC_G[idx]) * f) >> 4) : VC_G[31];
        dd = 65536u + (uint32_t)(((uint64_t)g * g) >> 16) + (uint32_t)(((uint64_t)g * k) >> 16);
        vc_a1 = 0x80000000u / (dd >> 1);
        vc_a2 = (uint32_t)(((uint64_t)g * vc_a1) >> 16);
        vc_a3 = (uint32_t)(((uint64_t)g * vc_a2) >> 16);
        vc_k = k;
    }
}

/* the block's filter and tremolo, in place: mix[0..n-1] is the voices' sum before the master gain */
static void vc_process(int32_t *mix, uint32_t n)
{
    uint32_t i, ft = vc_live.ftype;
    int32_t g = (int32_t)vc_gain0, gs = n ? ((int32_t)vc_gain - (int32_t)vc_gain0) / (int32_t)n : 0;
    if (!ft && vc_gain == 32768u && vc_gain0 == 32768u) return;
    for (i = 0; i < n; i++) {
        int32_t x = mix[i];
        if (ft) {
            int64_t v3 = (int64_t)x - vc_ic2, v1, v2;
            v1 = ((int64_t)vc_a1 * vc_ic1 + (int64_t)vc_a2 * v3) >> 16;
            v2 = (int64_t)vc_ic2 + (((int64_t)vc_a2 * vc_ic1 + (int64_t)vc_a3 * v3) >> 16);
            vc_ic1 = (int32_t)(2 * v1 - vc_ic1);
            vc_ic2 = (int32_t)(2 * v2 - vc_ic2);
            if (vc_ic1 > (1 << 28) || vc_ic1 < -(1 << 28)) vc_ic1 = vc_ic1 > 0 ? (1 << 28) : -(1 << 28);    /* (never out of range) */
            if (vc_ic2 > (1 << 28) || vc_ic2 < -(1 << 28)) vc_ic2 = vc_ic2 > 0 ? (1 << 28) : -(1 << 28);
            x = ft == 1u ? (int32_t)v2 : ft == 2u ? (int32_t)((v1 * (int64_t)vc_k) >> 16) : (int32_t)(x - ((v1 * (int64_t)vc_k) >> 16) - v2);
        }
        if (g != 32768) x = (int32_t)(((int64_t)x * g) >> 15);
        g += gs;
        mix[i] = x;
    }
}

/* the main loop hands its settings to the interrupt; a filter that has just come on starts from silence */
static void vc_publish(const vc_t *v)
{
    uint32_t i, same = 1;
    for (i = 0; i < sizeof *v; i++) same &= ((volatile uint8_t *)&vc_live)[i] == ((const uint8_t *)v)[i];
    if (same) return;                           /* (the main loop calls this every pass) */
    if (v->ftype != vc_live.ftype) vc_flush = 1;
    for (i = 0; i < sizeof *v; i++) ((volatile uint8_t *)&vc_live)[i] = ((const uint8_t *)v)[i];
}

/* the bend the voices get this block, in 1/4096 semitone: the wheel's (kit_midi.h's bend_q12()) and the pitch LFOs' together.
 * The set mode never bends: its answer is 0, and dinghy.c then leaves rs_bend at 65536. */
static int32_t vc_bend_s(int32_t wheel_s) { return vc_live.mode ? wheel_s + vc_pitch : 0; }
#endif
