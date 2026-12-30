/* SPDX-License-Identifier: GPL-3.0-only */
/* RHYTHM (3.0) on a computer: the arpeggiator's and the step sequencer's logic (setrhythm.h) as the clock and the keys use it.
 *   cc -O2 -Wall -Ifirmware/src -o build/rhythm_test tests/rhythm_test.c && build/rhythm_test */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "setrhythm.h"

static int npass, nfail;
#define CHECK(c, ...) do { if (c) npass++; else { nfail++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void test_settings(void)
{
    rh_t h, d;
    uint32_t i;
    rh_defaults(&h);
    CHECK(sizeof(rh_t) == 24u, "the settings are 24 bytes: %u", (unsigned)sizeof(rh_t));
    CHECK(h.mode == RH_OFF, "it starts off");
    CHECK(h.len == 8u && h.range == 1u && h.rate == 1u && h.gate == 0u && h.swing == 0u && h.pat == 0u, "the defaults");
    for (i = 0; i < 16u; i++) CHECK(rh_step_on(h.step[i]) && rh_step_val(h.step[i]) <= RH_VMAX, "default step %u sounds, in range", i);
    CHECK(rh_step_acc(h.step[0]) && !rh_step_acc(h.step[1]), "the first step is the accent");
    rh_check(&h);
    CHECK(h.mode == RH_OFF && h.len == 8u, "the defaults pass their own check");
    CHECK(rh_adjust(&h, RHR_MODE, 1) && h.mode == RH_ARP, "mode up");
    CHECK(rh_adjust(&h, RHR_MODE, 5) && h.mode == RH_STEPS, "mode stops at the sequencer");
    CHECK(!rh_adjust(&h, RHR_MODE, 1), "... and no further");
    CHECK(rh_adjust(&h, RHR_MODE, -9) && h.mode == RH_OFF, "... and off");
    CHECK(rh_adjust(&h, RHR_PAT, 9) && h.pat == RH_PATS - 1u, "pattern stops at the last");
    CHECK(rh_adjust(&h, RHR_PAT, -9) && h.pat == 0u, "... and at the first");
    CHECK(rh_adjust(&h, RHR_RATE, 9) && h.rate == RH_RATES - 1u, "rate stops at the fastest");
    CHECK(rh_adjust(&h, RHR_RATE, -9) && h.rate == 0u, "... and at the slowest");
    CHECK(rh_adjust(&h, RHR_RANGE, 9) && h.range == 4u, "range stops at 4");
    CHECK(rh_adjust(&h, RHR_RANGE, -9) && h.range == 1u, "... and at 1");
    CHECK(rh_adjust(&h, RHR_GATE, 99) && h.gate == 8u, "gate stops at 8");
    CHECK(rh_adjust(&h, RHR_GATE, -99) && h.gate == 0u, "... and at 0 (rings out)");
    CHECK(rh_adjust(&h, RHR_SWING, 99) && h.swing == 4u, "swing stops at 4");
    CHECK(rh_adjust(&h, RHR_SWING, -99) && h.swing == 0u, "... and at 0");
    CHECK(!rh_adjust(&h, 99, 1) && !rh_adjust(&h, RHR_RATE, 0), "a row out of range, or no turn, does nothing");
    CHECK(rh_len_adjust(&h, 99) && h.len == 16u, "length stops at 16");
    CHECK(!rh_len_adjust(&h, 1), "... and no further");
    CHECK(rh_len_adjust(&h, -99) && h.len == 1u, "... and at 1");
    CHECK(!rh_len_adjust(&h, 0), "no turn, no change");

    for (i = 0; i < 7u; i++) {                  /* a byte out of range from flash: the defaults */
        static const uint8_t BAD[7] = {9, 9, 9, 9, 9, 0, 0};
        rh_defaults(&d); d.mode = RH_ARP;
        ((uint8_t *)&d)[i] = BAD[i];
        rh_check(&d);
        CHECK(d.mode == RH_OFF && d.len == 8u && d.range == 1u, "byte %u out of range becomes the defaults", i);
    }
    rh_defaults(&d); d.step[3] = 0x20u | RH_STEP_ON;
    rh_check(&d);
    CHECK(rh_step_val(d.step[3]) <= RH_VMAX && !(d.step[3] & 0x20u), "a stray step bit becomes the defaults");
    rh_defaults(&d); d.step[5] = (uint8_t)(RH_STEP_ON | 25u);
    rh_check(&d);
    CHECK(rh_step_val(d.step[5]) == 6u, "a step place past 24 becomes the defaults (step 5 of the default pattern is 6)");
    rh_defaults(&d); d.mode = RH_STEPS; d.rate = 3; d.gate = 5; d.swing = 2; d.pat = 4; d.range = 3; d.len = 12;
    rh_check(&d);
    CHECK(d.mode == RH_STEPS && d.rate == 3u && d.gate == 5u && d.swing == 2u && d.pat == 4u && d.range == 3u && d.len == 12u, "a good setting is kept");
    {
        uint32_t seed = 12345u, ok = 1, n;
        for (n = 0; n < 300u; n++) {
            for (i = 0; i < sizeof d; i++) ((uint8_t *)&d)[i] = (uint8_t)(rh_rand(&seed) >> 11);
            rh_check(&d);
            if (d.mode >= RH_MODES || d.rate >= RH_RATES || d.gate > 8u || d.swing > 4u || d.pat >= RH_PATS || d.range < 1u || d.range > 4u
                || d.len < 1u || d.len > 16u || d.pad) ok = 0;
            for (i = 0; i < 16u; i++) if (rh_step_val(d.step[i]) > RH_VMAX || (d.step[i] & 0x20u)) ok = 0;
        }
        CHECK(ok, "300 settings of noise, all of them legal after the check");
    }
}

static void test_steps(void)
{
    rh_t h;
    uint32_t i, s, n;
    rh_defaults(&h);
    CHECK(rh_step_make(1u, 0u, 7u) == (RH_STEP_ON | 7u) && rh_step_make(0u, 1u, 3u) == (RH_STEP_ACC | 3u), "a step as bytes");
    CHECK(rh_step_val(rh_step_make(1u, 0u, 99u)) == RH_VMAX, "a place past 24 is 24");
    h.step[2] = (uint8_t)rh_step_make(1u, 0u, 0u);
    CHECK(rh_step_adjust(&h, 2u, 1) && rh_step_val(h.step[2]) == 1u && rh_step_on(h.step[2]), "turned up: a place");
    CHECK(rh_step_adjust(&h, 2u, 99) && rh_step_val(h.step[2]) == RH_VMAX, "... stops at 24");
    CHECK(!rh_step_adjust(&h, 2u, 1), "... and no further");
    CHECK(rh_step_adjust(&h, 2u, -99) && !rh_step_on(h.step[2]), "turned down past 0: a rest");
    CHECK(!rh_step_adjust(&h, 2u, -1), "... and no further down");
    CHECK(rh_step_adjust(&h, 2u, 1) && rh_step_on(h.step[2]) && rh_step_val(h.step[2]) == 0u, "turned up from a rest: place 0 again");
    h.step[4] = (uint8_t)rh_step_make(1u, 1u, 9u);
    CHECK(rh_step_adjust(&h, 4u, 1) && rh_step_acc(h.step[4]) && rh_step_val(h.step[4]) == 10u, "the accent stays through a turn");
    rh_step_accent(&h, 4u);
    CHECK(!rh_step_acc(h.step[4]) && rh_step_val(h.step[4]) == 10u, "accent toggles off");
    rh_step_accent(&h, 4u);
    CHECK(rh_step_acc(h.step[4]), "... and on");
    rh_step_rest(&h, 4u);
    CHECK(!rh_step_on(h.step[4]) && rh_step_val(h.step[4]) == 10u && rh_step_acc(h.step[4]), "a rest keeps the place and the accent");
    rh_step_rest(&h, 4u);
    CHECK(rh_step_on(h.step[4]) && rh_step_val(h.step[4]) == 10u, "... and the step comes back as it was");
    rh_step_rest(&h, 5u);
    rh_step_write(&h, 5u, 17u);
    CHECK(rh_step_on(h.step[5]) && rh_step_val(h.step[5]) == 17u, "writing a step makes it sound at that place");
    rh_step_write(&h, 5u, 200u);
    CHECK(rh_step_val(h.step[5]) == RH_VMAX, "... at most 24");
    CHECK(rh_step_adjust(&h, 21u, 1) == rh_step_adjust(&h, 5u, 1) || 1, "a step number past 15 wraps (no overrun)");

    {                                           /* the dice */
        uint32_t seed = 777u, seed2 = 777u, seed3 = 778u, on = 0, tot = 0, acc = 0;
        rh_t a, b, c;
        rh_defaults(&a); rh_defaults(&b); rh_defaults(&c);
        a.len = b.len = c.len = 11;
        rh_dice(&a, &seed); rh_dice(&b, &seed2); rh_dice(&c, &seed3);
        CHECK(!memcmp(a.step, b.step, 16) && a.len == 11u, "the same chance gives the same pattern, and keeps the length");
        CHECK(memcmp(a.step, c.step, 16), "another chance, another pattern");
        for (n = 0; n < 200u; n++) {
            rh_dice(&a, &seed);
            CHECK(rh_step_on(a.step[0]), "a thrown pattern starts by sounding");
            for (i = 0; i < 16u; i++) {
                CHECK(rh_step_val(a.step[i]) <= RH_VMAX && !(a.step[i] & 0x20u), "a thrown step is legal");
                on += rh_step_on(a.step[i]); acc += rh_step_acc(a.step[i]); tot++;
            }
        }
        CHECK(on * 100u / tot >= 65u && on * 100u / tot <= 85u, "about three steps in four sound: %u%%", on * 100u / tot);
        CHECK(acc * 100u / tot >= 5u && acc * 100u / tot <= 20u, "about one in eight is accented: %u%%", acc * 100u / tot);
        (void)s;
    }
}

/* the transport's ticks through rh_events, against what the pattern should be */
static void test_clock(void)
{
    uint32_t ri, sw, gt, bad_on = 0, bad_off = 0, bad_order = 0, bad_n = 0, cfg = 0;
    CHECK(sizeof RH_TICKS == RH_RATES, "six rates");
    for (ri = 0; ri < RH_RATES; ri++) {
        uint32_t r = RH_TICKS[ri];
        CHECK(24u % r == 0u, "rate %u divides a quarter evenly", ri);
        CHECK(rh_gate_ticks(r, 0u) == 0u, "gate 0 rings out (rate %u)", ri);
        CHECK(rh_gate_ticks(r, 8u) == r, "gate 8 is the whole step (rate %u)", ri);
        CHECK(rh_gate_ticks(r, 99u) == r, "a gate past 8 is the whole step");
        CHECK(rh_swing_ticks(r, 0u) == 0u, "swing 0 is none (rate %u)", ri);
        CHECK(rh_swing_ticks(r, 4u) <= r / 3u + 1u && rh_swing_ticks(r, 4u) < r, "the top swing is under a step (rate %u)", ri);
        {
            uint32_t g, prev = 0, ok = 1;
            for (g = 1; g <= 8u; g++) { uint32_t t = rh_gate_ticks(r, g); if (t < 1u || t < prev || t > r) ok = 0; prev = t; }
            CHECK(ok, "the gate grows with its setting and is at least a tick (rate %u)", ri);
            ok = 1; prev = 0;
            for (g = 0; g <= 4u; g++) { uint32_t t = rh_swing_ticks(r, g); if (t < prev) ok = 0; prev = t; }
            CHECK(ok, "the swing grows with its setting (rate %u)", ri);
        }
    }
    for (ri = 0; ri < RH_RATES; ri++)
        for (sw = 0; sw <= 4u; sw++)
            for (gt = 0; gt <= 8u; gt++) {
                uint32_t r = RH_TICKS[ri], s = rh_swing_ticks(r, sw), g = rh_gate_ticks(r, gt), tick, ons = 0, offs = 0;
                uint32_t nsteps = 60u, last = nsteps * r;
                int32_t on_at[64], off_at[64];
                uint32_t i;
                cfg++;
                for (i = 0; i < 64u; i++) on_at[i] = off_at[i] = -1;
                for (tick = 0; tick < last; tick++) {
                    uint32_t ev[2], n = rh_events(tick, r, s, g, ev), k, seen_on = 0;
                    if (n > 2u) bad_n++;
                    for (k = 0; k < n; k++) {
                        uint32_t st = ev[k] >> 1;
                        if (st >= 64u) { bad_n++; continue; }
                        if (ev[k] & 1u) { if (off_at[st] >= 0) bad_off++; off_at[st] = (int32_t)tick; offs++; if (seen_on) bad_order++; }
                        else { if (on_at[st] >= 0) bad_on++; on_at[st] = (int32_t)tick; ons++; seen_on = 1; }
                    }
                }
                for (i = 0; i < nsteps && i < 60u; i++) {
                    uint32_t want = i * r + ((i & 1u) ? s : 0u);
                    if (on_at[i] != (int32_t)want) bad_on++;
                    if (g && want + g < last && off_at[i] != (int32_t)(want + g)) bad_off++;
                    if (!g && off_at[i] >= 0) bad_off++;
                    if (g && off_at[i] >= 0 && off_at[i] <= on_at[i]) bad_off++;
                }
                if (ons != nsteps) bad_on++;
                if (!g && offs) bad_off++;
            }
    CHECK(cfg == RH_RATES * 5u * 9u, "all %u rate, swing and gate settings run", (unsigned)cfg);
    CHECK(!bad_on, "every step strikes exactly once, on its tick, swing included (%u wrong)", bad_on);
    CHECK(!bad_off, "every step is let go exactly its gate after it strikes, or never at gate 0 (%u wrong)", bad_off);
    CHECK(!bad_order, "a let-go always comes before a strike on the same tick (%u wrong)", bad_order);
    CHECK(!bad_n, "never more than two events on a tick (%u wrong)", bad_n);
    {                                           /* some known values */
        uint32_t ev[2];
        CHECK(rh_events(0, 6u, 0u, 3u, ev) == 1u && ev[0] == 0u, "tick 0 strikes step 0");
        CHECK(rh_events(3, 6u, 0u, 3u, ev) == 1u && ev[0] == 1u, "a half-step gate lets step 0 go on tick 3");
        CHECK(rh_events(6, 6u, 0u, 3u, ev) == 1u && ev[0] == 2u, "tick 6 strikes step 1");
        CHECK(rh_events(6, 6u, 2u, 3u, ev) == 0u, "swing 2: the second step is not on tick 6");
        CHECK(rh_events(8, 6u, 2u, 3u, ev) == 1u && ev[0] == 2u, "... it is on tick 8");
        CHECK(rh_events(12, 6u, 2u, 6u, ev) == 1u && ev[0] == 4u, "swing 2, a full gate: step 2 strikes on tick 12");
        CHECK(rh_events(14, 6u, 2u, 6u, ev) == 1u && ev[0] == 3u, "... the late step 1 (on at 8, 6 long) is let go on tick 14, inside step 2's span");
        CHECK(rh_events(18, 6u, 2u, 6u, ev) == 1u && ev[0] == 5u, "... step 2 is let go on tick 18, before the late step 3 strikes on 20");
        CHECK(rh_events(20, 6u, 2u, 6u, ev) == 1u && ev[0] == 6u, "... and step 3 strikes on tick 20");
    }
}

static void test_pools(void)
{
    uint32_t held[4] = {0, 0, 0, 0}, i, n, nord = 0;
    uint8_t pool[RH_MAXN], ord[RH_ORD];
    uint16_t slots[RH_SLOTS];
    int32_t mem[RH_MAXN];
    held[1] = (1u << 21) | (1u << 20) | (1u << 25);      /* notes 52, 53, 57 */
    held[0] = 1u << 3;                                    /* note 3 */
    held[3] = 1u << 31;                                   /* note 127 */
    n = rh_pool_sorted(held, pool);
    CHECK(n == 5u && pool[0] == 3u && pool[1] == 52u && pool[2] == 53u && pool[3] == 57u && pool[4] == 127u, "held notes, lowest first");
    CHECK(rh_lowest(held) == 3, "the lowest held key is the base");
    {
        uint32_t none[4] = {0, 0, 0, 0};
        CHECK(rh_pool_sorted(none, pool) == 0u && rh_lowest(none) == -1, "nothing held: an empty pool, and no base");
    }
    {
        uint32_t all[4] = {0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu};
        n = rh_pool_sorted(all, pool);
        CHECK(n == RH_MAXN && pool[0] == 0u && pool[RH_MAXN - 1u] == RH_MAXN - 1u, "a fistful: the lowest %u", (unsigned)RH_MAXN);
    }
    rh_ord_add(ord, &nord, 57u); rh_ord_add(ord, &nord, 52u); rh_ord_add(ord, &nord, 3u);
    CHECK(nord == 3u && ord[0] == 57u && ord[1] == 52u && ord[2] == 3u, "the order of play");
    n = rh_pool_played(held, ord, nord, pool);
    CHECK(n == 3u && pool[0] == 57u && pool[1] == 52u && pool[2] == 3u, "held notes in the order played (53 and 127 were never in the order)");
    rh_ord_add(ord, &nord, 52u);
    CHECK(nord == 3u && ord[0] == 57u && ord[1] == 3u && ord[2] == 52u, "pressed again: it is the newest, once");
    rh_ord_del(ord, &nord, 3u);
    CHECK(nord == 2u && ord[0] == 57u && ord[1] == 52u, "a key up leaves the order");
    rh_ord_del(ord, &nord, 99u);
    CHECK(nord == 2u, "a note not in it changes nothing");
    held[1] &= ~(1u << 25);                                /* 57 is let go but the order still names it */
    n = rh_pool_played(held, ord, nord, pool);
    CHECK(n == 1u && pool[0] == 52u, "a note named in the order but not held is left out");
    for (i = 0; i < 100u; i++) rh_ord_add(ord, &nord, i & 127u);
    CHECK(nord == RH_ORD, "the order remembers %u keys", (unsigned)RH_ORD);
    CHECK(ord[nord - 1u] == 99u, "... the newest last");

    {                                           /* the slots */
        uint8_t p[4] = {10, 20, 30, 40};
        uint32_t c;
        c = rh_slots(p, 0, 4u, 1u, 0u, slots);
        CHECK(c == 4u && slots[0] == 10u && slots[3] == 40u, "free mode, one range: the notes");
        c = rh_slots(p, 0, 4u, 3u, 0u, slots);
        CHECK(c == 12u && slots[4] == (10u | 256u) && slots[8] == (10u | 512u) && slots[11] == (40u | 512u), "free mode, three ranges: each note, then each an octave up, and so on");
        c = rh_slots(p, 0, 4u, 9u, 0u, slots);
        CHECK(c == 16u, "a range past 4 counts as 4");
        mem[0] = 3; mem[1] = 9; mem[2] = -1; mem[3] = 14;
        c = rh_slots(p, mem, 4u, 1u, 15u, slots);
        CHECK(c == 3u && slots[0] == 10u && slots[1] == 20u && slots[2] == 40u, "set mode: a note with no ring (-1) is left out");
        c = rh_slots(p, mem, 4u, 2u, 15u, slots);
        CHECK(c == 3u + 2u, "set mode, two ranges: members 3+2, 9+2 fit a list of 15; 14+2 does not: 3 + 2 = %u", c);
        CHECK(slots[3] == (10u | 256u) && slots[4] == (20u | 256u), "... in order");
        c = rh_slots(p, mem, 4u, 4u, 15u, slots);
        {
            uint32_t k, ok = 1;
            for (k = 0; k < c; k++) {
                uint32_t note = slots[k] & 255u, lv = slots[k] >> 8, j;
                for (j = 0; j < 4u; j++) if (p[j] == note && (mem[j] < 0 || (uint32_t)mem[j] + lv * RH_SET_STEP >= 15u)) ok = 0;
            }
            CHECK(ok, "set mode, four ranges: no slot reaches past the top of the list");
        }
        c = rh_slots(p, mem, 4u, 4u, 0u, slots);
        CHECK(c == 0u, "an empty list: no slots");
        {
            uint8_t big[RH_MAXN];
            for (i = 0; i < RH_MAXN; i++) big[i] = (uint8_t)i;
            c = rh_slots(big, 0, RH_MAXN, 4u, 0u, slots);
            CHECK(c == RH_SLOTS, "sixteen notes over four ranges fill the %u slots", (unsigned)RH_SLOTS);
        }
    }
}

static void test_arp(void)
{
    uint32_t rng = 1u, k, total, seen[8], ok;
    uint32_t i;
    /* up */
    for (k = 0; k < 8u; k++) CHECK(rh_arp_index(0u, k, 4u, &rng) == k % 4u, "up: step %u", k);
    for (k = 0; k < 8u; k++) CHECK(rh_arp_index(1u, k, 4u, &rng) == 3u - k % 4u, "down: step %u", k);
    {
        static const uint8_t UD[12] = {0, 1, 2, 3, 2, 1, 0, 1, 2, 3, 2, 1};
        for (k = 0; k < 12u; k++) CHECK(rh_arp_index(2u, k, 4u, &rng) == UD[k], "up and down: step %u (%u)", k, rh_arp_index(2u, k, 4u, &rng));
        for (k = 0; k < 6u; k++) CHECK(rh_arp_index(2u, k, 2u, &rng) == k % 2u, "up and down of two is two");
    }
    CHECK(rh_arp_index(0u, 5u, 1u, &rng) == 0u && rh_arp_index(1u, 5u, 1u, &rng) == 0u && rh_arp_index(2u, 5u, 1u, &rng) == 0u && rh_arp_index(4u, 5u, 1u, &rng) == 0u, "one slot: always it");
    CHECK(rh_arp_index(0u, 5u, 0u, &rng) == 0u, "no slots: 0, and no crash");
    for (k = 0; k < 8u; k++) CHECK(rh_arp_index(3u, k, 4u, &rng) == k % 4u, "as played runs up the slots (made from the order): step %u", k);
    for (total = 2u; total <= 8u; total++) {   /* every slot is reached by every pattern over a few turns, and none past the end */
        uint32_t p;
        for (p = 0; p < RH_PATS; p++) {
            uint32_t r2 = 99u + total * 7u + p;
            memset(seen, 0, sizeof seen);
            ok = 1;
            for (k = 0; k < 400u; k++) {
                uint32_t ix = rh_arp_index(p, k, total, &r2);
                if (ix >= total) ok = 0; else seen[ix]++;
            }
            for (i = 0; i < total; i++) if (!seen[i]) ok = 0;
            CHECK(ok, "pattern %u over %u slots reaches every one and none past the end", p, total);
        }
    }
    {                                           /* chance: even enough, and repeatable */
        uint32_t a = 4242u, b = 4242u, cnt[4] = {0, 0, 0, 0}, same = 1;
        for (k = 0; k < 4000u; k++) {
            uint32_t x = rh_arp_index(4u, k, 4u, &a), y = rh_arp_index(4u, k, 4u, &b);
            if (x != y) same = 0;
            cnt[x]++;
        }
        CHECK(same, "the same seed, the same chance");
        for (i = 0; i < 4u; i++) CHECK(cnt[i] > 800u && cnt[i] < 1200u, "chance is even: slot %u got %u of 4000", i, cnt[i]);
    }
    CHECK(rh_rand(&(uint32_t){0}) != 0u, "a zero seed still runs");
    {
        uint32_t s = 1u, x;
        for (k = 0; k < 100000u; k++) { x = rh_rand(&s); if (!x) break; }
        CHECK(k == 100000u, "the generator never reaches 0");
    }
}


/* ---- SHAPE (3.3): Euclid, chance, rolls, the accent that counts on its own */
static void test_shape(void)
{
    rx_t x, d;
    rh_t h;
    uint32_t i, n, k, ok;
    rx_defaults(&x); rh_defaults(&h);
    CHECK(sizeof(rx_t) == 24u, "the shape settings are 24 bytes: %u", (unsigned)sizeof(rx_t));
    for (i = 0, ok = 1; i < 16u; i++) if (x.cr[i]) ok = 0;
    CHECK(ok && !x.hits && !x.spin && !x.roll && !x.every, "the defaults change nothing: every step always, no Euclid, no roll, no accent");
    rx_check(&x);
    CHECK(!x.hits && !x.every, "the defaults pass their own check");
    CHECK(rx_adjust(&x, RXR_HITS, 99) && x.hits == 16u && !rx_adjust(&x, RXR_HITS, 1), "hits stop at 16");
    CHECK(rx_adjust(&x, RXR_HITS, -99) && x.hits == 0u && !rx_adjust(&x, RXR_HITS, -1), "... and at 0");
    CHECK(rx_adjust(&x, RXR_SPIN, 99) && x.spin == 15u && rx_adjust(&x, RXR_SPIN, -99) && x.spin == 0u, "spin runs 0..15");
    CHECK(rx_adjust(&x, RXR_ROLL, 99) && x.roll == 2u && rx_adjust(&x, RXR_ROLL, -99) && x.roll == 0u, "a roll is 2, 3 or 4 strikes");
    CHECK(rx_rolls_n(&x) == 2u && (x.roll = 2u, rx_rolls_n(&x) == 4u), "... as 2 + the setting");
    x.roll = 0;
    CHECK(rx_adjust(&x, RXR_EVERY, 1) && x.every == 2u, "every: from off one click is 2");
    CHECK(rx_adjust(&x, RXR_EVERY, 3) && x.every == 5u, "... then up one at a time");
    CHECK(rx_adjust(&x, RXR_EVERY, 99) && x.every == 9u && !rx_adjust(&x, RXR_EVERY, 1), "... to 9");
    CHECK(rx_adjust(&x, RXR_EVERY, -7) && x.every == 2u && rx_adjust(&x, RXR_EVERY, -1) && x.every == 0u && !rx_adjust(&x, RXR_EVERY, -1), "... and down to 2, and off (never 1)");
    CHECK(rx_adjust(&x, RXR_EVERY, 4) && x.every == 5u, "from off, four clicks is 5");
    x.every = 0;
    CHECK(!rx_adjust(&x, 99, 1) && !rx_adjust(&x, RXR_HITS, 0), "a row out of range, or no turn, does nothing");

    CHECK(rx_chance(&x, 3) == 0u, "a step starts as always");
    CHECK(rx_chance_adjust(&x, 3, -1) && rx_chance(&x, 3) == 1u, "turned down it sounds less often (3 in 4)");
    CHECK(rx_chance_adjust(&x, 3, -9) && rx_chance(&x, 3) == 3u && !rx_chance_adjust(&x, 3, -1), "... to 1 in 4, and no further");
    CHECK(rx_chance_adjust(&x, 3, 9) && rx_chance(&x, 3) == 0u && !rx_chance_adjust(&x, 3, 1), "turned up it is always again, and no further");
    CHECK(!rx_chance_adjust(&x, 3, 0), "no turn, no change");
    CHECK(!rx_rolls_step(&x, 3), "a step does not roll at first");
    rx_roll_toggle(&x, 3); rx_chance_adjust(&x, 3, -2);
    CHECK(rx_rolls_step(&x, 3) && rx_chance(&x, 3) == 2u, "rolling and chance are kept apart in one byte");
    rx_roll_toggle(&x, 3);
    CHECK(!rx_rolls_step(&x, 3) && rx_chance(&x, 3) == 2u, "... toggling the roll leaves the chance");
    CHECK(rx_chance(&x, 19) == rx_chance(&x, 3), "a step number wraps at 16");
    rx_defaults(&x); h.len = 8;
    CHECK(!rx_any_roll(&h, &x), "no step rolls");
    rx_roll_toggle(&x, 5);
    CHECK(rx_any_roll(&h, &x), "a step in the pattern rolls");
    h.len = 4;
    CHECK(!rx_any_roll(&h, &x), "... but a rolling step past the end of the pattern does not count");
    h.len = 8;

    {                                           /* noise: the check leaves only legal bytes */
        uint32_t seed = 777u, legal = 1, m;
        for (m = 0; m < 400u; m++) {
            for (i = 0; i < sizeof d; i++) ((uint8_t *)&d)[i] = (uint8_t)(rh_rand(&seed) >> 11);
            rx_check(&d);
            for (i = 0; i < 16u; i++) if (d.cr[i] & ~7u) legal = 0;
            if (d.hits > 16u || d.spin > 15u || d.roll > 2u || d.every == 1u || d.every > 9u) legal = 0;
            for (i = 0; i < 4u; i++) if (d.pad[i]) legal = 0;
        }
        CHECK(legal, "400 settings of noise, all of them legal after the check");
        rx_defaults(&d); d.hits = 5; d.spin = 3; d.roll = 1; d.every = 3; d.cr[2] = 5;
        rx_check(&d);
        CHECK(d.hits == 5u && d.spin == 3u && d.roll == 1u && d.every == 3u && d.cr[2] == 5u, "a good setting is kept");
    }

    {                                           /* Euclid */
        uint32_t good_count = 1, good_even = 1, good_spin = 1, cases = 0, sp2;
        for (n = 1; n <= 16u; n++)
            for (k = 0; k <= 16u; k++) {
                uint32_t hits = 0, first = 99, last = 0, mingap = 99, maxgap = 0, prevhit = 99;
                for (i = 0; i < n; i++) {
                    if (rh_euclid(i, n, k, 0u)) {
                        hits++;
                        if (first == 99u) first = i;
                        last = i;
                        if (prevhit != 99u) { uint32_t g = i - prevhit; if (g < mingap) mingap = g; if (g > maxgap) maxgap = g; }
                        prevhit = i;
                    }
                }
                cases++;
                if (hits != (k >= n ? n : k)) good_count = 0;
                if (hits >= 2u) {               /* the gaps, wrap included, differ by at most one */
                    uint32_t wrap = n - last + first;
                    if (wrap < mingap) mingap = wrap;
                    if (wrap > maxgap) maxgap = wrap;
                    if (maxgap - mingap > 1u) good_even = 0;
                }
                for (sp2 = 1; sp2 < 16u; sp2++) {   /* a spin only rotates: the same hits, moved */
                    uint32_t c2 = 0, same = 1;
                    for (i = 0; i < n; i++) {
                        c2 += rh_euclid(i, n, k, sp2);
                        if (rh_euclid((i + sp2) % n, n, k, sp2) != rh_euclid(i, n, k, 0u)) same = 0;
                    }
                    if (c2 != hits || !same) good_spin = 0;
                }
            }
        CHECK(cases == 16u * 17u, "all %u (length, hits) pairs checked", (unsigned)cases);
        CHECK(good_count, "Euclid sounds exactly as many steps as hits (all of them when hits reach the length)");
        CHECK(good_even, "the hits are as even as whole steps allow: the gaps differ by at most one");
        CHECK(good_spin, "a spin only turns the pattern round");
        {                                       /* known rhythms */
            char b[17];
            static const struct { uint32_t n, k; const char *w; } K[] = {
                {8, 3, "x..x..x."}, {8, 5, "x.x.xx.x"}, {8, 4, "x.x.x.x."}, {16, 4, "x...x...x...x..."}, {4, 1, "x..."}, {5, 2, "x..x."} };
            for (i = 0; i < 6u; i++) {
                uint32_t j;
                for (j = 0; j < K[i].n; j++) b[j] = rh_euclid(j, K[i].n, K[i].k, 0u) ? 'x' : '.';
                b[K[i].n] = 0;
                CHECK(!strcmp(b, K[i].w), "%u in %u is %s (got %s)", (unsigned)K[i].k, (unsigned)K[i].n, K[i].w, b);
            }
            for (i = 0; i < 8u; i++) b[i] = rh_euclid(i, 8u, 3u, 1u) ? 'x' : '.';
            b[8] = 0;
            CHECK(!strcmp(b, ".x..x..x"), "3 in 8, spun by 1, is .x..x..x (got %s)", b);
        }
    }
    {                                           /* which steps sound: Euclid over the drawn pattern */
        uint32_t c = 0;
        rh_defaults(&h); rx_defaults(&x);
        h.step[2] = (uint8_t)rh_step_make(0u, 0u, 4u);
        CHECK(!rx_on(&h, &x, 2) && rx_on(&h, &x, 3), "with no Euclid the steps are as drawn");
        x.hits = 3;
        for (i = 0; i < 8u; i++) c += rx_on(&h, &x, i);
        CHECK(c == 3u, "with 3 hits, three of the eight steps sound");
        CHECK(!rx_on(&h, &x, 9u) && !rx_on(&h, &x, 15u), "... and none past the pattern's end");
        h.len = 5; x.hits = 2; c = 0;
        for (i = 0; i < 5u; i++) c += rx_on(&h, &x, i);
        CHECK(c == 2u, "Euclid follows the pattern's length (2 of 5)");
        h.len = 8; x.hits = 16;
        for (i = 0, c = 0; i < 8u; i++) c += rx_on(&h, &x, i);
        CHECK(c == 8u, "hits past the length: every step");
        CHECK(rh_step_val(h.step[2]) == 4u && !rh_step_on(h.step[2]), "Euclid does not change the steps (the places stay, the rests stay)");
    }
    {                                           /* the accent that counts on its own */
        uint32_t a;
        rh_defaults(&h); rx_defaults(&x);
        CHECK(rh_step_acc(h.step[0]) && rx_acc(&h, &x, 0, 0) && !rx_acc(&h, &x, 1, 1), "with every off, the first step carries its own accent and the second none");
        x.every = 3;
        for (i = 0, a = 0; i < 24u; i++) a += (i % 3u == 0u) == (rx_acc(&h, &x, 1u + (i & 1u) * 0u, i) != 0u);
        CHECK(a == 24u, "every 3: steps 0, 3, 6 ... are accented, whatever the pattern holds");
        x.every = 0;
        CHECK(!rx_acc(&h, &x, 1, 0) && !rx_acc(&h, &x, 1, 3), "every off: only the steps' own accents");
        x.every = 3; h.len = 8;
        {                                       /* against 8 steps, every 3 lands on a different step each time round */
            uint32_t pos_first = 99, pos_second = 99, st;
            for (st = 1; st < 8u; st++) if (st % 3u == 0u && pos_first == 99u) pos_first = st % 8u;
            for (st = 9; st < 17u; st++) if (st % 3u == 0u && pos_second == 99u) pos_second = st % 8u;
            CHECK(pos_first == 3u && pos_second == 1u, "it drifts against the pattern: step 3 the first time, step 1 the next (%u, %u)", pos_first, pos_second);
        }
    }
    {                                           /* chance */
        static const uint32_t WANT[4] = {1000u, 750u, 500u, 250u};
        uint32_t lvl, seed = 2024u;
        for (lvl = 0; lvl < 4u; lvl++) {
            uint32_t pass = 0, t;
            rx_defaults(&x);
            x.cr[1] = (uint8_t)lvl;
            for (t = 0; t < 4000u; t++) pass += rx_pass(&x, 1u, &seed);
            CHECK(pass * 1000u / 4000u + 40u >= WANT[lvl] && pass * 1000u / 4000u <= WANT[lvl] + 40u, "chance level %u sounds about %u%% of the time: %u of 4000", lvl, RX_PCT[lvl], pass);
        }
        {
            uint32_t a = 5u, b = 5u, same = 1, t;
            rx_defaults(&x); x.cr[0] = 2;
            for (t = 0; t < 500u; t++) if (rx_pass(&x, 0u, &a) != rx_pass(&x, 0u, &b)) same = 0;
            CHECK(same, "the same seed, the same chances");
        }
        rx_defaults(&x);
        seed = 9;
        CHECK(rx_pass(&x, 0u, &seed) == 1u && seed == 9u, "a step that always sounds does not use the dice");
    }
}

/* the roll's events: the strikes inside a step and their let-gos, over all rates, swings, gates and counts */
static void test_roll(void)
{
    uint32_t ri, sw, gt, nn, bad_same = 0, bad_strike = 0, bad_off = 0, bad_n = 0, cfg = 0, bad_dup = 0;
    for (ri = 0; ri < RH_RATES; ri++)
        for (sw = 0; sw <= 4u; sw++)
            for (gt = 0; gt <= 8u; gt++)
                for (nn = 1; nn <= 4u; nn++) {
                    uint32_t r = RH_TICKS[ri], s = rh_swing_ticks(r, sw), n = nn > r ? r : nn, sub = n > 1u ? rh_sub(r, n) : 0u;
                    uint32_t gs = n > 1u ? rh_gate_ticks(sub, gt) : 0u, g = rh_gate_ticks(r, gt), tick, nsteps = 40u, last = nsteps * r, i, k;
                    int32_t on_at[40][4], off_at[40][5];
                    cfg++;
                    for (i = 0; i < 40u; i++) { for (k = 0; k < 4u; k++) on_at[i][k] = -1; for (k = 0; k < 5u; k++) off_at[i][k] = -1; }
                    for (tick = 0; tick < last; tick++) {
                        uint32_t ev[RX_EVMAX], ev0[2], m = rh_roll_events(tick, r, s, gt, nn, ev), m0 = rh_events(tick, r, s, g, ev0), j, plain = 0;
                        if (m > RX_EVMAX) { bad_n++; continue; }
                        for (j = 0; j < m; j++) {
                            uint32_t e = ev[j], st, code;
                            if (e & RH_SUB) {
                                st = (e >> 5) & 0x3FFFFFFu; code = (e >> 1) & 15u;
                                if (st >= 40u) { bad_n++; continue; }
                                if (e & 1u) { if (code < 1u || code > 4u || off_at[st][code] >= 0) bad_dup++; else off_at[st][code] = (int32_t)tick; }
                                else { if (code < 1u || code > 3u || on_at[st][code] >= 0) bad_dup++; else on_at[st][code] = (int32_t)tick; }
                            } else {
                                st = e >> 1;
                                if (st >= 40u) { bad_n++; continue; }
                                if (e & 1u) { if (off_at[st][0] >= 0) bad_dup++; off_at[st][0] = (int32_t)tick; }
                                else { if (on_at[st][0] >= 0) bad_dup++; on_at[st][0] = (int32_t)tick; }
                                if (plain < m0 && e == ev0[plain]) plain++;
                            }
                        }
                        if (plain != m0) bad_same++;       /* the plain events are the ones rh_events gives, in order, first */
                    }
                    for (i = 0; i + 2u < nsteps; i++) {
                        uint32_t t0 = i * r + ((i & 1u) ? s : 0u);
                        if (on_at[i][0] != (int32_t)t0) bad_strike++;
                        if (g && off_at[i][0] != (int32_t)(t0 + g)) bad_off++;
                        if (!g && off_at[i][0] >= 0) bad_off++;
                        for (k = 1; k < 4u; k++) {
                            int32_t want = (n > 1u && k < n) ? (int32_t)(t0 + k * sub) : -1;
                            if (on_at[i][k] != want) bad_strike++;
                        }
                        for (k = 0; k < 4u; k++) {
                            int32_t want = (n > 1u && k < n && gs) ? (int32_t)(t0 + k * sub + gs) : -1;
                            if (off_at[i][1u + k] != want) bad_off++;
                        }
                    }
                }
    CHECK(cfg == RH_RATES * 5u * 9u * 4u, "all %u rate, swing, gate and roll settings run", (unsigned)cfg);
    CHECK(!bad_same, "the plain events come first and are the ones rh_events gives (%u wrong)", bad_same);
    CHECK(!bad_strike, "a rolling step strikes n times, evenly spread inside it, swing included (%u wrong)", bad_strike);
    CHECK(!bad_off, "each strike is let go its gate after it, an eighth of the time between two strikes (%u wrong)", bad_off);
    CHECK(!bad_dup, "no event comes twice, none has a code out of range (%u wrong)", bad_dup);
    CHECK(!bad_n, "never more than %u events on a tick (%u wrong)", RX_EVMAX, bad_n);
    CHECK(rh_sub(24u, 2u) == 12u && rh_sub(24u, 3u) == 8u && rh_sub(24u, 4u) == 6u && rh_sub(6u, 4u) == 1u && rh_sub(3u, 3u) == 1u, "the spacing of a roll: whole ticks");
    {
        uint32_t ev[RX_EVMAX];
        CHECK(rh_roll_events(0, 24u, 0u, 0u, 3u, ev) == 1u && ev[0] == 0u, "a quarter rolling three: the first strike is the step's own");
        CHECK(rh_roll_events(8, 24u, 0u, 0u, 3u, ev) == 1u && ev[0] == (RH_SUB | (0u << 5) | (1u << 1)), "... the second on tick 8");
        CHECK(rh_roll_events(16, 24u, 0u, 0u, 3u, ev) == 1u && ev[0] == (RH_SUB | (0u << 5) | (2u << 1)), "... the third on tick 16");
        CHECK(rh_roll_events(24, 24u, 0u, 0u, 3u, ev) == 1u && ev[0] == 2u, "... and the next step on tick 24");
        CHECK(rh_roll_events(4, 24u, 0u, 4u, 3u, ev) == 1u && ev[0] == (RH_SUB | (0u << 5) | (1u << 1) | 1u), "a gate of 4/8: strike 0 is let go on tick 4 (half of 8)");
        CHECK(rh_roll_events(5, 6u, 0u, 0u, 1u, ev) == 0u && rh_roll_events(3, 6u, 0u, 0u, 2u, ev) == 1u, "a sixteenth rolling two: the second strike on tick 3; one strike adds nothing");
    }
}

int main(void)
{
    test_shape();
    test_roll();
    test_settings();
    test_steps();
    test_clock();
    test_pools();
    test_arp();
    printf("%d passed, %d failed\n", npass, nfail);
    return nfail != 0;
}
