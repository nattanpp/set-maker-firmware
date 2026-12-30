/* SPDX-License-Identifier: GPL-3.0-only */
/* RHYTHM (3.0), the running side: the clock's ticks become events, the events become strikes of the rings. setrhythm.h is the
 * logic (no platform); this file is what dinghy.c and tests/rhythm_run_test.c both include, after ringsynth.h and setapp.h. It
 * does not touch the clock itself (dinghy.c starts and stops it) and never calls the platform.
 *
 * Who does what.
 *   the clock's interrupt   rr_tick(tick): asks rh_events() what this tick holds and queues it (16 places). No post to the
 *                           voices, no division by a variable.
 *   the main loop           rr_poll(): sounds the queue. A strike is posted to the voices like a key's; a "let go" releases the
 *                           ring that step struck (the gate). rr_apply() publishes the settings to the interrupt.
 *   the keys                in ARP the keys held are the pool (held_notes of dinghy.c, and the order they came in); in STEPS they
 *                           only set the base, and with WRITE on a key writes the step under the cursor.
 *
 * Pitch. The set mode never moves a ring: an arpeggio plays the rings of the held keys and, for a range, the rings two places
 * further up the set's own list; a step is a place above the base in that list. Each is struck exactly as measured (sp_ratio).
 * Only the free mode (VOICE) works in semitones.
 *
 * SHAPE (3.3). STEPS' steps pass through set.rx before they sound: Euclid says which sound (rx_on), the chance may drop one
 * (rx_pass, the dice), an accent on every n-th step is added (rx_acc), and a step marked to roll strikes again inside its length.
 * The interrupt cannot tell which steps roll, so while any step of the pattern does it queues the extra strikes of every step
 * (rh_roll_events) and the main loop keeps only those of the steps that roll and that sounded: a step's own strike decided
 * whether it sounds (the dice are thrown once), its rolls follow. A rolling step's gate belongs to its strikes (an eighth of the
 * time between two), so the let-go of the step as a whole is dropped for it.
 *
 * Voice tags. A rhythm's ring has a tag of its own, so it never stops or fades a ring a key holds and a key never stops it:
 *   the set mode   0x2000 + ring + 1
 *   the free mode  0x2400 + ((semitones + 512) & 0x3FF)
 * The same ring struck again by the next step makes way for the old one (ringsynth.h), so a gate's let-go is dropped for a
 * ring that has been struck again since (rr_post forgets it). */
#ifndef SETRHYTHM_RUN_H
#define SETRHYTHM_RUN_H
#include "setrhythm.h"

#define RR_TAG_SET 0x2000u
#define RR_TAG_FREE 0x2400u
#define TOUCH_BITS() ((uint32_t)set.touch.hard | ((uint32_t)set.touch.bloom << 3) | ((uint32_t)set.touch.life << 6))

static volatile uint32_t rr_on;                 /* the interrupt asks rh_events() (the mode is not off) */
static volatile uint32_t rr_r, rr_sw, rr_gate, rr_n;   /* the rate in ticks, the swing in ticks, the gate in eighths, the strikes of a roll (1: none rolls): as the interrupt wants them */
static volatile uint32_t rr_qw, rr_qr;
static uint32_t rr_q[16];
static uint32_t rr_tag[8];                      /* the tag each recent step struck (0: a rest, let go, or struck again), by step & 7 */
static uint8_t rr_ok[8];                        /* the step sounded (Euclid, the dice): its rolls may follow, by step & 7 */
static uint32_t rr_k;                           /* the arpeggio: how many notes it has sounded since the keys came down */
static uint32_t rr_rng = 0x2545F491u;
static uint32_t rr_vel = 100u;                  /* the arpeggio's velocity: the last key's */
static uint32_t rr_cur, rr_write;               /* STEPS: the step the cursor is on, and a key writes it */
static uint32_t rr_pos, rr_moved;               /* STEPS: the step that sounded last (the screen follows it), and a step has moved */
static uint32_t rr_edited;                      /* a key wrote a step: the settings changed */

static void rr_apply(void)                      /* the settings, for the interrupt */
{
    const rh_t *h = &set.rhythm;
    uint32_t r = RH_TICKS[h->rate % RH_RATES];
    rr_r = r;
    rr_sw = rh_swing_ticks(r, h->swing);
    rr_gate = h->gate;
    rr_n = h->mode == RH_STEPS && rx_any_roll(h, &set.rx) ? rx_rolls_n(&set.rx) : 1u;
    rr_on = h->mode != RH_OFF;
}

/* the clock's interrupt: this tick's events (a let-go before a strike) into the queue */
static void rr_tick(uint32_t tick)
{
    uint32_t ev[RX_EVMAX], n, i;
    if (!rr_on) return;
    n = rh_roll_events(tick, rr_r, rr_sw, rr_gate, rr_n, ev);
    for (i = 0; i < n; i++)
        if (rr_qw - rr_qr < 16u) { rr_q[rr_qw & 15u] = ev[i]; rr_qw++; }
}

static void rr_flush(void) { rr_qr = rr_qw; }   /* (the clock stopped, or the mode changed: what was waiting is dropped) */
static void rr_release_all(void)                /* every ring a gate was still to let go */
{
    uint32_t i;
    for (i = 0; i < 8u; i++) {
        if (rr_tag[i]) rs_post(2u, rr_tag[i], 0u, 0u, 0u, 0u, 0u, 0u, 0u);
        rr_tag[i] = 0;
    }
}
static void rr_reset(void)                      /* all off: the voices were silenced, so only the counts are cleared */
{
    uint32_t i;
    rr_flush();
    for (i = 0; i < 8u; i++) { rr_tag[i] = 0; rr_ok[i] = 0; }
    rr_k = 0; rr_write = 0;
}

static void rr_post(uint32_t step, uint32_t tag, uint32_t ring, uint32_t ratio, uint32_t cut, uint32_t vel)
{
    uint32_t i;
    for (i = 0; i < 8u; i++) if (rr_tag[i] == tag) rr_tag[i] = 0;   /* (struck again: the old one makes way, the old step's let-go is dropped) */
    rr_tag[step & 7u] = tag;
    rs_post_ex(1u, tag, vel, ring, ratio, set.heard, set.dscale, set.damp, cut, set.voice.att, set.voice.sus, set.voice.rel, TOUCH_BITS());
}
static void rr_off(uint32_t step)               /* the gate: let go the ring this step struck */
{
    uint32_t t = rr_tag[step & 7u];
    if (!t) return;
    rr_tag[step & 7u] = 0;
    rs_post(2u, t, 0u, 0u, 0u, 0u, 0u, 0u, 0u);
}

/* a member of the list for a key: the whole keyboard's wrap applied; -1 if there is none */
static int32_t rr_member(uint32_t note)
{
    int32_t m = wrap_member(member_of(note), list.n);
    return m < 0 || (uint32_t)m >= list.n ? -1 : m;
}
/* STEPS' base in the set mode: the member of the lowest key held (the bank's first key when none is; WRITE ignores the keys) */
static int32_t rr_base_set(const uint32_t held[4])
{
    int32_t lo = rr_write ? -1 : rh_lowest(held), m;
    if (!list.n) return -1;
    m = lo >= 0 ? rr_member((uint32_t)lo) : -1;
    if (m < 0) m = (int32_t)(((uint32_t)set.bank * BANK_KEYS) % list.n);
    return m;
}
static int32_t rr_base_semis(const uint32_t held[4])    /* and in the free mode: the lowest key held, else the first key */
{
    int32_t lo = rr_write ? -1 : rh_lowest(held);
    return vc_semis(lo >= 0 ? (uint32_t)lo : PAGE_NOTE0, set.voice.oct);
}

/* does the step st roll (3.3): the pattern is running, a step is marked, and the interrupt is queueing the extra strikes */
static uint32_t rr_rolls(uint32_t st)
{
    return set.rhythm.mode == RH_STEPS && rr_n > 1u && rx_rolls_step(&set.rx, st % set.rhythm.len);
}
/* strike k of the step st: 0 is the step's own, 1.. are its rolls (a quarter softer each time the ring is struck again) */
static void rr_fire_steps(uint32_t st, uint32_t sub, const uint32_t held[4])
{
    const rh_t *h = &set.rhythm;
    uint32_t pos = st % h->len, s = h->step[pos], val = rh_step_val(s), vel = rx_acc(h, &set.rx, pos, st) ? RH_ACC_VEL : RH_VEL;
    if (sub) {                                  /* a roll: only when the step sounded, and rolls */
        if (!rr_ok[st & 7u] || !rr_rolls(st)) return;
        vel = vel * 3u / 4u;
    } else {
        rr_pos = pos; rr_moved = 1;
        rr_ok[st & 7u] = 0;
        if (!rx_on(h, &set.rx, pos) || !rx_pass(&set.rx, pos, &rr_rng)) { rr_tag[st & 7u] = 0; return; }
        rr_ok[st & 7u] = 1;
    }
    if (!set.voice.mode) {
        int32_t b = rr_base_set(held);
        const sp_mem *q;
        if (b < 0) return;
        q = &list.m[((uint32_t)b + val) % list.n];
        rr_post(st, RR_TAG_SET + q->ring + 1u, q->ring, sp_ratio(q), q->cut, vel);
    } else {
        int32_t semis = rr_base_semis(held) + (int32_t)val;
        rr_post(st, RR_TAG_FREE + (((uint32_t)semis + 512u) & 0x3FFu), by_pitch[set.voice.ring_i % RS_NRINGS], vc_ratio_q16(semis), 0u, vel);
    }
}
static void rr_fire_arp(uint32_t st, const uint32_t held[4], const uint8_t *order, uint32_t nord)
{
    const rh_t *h = &set.rhythm;
    uint8_t pool[RH_MAXN];
    int32_t mem[RH_MAXN];
    uint16_t slots[RH_SLOTS];
    uint32_t n, i, total, sl, lv, note;
    n = h->pat == 3u ? rh_pool_played(held, order, nord, pool) : rh_pool_sorted(held, pool);
    if (!n) { rr_k = 0; rr_tag[st & 7u] = 0; return; }
    if (!set.voice.mode) for (i = 0; i < n; i++) mem[i] = rr_member(pool[i]);
    total = rh_slots(pool, set.voice.mode ? 0 : mem, n, h->range, list.n, slots);
    if (!total) { rr_tag[st & 7u] = 0; return; }
    sl = slots[rh_arp_index(h->pat, rr_k, total, &rr_rng)];
    rr_k++;
    note = sl & 0xFFu; lv = sl >> 8;
    rr_moved = 1;
    if (!set.voice.mode) {
        const sp_mem *q;
        int32_t m = -1;
        for (i = 0; i < n; i++) if (pool[i] == note) m = mem[i];
        if (m < 0) return;
        q = &list.m[(uint32_t)m + lv * RH_SET_STEP];
        rr_post(st, RR_TAG_SET + q->ring + 1u, q->ring, sp_ratio(q), q->cut, rr_vel);
    } else {
        int32_t semis = vc_semis(note, set.voice.oct) + (int32_t)lv * 12;
        rr_post(st, RR_TAG_FREE + (((uint32_t)semis + 512u) & 0x3FFu), by_pitch[set.voice.ring_i % RS_NRINGS], vc_ratio_q16(semis), 0u, rr_vel);
    }
}
static void rr_fire(uint32_t st, const uint32_t held[4], const uint8_t *order, uint32_t nord)
{
    if (set.trk_keys) return;                   /* (the keys are on the tracks: the rhythm leaves the voices to the loops) */
    if (set.rhythm.mode == RH_STEPS) rr_fire_steps(st, 0u, held);
    else if (set.rhythm.mode == RH_ARP) rr_fire_arp(st, held, order, nord);
}

/* the main loop (and the idle while the screen draws): sound what the clock queued */
static void rr_poll(const uint32_t held[4], const uint8_t *order, uint32_t nord)
{
    while (rr_qr != rr_qw && (uint32_t)(rs_qw - rs_qr) + 4u < RS_QN) {
        uint32_t ev = rr_q[rr_qr & 15u];
        rr_qr++;
        if (ev & RH_SUB) {                      /* a roll's: a strike (code = which), or the let-go of one */
            uint32_t st = (ev >> 5) & 0x3FFFFFFu, code = (ev >> 1) & 15u;
            if (ev & 1u) { if (rr_rolls(st)) rr_off(st); }
            else if (!set.trk_keys && set.rhythm.mode == RH_STEPS) rr_fire_steps(st, code, held);
        } else if (ev & 1u) { if (!rr_rolls(ev >> 1)) rr_off(ev >> 1); }   /* (a rolling step lets go strike by strike) */
        else rr_fire(ev >> 1, held, order, nord);
    }
}

/* WRITE: a key goes down and writes the step under the cursor (its place in the bank, 0..24), and the cursor moves on.
 * Returns 1 if it did (the key sounds as it always does, so you hear what you wrote). */
static uint32_t rr_write_key(uint32_t note)
{
    uint32_t v = note > PAGE_NOTE0 ? note - PAGE_NOTE0 : 0u, len = set.rhythm.len;
    if (!rr_write) return 0;
    if (v > RH_VMAX) v = RH_VMAX;
    rh_step_write(&set.rhythm, rr_cur, v);
    rr_cur = rr_cur + 1u < len ? rr_cur + 1u : rr_cur < len ? 0u : (rr_cur + 1u) & 15u;
    rr_edited = 1;
    return 1;
}
#endif
