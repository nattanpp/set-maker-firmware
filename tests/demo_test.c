/* SPDX-License-Identifier: GPL-3.0-only */
/* Checks exhibition mode (firmware/src/setdemo.h) on a computer: the idle minute, the first touch, the silence between
 * pieces, the five ways of listening in turn, what holds it back (a set somebody plays, the loops, a note still ringing),
 * the switch, the clock's turn at 2^32 ms, a day of random touches against its rules, and that the exhibition's plans
 * can be made from every one of the fifteen ways a few sets can be collected. No platform; exits 1 if anything fails.
 *
 *   cc -O2 -Wall -Ifirmware/src -Ifirmware/gen -o build/demo_test tests/demo_test.c && build/demo_test */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "setapp.h"
#include "setdemo.h"

static unsigned fails, passes;
static void check(const char *name, int ok, const char *detail)
{
    if (ok) { passes++; printf("  ok    %s", name); if (*detail) printf("  (%s)", detail); printf("\n"); }
    else { fails++; printf("  FAIL  %s  (%s)\n", name, detail); }
}
#define CK(name, cond, ...) do { char d_[160]; snprintf(d_, sizeof d_, "" __VA_ARGS__); check(name, (cond), d_); } while (0)

static uint32_t rng = 12345u;
static uint32_t rnd(void) { rng = rng * 1664525u + 1013904223u; return rng >> 8; }

/* one pass: enabled, made, playing, loops, ringing */
#define STEP(d, t, en, mad, pl, lo, ri) dm_step(&(d), (t), (en), (mad), (pl), (lo), (ri))

int main(void)
{
    dm_t d;
    uint32_t t, r;

    printf("the quiet minute\n");
    dm_init(&d, 1000u);
    r = DM_NONE;
    for (t = 1000u; t < 1000u + DM_IDLE_MS - 1u; t += 7u) if (STEP(d, t, 1, 4, 0, 0, 0) != DM_NONE) r = DM_START;
    CK("nothing before the minute is up", r == DM_NONE);
    CK("it begins at the minute", STEP(d, 1000u + DM_IDLE_MS, 1, 4, 0, 0, 0) == DM_START && d.on && d.runs == 1u);
    CK("it began once", STEP(d, 1000u + DM_IDLE_MS + 1u, 1, 4, 1, 0, 1) == DM_NONE && d.on);

    dm_init(&d, 0u);
    CK("one millisecond early: not yet", STEP(d, DM_IDLE_MS - 1u, 1, 1, 0, 0, 0) == DM_NONE);
    CK("on the millisecond: it begins", STEP(d, DM_IDLE_MS, 1, 1, 0, 0, 0) == DM_START);

    printf("the switch and the sets\n");
    dm_init(&d, 0u);
    for (t = 0; t < 3u * DM_IDLE_MS; t += 100u) if (STEP(d, t, 0, 4, 0, 0, 0) != DM_NONE) break;
    CK("switched off: it never begins", t >= 3u * DM_IDLE_MS && !d.on);
    dm_init(&d, 0u);
    for (t = 0; t < 3u * DM_IDLE_MS; t += 100u) if (STEP(d, t, 1, 0, 0, 0, 0) != DM_NONE) break;
    CK("nothing collected: it never begins", t >= 3u * DM_IDLE_MS && !d.on);
    dm_init(&d, 0u);
    CK("switched on after a long quiet: the minute counts from the switch", STEP(d, 500000u, 0, 4, 0, 0, 0) == DM_NONE && STEP(d, 500000u + DM_IDLE_MS - 1u, 1, 4, 0, 0, 0) == DM_NONE && STEP(d, 500000u + DM_IDLE_MS, 1, 4, 0, 0, 0) == DM_START);
    dm_init(&d, 0u);
    (void)STEP(d, DM_IDLE_MS, 1, 4, 0, 0, 0);
    CK("switched off while it plays: it is told to stop, once", STEP(d, DM_IDLE_MS + 10u, 0, 4, 1, 0, 1) == DM_STOP && !d.on && STEP(d, DM_IDLE_MS + 20u, 0, 4, 0, 0, 0) == DM_NONE);
    dm_init(&d, 0u);
    (void)STEP(d, DM_IDLE_MS, 1, 4, 0, 0, 0);
    CK("the last set cleared while it plays: it is told to stop", STEP(d, DM_IDLE_MS + 10u, 1, 0, 1, 0, 1) == DM_STOP && !d.on);
    dm_init(&d, 0u);
    (void)STEP(d, DM_IDLE_MS, 1, 4, 0, 0, 0); (void)STEP(d, DM_IDLE_MS + 5u, 1, 4, 0, 0, 1);   /* its piece ended: waiting */
    CK("switched off in the silence between pieces: told to stop", d.wait && STEP(d, DM_IDLE_MS + 9u, 0, 4, 0, 0, 1) == DM_STOP && !dm_active(&d));

    printf("the first touch\n");
    dm_init(&d, 0u);
    CK("a touch while idle stops nothing", dm_touch(&d, 5000u) == 0u);
    CK("it counts the minute from the touch", STEP(d, 5000u + DM_IDLE_MS - 1u, 1, 4, 0, 0, 0) == DM_NONE && STEP(d, 5000u + DM_IDLE_MS, 1, 4, 0, 0, 0) == DM_START);
    CK("a touch while it plays: told it did", dm_touch(&d, 70000u) == 1u && !d.on && d.runs == 0u);
    CK("and the minute starts again", STEP(d, 70000u + DM_IDLE_MS - 1u, 1, 4, 0, 0, 0) == DM_NONE && STEP(d, 70000u + DM_IDLE_MS, 1, 4, 0, 0, 0) == DM_START);
    (void)STEP(d, 200000u, 1, 4, 0, 0, 1);                      /* the piece ended: waiting */
    CK("a touch in the silence between pieces: told it did", d.wait && dm_touch(&d, 201000u) == 1u && !d.wait);
    CK("a second touch right after: nothing to stop", dm_touch(&d, 201001u) == 0u);
    dm_init(&d, 0u);
    for (t = 0; t < 10u * DM_IDLE_MS; t += 5000u) { (void)dm_touch(&d, t); if (STEP(d, t + 1u, 1, 4, 0, 0, 0) != DM_NONE) break; }
    CK("a touch every five seconds: it never begins", t >= 10u * DM_IDLE_MS);

    printf("what holds it back\n");
    dm_init(&d, 0u);
    for (t = 0; t < 5u * DM_IDLE_MS; t += 100u) if (STEP(d, t, 1, 4, 1, 0, 1) != DM_NONE) break;
    CK("a set somebody plays for five minutes: it does not break in", t >= 5u * DM_IDLE_MS && !d.on);
    CK("and the minute is counted from where that set ended", STEP(d, 5u * DM_IDLE_MS + DM_IDLE_MS - 200u, 1, 4, 0, 0, 0) == DM_NONE && STEP(d, 6u * DM_IDLE_MS + 100u, 1, 4, 0, 0, 0) == DM_START);
    dm_init(&d, 0u);
    for (t = 0; t < 5u * DM_IDLE_MS; t += 100u) if (STEP(d, t, 1, 4, 0, 1, 1) != DM_NONE) break;
    CK("the loops running: it does not break in", t >= 5u * DM_IDLE_MS && !d.on);
    dm_init(&d, 0u);
    for (t = 0; t < 5u * DM_IDLE_MS; t += 100u) if (STEP(d, t, 1, 4, 0, 0, 1) != DM_NONE) break;
    CK("a note that rings on: it waits for it", t >= 5u * DM_IDLE_MS && !d.on);
    dm_init(&d, 0u);
    (void)STEP(d, DM_IDLE_MS, 1, 4, 0, 0, 0);
    CK("the loops start while it plays: it lets go, no stop is asked of the caller", STEP(d, DM_IDLE_MS + 50u, 1, 4, 0, 1, 1) == DM_NONE && !dm_active(&d));

    printf("piece after piece\n");
    {
        uint32_t starts = 0, mode_seen[MODES] = {0}, k, ok = 1, gap_ok = 1, ends = 0, start_t = 0;
        dm_init(&d, 0u);
        for (t = 0; t < 40u * 60000u && starts < 12u; t += 50u) {
            uint32_t playing = d.on && t < start_t + 20000u;       /* each piece lasts 20 s */
            uint32_t ringing = d.on || (ends && t < ends + 3000u);  /* and rings on for three seconds */
            uint32_t was_on = d.on;
            if (STEP(d, t, 1, 4, playing, 0, ringing) == DM_START) {
                if (starts > 0u && t - ends < DM_GAP_MS) gap_ok = 0;
                starts++; start_t = t;
                k = dm_mode(&d, 2u, MODES);
                mode_seen[k]++;
                if (d.runs != starts) ok = 0;
            }
            if (was_on && !d.on && d.wait) ends = t;
        }
        CK("twelve pieces in a row, each after the silence", starts == 12u && gap_ok, "%u pieces", starts);
        CK("the pieces are counted", ok);
        {
            uint32_t all = 1;
            for (k = 0; k < MODES; k++) if (mode_seen[k] < 2u) all = 0;
            CK("it turns through all five ways of listening", all, "%u %u %u %u %u", mode_seen[0], mode_seen[1], mode_seen[2], mode_seen[3], mode_seen[4]);
        }
        dm_init(&d, 0u); d.runs = 1;
        CK("the first piece is the way chosen", dm_mode(&d, 3u, MODES) == 3u);
        d.runs = 2;
        CK("the next is the one after", dm_mode(&d, 3u, MODES) == 4u);
        d.runs = 3;
        CK("and it wraps", dm_mode(&d, 3u, MODES) == 0u);
        d.runs = 0;
        CK("before any piece it is still the chosen one", dm_mode(&d, 1u, MODES) == 1u);
        d.runs = 1u + MODES;
        CK("after five pieces it is the chosen one again", dm_mode(&d, 4u, MODES) == 4u);
    }
    {
        dm_init(&d, 0u);
        (void)STEP(d, DM_IDLE_MS, 1, 1, 0, 0, 0);
        dm_abort(&d, DM_IDLE_MS + 1u);
        CK("a piece that could not be made: it gives up", !dm_active(&d) && d.runs == 0u);
        CK("and tries again after a quiet minute, not at once", STEP(d, DM_IDLE_MS + 6000u, 1, 1, 0, 0, 0) == DM_NONE && STEP(d, 2u * DM_IDLE_MS + 1u, 1, 1, 0, 0, 0) == DM_START);
    }

    printf("the clock's turn at 2^32 ms (49 days)\n");
    {
        uint32_t t0 = 0xFFFFFFFFu - 30000u, ok1, ok2;
        dm_init(&d, t0);
        ok1 = STEP(d, t0 + DM_IDLE_MS - 1u, 1, 4, 0, 0, 0) == DM_NONE;
        ok2 = STEP(d, t0 + DM_IDLE_MS, 1, 4, 0, 0, 0) == DM_START;
        CK("the minute holds across the turn", ok1 && ok2 && (t0 + DM_IDLE_MS) < t0);
        (void)STEP(d, t0 + DM_IDLE_MS + 100u, 1, 4, 0, 0, 1);   /* its piece ended: waiting, across the turn */
        CK("so does the silence", STEP(d, t0 + DM_IDLE_MS + 100u + DM_GAP_MS - 1u, 1, 4, 0, 0, 0) == DM_NONE && STEP(d, t0 + DM_IDLE_MS + 100u + DM_GAP_MS, 1, 4, 0, 0, 0) == DM_START);
    }

    printf("a day of touches against its rules\n");
    {
        uint32_t now = 100u, last_touch = 100u, own = 0, piece_end = 0, other_until = 0, ring_until = 0, starts = 0, stops = 0;
        uint32_t bad_early = 0, bad_over = 0, bad_off = 0, bad_stop = 0, bad_own = 0;
        uint32_t en = 1, mad = 4, loops = 0, tick;
        dm_init(&d, now);
        for (tick = 0; tick < 24u * 3600u * 10u; tick++) {      /* 24 h in 100 ms passes */
            uint32_t a, playing, ringing, was, r2;
            now += 100u;
            a = rnd() % 3000u;
            if (a == 0u) { if (dm_touch(&d, now)) own = 0; last_touch = now; }              /* a touch */
            else if (a == 1u) en = rnd() & 1u;                                              /* the switch */
            else if (a == 2u) mad = rnd() % 5u;                                             /* sets collected or cleared */
            else if (a == 3u) other_until = now + 1000u + rnd() % 200000u;                  /* somebody plays a set */
            else if (a == 4u) { loops = !loops; if (loops) own = 0; }                       /* the loops (they stop a plan) */
            if (own && now >= piece_end) own = 0;
            if (other_until > now && own) own = 0;                                          /* (a new plan replaces the old) */
            playing = own || other_until > now;
            if (playing) ring_until = now + 3000u;
            ringing = now < ring_until;
            was = dm_active(&d);
            r2 = STEP(d, now, en, mad, playing, loops, ringing);
            if (r2 == DM_START) {
                starts++;
                if (now - last_touch < DM_IDLE_MS) bad_early++;
                if (playing && !was) bad_over++;
                if (loops || (ringing && !was)) bad_over++;
                if (!en || !mad) bad_off++;
                own = 1; piece_end = now + 5000u + rnd() % 60000u;
            } else if (r2 == DM_STOP) {
                stops++;
                if (!was) bad_stop++;
                own = 0;
            }
            if ((!en || !mad) && dm_active(&d)) bad_off++;
            if (dm_active(&d) && loops) bad_own++;
        }
        CK("it never began before a minute without a touch", bad_early == 0u, "%u pieces began", starts);
        CK("never over a set somebody plays, the loops or a ringing note", bad_over == 0u);
        CK("never with the switch off or nothing collected", bad_off == 0u);
        CK("a stop was asked for only when it was playing", bad_stop == 0u, "%u stops", stops);
        CK("it never plays under the loops", bad_own == 0u);
        CK("and it did play now and then", starts > 20u, "%u pieces", starts);
    }

    printf("the exhibition's plans, from every way a few sets can be collected\n");
    {
        uint32_t mask, m, w, all = 1, nplans = 0, worst = 0;
        app_tables();
        set_defaults();
        recompute();
        for (mask = 1; mask < 16u; mask++) {
            sm_defaults(&set.cur);
            set.made = 0;
            for (w = 0; w < WAYS; w++) {
                if (!(mask >> w & 1u)) continue;
                set.way = (uint8_t)w; set.bank = 0; recompute(); ex_collect();
            }
            for (m = 0; m < MODES; m++) {
                sp_plan P;
                uint32_t i, ordered = 1, inrange = 1;
                sp_plan_listen(&P, xl, m, set.heard);
                for (i = 1; i < P.n; i++) if (P.e[i].t < P.e[i - 1u].t) ordered = 0;
                for (i = 0; i < P.n; i++) if (!P.e[i].mv && (P.e[i].ring >= SM_N || P.e[i].vel > 127u)) inrange = 0;
                if (!(P.n > 0u && P.n <= SP_MAX && P.end_ms > 0u && ordered && inrange && P.ways == (uint8_t)mask)) {
                    all = 0;
                    printf("  FAIL  ways %u mode %u: %u events, ends %u ms, ways %u\n", (unsigned)mask, (unsigned)m, (unsigned)P.n, (unsigned)P.end_ms, (unsigned)P.ways);
                }
                if (P.end_ms > worst) worst = P.end_ms;
                nplans++;
            }
        }
        CK("a plan for each of the 15 sets of ways in each of the 5 modes", all && nplans == 75u, "%u plans, the longest %u ms", nplans, worst);
        CK("the longest plan is a piece (under ten minutes)", worst < 600000u);
    }

    printf("the setting\n");
    {
        set_defaults();
        CK("it starts switched off", set.demo == 0u);
        set.demo = 7;
        set_check();
        CK("a stray byte in flash is a switch", set.demo == 1u);
        CK("the settings still fit a flash sector", sizeof(set_t) <= 4084u, "%u bytes", (unsigned)sizeof(set_t));
    }

    printf("\n%u passed, %u failed\n", passes, fails);
    return fails ? 1 : 0;
}
