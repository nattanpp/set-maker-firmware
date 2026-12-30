/* SPDX-License-Identifier: GPL-3.0-only */
/* Runs the rhythm (firmware/src/setrhythm_run.h) through the real ring voice on a computer, tick by tick as the clock would:
 * the step sequencer strikes the base's ring and the rings above it in the set's own list, each exactly as measured; the
 * arpeggio sounds the held keys up, down, up and down, as played and by chance, over its ranges; the gate lets a ring go, a
 * ring struck again is not let go by the step before; the free mode moves pitch in semitones, the set mode never; a rhythm's
 * tags never touch a key's ring. No platform; exits 1 if anything fails.
 *
 *   cc -O2 -Wall -Ifirmware/src -Ifirmware/gen -o build/rhythm_run_test tests/rhythm_run_test.c && build/rhythm_run_test */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ringsynth.h"
#include "setapp.h"
#include "settracks.h"
#include "setrhythm_run.h"

static unsigned fails, passes;
static void check(const char *name, int ok, const char *detail)
{
    if (ok) { passes++; printf("  ok    %s", name); if (*detail) printf("  (%s)", detail); printf("\n"); }
    else { fails++; printf("  FAIL  %s  (%s)\n", name, detail); }
}
#define CK(name, cond, ...) do { char d_[200]; snprintf(d_, sizeof d_, "" __VA_ARGS__); check(name, (cond), d_); } while (0)

static int32_t mix[RS_BLOCK_MAX];
static void blocks(uint32_t n) { uint32_t i; for (i = 0; i < n; i++) { memset(mix, 0, sizeof mix); rs_audio(mix, RS_BLOCK_MAX); } }
static void silence(void) { rs_post(3u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u); blocks(60); rr_reset(); }
static uint32_t with_tag(uint32_t tag) { uint32_t i, n = 0; for (i = 0; i < RS_NV; i++) n += rs_v[i].live && !rs_v[i].fade && rs_v[i].tag == tag; return n; }
static uint32_t held_with_tag(uint32_t tag) { uint32_t i, n = 0; for (i = 0; i < RS_NV; i++) n += rs_v[i].live && !rs_v[i].fade && !rs_v[i].released && rs_v[i].tag == tag; return n; }
static uint32_t released_with_tag(uint32_t tag) { uint32_t i, n = 0; for (i = 0; i < RS_NV; i++) n += rs_v[i].live && rs_v[i].released && rs_v[i].tag == tag; return n; }
static uint32_t live_voices(void) { uint32_t i, n = 0; for (i = 0; i < RS_NV; i++) n += rs_v[i].live && !rs_v[i].fade; return n; }
static uint32_t step0(uint32_t tag) { uint32_t i; for (i = 0; i < RS_NV; i++) if (rs_v[i].live && !rs_v[i].fade && rs_v[i].tag == tag) return rs_v[i].step[0]; return 0; }
static uint32_t amp0(uint32_t tag) { uint32_t i; for (i = 0; i < RS_NV; i++) if (rs_v[i].live && !rs_v[i].fade && rs_v[i].tag == tag) return rs_v[i].a[0]; return 0; }
/* the pitch a ring has when it is struck at this ratio: strike it on a tag of our own and read it */
static uint32_t ref_step(uint32_t ring, uint32_t ratio)
{
    uint32_t s;
    rs_post(1u, 0x7000u, 100u, ring, ratio, set.heard, set.dscale, 0u, 0u);
    blocks(1);
    s = step0(0x7000u);
    rs_post(2u, 0x7000u, 0u, 0u, 0u, 0u, 0u, 0u, 0u);
    blocks(60);
    return s;
}

static uint32_t held[4];
static uint8_t order[RH_ORD];
static uint32_t nord;
static void key_down(uint32_t note) { held[note >> 5] |= 1u << (note & 31u); rh_ord_add(order, &nord, note); }
static void key_up(uint32_t note) { held[note >> 5] &= ~(1u << (note & 31u)); rh_ord_del(order, &nord, note); }
static void keys_clear(void) { held[0] = held[1] = held[2] = held[3] = 0; nord = 0; }
/* the clock runs from tick a to tick b (exclusive): the interrupt's side, then the main loop's, then a block of sound */
static void run(uint32_t a, uint32_t b)
{
    uint32_t t;
    for (t = a; t < b; t++) { rr_tick(t); rr_poll(held, order, nord); blocks(1); }
}
/* the ring a step struck: the tag it left in rr_tag, as a member of the list (-1: none) */
static int32_t last_member(uint32_t st)
{
    uint32_t t = rr_tag[st & 7u], i;
    if (!t) return -1;
    for (i = 0; i < list.n; i++) if (RR_TAG_SET + list.m[i].ring + 1u == t) return (int32_t)i;
    return -2;
}
static void reset_rh(void)
{
    rh_defaults(&set.rhythm);
    rx_defaults(&set.rx);
    set.hands.fill = 1; set.trk_keys = 0; set.voice.mode = 0; set.voice.oct = 3; set.bank = 0;
    set.voice.att = set.voice.sus = set.voice.rel = 0;
    keys_clear(); rr_cur = rr_write = 0; rr_edited = 0;
    rr_apply(); silence();
}

int main(void)
{
    rs_nat = 0;                                 /* (this test measures the bare table: the natural strike has its own test) */
    uint32_t i;
    app_tables();
    set_defaults();
    sm_defaults(&set.cur); set.way = (uint8_t)WAY_CONTROL; set.left_out = 0; set.bank = 0; recompute();
    printf("settings\n");
    CK("the Control set has 12 rings (the tests below count on it)", list.n == 12u, "%u", list.n);
    CK("the engine's tags are above the loops' and below the free mode's", RR_TAG_SET > TRK_LOOP_TAG(TRACKS, 199u) && RR_TAG_FREE + 0x3FFu < 0x4000u && RR_TAG_SET + 256u <= RR_TAG_FREE);
    reset_rh();
    set.rhythm.rate = 1; set.rhythm.swing = 2; set.rhythm.gate = 4; rr_apply();
    CK("rr_apply publishes the rate and the swing in ticks, the gate in eighths, and one strike a step", rr_r == 12u && rr_sw == rh_swing_ticks(12u, 2u) && rr_gate == 4u && rr_n == 1u && !rr_on);
    set.rhythm.mode = RH_STEPS; rr_apply();
    CK("and turns the interrupt on with the mode", rr_on == 1u);

    printf("the interrupt's queue\n");
    {
        uint32_t t, total = 0, ev[RX_EVMAX];
        reset_rh(); set.rhythm.mode = RH_STEPS; set.rhythm.rate = 3; set.rhythm.swing = 3; set.rhythm.gate = 5; rr_apply();
        for (t = 0; t < 48u; t++) { rr_tick(t); total += rh_roll_events(t, rr_r, rr_sw, rr_gate, rr_n, ev); if (rr_qw - rr_qr > 16u) break; rr_qr = rr_qw; }
        CK("a tick queues what rh_events says (48 ticks, a sixteenth, swing 3, gate 5)", t == 48u && total >= 16u, "%u events", total);
        rr_qr = rr_qw = 0;
        for (t = 0; t < 400u; t++) rr_tick(t);                  /* the main loop is away: the queue keeps 16 and drops the rest */
        CK("a main loop that is away cannot overfill the queue", rr_qw - rr_qr == 16u);
        rr_flush();
        CK("flushed: nothing waits", rr_qr == rr_qw);
        set.rhythm.mode = RH_OFF; rr_apply();
        for (t = 0; t < 50u; t++) rr_tick(t);
        CK("off: the interrupt queues nothing", rr_qr == rr_qw);
    }

    printf("the step sequencer, set mode\n");
    {
        uint32_t st;
        const sp_mem *q;
        reset_rh();
        set.rhythm.mode = RH_STEPS; set.rhythm.rate = 1; rr_apply();     /* the default pattern: 0 2 4 6 8 6 4 2, the eighth */
        {
            static const uint8_t V[8] = {0, 2, 4, 6, 8, 6, 4, 2};
            int ok = 1, pitchok = 1;
            for (st = 0; st < 8u; st++) {
                silence();
                run(st * 12u, st * 12u + 1u);
                q = &list.m[V[st]];
                if (last_member(st) != (int32_t)V[st] || !held_with_tag(RR_TAG_SET + q->ring + 1u)) ok = 0;
                if (step0(RR_TAG_SET + q->ring + 1u) != ref_step(q->ring, sp_ratio(q))) pitchok = 0;
                silence();
            }
            CK("step by step the pattern strikes the base's ring and the ones above it, 0 2 4 6 8 6 4 2", ok);
            CK("each ring exactly as measured (its pitch is the ring's own, a cut included)", pitchok);
        }
        silence();
        run(0, 8u * 12u * 2u);
        CK("with no gate a ring rings out: nothing is let go", released_with_tag(RR_TAG_SET + list.m[0].ring + 1u) == 0u);
        CK("and a pattern of eight in the eighth lets the rings overlap (more than one at once)", live_voices() >= 2u, "%u", live_voices());

        reset_rh();
        set.rhythm.mode = RH_STEPS; set.rhythm.rate = 1; set.rhythm.len = 4; rr_apply();
        run(0, 12u * 4u * 3u);
        CK("a pattern of four goes round every four steps (the last steps struck 0 2 4 6; a ring struck again takes the older step's let-go)", last_member(8) == 0 && last_member(9) == 2 && last_member(10) == 4 && last_member(11) == 6 && last_member(4) == -1);

        reset_rh();                                             /* a rest */
        set.rhythm.mode = RH_STEPS; rr_apply();
        set.rhythm.step[1] = (uint8_t)rh_step_make(0u, 0u, 2u);
        run(0, 1u); blocks(2);
        { uint32_t before = live_voices(); run(12, 13u); CK("a rest strikes nothing", live_voices() == before && last_member(1) == -1, "%u -> %u", before, live_voices()); }

        reset_rh();                                             /* the accent */
        set.rhythm.mode = RH_STEPS; rr_apply();
        set.rhythm.step[0] = (uint8_t)rh_step_make(1u, 1u, 0u); set.rhythm.step[1] = (uint8_t)rh_step_make(1u, 0u, 0u);
        run(0, 1u);
        { uint32_t a = amp0(RR_TAG_SET + list.m[0].ring + 1u); silence(); run(12, 13u); CK("an accented step is struck harder", a > amp0(RR_TAG_SET + list.m[0].ring + 1u), "%u vs %u", a, amp0(RR_TAG_SET + list.m[0].ring + 1u)); }

        reset_rh();                                             /* the base */
        set.rhythm.mode = RH_STEPS; rr_apply();
        key_down(PAGE_NOTE0 + 5u);
        run(0, 1u);
        CK("a key held moves the base: step 0 strikes the key's own ring", last_member(0) == 5);
        run(12, 13u);
        CK("and the others go up the list from there (5 + 2)", last_member(1) == 7);
        key_down(PAGE_NOTE0 + 3u);
        run(24, 25u);
        CK("the lowest key held is the base", last_member(2) == 3 + 4);
        keys_clear(); key_down(PAGE_NOTE0 + 10u);
        run(36, 37u); run(48, 49u);
        CK("past the end of the list it comes round: 10 + 6 is member 4", last_member(3) == (10 + 6) % 12 && last_member(4) == (10 + 8) % 12);
        keys_clear();
        set.bank = 1;                                           /* bank 2 of a set of 12: the first key's member is 27 (wraps to 3) */
        run(60, 61);
        CK("no key held: the bank's first key, as the whole keyboard reads it (member 27 is 3)", last_member(5) == (27 + 6) % 12, "%d", last_member(5));
        set.bank = 0;
        set.hands.fill = 0;
        set.bank = 0; keys_clear(); key_down(PAGE_NOTE0 + 20u);
        run(72, 73);
        CK("with the whole keyboard off a key past the set's end is no base: the first key's is", last_member(6) == 4);
        set.hands.fill = 1;

        reset_rh();                                             /* the gate lets go */
        set.rhythm.mode = RH_STEPS; set.rhythm.gate = 4; rr_apply();
        run(0, 3u);
        CK("a gate of half: the ring is held", held_with_tag(RR_TAG_SET + list.m[0].ring + 1u) == 1u);
        run(3, 8u);
        CK("and let go at half a step (tick 6)", released_with_tag(RR_TAG_SET + list.m[0].ring + 1u) == 1u && held_with_tag(RR_TAG_SET + list.m[0].ring + 1u) == 0u);

        reset_rh();                                             /* a stopped rhythm, the key tags */
        set.rhythm.mode = RH_STEPS; set.rhythm.gate = 8; rr_apply();
        rs_post(1u, (uint32_t)list.m[0].ring + 1u, 100u, list.m[0].ring, sp_ratio(&list.m[0]), set.heard, set.dscale, 0u, list.m[0].cut);   /* a key holds ring 0 */
        blocks(1);
        run(0, 40u);
        CK("a key's ring is never let go by the rhythm's gates (its tag is the key's own)", held_with_tag((uint32_t)list.m[0].ring + 1u) == 1u);
        rr_release_all();
        blocks(2);
        CK("and release_all lets go the rhythm's rings only (the key's ring is still held)", held_with_tag((uint32_t)list.m[0].ring + 1u) == 1u && held_with_tag(RR_TAG_SET + list.m[0].ring + 1u) == 0u);

        reset_rh();                                             /* the keys on the tracks */
        set.rhythm.mode = RH_STEPS; rr_apply(); set.trk_keys = 1;
        run(0, 30u);
        CK("keys on the tracks: the rhythm leaves the voices to the loops", live_voices() == 0u);
        set.trk_keys = 0;
    }

    printf("a ring struck again, and the swing\n");
    {
        uint32_t t, bad = 0, s, firstbad = 0;
        reset_rh();                                             /* one key, no range: the same ring on every step, a full gate, swing 4 */
        set.rhythm.mode = RH_ARP; set.rhythm.rate = 3; set.rhythm.gate = 8; set.rhythm.swing = 4; rr_apply();
        key_down(PAGE_NOTE0 + 4u);
        for (t = 0; t < 240u; t++) {
            uint32_t exp = 0;
            rr_tick(t); rr_poll(held, order, nord); blocks(1);
            for (s = 0; s * 6u <= t; s++) { uint32_t on = s * 6u + ((s & 1u) ? rr_sw : 0u); if (on <= t && t < on + 6u) exp = 1; }   /* held from its own strike for its own gate */
            if ((held_with_tag(RR_TAG_SET + list.m[4].ring + 1u) != 0u) != (exp != 0u)) { if (!bad) firstbad = t; bad++; }
        }
        CK("the same ring, a full gate, swing 4: held from each strike to its own let-go, and the step before never cuts the next", bad == 0u, "%u ticks differ, the first at %u", bad, firstbad);
        CK("(and the arp ran: it sounded on the steps)", rr_k >= 35u, "%u", rr_k);
    }

    printf("the arpeggio, set mode\n");
    {
        uint32_t k;
        reset_rh();
        set.rhythm.mode = RH_ARP; set.rhythm.rate = 1; rr_apply();
        run(0, 12u * 3u);
        CK("no key held: nothing sounds", live_voices() == 0u && rr_k == 0u);
        key_down(PAGE_NOTE0 + 7u); key_down(PAGE_NOTE0 + 2u); key_down(PAGE_NOTE0 + 5u);
        silence();
        {
            int ok = 1;
            static const int32_t want[6] = {2, 5, 7, 2, 5, 7};
            for (k = 0; k < 6u; k++) { run(k * 12u, k * 12u + 1u); if (last_member(k) != want[k]) ok = 0; }
            CK("up: the held keys from the lowest, round and round (2 5 7 2 5 7)", ok);
        }
        reset_rh();
        set.rhythm.mode = RH_ARP; set.rhythm.pat = 1; rr_apply();
        key_down(PAGE_NOTE0 + 7u); key_down(PAGE_NOTE0 + 2u); key_down(PAGE_NOTE0 + 5u);
        {
            int ok = 1;
            static const int32_t want[6] = {7, 5, 2, 7, 5, 2};
            for (k = 0; k < 6u; k++) { run(k * 12u, k * 12u + 1u); if (last_member(k) != want[k]) ok = 0; }
            CK("down: 7 5 2 7 5 2", ok);
        }
        reset_rh();
        set.rhythm.mode = RH_ARP; set.rhythm.pat = 2; rr_apply();
        key_down(PAGE_NOTE0 + 7u); key_down(PAGE_NOTE0 + 2u); key_down(PAGE_NOTE0 + 5u);
        {
            int ok = 1;
            static const int32_t want[8] = {2, 5, 7, 5, 2, 5, 7, 5};
            for (k = 0; k < 8u; k++) { run(k * 12u, k * 12u + 1u); if (last_member(k) != want[k]) ok = 0; }
            CK("up and down: the ends once (2 5 7 5 2 5 7 5)", ok);
        }
        reset_rh();
        set.rhythm.mode = RH_ARP; set.rhythm.pat = 3; rr_apply();
        key_down(PAGE_NOTE0 + 7u); key_down(PAGE_NOTE0 + 2u); key_down(PAGE_NOTE0 + 5u);
        {
            int ok = 1;
            static const int32_t want[6] = {7, 2, 5, 7, 2, 5};
            for (k = 0; k < 6u; k++) { run(k * 12u, k * 12u + 1u); if (last_member(k) != want[k]) ok = 0; }
            CK("as played: the order the keys came down (7 2 5)", ok);
            key_up(PAGE_NOTE0 + 2u);
            run(72, 73); run(84, 85);
            CK("a key let go leaves the order (7 5 7 5)", last_member(6) == 7 && last_member(7) == 5);
        }
        reset_rh();
        set.rhythm.mode = RH_ARP; set.rhythm.range = 2; rr_apply();
        key_down(PAGE_NOTE0 + 1u); key_down(PAGE_NOTE0 + 4u);
        {
            int ok = 1;
            static const int32_t want[8] = {1, 4, 3, 6, 1, 4, 3, 6};
            for (k = 0; k < 8u; k++) { run(k * 12u, k * 12u + 1u); if (last_member(k) != want[k]) ok = 0; }
            CK("a range of two: every held ring, then the rings two places up the list (1 4 3 6)", ok);
        }
        reset_rh();
        set.rhythm.mode = RH_ARP; set.rhythm.range = 4; rr_apply();
        key_down(PAGE_NOTE0 + 9u);
        {
            int32_t got[6];
            for (k = 0; k < 6u; k++) { run(k * 12u, k * 12u + 1u); got[k] = last_member(k); }
            CK("a range past the top of the list leaves those rings out (9 and 11 only)", got[0] == 9 && got[1] == 11 && got[2] == 9 && got[3] == 11 && got[4] == 9, "%d %d %d %d %d", got[0], got[1], got[2], got[3], got[4]);
        }
        reset_rh();
        set.rhythm.mode = RH_ARP; set.rhythm.pat = 4; rr_apply();
        key_down(PAGE_NOTE0 + 1u); key_down(PAGE_NOTE0 + 3u); key_down(PAGE_NOTE0 + 8u);
        {
            uint32_t cnt[12] = {0}, bad = 0;
            for (k = 0; k < 600u; k++) { int32_t m; run(k * 12u, k * 12u + 1u); m = last_member(k); if (m < 0 || (m != 1 && m != 3 && m != 8)) bad++; else cnt[m]++; }
            CK("by chance: only the held rings, each about a third of the time", !bad && cnt[1] > 140u && cnt[3] > 140u && cnt[8] > 140u, "%u %u %u", cnt[1], cnt[3], cnt[8]);
        }
        reset_rh();                                             /* the keys come up: the pool empties and the count starts again */
        set.rhythm.mode = RH_ARP; rr_apply();
        key_down(PAGE_NOTE0 + 1u); key_down(PAGE_NOTE0 + 3u);
        run(0, 1u); run(12, 13u);
        keys_clear();
        run(24, 25u);
        CK("every key up: nothing is struck and the count is back to 0", rr_k == 0u && last_member(2) == -1);
        key_down(PAGE_NOTE0 + 1u); key_down(PAGE_NOTE0 + 3u);
        run(36, 37u);
        CK("pressed again, the arpeggio starts at its lowest", last_member(3) == 1);
        reset_rh();                                             /* whole keyboard: a key past the set's end plays on */
        set.rhythm.mode = RH_ARP; rr_apply();
        key_down(PAGE_NOTE0 + 14u);
        run(0, 1u);
        CK("whole keyboard: key 14 of a set of 12 is member 2", last_member(0) == 2);
        set.hands.fill = 0; rr_k = 0;
        run(12, 13u);
        CK("with the keyboard as the set's own, a key past the end has no ring: the arpeggio is silent", last_member(1) == -1);
        set.hands.fill = 1;
        reset_rh();                                             /* velocity */
        set.rhythm.mode = RH_ARP; rr_apply();
        key_down(PAGE_NOTE0 + 1u);
        rr_vel = 40u; run(0, 1u); { uint32_t soft = amp0(RR_TAG_SET + list.m[1].ring + 1u); silence(); key_down(PAGE_NOTE0 + 1u); rr_vel = 120u; run(0, 1u);
            CK("the arpeggio takes the last key's velocity", amp0(RR_TAG_SET + list.m[1].ring + 1u) > soft, "%u vs %u", soft, amp0(RR_TAG_SET + list.m[1].ring + 1u)); }
        rr_vel = 100u;
    }

    printf("the free mode: pitch in semitones\n");
    {
        uint32_t ring, k;
        reset_rh();
        set.voice.mode = 1; set.voice.oct = 3;
        ring = by_pitch[set.voice.ring_i % RS_NRINGS];
        set.rhythm.mode = RH_STEPS; rr_apply();
        run(0, 1u); run(12, 13u);
        {
            int32_t s0 = vc_semis(PAGE_NOTE0, 3u), s1 = s0 + 2;
            CK("steps: the first key's pitch and the pattern's places are semitones", with_tag(RR_TAG_FREE + (((uint32_t)s0 + 512u) & 0x3FFu)) == 1u
               && with_tag(RR_TAG_FREE + (((uint32_t)s1 + 512u) & 0x3FFu)) == 1u && step0(RR_TAG_FREE + (((uint32_t)s1 + 512u) & 0x3FFu)) == ref_step(ring, vc_ratio_q16(s1)));
        }
        key_down(PAGE_NOTE0 + 7u);
        silence();
        run(0, 1u);
        CK("a key held transposes it by that many semitones", with_tag(RR_TAG_FREE + (((uint32_t)vc_semis(PAGE_NOTE0 + 7u, 3u) + 512u) & 0x3FFu)) == 1u);
        reset_rh();
        set.voice.mode = 1; set.voice.oct = 3;
        set.rhythm.mode = RH_ARP; set.rhythm.range = 3; rr_apply();
        key_down(PAGE_NOTE0 + 0u); key_down(PAGE_NOTE0 + 4u);
        {
            int ok = 1;
            static const uint32_t note[6] = {0, 4, 0, 4, 0, 4}, lv[6] = {0, 0, 1, 1, 2, 2};
            for (k = 0; k < 6u; k++) {
                int32_t semis = vc_semis(PAGE_NOTE0 + note[k], 3u) + 12 * (int32_t)lv[k];
                silence(); keys_clear(); key_down(PAGE_NOTE0 + 0u); key_down(PAGE_NOTE0 + 4u); rr_k = k;
                run(0, 1u);
                if (!with_tag(RR_TAG_FREE + (((uint32_t)semis + 512u) & 0x3FFu))) ok = 0;
            }
            CK("arpeggio, a range of three: the held notes, then an octave up, then two octaves", ok);
        }
    }


    printf("SHAPE: Euclid, chance, the accent that counts, rolls\n");
    {
        uint32_t st, n, w0, lvl, seed_ok = 1, c;
        reset_rh();
        set.rhythm.mode = RH_STEPS; set.rhythm.rate = 1; rr_apply();
        CK("no roll marked: one strike a step (the interrupt does not queue the extra ones)", rr_n == 1u);
        set.rx.hits = 3; rr_apply();
        for (st = 0, n = 0, c = 0; st < 8u; st++) {
            silence(); rr_apply();
            run(st * 12u, st * 12u + 1u);
            if (rr_ok[st & 7u]) { n++; c |= 1u << st; }
        }
        CK("Euclid 3 hits over 8 steps: steps 0, 3 and 6 sound, the others are rests", n == 3u && c == ((1u << 0) | (1u << 3) | (1u << 6)), "mask %02x", c);
        reset_rh(); set.rhythm.mode = RH_STEPS; set.rx.hits = 3; set.rx.spin = 1; rr_apply();
        for (st = 0, c = 0; st < 8u; st++) { silence(); run(st * 12u, st * 12u + 1u); if (rr_ok[st & 7u]) c |= 1u << st; }
        CK("spun by one: steps 1, 4 and 7", c == ((1u << 1) | (1u << 4) | (1u << 7)), "mask %02x", c);
        reset_rh(); set.rhythm.mode = RH_STEPS; set.rhythm.len = 5; set.rx.hits = 2; rr_apply();
        for (st = 0, n = 0; st < 5u; st++) { silence(); run(st * 12u, st * 12u + 1u); n += rr_ok[st & 7u]; }
        CK("Euclid follows the pattern's length: 2 hits over 5", n == 2u);
        reset_rh(); set.rhythm.mode = RH_STEPS; set.rhythm.step[1] = (uint8_t)rh_step_make(0u, 0u, 2u); rr_apply();
        silence(); run(12, 13);
        CK("no Euclid: a rest drawn on the pattern is still a rest", rr_ok[1] == 0u && last_member(1) == -1);
        set.rx.hits = 8; rr_apply();
        silence(); run(24, 25);
        silence(); run(12, 13);
        CK("Euclid on (all 8 hits) sounds the drawn rest too, at the place that was drawn", rr_ok[1] == 1u && last_member(1) == 2);

        reset_rh(); set.rhythm.mode = RH_STEPS; set.rhythm.len = 1; set.rhythm.rate = 0; rr_apply();   /* a quarter, one step: the dice, 400 times */
        for (lvl = 1; lvl <= 3u; lvl++) {
            uint32_t sounded = 0;
            set.rx.cr[0] = (uint8_t)lvl; rr_apply(); rr_rng = 0x1234567u + lvl;
            for (st = 0; st < 400u; st++) { run(st * 24u, st * 24u + 1u); sounded += rr_ok[st & 7u]; if ((st & 31u) == 31u) silence(); }
            CK("chance level 1..3 sounds about 75, 50, 25 percent of 400 steps", sounded * 100u / 400u + 6u >= RX_PCT[lvl] && sounded * 100u / 400u <= RX_PCT[lvl] + 6u, "level %u: %u of 400", lvl, sounded);
            if (lvl == 3u && sounded == 0u) seed_ok = 0;
        }
        CK("(the dice did not stick)", seed_ok);

        reset_rh(); set.rhythm.mode = RH_STEPS; set.rhythm.rate = 1; set.rx.every = 3;
        for (i = 0; i < 8u; i++) set.rhythm.step[i] = (uint8_t)rh_step_make(1u, 0u, 0u);
        rr_apply();
        {
            uint32_t a3, a4, a6, a7;
            silence(); run(36, 37); a3 = amp0(RR_TAG_SET + list.m[0].ring + 1u);     /* step 3: every 3rd */
            silence(); run(48, 49); a4 = amp0(RR_TAG_SET + list.m[0].ring + 1u);
            silence(); run(72, 73); a6 = amp0(RR_TAG_SET + list.m[0].ring + 1u);
            silence(); run(84, 85); a7 = amp0(RR_TAG_SET + list.m[0].ring + 1u);
            CK("every 3: steps 3 and 6 are struck harder than 4 and 7, with no accent drawn", a3 > a4 && a6 > a7 && a3 == a6 && a4 == a7, "%u %u %u %u", a3, a4, a6, a7);
        }

        reset_rh(); set.rhythm.mode = RH_STEPS; set.rhythm.rate = 0; set.rhythm.len = 1; rr_apply();   /* a quarter: 24 ticks a step */
        silence(); w0 = rs_qw; run(0, 24u);
        CK("a step that does not roll: one strike in its 24 ticks", rs_qw - w0 == 1u, "%u", rs_qw - w0);
        set.rx.cr[0] = RX_ROLLF; set.rx.roll = 1; rr_apply();
        CK("a step marked to roll: the interrupt now queues the extra strikes (three)", rr_n == 3u);
        silence(); rr_apply(); w0 = rs_qw; run(0, 24u);
        CK("it strikes three times inside its own 24 ticks", rs_qw - w0 == 3u, "%u", rs_qw - w0);
        set.rx.roll = 2; rr_apply();
        silence(); rr_apply(); w0 = rs_qw; run(0, 24u);
        CK("a roll of four", rs_qw - w0 == 4u, "%u", rs_qw - w0);
        set.rx.roll = 0; rr_apply();
        silence(); rr_apply(); w0 = rs_qw; run(0, 24u);
        CK("a roll of two", rs_qw - w0 == 2u, "%u", rs_qw - w0);
        {
            uint32_t am, as;
            set.rx.roll = 1; rr_apply(); silence(); rr_apply();
            run(0, 1u); am = amp0(RR_TAG_SET + list.m[0].ring + 1u);
            run(1, 9u); as = amp0(RR_TAG_SET + list.m[0].ring + 1u);
            CK("the strikes after the first are softer", as < am, "%u then %u", am, as);
        }
        set.rx.cr[0] = 0; rr_apply(); silence(); rr_apply();
        CK("the roll mark removed: the interrupt queues one strike again", rr_n == 1u);

        reset_rh(); set.rhythm.mode = RH_STEPS; set.rhythm.rate = 1; set.rx.hits = 1;       /* a roll only follows a step that sounded */
        for (i = 0; i < 8u; i++) set.rx.cr[i] = RX_ROLLF;
        set.rx.roll = 0; rr_apply();
        silence(); rr_apply(); w0 = rs_qw; run(0, 96u);
        CK("Euclid with 1 hit, every step marked to roll two: the one step strikes twice, the rests none", rs_qw - w0 == 2u, "%u", rs_qw - w0);

        reset_rh(); set.rhythm.mode = RH_STEPS; set.rhythm.rate = 0; set.rhythm.len = 1; set.rx.cr[0] = (uint8_t)(RX_ROLLF | 3u); set.rx.roll = 1; rr_rng = 99u; rr_apply();
        {
            uint32_t bad = 0, all = 0, none = 0;
            for (st = 0; st < 300u; st++) {
                uint32_t a = rs_qw;
                run(st * 24u, st * 24u + 24u);
                a = rs_qw - a;
                if (a == 3u) all++; else if (a == 0u) none++; else bad++;
                if ((st & 15u) == 15u) silence();
            }
            CK("a rolling step with a chance of one in four: all three strikes or none (the dice are thrown once)", !bad && all > 40u && all < 110u && all + none == 300u, "%u all, %u none, %u odd", all, none, bad);
        }

        reset_rh(); set.rhythm.mode = RH_STEPS; set.rhythm.rate = 0; set.rhythm.len = 2; set.rhythm.gate = 8; set.rx.cr[0] = RX_ROLLF; set.rx.roll = 0; rr_apply();
        {
            uint32_t tg = RR_TAG_SET + list.m[0].ring + 1u;
            silence(); rr_apply();
            run(0, 12u);
            CK("a rolling step, full gate, two strikes: the first still rings until the second", held_with_tag(tg) == 1u && released_with_tag(tg) == 0u);
            run(12, 13u);
            CK("... on tick 12 it is let go and struck again (one held)", held_with_tag(tg) == 1u);
            run(13, 25u);
            CK("... the second strike is let go on tick 24, when the next step strikes (the step's own let-go, also on 24, was dropped for it)", released_with_tag(tg) >= 1u);
        }
        reset_rh(); set.rhythm.mode = RH_STEPS; set.rhythm.rate = 1; set.rhythm.gate = 4; set.rx.cr[1] = RX_ROLLF; rr_apply();
        {
            uint32_t tg0 = RR_TAG_SET + list.m[0].ring + 1u;
            silence(); rr_apply();
            run(0, 7u);
            CK("a step that does not roll, next to one that does, keeps its gate (step 0 let go at tick 6)", released_with_tag(tg0) == 1u && held_with_tag(tg0) == 0u);
        }
        reset_rh(); set.rhythm.mode = RH_ARP; set.rx.cr[0] = RX_ROLLF; rr_apply();
        CK("in the arpeggio no step rolls (the arpeggio has none)", rr_n == 1u && !rr_rolls(0));
    }

    printf("writing steps with the keys\n");
    {
        reset_rh();
        rr_cur = 2; rr_write = 0;
        CK("WRITE off: a key writes nothing", rr_write_key(PAGE_NOTE0 + 7u) == 0u && !rr_edited);
        rr_write = 1;
        CK("WRITE on: a key writes the step under the cursor, the place its number in the bank", rr_write_key(PAGE_NOTE0 + 7u) == 1u && rh_step_val(set.rhythm.step[2]) == 7u && rh_step_on(set.rhythm.step[2]) && rr_edited);
        CK("and the cursor moves on", rr_cur == 3u);
        rh_step_accent(&set.rhythm, 3); (void)rr_write_key(PAGE_NOTE0 + 26u);
        CK("a high key is clipped to 24, the accent stays", rh_step_val(set.rhythm.step[3]) == 24u && rh_step_acc(set.rhythm.step[3]));
        rr_cur = 7; (void)rr_write_key(PAGE_NOTE0);
        CK("at the end of the pattern the cursor comes back to the start", rr_cur == 0u);
        set.rhythm.step[4] = (uint8_t)rh_step_make(0u, 0u, 3u); rr_cur = 4; (void)rr_write_key(PAGE_NOTE0 + 1u);
        CK("writing a rest makes it sound again", rh_step_on(set.rhythm.step[4]) && rh_step_val(set.rhythm.step[4]) == 1u);
        rr_cur = 12; (void)rr_write_key(PAGE_NOTE0 + 2u);
        CK("a cursor past the length steps on without leaving the 16", rr_cur == 13u);
        rh_check(&set.rhythm);
        CK("what the keys wrote is a good setting", set.rhythm.mode == RH_OFF && rh_step_val(set.rhythm.step[2]) == 7u);
        reset_rh();
        set.rhythm.mode = RH_STEPS; rr_apply();
        key_down(PAGE_NOTE0 + 9u); rr_write = 1;
        run(0, 1u);
        CK("WRITE ignores the keys held as the base", last_member(0) == 0);
        rr_write = 0;
    }

    printf("stopping\n");
    {
        reset_rh();
        set.rhythm.mode = RH_STEPS; set.rhythm.gate = 8; rr_apply();
        run(0, 20u);
        rr_release_all();
        blocks(3);
        CK("release all: every ring the gates had still to let go is let go", live_voices() > 0u && held_with_tag(RR_TAG_SET + list.m[0].ring + 1u) == 0u && held_with_tag(RR_TAG_SET + list.m[2].ring + 1u) == 0u);
        for (i = 0; i < 8u; i++) if (rr_tag[i]) break;
        CK("and it forgets them", i == 8u);
        run(40, 50u);
        rr_reset();
        CK("reset: the queue, the tags and the count are cleared", rr_qr == rr_qw && rr_k == 0u && !rr_write && rr_tag[0] == 0u);
    }

    printf("\n%u passed, %u failed\n", passes, fails);
    return fails ? 1 : 0;
}
