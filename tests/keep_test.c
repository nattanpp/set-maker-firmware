/* SPDX-License-Identifier: GPL-3.0-only */
/* KEEP (firmware/src/setkeep.h) on a computer: a take is recorded from the first key, ended by REC, and loops; an overdub lands where it is
 * played and Undo takes the pass out again; a key you hold is not struck over by the loop; the take ends at 65.5 seconds on its own; the
 * eight slots keep a take whole and refuse a damaged one. No platform: this file keeps the clock and the log of what the loop struck. Exits 1 if
 * anything fails.
 *
 *   cc -O2 -Wall -Ifirmware/src -o build/keep_test tests/keep_test.c && build/keep_test */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#define KP_ON(note, vel) do { lg_add(1, (note), (vel)); } while (0)
#define KP_OFF(note) do { lg_add(0, (note), 0); } while (0)
static void lg_add(uint32_t on, uint32_t note, uint32_t vel);
#include "setkeep.h"

static unsigned fails, passes;
static void check(const char *name, int ok, const char *detail)
{
    if (ok) { passes++; printf("  ok    %s", name); if (*detail) printf("  (%s)", detail); printf("\n"); }
    else { fails++; printf("  FAIL  %s  (%s)\n", name, detail); }
}
#define CK(name, cond, ...) do { char d_[200]; snprintf(d_, sizeof d_, "" __VA_ARGS__); check(name, (cond), d_); } while (0)

static struct { uint32_t on, note, vel; } lg[100000];
static uint32_t lg_n, ringing[4];
static void lg_add(uint32_t on, uint32_t note, uint32_t vel)
{
    if (lg_n < 100000u) { lg[lg_n].on = on; lg[lg_n].note = note; lg[lg_n].vel = vel; lg_n++; }
    if (on) ringing[note >> 5] |= 1u << (note & 31u); else ringing[note >> 5] &= ~(1u << (note & 31u));
}
static void lg_clear(void) { lg_n = 0; }
static uint32_t rings(uint32_t note) { return ringing[note >> 5] >> (note & 31u) & 1u; }
static uint32_t count_on(uint32_t note) { uint32_t i, c = 0; for (i = 0; i < lg_n; i++) c += lg[i].on && lg[i].note == note; return c; }
static uint32_t count_off(uint32_t note) { uint32_t i, c = 0; for (i = 0; i < lg_n; i++) c += !lg[i].on && lg[i].note == note; return c; }

static void reset(void)
{
    kp_t z = {KP_IDLE, KP_LEVELS, 0, 0, 0, 0, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}};
    kp = z;
    memset(&kp_take, 0, sizeof kp_take);
    memset(kp_info, 0, sizeof kp_info); kp_known = 0;
    memset(ringing, 0, sizeof ringing);
    lg_clear();
}
/* the player's keys */
static void key(uint32_t now, uint32_t on, uint32_t note, uint32_t vel) { kp_input(now, on, note, vel); }
/* run the loop's poll from a to b, every 10 ms */
static void run(uint32_t a, uint32_t b) { uint32_t t; for (t = a; t <= b; t += 10u) kp_poll(t); }

/* a take of two notes: 60 at 0..300, 64 at 500..800, ended at 1200: starts playing at 2400 */
static void take_two(void)
{
    reset();
    kp_rec_press(1000);
    key(1200, 1, 60, 100); key(1500, 0, 60, 0); key(1700, 1, 64, 80); key(2000, 0, 64, 0);
    kp_rec_press(2400);
}

static int fake_ok = 1;
static uint8_t fake[KP_NSLOT][4 + 4u * 0x1000u];
static int fake_load(uint32_t i, void *p, uint32_t n)
{
    if (i >= KP_NSLOT || !fake_ok || !fake[i][0] || n != (uint32_t)(fake[i][1] | fake[i][2] << 8 | fake[i][3] << 16)) return -1;
    memcpy(p, fake[i] + 4, n);
    return 0;
}
static int fake_save(uint32_t i, const void *p, uint32_t n)
{
    if (i >= KP_NSLOT || !fake_ok || n > 4u * 0x1000u - 12u) return -1;
    fake[i][0] = 1; fake[i][1] = (uint8_t)n; fake[i][2] = (uint8_t)(n >> 8); fake[i][3] = (uint8_t)(n >> 16);
    memcpy(fake[i] + 4, p, n);
    return 0;
}

static uint32_t sorted_ok(void)
{
    uint32_t i;
    for (i = 0; i < kp_take.h.n; i++) {
        if (kp_take.h.len && kp_take.e[i].t >= kp_take.h.len) return 0;
        if (i && kp_take.e[i].t < kp_take.e[i - 1u].t) return 0;
    }
    return 1;
}

int main(void)
{
    uint32_t i;

    CK("a take is exactly a flash slot", sizeof(kp_blob) == 16372u && sizeof(kp_ev) == 4u && sizeof(kp_head) == 12u, "%u B", (unsigned)sizeof(kp_blob));

    /* ---- recording */
    reset();
    kp_rec_press(1000);
    CK("REC with nothing kept waits (ARM)", kp.st == KP_ARM && kp_take.h.n == 0);
    run(1000, 1500);
    CK("a waiting take strikes nothing", lg_n == 0);
    key(1200, 1, 60, 100);
    CK("the first key starts the take", kp.st == KP_REC && kp.t0 == 1200 && kp_take.h.n == 1 && kp_take.e[0].t == 0 && kp_take.e[0].nk == (60u | 128u) && kp_take.e[0].vl == 100);
    key(1500, 0, 60, 0); key(1700, 1, 64, 80); key(2000, 0, 64, 0);
    CK("notes are kept with their times", kp_take.h.n == 4 && kp_take.e[1].t == 300 && kp_take.e[2].t == 500 && kp_take.e[3].t == 800 && kp_take.e[3].nk == 64u);
    kp_rec_press(2400);
    CK("REC again ends it: the loop is as long as the take", kp.st == KP_PLAY && kp_take.h.len == 1200, "len %u", kp_take.h.len);
    CK("... and plays at once", kp.t0 == 2400 && kp.next == 0);
    CK("the player's own notes were never struck by the loop", lg_n == 0);

    /* ---- the loop */
    kp_poll(2400);
    CK("at the top the first note strikes", lg_n == 1 && lg[0].on && lg[0].note == 60 && lg[0].vel == 100);
    run(2410, 2690);
    CK("it is held until its let-go", rings(60) && lg_n == 1);
    run(2700, 2900);
    CK("the let-go and the next note", !rings(60) && rings(64) && lg[2].note == 64 && lg[2].vel == 80, "%u events", lg_n);
    run(2910, 3190);
    CK("held to the end of its time", rings(64));
    run(3200, 3590);
    CK("the second note let go; nothing struck over the gap", !rings(64) && lg_n == 4);
    run(3600, 3600);
    CK("the loop wraps and strikes the first note again", lg_n == 5 && lg[4].on && lg[4].note == 60 && kp.t0 == 3600);
    run(3610, 4900);
    CK("every pass the same: three passes make three strikes of each note", count_on(60) == 3 && count_on(64) == 2, "60 x%u 64 x%u", count_on(60), count_on(64));

    /* a poll that comes late: a whole loop and more */
    kp_poll(4900 + 5000);
    CK("a poll that is a whole loop late does not loop for ever", kp.t0 <= 4900u + 5000u && kp_playing());

    /* ---- a key you hold is yours */
    take_two(); lg_clear();
    key(2390, 1, 60, 90);                        /* held as the loop comes round */
    kp_poll(2400);
    CK("the loop does not strike over a held key", count_on(60) == 0);
    run(2410, 2710);
    CK("... nor let it go", count_off(60) == 0);
    key(2800, 0, 60, 0);
    CK("the player's let-go is not recorded in a loop that only plays", kp_take.h.n == 4);

    /* the loop's note, then the player takes the same key: its let-go is not the loop's to cut */
    take_two(); lg_clear();
    kp_poll(2400);
    key(2500, 1, 60, 70);
    run(2510, 2900);
    CK("a note struck by the player after the loop's keeps ringing", count_off(60) == 0);

    /* ---- level */
    take_two(); lg_clear();
    CK("the level moves", kp_level_adjust(-3) && kp.level == 7 && !kp_level_adjust(100) == 0 && kp.level == KP_LEVELS);
    kp_level_adjust(-5);
    kp_poll(2400);
    CK("the loop strikes at its level", lg_n == 1 && lg[0].vel == 50, "vel %u", lg[0].vel);
    kp_level_adjust(-99);
    CK("the level stops at 1", kp.level == 1);
    take_two(); kp.level = 1; lg_clear();
    key(2400, 0, 5, 0);                          /* (a let-go that was never down: ignored) */
    kp_rec_press(2400); kp_rec_press(2410);
    CK("a velocity never reaches 0", kp_vel(1) == 1 && kp_vel(100) == 10);

    /* ---- overdub */
    take_two(); lg_clear();
    run(2400, 2800);                              /* 60 is struck and let go, 64 struck at 2900 */
    kp_rec_press(2810);                           /* pos 410 */
    CK("REC in the loop takes more notes (DUB)", kp.st == KP_DUB);
    key(2860, 1, 67, 90);                         /* pos 460 */
    run(2870, 2990);
    key(3000, 0, 67, 0);                          /* pos 600 */
    CK("the overdub lands where it was played, in order", kp_take.h.n == 6 && sorted_ok());
    {
        uint32_t t67 = 0, on67 = 0;
        for (i = 0; i < kp_take.h.n; i++) if ((kp_take.e[i].nk & 127u) == 67u) { on67 += kp_take.e[i].nk >> 7; t67 = t67 * 1000u + kp_take.e[i].t; }
        CK("... at the right places", on67 == 1 && t67 == 460u * 1000u + 600u, "%u", t67);
    }
    CK("the overdub is marked as the last pass", kp_layer() == 2);
    CK("the note you played did not sound twice", count_on(67) == 0);
    kp_rec_press(3010);                           /* back to the loop: pos 610 */
    CK("REC again goes back to the loop", kp.st == KP_PLAY);
    lg_clear();
    run(3020, 3600 + 620);
    CK("the next pass strikes the overdubbed note", count_on(67) == 1 && count_off(67) == 1, "on %u off %u", count_on(67), count_off(67));
    CK("undo takes the pass out", kp_undo(3700) == 1 && kp_take.h.n == 4 && kp_layer() == 0 && sorted_ok());
    CK("... a second undo finds nothing", kp_undo(3700) == 0);
    lg_clear();
    run(3710, 3710 + 2500);
    CK("the loop plays as it did before", count_on(67) == 0 && count_on(60) >= 2);

    /* an overdub left open: REC ends it with the note still down */
    take_two(); lg_clear();
    run(2400, 2500);
    kp_rec_press(2510);
    key(2600, 1, 70, 100);                        /* pos 200 */
    kp_rec_press(2700);                           /* pos 300: still held */
    {
        uint32_t off = 0;
        for (i = 0; i < kp_take.h.n; i++) if ((kp_take.e[i].nk & 127u) == 70u && !(kp_take.e[i].nk & 128u)) off = kp_take.e[i].t;
        CK("a note still down when the pass ends is let go there", off == 300 && sorted_ok(), "off at %u", off);
    }
    key(2800, 0, 70, 0);
    CK("its real let-go adds nothing", kp_take.h.n == 6);

    /* two layers: the second undo goes back to the take before */
    take_two();
    kp_rec_press(2500); key(2600, 1, 70, 100); key(2650, 0, 70, 0); kp_rec_press(2700);
    kp_rec_press(2800); key(2900, 1, 72, 100); key(2950, 0, 72, 0); kp_rec_press(3000);
    CK("a new pass commits the one before", kp_take.h.n == 8 && kp_layer() == 2);
    {
        uint32_t has72 = 0;
        CK("undo takes only the last", kp_undo(3000) && kp_take.h.n == 6 && sorted_ok());
        for (i = 0; i < kp_take.h.n; i++) has72 |= (kp_take.e[i].nk & 127u) == 72u;
        CK("... the pass before stays", !has72);
    }

    /* undo while a note of the pass rings */
    take_two(); lg_clear();
    kp_rec_press(2500); key(2600, 1, 70, 100); key(2650, 0, 70, 0); kp_rec_press(2700);
    run(2710, 3820);
    CK("a pass's notes sound on the next loop", rings(70) && count_on(70) == 1);
    kp_undo(3825);
    CK("after an undo nothing it kept still rings", !rings(70));

    /* ---- play and stop */
    take_two(); lg_clear();
    run(2400, 2950);
    CK("PLAY stops the loop and lets go what it holds", kp_play_press(2960) == 1 && kp.st == KP_STOP && !rings(64) && !rings(60));
    lg_clear(); run(2970, 4000);
    CK("a stopped loop strikes nothing", lg_n == 0);
    CK("PLAY starts it again from the top", kp_play_press(5000) == 1 && kp.st == KP_PLAY && kp.t0 == 5000);
    kp_poll(5000);
    CK("... and strikes the first note", count_on(60) == 1);
    kp_play_press(5100);
    kp_rec_press(5200);
    CK("REC with a stopped take plays it and takes more", kp.st == KP_DUB && kp.t0 == 5200);
    kp_rec_press(5300);
    kp_clear();
    CK("clear forgets the take", kp.st == KP_IDLE && kp_take.h.n == 0 && kp_take.h.len == 0 && !kp_busy());
    CK("PLAY with nothing kept does nothing", kp_play_press(6000) == 0 && kp.st == KP_IDLE);

    /* ---- a take cut short or left open */
    reset();
    kp_rec_press(0); key(100, 1, 60, 100); key(150, 0, 60, 0); kp_rec_press(180);
    CK("a take is at least a quarter of a second", kp_take.h.len == KP_MINLEN);
    reset();
    kp_rec_press(0); key(100, 1, 60, 100); key(600, 0, 60, 0); kp_rec_press(2000);
    CK("the loop is as long as the REC press says", kp_take.h.len == 1900, "%u", kp_take.h.len);
    reset();
    kp_rec_press(0); key(100, 1, 60, 100); key(150, 1, 62, 100); kp_rec_press(1100);
    {
        uint32_t o60 = 0, o62 = 0;
        for (i = 0; i < kp_take.h.n; i++) { if (kp_take.e[i].nk == 60u) o60 = kp_take.e[i].t + 1u; if (kp_take.e[i].nk == 62u) o62 = kp_take.e[i].t + 1u; }
        CK("notes still down at the end end with the loop", o60 == 1000u && o62 == 1000u && sorted_ok(), "%u %u", o60, o62);
    }
    reset();
    kp_rec_press(0); key(0, 1, 60, 100); kp_rec_press(0);
    CK("a take of one instant still has a length that holds it", kp_take.h.len >= KP_MINLEN && sorted_ok());
    reset();
    kp_rec_press(0); key(10, 1, 60, 100);
    key(10 + KP_TMAX + 50u, 0, 60, 0);
    CK("the take ends by itself at 65.5 s", kp.st == KP_PLAY && kp_take.h.len == KP_TMAX && sorted_ok(), "st %u len %u", kp.st, kp_take.h.len);
    reset();
    kp_rec_press(0); kp_rec_press(5);
    CK("REC pressed twice before any key goes back to nothing", kp.st == KP_IDLE && kp_take.h.n == 0);

    /* a take full of notes: it stops taking notes, never overruns, and what is held is still let go */
    reset();
    kp_rec_press(0);
    for (i = 0; i < 5000u; i++) { key(i * 10u, 1, 40 + (i & 31u), 100); if (i & 1u) key(i * 10u + 5u, 0, 40 + ((i - 1u) & 31u), 0); }
    CK("a full take stays within its slot", kp_take.h.n <= KP_MAX && sorted_ok(), "%u events", kp_take.h.n);
    kp_rec_press(60000);
    CK("... and ends cleanly", kp.st == KP_PLAY && sorted_ok() && kp_take.h.n <= KP_MAX);

    /* ---- the panic */
    take_two(); lg_clear();
    run(2400, 2950);
    kp_halt(2960);
    CK("the panic stops the loop and keeps the take", kp.st == KP_STOP && kp_take.h.n == 4 && kp.lh[0] == 0 && kp.lh[1] == 0);
    reset(); kp_rec_press(0); key(10, 1, 60, 100);
    kp_halt(400);
    CK("the panic during a take ends it and keeps it", kp.st == KP_STOP && kp_take.h.len >= KP_MINLEN && sorted_ok());
    reset(); kp_rec_press(0); kp_halt(10);
    CK("the panic while waiting stops waiting", kp.st == KP_IDLE);

    /* ---- the slots */
    take_two();
    memset(fake, 0, sizeof fake); fake_ok = 1;
    CK("a take that is playing is not saved", kp_save(fake_save, 2) == 0);
    kp_play_press(2500);
    kp_rec_press(2600);                           /* (STOP -> DUB) */
    kp_rec_press(2700);                           /* back to PLAY */
    kp_play_press(2800);
    kp.level = 6;
    CK("a stopped take is saved", kp_save(fake_save, 2) == 1 && kp_info[2].n == kp_take.h.n && kp_info[2].len == 1200 && !kp.dirty, "n %u", kp_info[2].n);
    CK("the slot is the whole flash slot", fake[2][1] == (16372u & 255u) && fake[2][2] == (16372u >> 8 & 255u));
    {
        uint32_t n0 = kp_take.h.n, l0 = kp_take.h.len;
        kp_blob keep = kp_take;
        kp_clear();
        CK("a slot loads", kp_load(fake_load, 2) == 1 && kp.st == KP_STOP && kp_take.h.n == n0 && kp_take.h.len == l0 && kp.level == 6);
        CK("... with every event", memcmp(kp_take.e, keep.e, n0 * sizeof(kp_ev)) == 0);
    }
    CK("a slot never saved reads as empty", kp_scan(fake_load, 5) == 0 && kp_info[5].n == 0 && (kp_known >> 5 & 1u));
    CK("a slot kept reads as a take", kp_scan(fake_load, 2) == 1 && kp_info[2].len == 1200);
    CK("a slot never saved does not load", kp_load(fake_load, 5) == 0);
    /* a shorter take saved over a longer one leaves nothing of the old */
    {
        uint32_t k;
        reset();
        kp_rec_press(0); key(10, 1, 60, 100); key(20, 0, 60, 0); kp_rec_press(400); kp_play_press(410);
        CK("a short take saves", kp_save(fake_save, 2) == 1);
        { kp_blob b; memcpy(&b, fake[2] + 4, sizeof b); k = 0; for (i = 2; i < KP_MAX; i++) k |= b.e[i].t | b.e[i].nk | b.e[i].vl; CK("nothing of the old take is left after the new one", k == 0 && b.h.n == 2); }
    }
    /* damage */
    {
        kp_blob b;
        memcpy(&b, fake[2] + 4, sizeof b);
        b.h.magic ^= 1u; memcpy(fake[2] + 4, &b, sizeof b);
        CK("a slot without the magic is not a take", kp_scan(fake_load, 2) == 0);
        b.h.magic ^= 1u; b.h.ver = 9; memcpy(fake[2] + 4, &b, sizeof b);
        CK("a take of another version is refused", kp_scan(fake_load, 2) == 0);
        b.h.ver = KP_VER; b.e[0].t = 700; memcpy(fake[2] + 4, &b, sizeof b);
        CK("a take out of order is refused", kp_scan(fake_load, 2) == 0);
        b.e[0].t = 0; b.h.n = KP_MAX + 1u; memcpy(fake[2] + 4, &b, sizeof b);
        CK("a take with too many events is refused", kp_scan(fake_load, 2) == 0);
        b.h.n = 2; b.h.len = 0; memcpy(fake[2] + 4, &b, sizeof b);
        CK("a take with no length is refused", kp_scan(fake_load, 2) == 0);
        b.h.len = 10; b.e[1].t = 20; memcpy(fake[2] + 4, &b, sizeof b);
        CK("an event past the end of the loop is refused", kp_scan(fake_load, 2) == 0);
    }
    fake_ok = 0;
    CK("a slot that cannot be read is not a take", kp_scan(fake_load, 2) == 0 && kp_load(fake_load, 2) == 0);
    CK("a save that fails says so", (kp_clear(), 1) && kp_save(fake_save, 2) == 0);
    fake_ok = 1;
    take_two(); kp_play_press(2500);
    fake_ok = 0;
    CK("a failed save leaves the take as it was", kp_save(fake_save, 2) == 0 && kp.dirty == 1 && kp_take.h.n == 4);
    fake_ok = 1;
    CK("a bad slot number is refused", kp_save(fake_save, KP_NSLOT) == 0 && kp_load(fake_load, KP_NSLOT) == 0 && kp_scan(fake_load, KP_NSLOT) == 0);
    CK("a loop that plays does not load over itself", (kp_play_press(2600), kp_busy()) && kp_load(fake_load, 2) == 0);

    /* ---- fuzz: keys, polls and buttons in any order never break the take */
    {
        uint32_t seed = 12345u, now = 0, bad = 0, round, n_ev = 0;
        for (round = 0; round < 40u; round++) {
            reset();
            for (i = 0; i < 4000u; i++) {
                uint32_t r;
                seed = seed * 1664525u + 1013904223u; r = seed >> 16;
                now += 1u + (r & 63u);
                switch (r % 11u) {
                case 0: case 1: case 2: key(now, 1, 40 + (r >> 4 & 15u), 1 + (r >> 8 & 127u)); break;
                case 3: case 4: case 5: key(now, 0, 40 + (r >> 4 & 15u), 0); break;
                case 6: kp_rec_press(now); break;
                case 7: if (!(r >> 5 & 3u)) kp_play_press(now); break;
                case 8: if (!(r >> 5 & 7u)) kp_undo(now); break;
                case 9: if (!(r >> 5 & 31u)) kp_halt(now); break;
                default: kp_poll(now); break;
                }
                if (kp_take.h.len && !sorted_ok()) bad++;
                if (kp_take.h.n > KP_MAX) bad++;
                n_ev += kp_take.h.n;
                if (kp.st == KP_IDLE && kp.lh[0] | kp.lh[1] | kp.lh[2] | kp.lh[3]) { if (!kp_take.h.n) bad++; }
            }
            if (kp_playing()) kp_play_press(now);
            { uint32_t k; for (k = 0; k < 128u; k++) if (kp_has(kp.lh, k) && !rings(k)) bad++; }
        }
        CK("a long run of keys and buttons in any order keeps the take in order", bad == 0, "%u problems, %u events seen", bad, n_ev);
    }

    printf("%u passed, %u failed\n", passes, fails);
    return fails ? 1 : 0;
}
