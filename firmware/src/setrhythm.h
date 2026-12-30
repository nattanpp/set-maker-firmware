/* SPDX-License-Identifier: GPL-3.0-only */
/* RHYTHM (3.0): the arpeggiator and the step sequencer. Integers only, nothing of the platform: dinghy.c wires it to the clock
 * and the voices, setui.h draws it, tests/rhythm_test.c runs it on a computer.
 *
 *   ARP     the keys held down are sounded one after another on the clock instead of all at once: up, down, up and down, in
 *           the order played, or by chance, over one to four ranges. In the free mode a range is an octave; in the set mode
 *           it is the rings two places further up the set's own list, each exactly as measured (a key never moves a ring's
 *           pitch). HOLD (HANDS) makes it an arpeggio that plays on its own.
 *   STEPS   a pattern of up to 16 steps on the clock: each step is a rest or a place above the base (list places in the set
 *           mode, semitones in the free mode), with an accent. The base is the lowest key held (the bank's first key when
 *           none is held), so a key held transposes the pattern along the set's list, never the rings.
 *   Both    run on the transport's 24 ticks to a quarter, at a rate from a quarter to a thirty-second (and two triplets),
 *           with a gate (how long a note is held before it is let go; 0 lets it ring out) and a swing (every second step
 *           comes a little late).
 *
 * 3.3 SHAPE (rx_t, kept after the settings of the rest): on the step sequencer,
 *   EUCLID   HITS of the pattern's steps sound, spread as evenly as they can be (3 of 8 is the tresillo), and SPIN turns the
 *            pattern round; the places stay as they were, only which steps sound changes. 0 hits leaves the steps as drawn.
 *   CHANCE   each step sounds always, three times in four, half the time or one time in four.
 *   ROLL     a step marked to roll strikes two, three or four times inside its own length (a ratchet).
 *   EVERY    an accent on every n-th step of the run, counted on its own: against a pattern of another length it drifts.
 * How it runs. The clock's interrupt (kit_clock.h) calls rh_events() on every tick and queues what it says; the main loop
 * sounds it (the interrupt must not post to the voices). An event is (step number << 1) | off: bit 0 set means "let go the
 * note that step struck". rh_events() uses no division by a variable (the chip has no divide).
 * RAM: 24 bytes of settings. */
#ifndef SETRHYTHM_H
#define SETRHYTHM_H
#include <stdint.h>

typedef struct {
    uint8_t mode;                               /* 0 off, 1 arpeggiator, 2 step sequencer */
    uint8_t rate;                               /* 0..5: see RH_TICKS */
    uint8_t gate;                               /* 0 rings out, 1..8 eighths of a step */
    uint8_t swing;                              /* 0..4 */
    uint8_t pat;                                /* the arpeggio: 0 up, 1 down, 2 up and down, 3 as played, 4 by chance */
    uint8_t range;                              /* 1..4 */
    uint8_t len;                                /* the pattern's length, 1..16 steps */
    uint8_t pad;
    uint8_t step[16];                           /* bit 7 the step sounds, bit 6 accent, bits 0..4 the place above the base (0..24) */
} rh_t;
enum { RH_OFF, RH_ARP, RH_STEPS, RH_MODES };
enum { RH_RATES = 6, RH_PATS = 5, RH_MAXLEN = 16, RH_VMAX = 24 };
enum { RHR_MODE, RHR_PAT, RHR_RATE, RHR_RANGE, RHR_GATE, RHR_SWING, RH_ROWS };   /* the ARP page's rows (STEPS' knobs use the same) */

static const uint8_t RH_TICKS[RH_RATES] = {24, 12, 8, 6, 4, 3};         /* a quarter, an eighth, an eighth triplet, a sixteenth, a sixteenth triplet, a thirty-second */
static const char *const RH_RATE_TXT[RH_RATES] = {"1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32"};
static const char *const RH_PAT_TXT[RH_PATS] = {"UP", "DOWN", "UP DOWN", "PLAYED", "RANDOM"};
#define RH_STEP_ON 0x80u
#define RH_STEP_ACC 0x40u
#define RH_SET_STEP 2u                          /* a range in the set mode: this many places up the list */
#define RH_VEL 90u                              /* a step's velocity; an accent is 127 */
#define RH_ACC_VEL 127u

static uint32_t rh_step_make(uint32_t on, uint32_t acc, uint32_t val) { return (on ? RH_STEP_ON : 0u) | (acc ? RH_STEP_ACC : 0u) | (val > RH_VMAX ? RH_VMAX : val); }
static uint32_t rh_step_on(uint32_t s) { return (s & RH_STEP_ON) != 0u; }
static uint32_t rh_step_acc(uint32_t s) { return (s & RH_STEP_ACC) != 0u; }
static uint32_t rh_step_val(uint32_t s) { return s & 31u; }

static void rh_pattern_default(rh_t *h)         /* up and back by twos, the first step accented */
{
    static const uint8_t V[8] = {0, 2, 4, 6, 8, 6, 4, 2};
    uint32_t i;
    for (i = 0; i < 16u; i++) h->step[i] = (uint8_t)rh_step_make(1u, i == 0u, V[i & 7u]);
    h->len = 8;
}
static void rh_defaults(rh_t *h)
{
    h->mode = RH_OFF; h->rate = 1; h->gate = 0; h->swing = 0; h->pat = 0; h->range = 1; h->pad = 0;
    rh_pattern_default(h);
}
static void rh_check(rh_t *h)                   /* settings from flash that cannot be right become the defaults */
{
    uint32_t i, bad = 0;
    for (i = 0; i < 16u; i++) if ((h->step[i] & 0x20u) || rh_step_val(h->step[i]) > RH_VMAX) bad = 1;
    if (h->mode >= RH_MODES || h->rate >= RH_RATES || h->gate > 8u || h->swing > 4u || h->pat >= RH_PATS
        || h->range < 1u || h->range > 4u || h->len < 1u || h->len > RH_MAXLEN || bad) rh_defaults(h);
    h->pad = 0;
}
static uint32_t rh_adjust(rh_t *h, uint32_t row, int32_t d)
{
    uint8_t *p;
    int32_t lo = 0, hi, x;
    switch (row) {
    case RHR_MODE: p = &h->mode; hi = RH_MODES - 1; break;
    case RHR_PAT: p = &h->pat; hi = RH_PATS - 1; break;
    case RHR_RATE: p = &h->rate; hi = RH_RATES - 1; break;
    case RHR_RANGE: p = &h->range; lo = 1; hi = 4; break;
    case RHR_GATE: p = &h->gate; hi = 8; break;
    case RHR_SWING: p = &h->swing; hi = 4; break;
    default: return 0;
    }
    if (!d) return 0;
    x = (int32_t)*p + d;
    x = x < lo ? lo : x > hi ? hi : x;
    if (x == (int32_t)*p) return 0;
    *p = (uint8_t)x;
    return 1;
}
static uint32_t rh_len_adjust(rh_t *h, int32_t d)
{
    int32_t x = (int32_t)h->len + d;
    x = x < 1 ? 1 : x > (int32_t)RH_MAXLEN ? (int32_t)RH_MAXLEN : x;
    if (!d || x == (int32_t)h->len) return 0;
    h->len = (uint8_t)x;
    return 1;
}
/* a step's place: turned down past 0 it is a rest, turned up from a rest it is 0 again */
static uint32_t rh_step_adjust(rh_t *h, uint32_t i, int32_t d)
{
    uint32_t s = h->step[i & 15u];
    int32_t x = rh_step_on(s) ? (int32_t)rh_step_val(s) : -1;
    if (!d) return 0;
    x += d;
    x = x < -1 ? -1 : x > (int32_t)RH_VMAX ? (int32_t)RH_VMAX : x;
    if (x == (rh_step_on(s) ? (int32_t)rh_step_val(s) : -1)) return 0;
    h->step[i & 15u] = (uint8_t)rh_step_make(x >= 0, rh_step_acc(s), x >= 0 ? (uint32_t)x : rh_step_val(s));
    return 1;
}
static void rh_step_accent(rh_t *h, uint32_t i) { h->step[i & 15u] ^= RH_STEP_ACC; }
static void rh_step_rest(rh_t *h, uint32_t i) { h->step[i & 15u] ^= RH_STEP_ON; }
static void rh_step_write(rh_t *h, uint32_t i, uint32_t val)    /* a key writes the step: sounding, at this place */
{
    uint32_t s = h->step[i & 15u];
    h->step[i & 15u] = (uint8_t)rh_step_make(1u, rh_step_acc(s), val);
}

/* chance: xorshift32 */
static uint32_t rh_rand(uint32_t *st)
{
    uint32_t x = *st ? *st : 0x9E3779B9u;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    *st = x;
    return x;
}
/* the dice: a new pattern of the same length, about three steps in four sounding, places from a pentatonic spread */
static void rh_dice(rh_t *h, uint32_t *rng)
{
    static const uint8_t P[10] = {0, 2, 4, 7, 9, 12, 14, 16, 19, 21};
    uint32_t i;
    for (i = 0; i < 16u; i++) {
        uint32_t a = rh_rand(rng), on = (a & 3u) != 0u, acc = ((a >> 4) & 7u) == 0u, v = P[(a >> 8) % 10u];
        h->step[i] = (uint8_t)rh_step_make(on, acc, v);
    }
    h->step[0] |= RH_STEP_ON;                   /* (a pattern starts by sounding) */
}

/* ---- SHAPE (3.3): Euclid, chance, rolls, an accent that counts on its own. Stored after the rest of the settings (setapp.h). */
typedef struct {
    uint8_t cr[16];                             /* per step: bits 0..1 the chance (0 always, 1 three in four, 2 half, 3 one in four), bit 2 the step rolls */
    uint8_t hits, spin;                         /* Euclid: 0 off, else 1..16 hits over the pattern's length; the spin 0..15 */
    uint8_t roll;                               /* a rolling step strikes 2 + roll times (0..2) */
    uint8_t every;                              /* an accent on every n-th step of the run: 0 off, 2..9 */
    uint8_t pad[4];
} rx_t;
enum { RXR_HITS, RXR_SPIN, RXR_ROLL, RXR_EVERY, RX_ROWS };
#define RX_ROLLF 4u
#define RX_CHMAX 3u
#define RX_EVMAX 8u                             /* what one tick can queue at most */
#define RH_SUB 0x80000000u                      /* an event of a roll: SUB | step << 5 | code << 1 | off (code: the strike, or 1 + the strike a let-go ends) */
static const uint8_t RX_PCT[4] = {100, 75, 50, 25};

static void rx_defaults(rx_t *x)
{
    uint32_t i;
    for (i = 0; i < 16u; i++) x->cr[i] = 0;
    x->hits = 0; x->spin = 0; x->roll = 0; x->every = 0;
    for (i = 0; i < 4u; i++) x->pad[i] = 0;
}
static void rx_check(rx_t *x)                   /* what flash cannot have right becomes the defaults */
{
    uint32_t i, bad = 0;
    for (i = 0; i < 16u; i++) if (x->cr[i] & ~7u) bad = 1;
    if (x->hits > 16u || x->spin > 15u || x->roll > 2u || x->every == 1u || x->every > 9u) bad = 1;
    if (bad) rx_defaults(x);
    for (i = 0; i < 4u; i++) x->pad[i] = 0;
}
static uint32_t rx_adjust(rx_t *x, uint32_t row, int32_t d)
{
    uint8_t *p;
    int32_t lo = 0, hi, v;
    switch (row) {
    case RXR_HITS: p = &x->hits; hi = 16; break;
    case RXR_SPIN: p = &x->spin; hi = 15; break;
    case RXR_ROLL: p = &x->roll; hi = 2; break;
    case RXR_EVERY: p = &x->every; hi = 9; break;
    default: return 0;
    }
    if (!d) return 0;
    v = (int32_t)*p + d;
    if (row == RXR_EVERY) {                     /* off, or 2..9: from off one click is 2, and 2 turned down is off */
        if (*p == 0u && d > 0) v = d + 1;
        else if (v < 2) v = 0;
    }
    v = v < lo ? lo : v > hi ? hi : v;
    if (v == (int32_t)*p) return 0;
    *p = (uint8_t)v;
    return 1;
}
/* a step's chance: turned up it sounds more often (up to always), turned down less */
static uint32_t rx_chance_adjust(rx_t *x, uint32_t i, int32_t d)
{
    int32_t v = (int32_t)(x->cr[i & 15u] & 3u) - d;
    v = v < 0 ? 0 : v > (int32_t)RX_CHMAX ? (int32_t)RX_CHMAX : v;
    if (!d || v == (int32_t)(x->cr[i & 15u] & 3u)) return 0;
    x->cr[i & 15u] = (uint8_t)((x->cr[i & 15u] & ~3u) | (uint32_t)v);
    return 1;
}
static void rx_roll_toggle(rx_t *x, uint32_t i) { x->cr[i & 15u] ^= RX_ROLLF; }
static uint32_t rx_chance(const rx_t *x, uint32_t i) { return x->cr[i & 15u] & 3u; }
static uint32_t rx_rolls_step(const rx_t *x, uint32_t i) { return (x->cr[i & 15u] & RX_ROLLF) != 0u; }
static uint32_t rx_rolls_n(const rx_t *x) { return 2u + x->roll; }          /* the strikes of a rolling step */
static uint32_t rx_any_roll(const rh_t *h, const rx_t *x)                   /* any step of the pattern rolls */
{
    uint32_t i;
    for (i = 0; i < h->len && i < 16u; i++) if (rx_rolls_step(x, i)) return 1;
    return 0;
}
/* Euclid: step i of n is a hit when its turn, (j x hits) mod n, falls under hits: the hits fall as evenly as whole steps allow */
static uint32_t rh_euclid(uint32_t i, uint32_t n, uint32_t hits, uint32_t spin)
{
    uint32_t j;
    if (!hits || !n) return 0;
    if (hits >= n) return 1;
    j = (i + n - spin % n) % n;
    return (j * hits) % n < hits;
}
/* does the pattern's step sound (before the chance)? With Euclid on, the hits decide; else the steps as drawn */
static uint32_t rx_on(const rh_t *h, const rx_t *x, uint32_t pos)
{
    pos &= 15u;
    if (x->hits) return pos < h->len && rh_euclid(pos, h->len, x->hits, x->spin);
    return rh_step_on(h->step[pos]);
}
/* the accent: the step's own, or the run's every-n-th (st counts the steps since the clock started) */
static uint32_t rx_acc(const rh_t *h, const rx_t *x, uint32_t pos, uint32_t st)
{
    return rh_step_acc(h->step[pos & 15u]) || (x->every && st % x->every == 0u);
}
/* the chance's dice: 1 if the step sounds this time */
static uint32_t rx_pass(const rx_t *x, uint32_t pos, uint32_t *rng)
{
    uint32_t c = rx_chance(x, pos), d;
    if (!c) return 1;
    d = (rh_rand(rng) >> 16) & 3u;              /* 0..3, each a quarter */
    return d >= c;                              /* 1: three in four; 2: two in four; 3: one in four */
}

/* ---- the clock's side: what a tick of the transport asks of the rhythm */
static uint32_t rh_div(uint32_t t, uint32_t r)  /* t / r for the six rates, by constants (no divide by a variable) */
{
    switch (r) {
    case 3u: return t / 3u;
    case 4u: return t / 4u;
    case 6u: return t / 6u;
    case 8u: return t / 8u;
    case 12u: return t / 12u;
    default: return t / 24u;
    }
}
static uint32_t rh_gate_ticks(uint32_t r, uint32_t gate)    /* the gate in ticks: 0 rings out; else an eighth of a step each, at least one tick */
{
    uint32_t g;
    if (!gate) return 0;
    g = r * (gate > 8u ? 8u : gate) / 8u;
    return g < 1u ? 1u : g;
}
static uint32_t rh_swing_ticks(uint32_t r, uint32_t swing)  /* how late every second step comes: up to a third of a step */
{
    return (r * (swing > 4u ? 4u : swing) + 6u) / 12u;
}
/* the events at this tick (tick 0 is the downbeat): out[0..n-1], each (step << 1) | off. A let-go is listed before a strike. */
static uint32_t rh_events(uint32_t tick, uint32_t r, uint32_t sw, uint32_t g, uint32_t out[2])
{
    uint32_t n = 0, st = rh_div(tick, r), ph = tick - st * r, at = (st & 1u) ? sw : 0u;
    if (g) {
        if (st > 0u) {                          /* the step before may end in this one (a long gate, or a late one) */
            uint32_t s = st - 1u, a2 = (s & 1u) ? sw : 0u;
            if (tick == s * r + a2 + g) out[n++] = (s << 1) | 1u;
        }
        if (ph == at + g) out[n++] = (st << 1) | 1u;
    }
    if (ph == at) out[n++] = st << 1;
    return n;
}

static uint32_t rh_sub(uint32_t r, uint32_t n)  /* the ticks between the strikes of a roll (by constants) */
{
    switch (n) {
    case 2u: return r / 2u;
    case 3u: return r / 3u;
    default: return r / 4u;
    }
}
/* the events at this tick for a pattern that may roll: what rh_events says, and the extra strikes of a rolling step and their
 * let-gos. A roll of n strikes spreads them evenly over the step (it is swung with the step); the gate is then an eighth of the
 * time between two strikes. The interrupt cannot tell which steps roll, so it queues the strikes of every step; the main loop
 * drops those of the steps that do not (setrhythm_run.h). n < 2: nothing extra. */
static uint32_t rh_roll_events(uint32_t tick, uint32_t r, uint32_t sw, uint32_t gate, uint32_t n, uint32_t out[RX_EVMAX])
{
    uint32_t m = rh_events(tick, r, sw, rh_gate_ticks(r, gate), out), st, sp, gs, i, k, s, t0;
    if (n < 2u) return m;
    if (n > r) n = r;                           /* (a thirty-second has three ticks: at most three strikes) */
    if (n < 2u) return m;
    sp = rh_sub(r, n); gs = rh_gate_ticks(sp, gate);
    st = rh_div(tick, r);
    for (i = 0; i < 2u; i++) {                  /* the step before (a late one ends in this), then this one */
        if (i == 0u) { if (!st) continue; s = st - 1u; } else s = st;
        t0 = s * r + ((s & 1u) ? sw : 0u);
        if (gs) for (k = 0; k < n; k++) if (tick == t0 + k * sp + gs) out[m++] = RH_SUB | (s << 5) | ((1u + k) << 1) | 1u;
        for (k = 1; k < n; k++) if (tick == t0 + k * sp) out[m++] = RH_SUB | (s << 5) | (k << 1);
    }
    return m;
}

/* ---- the arpeggio */
#define RH_MAXN 16u                             /* held notes counted (the lowest, or the first played) */
#define RH_SLOTS 64u                            /* notes x ranges */
#define RH_ORD 32u                              /* the order of play remembered */

/* the held notes of a 128-bit map, lowest first (at most RH_MAXN) */
static uint32_t rh_pool_sorted(const uint32_t held[4], uint8_t out[RH_MAXN])
{
    uint32_t n = 0, i, w;
    for (w = 0; w < 4u && n < RH_MAXN; w++)
        for (i = 0; i < 32u && n < RH_MAXN; i++) if (held[w] >> i & 1u) out[n++] = (uint8_t)(w * 32u + i);
    return n;
}
/* the held notes in the order they were pressed (order[0..nord-1]), those still held, once each */
static uint32_t rh_pool_played(const uint32_t held[4], const uint8_t *order, uint32_t nord, uint8_t out[RH_MAXN])
{
    uint32_t n = 0, i, j;
    for (i = 0; i < nord && n < RH_MAXN; i++) {
        uint32_t nt = order[i] & 127u, dup = 0;
        if (!(held[nt >> 5] >> (nt & 31u) & 1u)) continue;
        for (j = 0; j < n; j++) if (out[j] == nt) dup = 1;
        if (!dup) out[n++] = (uint8_t)nt;
    }
    return n;
}
static void rh_ord_add(uint8_t *order, uint32_t *n, uint32_t note)      /* a key goes down: it is the newest */
{
    uint32_t i, j;
    for (i = 0; i < *n; i++) if (order[i] == note) { for (j = i; j + 1u < *n; j++) order[j] = order[j + 1u]; (*n)--; break; }
    if (*n >= RH_ORD) { for (j = 0; j + 1u < *n; j++) order[j] = order[j + 1u]; (*n)--; }
    order[(*n)++] = (uint8_t)note;
}
static void rh_ord_del(uint8_t *order, uint32_t *n, uint32_t note)
{
    uint32_t i, j;
    for (i = 0; i < *n; i++) if (order[i] == note) { for (j = i; j + 1u < *n; j++) order[j] = order[j + 1u]; (*n)--; return; }
}
/* the slots of an arpeggio: every held note at range 0, then at range 1 and so on. A slot is note | range << 8. In the set mode
 * (mem != 0: each note's place in the list, or -1) a slot whose ring is past the top of the list (list_n) is left out. */
static uint32_t rh_slots(const uint8_t *pool, const int32_t *mem, uint32_t n, uint32_t range, uint32_t list_n, uint16_t out[RH_SLOTS])
{
    uint32_t c = 0, lv, i;
    for (lv = 0; lv < range && lv < 4u; lv++)
        for (i = 0; i < n && c < RH_SLOTS; i++) {
            if (mem) {
                int32_t m = mem[i];
                if (m < 0 || (uint32_t)m + lv * RH_SET_STEP >= list_n) continue;
            }
            out[c++] = (uint16_t)(pool[i] | (lv << 8));
        }
    return c;
}
/* which slot the k-th step of an arpeggio sounds, of total. pat: 0 up, 1 down, 2 up and down (the ends once), 3 as played (the
 * slots were made from the played order, so it runs up), 4 by chance. */
static uint32_t rh_arp_index(uint32_t pat, uint32_t k, uint32_t total, uint32_t *rng)
{
    uint32_t period, p;
    if (total < 2u) return 0;
    switch (pat) {
    case 1u: return total - 1u - k % total;
    case 2u: period = 2u * total - 2u; p = k % period; return p < total ? p : period - p;
    case 4u: return rh_rand(rng) % total;
    default: return k % total;
    }
}

/* the step sequencer's base: the lowest key held, or none (-1) */
static int32_t rh_lowest(const uint32_t held[4])
{
    uint32_t w, i;
    for (w = 0; w < 4u; w++)
        for (i = 0; i < 32u; i++) if (held[w] >> i & 1u) return (int32_t)(w * 32u + i);
    return -1;
}
#endif
