/* SPDX-License-Identifier: GPL-3.0-only */
/* Plays the tracks (firmware/src/settracks.h) through the real ring voice on a computer: one key strikes a ring in every track
 * that sounds, at that track's level, with a voice tag of its own; releasing the key releases them all; a loop step strikes the
 * next ring of each track and never touches a ring a key holds; four tracks of loops stay inside the voices' budget and the
 * level of the sound follows the tracks' levels. No platform; exits 1 if anything fails.
 *
 *   cc -O2 -Wall -Ifirmware/src -Ifirmware/gen -o build/tracks_test tests/tracks_test.c && build/tracks_test */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ringsynth.h"
#include "setapp.h"
#include "settracks.h"

static unsigned fails, passes;
static void check(const char *name, int ok, const char *detail)
{
    if (ok) { passes++; printf("  ok    %s", name); if (*detail) printf("  (%s)", detail); printf("\n"); }
    else { fails++; printf("  FAIL  %s  (%s)\n", name, detail); }
}
#define CK(name, cond, ...) do { char d_[200]; snprintf(d_, sizeof d_, "" __VA_ARGS__); check(name, (cond), d_); } while (0)

static int32_t mix[RS_BLOCK_MAX];
static void blocks(uint32_t n) { uint32_t i; for (i = 0; i < n; i++) { memset(mix, 0, sizeof mix); rs_audio(mix, RS_BLOCK_MAX); } }
static uint32_t live_voices(void) { uint32_t i, n = 0; for (i = 0; i < RS_NV; i++) n += rs_v[i].live && !rs_v[i].fade; return n; }
static uint32_t with_tag(uint32_t tag) { uint32_t i, n = 0; for (i = 0; i < RS_NV; i++) n += rs_v[i].live && !rs_v[i].fade && rs_v[i].tag == tag; return n; }
static uint32_t released_with_tag(uint32_t tag) { uint32_t i, n = 0; for (i = 0; i < RS_NV; i++) n += rs_v[i].live && rs_v[i].released && rs_v[i].tag == tag; return n; }
static uint32_t partials(void) { uint32_t i, n = 0; for (i = 0; i < RS_NV; i++) if (rs_v[i].live && !rs_v[i].fade) n += rs_v[i].pc; return n; }
static void silence(void) { rs_post(3u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u); blocks(60); }
static uint32_t first_amp(uint32_t tag) { uint32_t i; for (i = 0; i < RS_NV; i++) if (rs_v[i].live && !rs_v[i].fade && rs_v[i].tag == tag) return rs_v[i].a[0]; return 0; }

int main(void)
{
    rs_nat = 0;                                 /* (this test measures the bare table: the natural strike has its own test) */
    uint32_t w, k;
    app_tables();
    set_defaults();
    sm_defaults(&set.cur);
    for (w = 0; w < WAYS; w++) { set.way = (uint8_t)w; set.bank = 0; recompute(); ex_collect(); }
    set.way = 0; recompute();
    set.trk_keys = 1;

    printf("keys on the tracks\n");
    {
        uint32_t n = trk_note_on(53u + 5u, 100u), tags_ok = 1;
        blocks(1);
        CK("one key strikes one ring in every track that sounds", n == 4u && live_voices() == 4u, "%u rings, %u voices", n, live_voices());
        for (w = 0; w < WAYS; w++) {
            const sp_mem *q = &xl[w].m[5];
            if (with_tag(TRK_TAG(w, q->ring)) != 1u) tags_ok = 0;
        }
        CK("each has its own tag: the track's number x 256 + the ring + 1", tags_ok);
        trk_note_off(53u + 5u);
        blocks(1);
        CK("the key coming up releases all four", released_with_tag(TRK_TAG(0, xl[0].m[5].ring)) == 1u && released_with_tag(TRK_TAG(3, xl[3].m[5].ring)) == 1u);
        silence();
    }
    {                                           /* each track at its own level */
        uint32_t a[4];
        set.trk_lvl[0] = 8; set.trk_lvl[1] = 6; set.trk_lvl[2] = 4; set.trk_lvl[3] = 2;
        (void)trk_note_on(53u + 3u, 100u);
        blocks(1);
        for (w = 0; w < WAYS; w++) a[w] = first_amp(TRK_TAG(w, xl[w].m[3].ring));
        CK("a track at a higher level strikes its ring louder (levels 8, 6, 4, 2)", a[0] > 0u && a[1] > 0u && a[2] > 0u && a[3] > 0u, "%u %u %u %u", a[0] >> 16, a[1] >> 16, a[2] >> 16, a[3] >> 16);
        {   /* (different rings have different first partials: compare against the same ring at full level, struck on its own) */
            uint32_t ok = 1;
            for (w = 0; w < WAYS; w++) {
                uint32_t full;
                const sp_mem *q = &xl[w].m[3];
                silence();
                rs_post(1u, 999u, 100u, q->ring, sp_ratio(q), set.heard, set.dscale, set.damp, q->cut);
                blocks(1);
                full = first_amp(999u);
                {
                    uint32_t want = (uint32_t)((uint64_t)full * trk_vel(w, 100u) / 100u);
                    uint32_t got = a[w];
                    if (got + (want >> 6) < want || got > want + (want >> 6) + 1u) ok = 0;
                }
            }
            CK("and by the right amount: the ring's own amplitude x the track's level", ok);
        }
        silence();
        set.trk_lvl[0] = set.trk_lvl[1] = set.trk_lvl[2] = set.trk_lvl[3] = 6;
    }
    {                                           /* two tracks can hold one ring: both sound */
        uint32_t found = 0, r1 = 0, i1 = 0, i0 = 0, tries;
        for (i0 = 0; i0 < xl[0].n && !found; i0++)
            for (i1 = 0; i1 < xl[3].n && !found; i1++)
                if (xl[0].m[i0].ring == xl[3].m[i1].ring) { found = 1; r1 = xl[0].m[i0].ring; break; }
        i0--;
        (void)tries;
        CK("(Control and Ordering share a ring: found one)", found == 1u, "ring %u", r1);
        if (found) {
            rs_post(1u, TRK_TAG(0, r1), 80u, r1, 65536u, 8u, 2u, 0u, 0u);
            rs_post(1u, TRK_TAG(3, r1), 80u, r1, 65536u, 8u, 2u, 0u, 0u);
            blocks(1);
            CK("the same ring in two tracks: two voices (different tags do not make each other way)", live_voices() == 2u && with_tag(TRK_TAG(0, r1)) == 1u && with_tag(TRK_TAG(3, r1)) == 1u);
            silence();
        }
    }
    {                                           /* a mute, a solo, a short track */
        uint32_t n;
        set.trk_mute = 1u << 2;
        n = trk_note_on(53u, 100u);
        CK("a muted track does not strike", n == 3u, "%u", n);
        trk_note_off(53u);
        set.trk_mute = 0; set.trk_solo = 1u << 0;
        n = trk_note_on(53u, 100u); trk_note_off(53u);
        CK("a soloed track is the only one", n == 1u, "%u", n);
        set.trk_solo = 0; set.bank = 0;
        set.hands.fill = 0;                     /* (the keys that stop at a track's end; the whole keyboard is tested below) */
        n = trk_note_on(53u + 20u, 100u); trk_note_off(53u + 20u);   /* member 20: track 0 has 12 */
        CK("a key past a short track's end strikes only the longer tracks", n == 3u, "%u", n);
        silence();
        n = trk_note_on(20u, 100u);
        CK("a note below the keys strikes nothing", n == 0u);
        n = trk_note_on(53u, 0u);
        CK("a velocity of 0 is a note off, strikes nothing", n == 0u);
        set.bank = 2;
        n = trk_note_on(53u, 100u); trk_note_off(53u);
        CK("bank 3 (members 54 and up): the 12 and 40 are past their ends", n == 2u, "%u", n);
        set.bank = 0;
        silence();
        set.hands.fill = 1;                     /* THE WHOLE KEYBOARD: every track plays on past its end, from its start */
        n = trk_note_on(53u + 20u, 100u);
        CK("whole keyboard: a key past a short track's end strikes every track", n == 4u, "%u", n);
        CK("... track 0 (12 rings) plays its member 8, track 1 (40) its member 20", note_trk[53u + 20u][0] == xl[0].m[20u % 12u].ring + 1u && note_trk[53u + 20u][1] == xl[1].m[20].ring + 1u);
        trk_note_off(53u + 20u);
        silence();
        n = trk_note_on(53u - 5u, 100u); trk_note_off(53u - 5u);
        CK("whole keyboard: a note below the first key plays from the end of each track", n == 4u, "%u", n);
        set.bank = 2;
        n = trk_note_on(53u, 100u);
        CK("whole keyboard: bank 3, members 54 and up, every track plays on", n == 4u && note_trk[53u][0] == xl[0].m[54u % 12u].ring + 1u && note_trk[53u][1] == xl[1].m[54u % 40u].ring + 1u, "%u", n);
        trk_note_off(53u);
        set.bank = 0;
        silence();
    }
    {                                           /* the key held while the bank changes: its own rings are released */
        uint32_t held_ring = xl[3].m[0].ring;
        (void)trk_note_on(53u, 100u);
        blocks(1);
        set.bank = 3; set.trk_mute = 0xF; set.trk_keys = 0;
        trk_note_off(53u);
        blocks(1);
        CK("a key let go after the bank, the mutes and the mode changed still releases what it struck", released_with_tag(TRK_TAG(3, held_ring)) == 1u);
        set.bank = 0; set.trk_mute = 0; set.trk_keys = 1;
        silence();
    }

    printf("loops\n");
    {
        uint32_t n, ok = 1;
        n = trk_fire_step(0);
        blocks(1);
        CK("a step strikes one ring in each track that sounds", n == 4u && live_voices() == 4u);
        for (w = 0; w < WAYS; w++) if (with_tag(TRK_LOOP_TAG(w, xl[w].m[0].ring)) != 1u) ok = 0;
        CK("with loop tags (4096 + the key's)", ok);
        silence();
        (void)trk_fire_step(12u); blocks(1);
        CK("step 12: Control (12 rings) is back at its first ring, the others at their 13th", with_tag(TRK_LOOP_TAG(0, xl[0].m[0].ring)) == 1u && with_tag(TRK_LOOP_TAG(1, xl[1].m[12].ring)) == 1u && with_tag(TRK_LOOP_TAG(3, xl[3].m[12].ring)) == 1u);
        silence();
    }
    {                                           /* a loop and a held key never touch each other */
        uint32_t r = xl[3].m[0].ring;
        set.trk_mute = 0x7;                     /* only Ordering sounds */
        (void)trk_note_on(53u, 100u);
        blocks(1);
        (void)trk_fire_step(0);                 /* Ordering's loop strikes the same ring (member 0) */
        blocks(1);
        CK("a held key and a loop on the same ring: both sound", with_tag(TRK_TAG(3, r)) == 1u && with_tag(TRK_LOOP_TAG(3, r)) == 1u && live_voices() == 2u);
        trk_note_off(53u);
        blocks(1);
        CK("releasing the key does not release the loop's ring", released_with_tag(TRK_LOOP_TAG(3, r)) == 0u && released_with_tag(TRK_TAG(3, r)) == 1u);
        set.trk_mute = 0;
        silence();
    }
    {                                           /* a whole run: 64 steps of four tracks at the 1/8 note */
        uint32_t step, maxv = 0, maxp = 0, quiet_end;
        int32_t peak = 0;
        for (step = 0; step < 64u; step++) {
            uint32_t b, i;
            (void)trk_fire_step(step);
            for (b = 0; b < 43u; b++) {         /* 250 ms: an eighth at 120 BPM */
                memset(mix, 0, sizeof mix);
                rs_audio(mix, RS_BLOCK_MAX);
                for (i = 0; i < RS_BLOCK_MAX; i++) { int32_t s = mix[i] < 0 ? -mix[i] : mix[i]; if (s > peak) peak = s; }
                if (live_voices() > maxv) maxv = live_voices();
                if (partials() > maxp) maxp = partials();
            }
        }
        CK("four tracks of loops stay inside the voices (24)", maxv <= RS_NV, "most at once %u", maxv);
        CK("and inside the partial budget (64)", maxp <= RS_PBUDGET, "most at once %u", maxp);
        CK("and the sound is there (a peak)", peak > 2000, "peak %d", peak);
        CK("rings of a loop sound at most 4 partials each", partials() <= maxv * TRK_PARTS);
        silence();
        quiet_end = rs_alive() == 0u;
        CK("all off silences it", quiet_end);
    }
    {                                           /* the queue: four tracks strike four events a step; a step never overruns it */
        uint32_t room;
        silence();
        for (k = 0; k < 6u; k++) (void)trk_fire_step(k);   /* 24 events without a block between: the queue holds 32 */
        room = RS_QN - (uint32_t)(rs_qw - rs_qr);
        CK("six steps in a row (24 events) fit the event queue of 32", room >= 8u, "%u free", room);
        blocks(2);
        silence();
    }

    printf("five tracks: the left-out is the fifth\n");
    {
        uint32_t n, ok = 1, step, maxv = 0, maxp = 0, room;
        int32_t peak = 0;
        set.slot[WAY_ORDERING].ord.max_idx = 2; ex_refresh();      /* Ordering keeps 12: the other 188 are left over */
        set.trk_mute = set.trk_solo = 0; set.trk_keys = 1; set.bank = 0;
        CK("(Ordering thinned: the left-out track has rings)", xl[3].n == 12u && xl[TRK_LEFT].n > 0u && trk_count() == 5u, "%u rings, %u tracks", xl[TRK_LEFT].n, trk_count());
        n = trk_note_on(53u + 2u, 100u);
        blocks(1);
        CK("one key strikes one ring in every one of the five tracks", n == 5u && live_voices() == 5u, "%u rings, %u voices", n, live_voices());
        for (w = 0; w < TRACKS; w++) if (with_tag(TRK_TAG(w, xl[w].m[2].ring)) != 1u) ok = 0;
        CK("the left-out's ring has its own tag (track 5 x 256 + the ring + 1)", ok && TRK_TAG(TRK_LEFT, 0) == (5u << 8 | 1u));
        trk_note_off(53u + 2u);
        blocks(1);
        CK("the key coming up releases the left-out's ring too", released_with_tag(TRK_TAG(TRK_LEFT, xl[TRK_LEFT].m[2].ring)) == 1u && note_trk[53u + 2u][TRK_LEFT] == 0u);
        silence();
        n = trk_fire_step(1u);
        blocks(1);
        ok = 1;
        for (w = 0; w < TRACKS; w++) if (with_tag(TRK_LOOP_TAG(w, xl[w].m[1u % xl[w].n].ring)) != 1u) ok = 0;
        CK("a loop step strikes one ring in each of the five", n == 5u && live_voices() == 5u && ok);
        silence();
        set.trk_mute = 1u << TRK_LEFT;
        n = trk_note_on(53u, 100u); trk_note_off(53u);
        CK("a muted left-out does not strike; the four do", n == 4u, "%u", n);
        set.trk_mute = 0; set.trk_solo = 1u << TRK_LEFT;
        n = trk_note_on(53u, 100u); trk_note_off(53u);
        CK("a soloed left-out is the only one", n == 1u, "%u", n);
        set.trk_solo = 0;
        silence();
        for (step = 0; step < 96u; step++) {    /* a whole run: 96 steps of five tracks at the 1/8 note */
            uint32_t b, i;
            (void)trk_fire_step(step);
            for (b = 0; b < 43u; b++) {
                memset(mix, 0, sizeof mix);
                rs_audio(mix, RS_BLOCK_MAX);
                for (i = 0; i < RS_BLOCK_MAX; i++) { int32_t sm = mix[i] < 0 ? -mix[i] : mix[i]; if (sm > peak) peak = sm; }
                if (live_voices() > maxv) maxv = live_voices();
                if (partials() > maxp) maxp = partials();
            }
        }
        CK("five tracks of loops stay inside the voices (24)", maxv <= RS_NV, "most at once %u", maxv);
        CK("and inside the partial budget (64)", maxp <= RS_PBUDGET, "most at once %u", maxp);
        CK("and the sound is there (a peak)", peak > 2000, "peak %d", peak);
        silence();
        for (k = 0; k < 6u; k++) (void)trk_fire_step(k);   /* six steps with no block between: 30 events */
        room = RS_QN - (uint32_t)(rs_qw - rs_qr);
        CK("six steps in a row (30 events) fit the event queue of 32", room >= 2u, "%u free", room);
        blocks(2);
        silence();
        set.slot[WAY_ORDERING].ord.max_idx = 0; ex_refresh();
        set.trk_keys = 0;
    }

    printf("\n%u passed, %u failed\n", passes, fails);
    return fails ? 1 : 0;
}
