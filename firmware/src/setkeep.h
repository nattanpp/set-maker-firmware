/* SPDX-License-Identifier: GPL-3.0-only */
/* KEEP (3.4): the keys as you play them, kept, looped and played again; and eight places in flash to keep a take. No platform:
 * dinghy.c gives it the time and the notes, tests/keep_test.c does the same with a clock of its own. Include after nothing but <stdint.h>.
 *
 * What is kept. Each key (or MIDI note) down or up, as the player did it: the note, the velocity and when, in milliseconds from the start of
 * the take. Not the sound: the loop plays the notes again through play() and stop(), so whatever the voice is now (the set, the free mode, the
 * tracks, a chord, the arpeggio) is what the take sounds with. The take is one loop of up to 65.5 seconds and 4,090 events (an event is four bytes).
 *
 * The takes.   REC with nothing kept waits for the first key (ARM); the first key starts the take (REC) and the second press of REC ends it: the
 *              loop is as long as that (at least a quarter of a second) and plays at once (PLAY). REC again while it loops takes more notes into
 *              it at the places you play them (DUB); REC again goes back to the loop. PLAY stops and starts it (from its top); REC with a stopped
 *              take plays it and takes more. Undo takes the last pass of notes out again. Clear forgets the take.
 *              A key you hold when the loop would strike the same note is yours: the loop leaves it. A note the loop holds ends where it was
 *              kept to end; a take ended with a key down ends that note at the end of the loop.
 * The time.    The loop keeps its own time in milliseconds from fm1_ms: it is not locked to the clock (a pattern on STEPS and a loop of another
 *              length drift against each other).
 * The slots.   Eight, each a whole flash slot (slot_save and slot_load: 16,372 bytes, the take padded with zeros: one write, the header last, so a
 *              cut save stays invalid). A save erases (the sound drops out for about a third of a second): dinghy.c does it only when nothing
 *              sounds. What each slot holds is read one at a time into the second buffer and shown (kp_info).
 *
 * dinghy.c defines KP_ON(note, vel) and KP_OFF(note) before the include (what the loop strikes and lets go) and KP_POOL (the two buffers go in the
 * pool: 32 KB the 96 KB of RAM does not hold). */
#ifndef SETKEEP_H
#define SETKEEP_H

#include <stdint.h>

#define KP_MAX 4090u                            /* events in a take: (a flash slot - its header) / 4 */
#define KP_NSLOT 8u
#define KP_MAGIC 0x5045454Bu                    /* "KEEP" */
#define KP_VER 1u
#define KP_MINLEN 250u                          /* the shortest loop, ms */
#define KP_TMAX 65535u                          /* the longest, ms (16 bits) */
#define KP_RES 128u                             /* events held back for the let-gos of notes still down when a pass ends (at most 128 notes) */
#define KP_LEVELS 10u                           /* the loop's level, tenths of the velocity played */
#ifndef KP_POOL
#define KP_POOL
#endif
#ifndef KP_ON
#define KP_ON(note, vel) ((void)(note), (void)(vel))
#endif
#ifndef KP_OFF
#define KP_OFF(note) ((void)(note))
#endif

typedef struct { uint16_t t; uint8_t nk; uint8_t vl; } kp_ev;          /* t: ms in the loop; nk: note + 128 for a note on; vl: velocity, + 128 for the last pass's */
typedef struct { uint32_t magic; uint16_t len; uint16_t n; uint8_t ver, level, pad[2]; } kp_head;
typedef struct { kp_head h; kp_ev e[KP_MAX]; } kp_blob;
typedef char kp_blob_is_a_slot[sizeof(kp_blob) == 4u * 0x1000u - 12u ? 1 : -1];   /* (SLOT_MAX, store.h: dinghy.c asserts it against the real one) */

static kp_blob kp_take KP_POOL;                 /* the take */
static kp_blob kp_scr KP_POOL;                  /* a slot, read to look at it or to load it */

enum { KP_IDLE, KP_ARM, KP_REC, KP_PLAY, KP_DUB, KP_STOP };
typedef struct {
    uint8_t st, level, dirty, pad;
    uint32_t t0;                                /* REC: when the first key came; PLAY and DUB: when the loop's top was (ms) */
    uint32_t next;                              /* PLAY and DUB: the next event to strike */
    uint32_t down[4];                           /* the notes the player holds (as played, not as the loop strikes them) */
    uint32_t lh[4];                             /* the notes the loop holds */
    uint32_t open[4];                           /* the notes struck in this pass of the take and not yet let go */
} kp_t;
static kp_t kp = {KP_IDLE, KP_LEVELS, 0, 0, 0, 0, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}};
static struct { uint16_t len, n, notes; } kp_info[KP_NSLOT];   /* what the slots hold (n 0: nothing, or not read yet) */
static uint32_t kp_known;                       /* bit i: slot i has been read */
static uint8_t kp_sel;                          /* the slot the page has chosen, 0..7 */
static uint8_t kp_pend;                         /* a save waiting for the sound to die away: slot + 1, or 0 */

static uint32_t kp_has(const uint32_t m[4], uint32_t n) { return m[n >> 5] >> (n & 31u) & 1u; }
static void kp_set(uint32_t m[4], uint32_t n, uint32_t v)
{
    if (v) m[n >> 5] |= 1u << (n & 31u);
    else m[n >> 5] &= ~(1u << (n & 31u));
}
static void kp_none(uint32_t m[4]) { m[0] = m[1] = m[2] = m[3] = 0; }
static uint32_t kp_playing(void) { return kp.st == KP_PLAY || kp.st == KP_DUB; }
static uint32_t kp_busy(void) { return kp.st == KP_ARM || kp.st == KP_REC || kp.st == KP_PLAY || kp.st == KP_DUB; }
static uint32_t kp_vel(uint32_t v)              /* the velocity the loop strikes with */
{
    v = v * kp.level / KP_LEVELS;
    return v ? v : 1u;
}
static void kp_release(void)                    /* the loop lets go of what it holds */
{
    uint32_t n;
    for (n = 0; n < 128u; n++) if (kp_has(kp.lh, n)) KP_OFF(n);
    kp_none(kp.lh);
}
static uint32_t kp_pos(uint32_t now)            /* where the loop is, 0 .. length - 1 */
{
    uint32_t p = now - kp.t0, len = kp_take.h.len;
    if (p >= len) p -= len;
    return p >= len ? len - 1u : p;
}
static void kp_start(uint32_t now)              /* the loop from its top */
{
    kp_release();
    kp.t0 = now; kp.next = 0;
}
static void kp_commit(void)                     /* the last pass of notes is the take's now (Undo keeps to the next) */
{
    uint32_t i;
    for (i = 0; i < kp_take.h.n; i++) kp_take.e[i].vl &= 0x7Fu;
}
static uint32_t kp_layer(void)                  /* events in the last pass of notes */
{
    uint32_t i, c = 0;
    for (i = 0; i < kp_take.h.n; i++) c += kp_take.e[i].vl >> 7;
    return c;
}
static uint32_t kp_notes(void)                  /* notes in the take */
{
    uint32_t i, c = 0;
    for (i = 0; i < kp_take.h.n; i++) c += kp_take.e[i].nk >> 7;
    return c;
}

/* an event in time order, after the ones at the same time. 0: no room */
__attribute__((noinline)) static uint32_t kp_put(uint32_t t, uint32_t nk, uint32_t vl)
{
    uint32_t n = kp_take.h.n, i = n, j;
    if (n >= KP_MAX) return 0;
    while (i > 0 && kp_take.e[i - 1u].t > t) i--;
    for (j = n; j > i; j--) kp_take.e[j] = kp_take.e[j - 1u];
    kp_take.e[i].t = (uint16_t)t; kp_take.e[i].nk = (uint8_t)nk; kp_take.e[i].vl = (uint8_t)vl;
    kp_take.h.n = (uint16_t)(n + 1u);
    if (i <= kp.next && kp_playing()) kp.next++;   /* (it sounded as it was played: the loop does not strike it this time) */
    return 1;
}
static void kp_close(uint32_t t)                /* the notes this pass struck and never let go end at t */
{
    uint32_t n, lay = kp.st == KP_DUB ? 0x80u : 0u;
    for (n = 0; n < 128u; n++) if (kp_has(kp.open, n)) (void)kp_put(t, n, lay);
    kp_none(kp.open);
}
static void kp_note_rec(uint32_t t, uint32_t on, uint32_t note, uint32_t vel)
{
    uint32_t lay = kp.st == KP_DUB ? 0x80u : 0u;
    if (on) {
        if (kp_take.h.n >= KP_MAX - KP_RES) return;                   /* (full: what is held can still be let go) */
        if (kp_put(t, note | 0x80u, vel | lay)) kp_set(kp.open, note, 1);
        if (lay) kp.dirty = 1;
    } else if (kp_has(kp.open, note)) {
        (void)kp_put(t, note, lay);
        kp_set(kp.open, note, 0);
    }
    if (!lay) kp.dirty = 1;
}
__attribute__((noinline)) static void kp_finish(uint32_t now)             /* REC ends the take: the loop is as long as it took, and plays */
{
    uint32_t len = now - kp.t0, last = kp_take.h.n ? kp_take.e[kp_take.h.n - 1u].t : 0u;
    if (len > KP_TMAX) len = KP_TMAX;
    if (len < KP_MINLEN) len = KP_MINLEN;
    if (len <= last) len = last + 1u;
    kp_take.h.len = (uint16_t)len;
    kp_close(len - 1u);
    kp.st = KP_PLAY; kp.dirty = 1;
    kp_start(now);
}

/* a key or a MIDI note as played: the loop's own strikes never come here */
static void kp_poll(uint32_t now);
__attribute__((noinline)) static void kp_input(uint32_t now, uint32_t on, uint32_t note, uint32_t vel)
{
    note &= 127u;
    if (kp.st == KP_DUB) kp_poll(now);          /* (what the loop owes up to now sounds first: a note you play lands after it) */
    if (on) {
        kp_set(kp.down, note, 1);
        kp_set(kp.lh, note, 0);                 /* (a note you strike is yours: the loop's let-go will not cut it) */
    } else {
        if (!kp_has(kp.down, note)) return;     /* (the panic lets go of every note: only the ones that were down count) */
        kp_set(kp.down, note, 0);
    }
    if (kp.st == KP_ARM) {
        if (!on) return;
        kp.st = KP_REC; kp.t0 = now;
    }
    if (kp.st == KP_REC) {
        uint32_t t = now - kp.t0;
        if (t >= KP_TMAX) { kp_finish(now); return; }
        kp_note_rec(t, on, note, vel);
    } else if (kp.st == KP_DUB) {
        kp_note_rec(kp_pos(now), on, note, vel);
    }
}

__attribute__((noinline)) static void kp_fire(const kp_ev *e)             /* one event of the loop, as the loop plays it */
{
    uint32_t note = e->nk & 127u;
    if (e->nk & 0x80u) {
        if (kp_has(kp.down, note)) return;      /* you hold this note: it is yours */
        kp_set(kp.lh, note, 1);
        KP_ON(note, kp_vel(e->vl & 127u));
    } else if (kp_has(kp.lh, note)) {
        kp_set(kp.lh, note, 0);
        KP_OFF(note);
    }
}
/* the main loop calls this as often as it can */
__attribute__((noinline)) static void kp_poll(uint32_t now)
{
    uint32_t p, len = kp_take.h.len;
    if (!kp_playing()) return;
    p = now - kp.t0;
    for (;;) {
        while (kp.next < kp_take.h.n && kp_take.e[kp.next].t <= p && kp_take.e[kp.next].t < len) kp_fire(&kp_take.e[kp.next++]);
        if (p < len) break;
        kp.next = 0; kp.t0 += len; p = now - kp.t0;
        if (p >= len) { kp.t0 = now; p = 0; }   /* (the loop was not looked at for a whole turn: it begins again) */
    }
}

/* ---- the buttons */
static void kp_rec_press(uint32_t now)
{
    switch (kp.st) {
    case KP_IDLE: kp.st = KP_ARM; break;                              /* nothing kept: it waits for the first key */
    case KP_ARM: kp.st = KP_IDLE; break;
    case KP_REC: kp_finish(now); break;
    case KP_PLAY: kp_commit(); kp_none(kp.open); kp.st = KP_DUB; break;
    case KP_DUB: kp_close(kp_pos(now)); kp.st = KP_PLAY; break;
    default: kp_start(now); kp_commit(); kp_none(kp.open); kp.st = KP_DUB; break;   /* STOP: it plays and takes more */
    }
}
static uint32_t kp_play_press(uint32_t now)     /* 0: nothing kept to play */
{
    switch (kp.st) {
    case KP_IDLE: return 0;
    case KP_ARM: kp.st = KP_IDLE; return 1;
    case KP_REC: kp_finish(now); return 1;
    case KP_PLAY: case KP_DUB:
        if (kp.st == KP_DUB) kp_close(kp_pos(now));
        kp_release(); kp.st = KP_STOP;
        return 1;
    default: kp_start(now); kp.st = KP_PLAY; return 1;
    }
}
static void kp_clear(void)                      /* forget the take */
{
    kp_release();
    kp_take.h.n = 0; kp_take.h.len = 0;
    kp.st = KP_IDLE; kp.dirty = 0; kp.next = 0;
    kp_none(kp.open);
}
static uint32_t kp_undo(uint32_t now)           /* the last pass of notes goes; 0: there was none */
{
    uint32_t i, j = 0, n = kp_take.h.n;
    for (i = 0; i < n; i++) if (!(kp_take.e[i].vl & 0x80u)) kp_take.e[j++] = kp_take.e[i];
    if (j == n) return 0;
    kp_take.h.n = (uint16_t)j;
    kp.dirty = 1;
    kp_release();                               /* (a note of that pass may be ringing: its let-go is gone) */
    kp_none(kp.open);
    if (kp_playing()) {
        uint32_t p = kp_pos(now);
        kp.next = 0;
        while (kp.next < j && kp_take.e[kp.next].t <= p) kp.next++;
    }
    return 1;
}
static void kp_halt(uint32_t now)               /* the panic: every voice was silenced already, the loop stops and the take stays */
{
    if (kp.st == KP_ARM) kp.st = KP_IDLE;
    else if (kp.st == KP_REC) { kp_finish(now); kp.st = KP_STOP; }
    else if (kp.st == KP_DUB) { kp_close(kp_pos(now)); kp.st = KP_STOP; }
    else if (kp.st == KP_PLAY) kp.st = KP_STOP;
    kp_release();                               /* (the voices are silent already: what goes out over MIDI is let go too) */
    kp_none(kp.down);                           /* (and the keys the panic let go of are no longer down) */
}
static uint32_t kp_level_adjust(int32_t d)      /* 1 when it moved */
{
    int32_t v = (int32_t)kp.level + d;
    if (v < 1) v = 1;
    if (v > (int32_t)KP_LEVELS) v = (int32_t)KP_LEVELS;
    if ((uint32_t)v == kp.level) return 0;
    kp.level = (uint8_t)v;
    return 1;
}

/* ---- the slots */
static uint32_t kp_check(const kp_blob *b)      /* a take that makes sense: 1 */
{
    uint32_t i, t = 0;
    if (b->h.magic != KP_MAGIC || b->h.ver != KP_VER || !b->h.len || !b->h.n || b->h.n > KP_MAX || b->h.level < 1u || b->h.level > KP_LEVELS)
        return 0;
    for (i = 0; i < b->h.n; i++) {
        if (b->e[i].t < t || b->e[i].t >= b->h.len) return 0;
        t = b->e[i].t;
    }
    return 1;
}
static void kp_seen(uint32_t i, uint32_t ok)    /* what slot i holds, from kp_scr */
{
    uint32_t k, c = 0;
    if (ok) for (k = 0; k < kp_scr.h.n; k++) c += kp_scr.e[k].nk >> 7;
    kp_info[i].len = ok ? kp_scr.h.len : 0u;
    kp_info[i].n = ok ? kp_scr.h.n : 0u;
    kp_info[i].notes = (uint16_t)c;
    kp_known |= 1u << i;
}
static uint32_t kp_scan(int (*load)(uint32_t, void *, uint32_t), uint32_t i)   /* read slot i to see what it holds; 1: a take */
{
    uint32_t ok;
    if (i >= KP_NSLOT) return 0;
    ok = !load(i, &kp_scr, sizeof kp_scr) && kp_check(&kp_scr);
    kp_seen(i, ok);
    return ok;
}
static uint32_t kp_save(int (*save)(uint32_t, const void *, uint32_t), uint32_t i)   /* 1: the take is in slot i */
{
    uint32_t k;
    if (i >= KP_NSLOT || kp_busy() || !kp_take.h.len || !kp_take.h.n) return 0;
    kp_commit();
    kp_take.h.magic = KP_MAGIC; kp_take.h.ver = KP_VER; kp_take.h.level = kp.level; kp_take.h.pad[0] = kp_take.h.pad[1] = 0;
    for (k = kp_take.h.n; k < KP_MAX; k++) { kp_take.e[k].t = 0; kp_take.e[k].nk = 0; kp_take.e[k].vl = 0; }   /* (what lies after the last event is zero: no old take left in a slot) */
    if (save(i, &kp_take, sizeof kp_take)) return 0;
    kp_info[i].len = kp_take.h.len; kp_info[i].n = kp_take.h.n; kp_info[i].notes = (uint16_t)kp_notes(); kp_known |= 1u << i;
    kp.dirty = 0;
    return 1;
}
static uint32_t kp_load(int (*load)(uint32_t, void *, uint32_t), uint32_t i)   /* 1: slot i is the take (stopped) */
{
    uint32_t j;
    if (i >= KP_NSLOT || kp_busy()) return 0;
    if (load(i, &kp_scr, sizeof kp_scr) || !kp_check(&kp_scr)) { kp_seen(i, 0u); return 0; }
    kp_seen(i, 1u);
    kp_release();
    kp_take.h = kp_scr.h;
    for (j = 0; j < kp_scr.h.n; j++) kp_take.e[j] = kp_scr.e[j];
    kp_commit();
    kp.level = kp_scr.h.level;
    kp.st = KP_STOP; kp.dirty = 0; kp.next = 0;
    kp_none(kp.open);
    return 1;
}

#endif
