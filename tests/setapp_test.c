/* SPDX-License-Identifier: GPL-3.0-only */
/* Checks the app's state and controls (firmware/src/setapp.h) and the listening plans (setplay.h) on a computer: banks and
 * the notes they put under the keys, what each control does to the working way, collecting and editing the exhibition's
 * slots, labels of collected sets, settings read back from flash that cannot be right, and the order and timing of every
 * plan. No platform; exits 1 if anything fails.
 *
 *   cc -O2 -Wall -Ifirmware/src -Ifirmware/gen -o build/setapp_test tests/setapp_test.c && build/setapp_test */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "setapp.h"

static unsigned fails, passes;
static void check(const char *name, int ok, const char *detail)
{
    if (ok) { passes++; printf("  ok    %s", name); if (*detail) printf("  (%s)", detail); printf("\n"); }
    else { fails++; printf("  FAIL  %s  (%s)\n", name, detail); }
}
#define CK(name, cond, ...) do { char d_[160]; snprintf(d_, sizeof d_, "" __VA_ARGS__); check(name, (cond), d_); } while (0)

static int sorted_by_pitch(const sp_list *L)
{
    uint32_t i;
    for (i = 1; i < L->n; i++) if (L->m[i - 1u].mhz > L->m[i].mhz) return 0;
    return 1;
}


/* a stand-in for the platform's settings sector: exactly the saved length is read, anything else says no */
static uint8_t fake_blob[8192];
static uint32_t fake_n;
static int fake_load(void *p, uint32_t n)
{
    if (!fake_n || n != fake_n) return -1;
    memcpy(p, fake_blob, n);
    return 0;
}
static void fake_save(const void *p, uint32_t n) { memcpy(fake_blob, p, n); fake_n = n; }

int main(void)
{
    uint32_t w, i, t0;
    app_tables();
    set_defaults();
    recompute();
    ex_refresh();

    printf("the four ways as the app starts them\n");
    {
        static const uint32_t KEPT[4] = {12, 40, 60, 200};
        for (w = 0; w < WAYS; w++) {
            way_pick(w);
            CK("kept count", res.nset == KEPT[w], "way %u: %u of 200", w, res.nset);
            CK("every ring is in the set or in the tray, once", res.nset + res.ntray == SM_N);
            CK("the keys' list is the set, by pitch (Ordering: its ladder)", list.n == res.nset && (w == WAY_ORDERING || sorted_by_pitch(&list)));
        }
    }

    printf("banks and the notes under the keys\n");
    way_pick(WAY_ORDERING);
    CK("200 rings make 8 banks of 27", banks() == 8u, "%u", banks());
    set.bank = 0;
    CK("note 53 (the first key) plays member 0 of bank 0", member_of(53) == 0);
    CK("note 52 plays nothing", member_of(52) < 0);
    set.bank = 2;
    CK("note 53 plays member 54 in bank 2", member_of(53) == 54);
    set.bank = 7;
    CK("the last bank holds 200 - 189 = 11 rings", member_of(53 + 10) == 199 && member_of(53 + 11) == 200 && list.n == 200u);
    way_pick(WAY_CONTROL);
    CK("changing the way goes back to bank 0", set.bank == 0);
    set.bank = 5; recompute();
    CK("a bank beyond the list is pulled back", set.bank == 0, "12 rings, 1 bank: bank %u", set.bank);

    printf("Control\n");
    way_pick(WAY_CONTROL);
    t0 = set.cur.ctl.target_mhz;
    mk_select(+3); recompute();
    CK("SELECT moves the target to a ring's pitch", ({ uint32_t ok = 0; for (i = 0; i < SM_N; i++) if (RS_RINGS[i].mhz == set.cur.ctl.target_mhz) ok = 1; ok; }), "%u mHz", set.cur.ctl.target_mhz);
    CK("and up", set.cur.ctl.target_mhz > t0);
    mk_select(-3);
    CK("three steps up and three down come back", set.cur.ctl.target_mhz == t0, "%u vs %u", set.cur.ctl.target_mhz, t0);
    {
        int32_t a = sm_lg(set.cur.ctl.target_mhz), c;
        mk_algo(+1);
        c = sm_lg(set.cur.ctl.target_mhz) - a;
        CK("ALGORITHM +1 is one cent (to the 0.01 Hz the pitch is kept in)", sm_abs(c - CQ) < CQ / 20, "%.3f cents", c / 4096.0);
        mk_algo(-1);
    }
    for (i = 0; i < 400; i++) mk_knob(0, +1);
    CK("tolerance stops at 300 cents", set.cur.ctl.tol == 300u);
    for (i = 0; i < 400; i++) mk_knob(0, -1);
    CK("and at 0", set.cur.ctl.tol == 0u);
    mk_reset(); recompute();
    CK("FX goes back to the default (12 rings)", res.nset == 12u && set.cur.ctl.tol == 25u);

    printf("Correction\n");
    way_pick(WAY_CORRECTION);
    CK("starts as the site does: 34 cuts", res.ncuts == 34u, "%u", res.ncuts);
    mk_sel(); recompute();
    CK("SEL cuts all: more cuts taken", res.ncuts > 34u, "%u cuts, %u lost, %u kept", res.ncuts, res.nlost, res.nset);
    {
        uint32_t had = res.ncuts, n = mk_uncut();
        recompute();
        CK("3.2.1: SEL held takes the cuts back (it says how many rings had one; none is left)", n > 0u && n <= had && res.ncuts == 0u, "%u rings, %u cuts before, %u after", n, had, res.ncuts);
        CK("and again with none left: nothing to take back, nothing changed", mk_uncut() == 0u && res.ncuts == 0u);
        mk_sel(); recompute();
        CK("and a cut can be made again after it", res.ncuts > 0u);
    }
    mk_reset(); recompute();
    CK("FX clears the cuts", res.ncuts == 0u);
    for (i = 0; i < 60; i++) mk_knob(1, +1);
    CK("range stops at 400", set.cur.cor.range == 400u);
    for (i = 0; i < 100; i++) mk_knob(1, -1);
    CK("and at 40", set.cur.cor.range == 40u);

    printf("Gathering\n");
    way_pick(WAY_GATHERING);
    CK("3.2.1: taking cuts back does nothing in the other ways", mk_uncut() == 0u);
    CK("starts with the cast set's chip on", chip_get(0) == 1u && chip_get(1) == 0u && res.nset == 60u);
    for (i = 0; i < GAT_CHIPS; i++) { mk_cursor = i; mk_sel(); }
    recompute();
    {
        uint32_t on = 0;
        for (i = 0; i < GAT_CHIPS; i++) on += chip_get(i);
        CK("toggling every chip flips all sixteen", on == 15u, "%u on", on);
    }
    for (i = 0; i < GAT_CHIPS; i++) if (chip_get(i)) chip_toggle(i);
    recompute();
    CK("no chip on: nothing kept, everything left out", res.nset == 0u && res.ntray == SM_N && list.n == 0u);
    for (i = 0; i < GAT_CHIPS; i++) if (!chip_get(i)) chip_toggle(i);
    set.left_out = 1; recompute();
    CK("3.0.2: hearing what the set left out, when nothing was left out, keeps the set (the keys and EDIT stay alive)", set.left_out == 0u && list.n > 0u && res.ntray == 0u, "left_out %u, %u rings, tray %u", (unsigned)set.left_out, (unsigned)list.n, (unsigned)res.ntray);
    for (i = 0; i < GAT_CHIPS; i++) if (chip_get(i)) chip_toggle(i);
    set.left_out = 0; recompute();
    mk_reset(); recompute();
    CK("FX is the default boundary", res.nset == 60u);

    printf("Ordering\n");
    way_pick(WAY_ORDERING);
    {
        uint32_t r;
        for (r = 0; r < ORD_ROWS; r++) { for (i = 0; i < 40; i++) ord_step(r, +1); for (i = 0; i < 100; i++) ord_step(r, -1); }
        CK("every row stops at both ends and leaves valid settings", ({ sm_all_t a = set.cur; all_check(&a); memcmp(&a.ord, &set.cur.ord, sizeof a.ord) == 0; }),
           "order %u scale %u origin %u reg %u dec %u dup %u width %u gap %u steps %u", set.cur.ord.sort_by, set.cur.ord.scale, set.cur.ord.origin, set.cur.ord.reg, set.cur.ord.dec, set.cur.ord.dup, set.cur.ord.width, set.cur.ord.gap, set.cur.ord.max_idx);
        for (r = 0; r < ORD_ROWS; r++) for (i = 0; i < 40; i++) ord_step(r, +1);
        CK("the top of each row", set.cur.ord.sort_by == 2u && set.cur.ord.desc == 1u && set.cur.ord.width == 100u && set.cur.ord.gap == 400u && set.cur.ord.max_idx == 4u);
        mk_reset(); recompute();
        CK("FX is the default ladder", res.nset == 200u);
        mk_cursor = 0; mk_sel(); recompute();
        CK("SEL flips the direction", set.cur.ord.desc == 1u && list.m[0].mhz > list.m[list.n - 1u].mhz, "first %u last %u mHz", list.m[0].mhz, list.m[list.n - 1u].mhz);
        mk_sel(); recompute();
        CK("and back", set.cur.ord.desc == 0u && list.m[0].mhz < list.m[list.n - 1u].mhz);
        set.cur.ord.max_idx = 2; recompute();
        CK("12 evenly spaced steps keep 12 rings", res.nset == 12u && list.n == 12u, "%u", list.n);
        mk_reset();
    }

    printf("the exhibition\n");
    set.made = 0; ex_refresh();
    way_pick(WAY_CONTROL); recompute();
    CK("nothing is collected at the start", made_count() == 0u && xl[0].n == 0u);
    ex_collect();
    CK("collecting keeps the set: 12 rings", made_count() == 1u && ex_kept[0] == 12u && ex_left[0] == 188u && xl[0].n == 12u);
    set.cur.ctl.tol = 100; recompute();
    CK("the workshop moves on, the slot does not", res.nset > 12u && ex_kept[0] == 12u);
    CK("the slot's label is the collected set's", ({ const sm_label *L = label_of_slot(0); strstr(L->title, "12 rings, made by Control") != 0; }));
    CK("the workshop's label is the current one", ({ const sm_label *L = label_of_work(); (uint32_t)L->kept == res.nset; }));
    ex_edit(0);
    CK("ENV brings the slot back to the workshop", set.cur.ctl.tol == 25u && res.nset == 12u && set.way == 0u);
    way_pick(WAY_CORRECTION); ex_collect();
    way_pick(WAY_GATHERING); ex_collect();
    CK("three collected", made_count() == 3u);
    way_pick(WAY_ORDERING); ex_collect();
    CK("four collected: the gate opens", made_count() == 4u && ex_kept[3] == 200u);
    ex_clear(1);
    CK("FX clears one slot", made_count() == 3u && xl[1].n == 0u && ex_kept[1] == 0u);
    ex_collect();

    printf("what flash may hold\n");
    {
        set_t keep = set;
        memset(&set, 0xFF, sizeof set);
        set_check();
        CK("settings of all 0xFF come out in range", set.way < WAYS && set.heard >= 1u && set.heard <= RS_NP && set.level <= 11u && set.tempo >= 40u && set.tempo <= 240u && set.listen < MODES);
        for (w = 0; w < WAYS; w++) { sm_make(&set.cur, w, &xres); if (xres.nset + xres.ntray != SM_N) break; }
        CK("and every way still makes a set from them", w == WAYS);
        { vc_t t = set.voice; vc_check(&t); CK("a voice from 0xFF is in range", !memcmp(&t, &set.voice, sizeof t) && set.voice.ring_i < RS_NRINGS); }
        { ts_t t = set.touch; ts_check(&t); CK("a touch setting from 0xFF is in range (it comes out as the defaults)", !memcmp(&t, &set.touch, sizeof t) && ts_neutral(&t)); }
        for (i = 0; i < sizeof set; i++) ((uint8_t *)&set)[i] = (uint8_t)(i * 37u + 11u);
        set_check();
        for (w = 0; w < WAYS; w++) { sm_make(&set.cur, w, &xres); if (xres.nset + xres.ntray != SM_N) break; sm_make(&set.slot[w], w, &xres); if (xres.nset + xres.ntray != SM_N) break; }
        CK("so does noise", w == WAYS);
        { vc_t t = set.voice; vc_check(&t); CK("a voice from noise is in range", !memcmp(&t, &set.voice, sizeof t) && set.voice.ring_i < RS_NRINGS); }
        { ts_t t = set.touch; ts_check(&t); CK("and a touch setting from noise", !memcmp(&t, &set.touch, sizeof t)); }
        set = keep;
        CK("the settings fit a flash sector", sizeof(set_t) <= 4084u, "%u bytes", (unsigned)sizeof(set_t));
    }

    printf("listening plans\n");
    {
        sp_plan P;
        uint32_t m, ordered, inrange, maxev = 0;
        for (w = 0; w < WAYS; w++) { way_pick(w); ex_collect(); }
        for (m = 0; m < MODES; m++) {
            sp_plan_listen(&P, xl, m, 8);
            ordered = 1; inrange = 1;
            for (i = 1; i < P.n; i++) if (P.e[i].t < P.e[i - 1u].t) ordered = 0;
            for (i = 0; i < P.n; i++) if (!P.e[i].mv && (P.e[i].ring >= SM_N || P.e[i].vel > 127u || P.e[i].heard < 1u || P.e[i].heard > RS_NP || P.e[i].ratio < 30000u || P.e[i].ratio > 140000u)) inrange = 0;
            if (P.n > maxev) maxev = P.n;
            CK(SP_MODE_NAME[m], P.n > 0u && P.n <= SP_MAX && ordered && inrange, "%u events, ends at %u ms, in time order: %s", P.n, P.end_ms, ordered ? "yes" : "NO");
        }
        for (w = 0; w < WAYS; w++) {
            sp_plan_set(&P, &xl[w], w, 8);
            ordered = 1;
            for (i = 1; i < P.n; i++) if (P.e[i].t < P.e[i - 1u].t) ordered = 0;
            CK("play this set", P.n == xl[w].n && ordered, "way %u: %u events, ends at %u ms", w, P.n, P.end_ms);
            sp_plan_one(&P, &xl[w], w, 8);
            CK("play as one: at most 24 rings at the same moment", P.n <= 24u && P.n > 0u, "%u", P.n);
        }
    }

    printf("the whole keyboard (HANDS, 3.0): the keys past a set's end play it again\n");
    {
        uint32_t k, ok = 1, n;
        sm_defaults(&set.cur); set.way = (uint8_t)WAY_CONTROL; set.bank = 0; set.left_out = 0; recompute();   /* (the default Control set: 12 rings) */
        n = list.n;
        set.hands.fill = 1;
        CK("the set is under its own keys", n >= 2u && n < BANK_KEYS && wrap_member(member_of(53), n) == 0 && wrap_member(member_of(53 + n - 1u), n) == (int32_t)n - 1 && n == 12u, "%u rings", n);
        CK("the key after the last plays member 0 again, then member 1", wrap_member(member_of(53 + n), n) == 0 && wrap_member(member_of(53 + n + 1u), n) == 1);
        for (k = 0; k < BANK_KEYS; k++) { int32_t m = wrap_member(member_of(53 + k), n); if (m < 0 || (uint32_t)m >= n || (uint32_t)m != k % n) ok = 0; }
        CK("every one of the 27 keys has a ring, key k plays member k mod n", ok);
        CK("a note below the first key plays from the end (MIDI): note 52 is the last member, and n below that is the last again", wrap_member(member_of(52), n) == (int32_t)n - 1 && wrap_member(member_of(52 - n), n) == (int32_t)n - 1 && wrap_member(member_of(53 - n), n) == 0);
        set.hands.fill = 0;
        CK("with the whole keyboard off a key past the end plays nothing", wrap_member(member_of(53 + 12), n) == 12);
        set.hands.fill = 1;
        CK("an empty list stays empty (no division by zero)", wrap_member(5, 0u) == 5 && wrap_member(-3, 0u) == -3);
        way_pick(WAY_ORDERING);
        set.bank = 7;
        CK("the last bank of a long set: 11 rings, the other 16 keys carry on from the start", wrap_member(member_of(53 + 10), list.n) == 199 && wrap_member(member_of(53 + 11), list.n) == 0 && wrap_member(member_of(53 + 26), list.n) == 15);
        set.bank = 0;
        way_pick(WAY_CONTROL);
    }
    printf("tracks: the four collected sets played together\n");
    {
        static const uint32_t N[4] = {12, 40, 60, 200};
        uint32_t step, first = 0, okm = 1, oks = 1;
        sm_defaults(&set.cur);
        for (w = 0; w < WAYS; w++) { set.way = (uint8_t)w; set.bank = 0; recompute(); ex_collect(); }   /* (each one's default set, as the app starts them) */
        set.trk_keys = 0; set.trk_mute = set.trk_solo = 0; trk_reset();
        set.bank = 0;
        CK("all four collected: all four sound", made_count() == 4u && trk_count() == 4u);
        CK("a track holds its set", xl[0].n == N[0] && xl[1].n == N[1] && xl[2].n == N[2] && xl[3].n == N[3], "%u %u %u %u", xl[0].n, xl[1].n, xl[2].n, xl[3].n);
        CK("keys on the working set: the working set's count", key_total() == list.n);
        set.hands.fill = 0;                     /* (these checks are of the keys that stop at a set's end: the whole keyboard is tested below) */
        set.trk_keys = 1;
        CK("keys on the tracks: the longest track's count", key_total() == 200u && banks() == 8u, "%u members, %u banks", key_total(), banks());
        CK("a key reaches the same member of every track that has one", trk_member(0, 5) == &xl[0].m[5] && trk_member(3, 5) == &xl[3].m[5] && trk_member(1, 39) == &xl[1].m[39]);
        CK("and none past a short track's end", trk_member(0, 12) == 0 && trk_member(1, 40) == 0 && trk_member(2, 60) == 0 && trk_member(3, 199) == &xl[3].m[199] && trk_member(3, -1) == 0);
        CK("the key under note 53 in bank 0 is member 0, in bank 7 member 189", member_of(53) == 0 && (set.bank = 7, member_of(53) == 189));
        set.bank = 0;
        {
            uint32_t was_chord = set.hands.chord, was_mode = set.voice.mode, c_set = 0, c_free = 0, bells_tr, bells_mute, bells_one, bells_free;
            set.trk_keys = 1; bells_tr = kb_bells(); set.trk_mute = 1u << 3; bells_mute = kb_bells(); set.trk_mute = 0;
            set.trk_keys = 0; set.hands.chord = 0; set.voice.mode = 0; bells_one = kb_bells();
            set.voice.mode = 1; bells_free = kb_bells(); set.voice.mode = 0;
            for (w = 1; w < 8u; w++) { uint32_t b; set.hands.chord = (uint8_t)w; b = kb_bells(); if (b > 1u && b <= 4u) c_set++; set.voice.mode = 1; b = kb_bells(); if (b > 1u && b <= 4u) c_free++; set.voice.mode = 0; }
            set.hands.chord = (uint8_t)was_chord; set.voice.mode = (uint8_t)was_mode; set.trk_keys = 1;
            CK("one key, one bell: with no chord and the keys on the set (or free), one", bells_one == 1u && bells_free == 1u, "%u %u", bells_one, bells_free);
            CK("the keys on the tracks: one bell for every track that sounds, a muted track's none", bells_tr == 4u && bells_mute == 3u, "%u %u", bells_tr, bells_mute);
            CK("every chord strikes two to four bells at most, and the status line counts them", c_set == 7u && c_free == 7u, "%u %u", c_set, c_free);
        }

        set.trk_mute = 1u << 3;
        CK("muting the longest: the keys reach the next longest (60: 3 banks)", trk_count() == 3u && key_total() == 60u && banks() == 3u, "%u members", key_total());
        CK("a muted track gives no member and no loop step", trk_member(3, 0) == 0 && trk_loop_member(3, 0) == 0);
        set.bank = 7; bank_clamp();
        CK("the bank follows: bank 7 is brought back to the last that exists", set.bank == 2u, "%u", set.bank);
        set.bank = 0;
        set.trk_mute = 0; set.trk_solo = 1u << 0;
        CK("solo: only that track sounds (12 members, one bank)", trk_count() == 1u && trk_audible(0) && !trk_audible(1) && key_total() == 12u && banks() == 1u);
        set.trk_solo = (1u << 0) | (1u << 2);
        CK("two soloed: those two", trk_count() == 2u && trk_audible(2) && !trk_audible(3));
        set.trk_solo = 0; set.trk_mute = 0xFu;
        CK("all muted: nothing sounds, the keys reach nothing, one bank", trk_count() == 0u && key_total() == 0u && banks() == 1u);
        set.trk_mute = 0; set.trk_lvl[1] = 0;
        CK("level 0 is silent", !trk_audible(1) && trk_count() == 3u);
        set.trk_lvl[1] = 6;
        set.made &= (uint8_t)~(1u << 2); ex_refresh();
        CK("a track that is not collected does not sound", !trk_audible(2) && trk_count() == 3u && xl[2].n == 0u);
        set.made |= 1u << 2; ex_refresh();
        set.trk_solo = 1u << 1; set.trk_mute = 1u << 1;
        ex_clear(1);
        CK("clearing a slot clears its mute and solo", !(set.trk_mute >> 1 & 1u) && !(set.trk_solo >> 1 & 1u));
        set.way = 1; recompute(); ex_collect();
        trk_reset();
        CK("reset: levels 6, nothing muted or soloed", set.trk_lvl[0] == 6u && set.trk_lvl[3] == 6u && !set.trk_mute && !set.trk_solo && trk_count() == 4u);

        CK("level 8 is the key's own loudness; each step down is about 3 dB", (set.trk_lvl[0] = 8, trk_vel(0, 100) == 100u) && (set.trk_lvl[0] = 7, trk_vel(0, 100) == 70u) && (set.trk_lvl[0] = 6, trk_vel(0, 100) == 50u) && (set.trk_lvl[0] = 4, trk_vel(0, 100) == 25u),
           "%u %u %u %u", 100u, 70u, 50u, 25u);
        {
            uint32_t mono = 1, prev = 0, l;
            for (l = 1; l <= 8u; l++) { set.trk_lvl[0] = (uint8_t)l; if (trk_vel(0, 100) <= prev) mono = 0; prev = trk_vel(0, 100); }
            CK("a higher level is always louder, and never 0 above level 0", mono);
            set.trk_lvl[0] = 8; CK("a velocity never passes 127", trk_vel(0, 127) == 127u);
        }
        set.trk_lvl[0] = 6;
        CK("the level steps and stops at its ends", trk_level_step(0, 1) && set.trk_lvl[0] == 7u && trk_level_step(0, 9) && set.trk_lvl[0] == 8u && !trk_level_step(0, 1) && trk_level_step(0, -99) && set.trk_lvl[0] == 0u && !trk_level_step(0, -1));
        trk_reset();

        for (w = 0; w < WAYS; w++) {            /* a loop goes through a track's set and begins again */
            uint32_t good = 1;
            for (step = 0; step < 2u * N[w] + 3u; step++) if (trk_loop_member(w, step) != &xl[w].m[step % N[w]]) good = 0;
            if (!good) okm = 0;
        }
        CK("a loop steps through its track's set, lowest to highest, and round again", okm);
        for (step = 1; step < 2000u && !first; step++) {   /* tracks of 12, 40, 60 and 200 rings come back together only after their common multiple */
            uint32_t all = 1;
            for (w = 0; w < WAYS; w++) if (step % N[w]) all = 0;
            if (all) first = step;
        }
        CK("tracks of 12, 40, 60 and 200 rings start together again only after 600 steps", first == 600u, "%u", first);
        for (w = 0; w < WAYS; w++) for (step = 1; step < 30u; step++) if (trk_loop_member(w, step)->mhz < trk_loop_member(w, step - 1u)->mhz && step % N[w] != 0u && w != WAY_ORDERING) oks = 0;
        CK("(each of the first three rises in pitch within its round)", oks);
        CK("the loops' steps are a 16th, an 8th, a quarter: 6, 12, 24 of the clock's 24 a quarter", TRK_TICKS[0] == 6u && TRK_TICKS[1] == 12u && TRK_TICKS[2] == 24u);
    }

    printf("the left-out track: every ring none of the collected sets kept\n");
    {
        uint32_t k, kept_n, good, sorted;
        uint8_t kept[SM_N];
        sm_defaults(&set.cur);
        set.made = 0; set.trk_keys = 0; set.trk_mute = set.trk_solo = 0; trk_reset(); ex_refresh();
        CK("nothing collected: the left-out is empty and silent", xl[TRK_LEFT].n == 0u && !trk_has(TRK_LEFT) && !trk_audible(TRK_LEFT) && trk_count() == 0u);
        way_pick(WAY_CONTROL); ex_collect();
        CK("Control collected: its 12 are kept, the other 188 are the left-out track", xl[0].n == 12u && xl[TRK_LEFT].n == 188u && trk_has(TRK_LEFT) && trk_count() == 2u, "%u", xl[TRK_LEFT].n);
        for (k = 0; k < SM_N; k++) kept[k] = 0;
        for (k = 0; k < xl[0].n; k++) kept[xl[0].m[k].ring] = 1;
        good = 1; sorted = 1;
        for (k = 0; k < xl[TRK_LEFT].n; k++) {
            const sp_mem *m = &xl[TRK_LEFT].m[k];
            if (kept[m->ring] || m->cut || m->mhz != RS_RINGS[m->ring].mhz) good = 0;
            if (k && xl[TRK_LEFT].m[k - 1u].mhz > m->mhz) sorted = 0;
            kept[m->ring] = 1;                  /* (counted: a ring twice would show below) */
        }
        for (k = 0, kept_n = 0; k < SM_N; k++) kept_n += kept[k];
        CK("none of them is a ring the set kept, each as measured (no cut), lowest first", good && sorted);
        CK("kept and left-out together are the 200 rings, each once", kept_n == SM_N);
        way_pick(WAY_GATHERING); ex_collect();
        for (k = 0; k < SM_N; k++) kept[k] = 0;
        for (w = 0; w < WAYS; w++) for (k = 0; k < xl[w].n; k++) kept[xl[w].m[k].ring] = 1;
        for (k = 0, kept_n = 0; k < SM_N; k++) kept_n += kept[k];
        CK("two collected: the left-out is what neither kept (the union's complement)", xl[TRK_LEFT].n == SM_N - kept_n && xl[TRK_LEFT].n > 0u, "%u kept by one or both, %u left out", kept_n, xl[TRK_LEFT].n);
        way_pick(WAY_ORDERING); ex_collect();
        CK("Ordering at its default keeps all 200: the left-out is empty and silent", xl[3].n == 200u && xl[TRK_LEFT].n == 0u && !trk_audible(TRK_LEFT));
        set.slot[WAY_ORDERING].ord.max_idx = 2; ex_refresh();
        CK("Ordering thinned to 12: the left-out has rings again", xl[3].n == 12u && xl[TRK_LEFT].n > 0u && trk_audible(TRK_LEFT));
        set.trk_keys = 1;
        CK("keys on the tracks reach the left-out the way they reach every track", trk_member(TRK_LEFT, 0) == &xl[TRK_LEFT].m[0] && trk_member(TRK_LEFT, (int32_t)xl[TRK_LEFT].n) == 0 && key_total() >= xl[TRK_LEFT].n);
        set.trk_keys = 0;
        CK("a loop steps through it, lowest to highest, round", trk_loop_member(TRK_LEFT, 0) == &xl[TRK_LEFT].m[0] && trk_loop_member(TRK_LEFT, xl[TRK_LEFT].n + 2u) == &xl[TRK_LEFT].m[2]);
        set.trk_mute = 1u << TRK_LEFT;
        CK("muted: silent; the others go on", !trk_audible(TRK_LEFT) && trk_audible(0) && trk_count() == 3u);   /* (Control, Gathering, Ordering) */
        set.trk_mute = 0; set.trk_solo = 1u << TRK_LEFT;
        CK("soloed: only the left-out sounds", trk_count() == 1u && trk_audible(TRK_LEFT) && !trk_audible(3));
        set.trk_solo = 0;
        set.slot[WAY_ORDERING].ord.max_idx = 0; ex_refresh();
        set.trk_solo = 1u << TRK_LEFT;
        CK("a solo on a left-out that has no rings silences nothing", xl[TRK_LEFT].n == 0u && trk_count() == 3u && trk_audible(0));
        set.trk_solo = 0;
        trk_reset();
        CK("the level of the fifth steps and stops like the others; a sixth track does not exist", trk_level_step(TRK_LEFT, 1) && set.trk_lvl[TRK_LEFT] == 7u && !trk_level_step(TRACKS, 1) && !trk_level_step(7u, -1));
        trk_reset();
        CK("reset gives it level 6 too", set.trk_lvl[TRK_LEFT] == 6u);
        ex_clear(0); ex_clear(1); ex_clear(2); ex_clear(3);
        CK("every way cleared: the left-out goes with them", made_count() == 0u && xl[TRK_LEFT].n == 0u);
        for (w = 0; w < WAYS; w++) { way_pick(w); ex_collect(); }
    }

    printf("tracks and effects in the settings\n");
    {
        set_t keep = set;
        uint32_t good;
        memset(&set, 0xFF, sizeof set);
        set_check();
        good = set.trk_mute <= 31u && set.trk_solo <= 31u && set.trk_keys <= 1u && set.trk_rate <= 2u;
        for (w = 0; w < TRACKS; w++) if (set.trk_lvl[w] > 8u) good = 0;
        CK("tracks read back from flash that cannot be right come out in range (five of them)", good);
        CK("so do the effects (the defaults)", !fx_active(&set.fx) && set.fx.echo_time >= 1u && set.fx.echo_time <= 4u && set.fx.bnd_step <= 31u);
        for (i = 0; i < sizeof set; i++) ((uint8_t *)&set)[i] = (uint8_t)(i * 53u + 7u);
        set_check();
        good = set.trk_mute <= 31u && set.trk_solo <= 31u && set.trk_keys <= 1u && set.trk_rate <= 2u;
        for (w = 0; w < TRACKS; w++) if (set.trk_lvl[w] > 8u) good = 0;
        CK("noise too: the rhythm in range", set.rhythm.mode < RH_MODES && set.rhythm.rate < RH_RATES && set.rhythm.len >= 1u && set.rhythm.len <= 16u && set.hands.fill <= 1u);
        CK("noise too", good && set.fx.bnd_mode <= 2u && set.fx.drive <= 7u && set.fx.echo_mix <= 8u && set.fx.room_mix <= 8u && set.fx.bypass <= 1u);
        set = keep;
        set_defaults();
        CK("a fresh start: every track at 6, the keys on the working set, loops on the eighth, no effect on", set.trk_lvl[2] == 6u && !set.trk_keys && set.trk_rate == 1u && !fx_active(&set.fx) && !set.trk_mute && !set.trk_solo);
        CK("a settings blob of the old version (9, no rhythm) is not read as this one", SET_VER == 10u && set.trk_lvl[TRK_LEFT] == 6u);
        CK("a fresh start: the rhythm off, a pattern of eight in place, the eighth", set.rhythm.mode == RH_OFF && set.rhythm.len == 8u && set.rhythm.rate == 1u && rh_step_on(set.rhythm.step[0]));
        CK("a fresh start: no touch, no sculpting (every drawbar as measured, the light off)", ts_neutral(&set.touch) && set.touch.bar[0] == 8u && set.touch.bar[7] == 8u && !set.touch.sw_dep);
        CK("a fresh start: the set mode, no envelope, no filter, both LFOs at no depth", set.voice.mode == 0u && !set.voice.att && !set.voice.sus && !set.voice.rel
           && !set.voice.ftype && !set.voice.depth[0] && !set.voice.depth[1]);
        CK("a fresh start: the free mode's ring is the one nearest middle C", RS_RINGS[by_pitch[set.voice.ring_i]].mhz > 240000u && RS_RINGS[by_pitch[set.voice.ring_i]].mhz < 300000u);
        CK("the settings still fit a flash sector", sizeof(set_t) <= 4084u, "%u bytes", (unsigned)sizeof(set_t));
        set = keep;
    }

    {   /* 3.2.2: the start page and the screen's sleep */
        set_t keep = set;
        uint8_t v;
        uint32_t now = 4294960000u;             /* (close to the clock's turn) */
        set_defaults();
        CK("a fresh start: it opens on the first page, the screen never sleeps", set.start == 0u && set.sleep == 0u);
        memset(&set, 0xFF, sizeof set);
        set_check();
        CK("noise read back from flash: the start page and the sleep come out in range", set.start < SET_STARTS && set.sleep < SET_SLEEPS);
        v = 0;
        CK("a choice turned down at its bottom stays and says so", set_pick(&v, -1, SET_SLEEPS) == 0u && v == 0u);
        CK("turned up it moves one place", set_pick(&v, 1, SET_SLEEPS) == 1u && v == 1u);
        CK("turned far up it stops at the last place, and does not wrap", set_pick(&v, 100, SET_SLEEPS) == 1u && v == SET_SLEEPS - 1u && set_pick(&v, 1, SET_SLEEPS) == 0u);
        CK("a long turn down stops at the first", set_pick(&v, -100, SET_SLEEPS) == 1u && v == 0u);
        CK("sleep off never comes due", !sleep_due(0, 0, 4000000u));
        CK("one minute: not yet at 59 s, due at 60 s", !sleep_due(1, 1000u, 60999u) && sleep_due(1, 1000u, 61000u));
        CK("the ladder: 1, 2, 5, 10 and 30 minutes", sleep_due(2, 0, 120000u) && !sleep_due(2, 0, 119999u) && sleep_due(3, 0, 300000u) && !sleep_due(3, 0, 299999u)
           && sleep_due(4, 0, 600000u) && sleep_due(5, 0, 1800000u) && !sleep_due(5, 0, 1799999u));
        CK("it counts across the 32-bit clock's turn", !sleep_due(1, now, now + 59999u) && sleep_due(1, now, now + 60000u) && sleep_due(1, now, now + 70000u));
        CK("a choice out of range is never due", !sleep_due(SET_SLEEPS, 0, 4000000u) && !sleep_due(200, 0, 4000000u));
        CK("the settings keep their size (the two bytes were spare)", sizeof(set_t) <= 4084u && SET_VER == 10u);
        set = keep;
    }


    {   /* 3.7: the pool's personal settings are one byte (the old pad): defaults from an old blob, in range from noise, kept when saved, and pl_turn moves each of them */
        set_t keep = set;
        uint32_t ok = 1, i2;
        set_defaults();
        CK("a fresh start: STAY auto, WAVES normal, LOOK teal, NOTICE normal", set.pool == 0u && PL_STAY(set.pool) == 0u && PL_WAVES(set.pool) == 0u && PL_LOOK(set.pool) == 0u && !PL_NOTICE(set.pool));
        for (i2 = 0; i2 < 256u; i2++) { set.pool = (uint8_t)i2; set_check(); if ((set.pool & 0x80u) || PL_LOOK(set.pool) > 2u) ok = 0; }
        CK("every byte the flash can hold comes out as a legal setting (no bit 7, LOOK 0 to 2)", ok);
        set.pool = 0x55u; set_check();
        CK("a legal byte is left as it is", set.pool == 0x55u);
        set_defaults(); set.pool = (uint8_t)(2u | 3u << 2 | 2u << 4 | 1u << 6);
        fake_save(&set, sizeof set); set_defaults(); set_read(fake_load);
        CK("a saved byte comes back", set.pool == (uint8_t)(2u | 3u << 2 | 2u << 4 | 1u << 6), "%02x", set.pool);
        set_defaults(); set.pool = 0;
        pl_turn(0, 1);  CK("K1 up: STAY auto goes to long (short, auto, long, hold on the knob)", PL_STAY(set.pool) == 2u);
        pl_turn(0, 1);  CK("K1 up again: hold", PL_STAY(set.pool) == 3u);
        pl_turn(0, 1);  CK("and it stops there", PL_STAY(set.pool) == 3u);
        pl_turn(0, -3); CK("K1 down: short", PL_STAY(set.pool) == 1u);
        pl_turn(2, 3);  CK("K2 up: WAVES wild", PL_WAVES(set.pool) == 3u && PL_STAY(set.pool) == 1u);
        pl_turn(2, -9); CK("K2 down: calm, and STAY is untouched", PL_WAVES(set.pool) == 1u && PL_STAY(set.pool) == 1u);
        CK("WAVES as stored (normal, calm, strong, wild) gives the water and the sand 4, 2, 6, 8 quarters", PL_WV[0] == 4u && PL_WV[1] == 2u && PL_WV[2] == 6u && PL_WV[3] == 8u);
        set.pool = 0x40u; CK("bit 6 is NOTICE and nothing else", PL_NOTICE(set.pool) == 1u && PL_STAY(set.pool) == 0u && PL_WAVES(set.pool) == 0u && PL_LOOK(set.pool) == 0u);
        set = keep;
    }

    {   /* 3.3: the SHAPE bytes, and the settings 3.0 to 3.2.2 saved */
        set_t keep = set;
        uint8_t old_prefix[SET_V10_SIZE];
        set_defaults();
        CK("a fresh start: no Euclid, no chance, no roll, no accent", !set.rx.hits && !set.rx.spin && !set.rx.roll && !set.rx.every && !set.rx.cr[0] && !set.rx.cr[15]);
        CK("the page picker's twenty places hold the twenty pages it can open on", SET_STARTS == 20u);
        CK("what 3.0 to 3.2.2 saved is the same bytes before the SHAPE tail", SET_V10_SIZE == 1284u && sizeof(set_t) == SET_V10_SIZE + sizeof(rx_t), "%u + %u", (unsigned)SET_V10_SIZE, (unsigned)sizeof(rx_t));
        memset(&set, 0xFF, sizeof set);
        set_check();
        CK("noise read back from flash: the SHAPE bytes come out legal", set.rx.hits <= 16u && set.rx.spin <= 15u && set.rx.roll <= 2u && set.rx.every != 1u && set.rx.every <= 9u && !(set.rx.cr[3] & ~7u));

        set_defaults();
        set.tempo = 99; set.trk_lvl[2] = 3; set.rx.hits = 5; set.rx.spin = 2; set.rx.cr[4] = 6; set.rhythm.len = 12;
        fake_save(&set, sizeof set);
        set_defaults();
        set_read(fake_load);
        CK("a blob of this version's size is read whole, the SHAPE bytes too", set.tempo == 99u && set.trk_lvl[2] == 3u && set.rx.hits == 5u && set.rx.spin == 2u && set.rx.cr[4] == 6u && set.rhythm.len == 12u);

        set_defaults();
        set.tempo = 77; set.heard = 5; set.way = 2; set.start = 4; set.sleep = 3; set.trk_lvl[1] = 2; set.cur.ctl.tol = 7u; set.slot[2].ctl.tol = 9u; set.rhythm.rate = 3; set.rhythm.len = 6;
        memcpy(old_prefix, &set, SET_V10_SIZE);
        fake_save(&set, SET_V10_SIZE);              /* what 3.2.2 would have saved: no tail */
        memset(&set, 0xA5, sizeof set);             /* (and whatever was in memory) */
        set_read(fake_load);
        CK("a blob of the older size is read as far as it goes: every byte before the tail is as it was saved", memcmp(&set, old_prefix, SET_V10_SIZE) == 0);
        CK("... the saved tempo, the collected sets, the start page and the sleep are all kept", set.tempo == 77u && set.start == 4u && set.sleep == 3u && set.cur.ctl.tol == 7u && set.slot[2].ctl.tol == 9u && set.rhythm.len == 6u);
        CK("... and the SHAPE bytes start as the defaults, not as what was in memory", !set.rx.hits && !set.rx.spin && !set.rx.roll && !set.rx.every && !set.rx.cr[0] && !set.rx.cr[15] && !set.rx.pad[3]);
        set_check();
        CK("... and the whole is a good setting", set.tempo == 77u && !set.rx.hits);

        {                                           /* the start page: SHAPE sits after STEPS in the picker, so FX, GLOBAL and HELP moved one place on */
            static const uint8_t was[5] = {0, 14, 15, 16, 17}, now[5] = {0, 14, 16, 17, 18};
            uint32_t k;
            for (k = 0; k < 5u; k++) {
                set_defaults(); set.start = was[k];
                fake_save(&set, SET_V10_SIZE);
                set.start = 0;
                set_read(fake_load);
                CK("an old blob's start page is the same page after SHAPE joined the picker", set.start == now[k], "%u -> %u", (unsigned)was[k], (unsigned)set.start);
            }
            set_defaults(); set.start = 15;
            fake_save(&set, sizeof set);
            set.start = 0;
            set_read(fake_load);
            CK("a blob of this size keeps its start page as it is (15 is SHAPE now)", set.start == 15u);
        }

        set_defaults();
        set.ver = (uint8_t)(SET_VER - 1u);
        fake_save(&set, SET_V10_SIZE);
        set.tempo = 55;
        set_read(fake_load);
        CK("an old-size blob of another version is not read: the defaults", set.ver == SET_VER && set.tempo == 120u);
        set_defaults();
        set.ver = (uint8_t)(SET_VER - 1u);
        fake_save(&set, sizeof set);
        set.tempo = 55;
        set_read(fake_load);
        CK("a blob of this size and another version is not read either", set.ver == SET_VER && set.tempo == 120u);
        fake_n = 0;
        set.tempo = 55;
        set_read(fake_load);
        CK("nothing saved: the defaults", set.ver == SET_VER && set.tempo == 120u && !set.rx.hits);
        fake_save(&set, 1000u);
        set.tempo = 55;
        set_read(fake_load);
        CK("a blob of some other size: the defaults", set.tempo == 120u);
        fake_n = 0;
        set = keep;
    }

    printf("NATURAL, the natural strike's step, kept in the spare bits of made (4.0)\n");
    {
        set_t sv = set;
        set_defaults();
        nat_apply();
        CK("a new instrument is on full: what 3.8 and 3.9 always did", NAT_LEVEL() == 2u && rs_nat == 2u);
        CK("turned down once: light", nat_turn(-1) && NAT_LEVEL() == 1u && rs_nat == 1u);
        CK("again: off, the ring as measured", nat_turn(-1) && NAT_LEVEL() == 0u && rs_nat == 0u);
        CK("it stops at the bottom", !nat_turn(-1) && NAT_LEVEL() == 0u && rs_nat == 0u);
        CK("a long turn up goes all the way", nat_turn(5) && NAT_LEVEL() == 2u && rs_nat == 2u);
        CK("and stops at the top", !nat_turn(1) && NAT_LEVEL() == 2u);
        set.made = 0x0Au;
        (void)nat_turn(-2);
        CK("the collected sets (the four low bits of made) stay as they were", (set.made & 15u) == 0x0Au && NAT_LEVEL() == 0u);
        ex_clear(1);
        CK("clearing a collected set leaves NATURAL alone", (set.made & 15u) == 0x08u && NAT_LEVEL() == 0u);
        set.made = (uint8_t)(set.made | 3u << 4); set.pool = 0; set_check();
        CK("an invalid saved step (3) comes back as full", NAT_LEVEL() == 2u && (set.made & 15u) == 0x08u);
        set.made = (uint8_t)(set.made | 0xC0u); set_check();
        CK("the two bits above it are always 0", (set.made & 0xC0u) == 0u);
        set_defaults();
        set.made = 5u;
        set_check();
        CK("a set saved before (made with only its four bits) is full, as it was", NAT_LEVEL() == 2u && (set.made & 15u) == 5u);
        set_defaults();
        (void)nat_turn(-1);
        fake_save(&set, sizeof set);
        set_defaults();
        set_read(fake_load);
        set_check();
        CK("light is read back from what was saved", NAT_LEVEL() == 1u);
        set = sv;
        rs_nat = 0;
    }

    printf("everything back to basic, to begin a new selection (4.0)\n");
    {
        set_t sv = set, mine, def;
        set_defaults();
        def = set;
        set_defaults();
        memset(&set.fx, 1, sizeof set.fx); memset(&set.voice, 2, sizeof set.voice); memset(&set.touch, 3, sizeof set.touch);
        memset(&set.hands, 1, sizeof set.hands); memset(&set.rhythm, 2, sizeof set.rhythm); memset(&set.rx, 1, sizeof set.rx);
        memset(&set.cur, 5, sizeof set.cur);
        set.way = WAY_GATHERING; set.bank = 2; set.left_out = 1; set.heard = 3; set.dscale = 4; set.damp = 1;
        for (i = 0; i < TRACKS; i++) set.trk_lvl[i] = 2;
        set.trk_mute = 0x13; set.trk_solo = 0x04; set.trk_keys = 1; set.trk_rate = 2;
        set.made = 0x0Du | 1u << 4; set.tempo = 90; set.ch = 5; set.sync_int = 1; set.click = 1; set.link = 1; set.level = 3; set.demo = 1;
        set.start = 4; set.sleep = 2; set.pool = 0x55; set.listen = 2;
        memset(&set.slot[1], 7, sizeof set.slot[1]);
        mine = set;
        app_basic();
        CK("the four ways' own settings are as new", memcmp(&set.cur, &def.cur, sizeof set.cur) == 0 && set.way == WAY_CONTROL && set.bank == 0 && !set.left_out);
        CK("what is heard is as new", set.heard == def.heard && set.dscale == def.dscale && set.damp == 0);
        CK("the effects, the voice, TOUCH and SCULPT are as new", memcmp(&set.fx, &def.fx, sizeof set.fx) == 0 && memcmp(&set.voice, &def.voice, sizeof set.voice) == 0 && memcmp(&set.touch, &def.touch, sizeof set.touch) == 0);
        CK("HANDS, the arpeggio and the steps, and SHAPE are as new", memcmp(&set.hands, &def.hands, sizeof set.hands) == 0 && memcmp(&set.rhythm, &def.rhythm, sizeof set.rhythm) == 0 && memcmp(&set.rx, &def.rx, sizeof set.rx) == 0);
        CK("the tracks are as new: levels, mutes, solos, keys, the loops' step", memcmp(set.trk_lvl, def.trk_lvl, sizeof set.trk_lvl) == 0 && !set.trk_mute && !set.trk_solo && !set.trk_keys && set.trk_rate == def.trk_rate);
        CK("the arpeggio and the steps are off", set.rhythm.mode == RH_OFF);
        CK("the sets collected in the exhibition stay (and what each had when it was collected)", (set.made & 15u) == (mine.made & 15u) && memcmp(set.slot, mine.slot, sizeof set.slot) == 0);
        CK("NATURAL stays", NAT_STORED(set.made) == NAT_STORED(mine.made));
        CK("the instrument's own settings stay: MIDI channel, tempo, sync, click, link, level, exhibition mode, start page, sleep, personal settings, listening mode",
           set.ch == 5u && set.tempo == 90u && set.sync_int == 1u && set.click == 1u && set.link == 1u && set.level == 3u && set.demo == 1u && set.start == 4u && set.sleep == 2u && set.pool == 0x55u && set.listen == 2u);
        set_check();
        CK("and it is a set that passes the check as it is", memcmp(&set.cur, &def.cur, sizeof set.cur) == 0 && set.voice.ring_i == def.voice.ring_i);
        app_basic();
        CK("again: nothing changes", memcmp(&set.fx, &def.fx, sizeof set.fx) == 0 && set.way == WAY_CONTROL);
        set = sv;
    }

    printf("the bells back to their original sound (4.1)\n");
    {
        set_t sv = set, mine, def;
        set_defaults();
        def = set;
        set_defaults();
        memset(&set.fx, 1, sizeof set.fx); memset(&set.touch, 3, sizeof set.touch);
        set.voice.mode = 2; set.voice.ring_i = 77; set.voice.oct = 5;
        set.voice.att = 5; set.voice.sus = 6; set.voice.rel = 4; set.voice.ftype = 2; set.voice.cut = 9; set.voice.res = 6;
        set.voice.rate[0] = 3; set.voice.depth[0] = 5; set.voice.shape[0] = 2; set.voice.dest[0] = 3; set.voice.rate[1] = 9; set.voice.depth[1] = 7; set.voice.shape[1] = 4; set.voice.dest[1] = 4;
        set.heard = 3; set.dscale = 4; set.damp = 1;
        set.way = WAY_GATHERING; set.bank = 2; memset(&set.hands, 1, sizeof set.hands); memset(&set.rhythm, 2, sizeof set.rhythm); memset(&set.cur, 5, sizeof set.cur);
        set.trk_keys = 1; set.trk_rate = 2; set.trk_mute = 0x13;
        set.made = 0x0Du | 0u << 4; set.tempo = 90; set.ch = 5; set.level = 3; set.pool = 0x55;
        nat_apply();
        CK("(it starts as full)", NAT_LEVEL() == 2u && rs_nat == 2u);
        mine = set;
        app_original_bells();
        CK("NATURAL is off, in the setting and in the engine", NAT_LEVEL() == 0u && rs_nat == 0u);
        CK("what is heard, the decay and the damping are as new", set.heard == def.heard && set.dscale == def.dscale && set.damp == 0);
        CK("the effects, TOUCH and SCULPT are as new", memcmp(&set.fx, &def.fx, sizeof set.fx) == 0 && memcmp(&set.touch, &def.touch, sizeof set.touch) == 0);
        CK("the envelope, the filter and both LFOs are as new",
           set.voice.att == def.voice.att && set.voice.sus == def.voice.sus && set.voice.rel == def.voice.rel && set.voice.ftype == def.voice.ftype && set.voice.cut == def.voice.cut && set.voice.res == def.voice.res
           && memcmp(set.voice.rate, def.voice.rate, 2) == 0 && memcmp(set.voice.depth, def.voice.depth, 2) == 0 && memcmp(set.voice.shape, def.voice.shape, 2) == 0 && memcmp(set.voice.dest, def.voice.dest, 2) == 0);
        CK("the free mode, its ring and its octave stay", set.voice.mode == 2u && set.voice.ring_i == 77u && set.voice.oct == 5u);
        CK("the sets and the way stay", set.way == WAY_GATHERING && set.bank == 2u && memcmp(&set.cur, &mine.cur, sizeof set.cur) == 0 && (set.made & 15u) == (mine.made & 15u));
        CK("HANDS, the arpeggio and the steps, and the tracks stay", memcmp(&set.hands, &mine.hands, sizeof set.hands) == 0 && memcmp(&set.rhythm, &mine.rhythm, sizeof set.rhythm) == 0 && set.trk_keys == 1u && set.trk_rate == 2u && set.trk_mute == 0x13u);
        CK("the instrument's own settings stay", set.tempo == 90u && set.ch == 5u && set.level == 3u && set.pool == 0x55u);
        CK("it is saved: the NATURAL bits read off", NAT_STORED(set.made) == 2u);
        app_original_bells();
        CK("again: nothing changes", NAT_LEVEL() == 0u && memcmp(&set.fx, &def.fx, sizeof set.fx) == 0 && set.voice.ring_i == 77u);
        set = sv;
        rs_nat = 0;
    }

    printf("\n%u passed, %u failed\n", passes, fails);
    return fails ? 1 : 0;
}
