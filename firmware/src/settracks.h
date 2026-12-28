/* SPDX-License-Identifier: GPL-3.0-only */
/* Playing the tracks: the four collected sets and the left-out (the rings none of them kept), together. A key (or a MIDI note) strikes the matching ring of every track
 * that sounds, each at its own level; a loop step strikes the next ring of each. dinghy.c calls these from its main loop;
 * tests/tracks_test.c calls the same lines with the real ring voice. No platform. Include after ringsynth.h and setapp.h.
 *
 * Voice tags. A voice is stopped, or made to make way, by its tag (ringsynth.h), so every ring a track strikes has its own:
 *   a key's ring, the working set    ring + 1
 *   a key's ring, track w            (w + 1) x 256 + ring + 1       (w = 4 is the left-out)
 *   a loop's ring, track w           4096 + (w + 1) x 256 + ring + 1
 * Two tracks can hold the same ring and both sound; a loop never stops or fades a ring a key is holding. */
#ifndef SETTRACKS_H
#define SETTRACKS_H

#define TRK_TAG(w, ring) ((((uint32_t)(w) + 1u) << 8) | ((uint32_t)(ring) + 1u))
#define TRK_LOOP_TAG(w, ring) (0x1000u | TRK_TAG(w, ring))

static uint8_t note_trk[128][TRACKS];             /* the rings (+ 1) a held note struck in each track */

/* a key (or MIDI note) goes down with the keys on the tracks: every track that sounds strikes its member of this note's index.
 * Returns how many rings it struck. */
static uint32_t trk_note_on(uint32_t note, uint32_t vel)
{
    uint32_t w, n = 0;
    int32_t m;
    if (note > 127u || !vel) return 0;
    m = member_of(note);
    for (w = 0; w < TRACKS; w++) {
        const sp_mem *q = trk_member(w, m);
        if (!q) continue;
        note_trk[note][w] = (uint8_t)(q->ring + 1u);
        rs_post(1u, TRK_TAG(w, q->ring), trk_vel(w, vel), q->ring, sp_ratio(q), set.heard, set.dscale, set.damp, q->cut);
        n++;
    }
    return n;
}
/* the key comes up: whatever it struck in the tracks is released (even if the keys, the bank or a track changed meanwhile) */
static void trk_note_off(uint32_t note)
{
    uint32_t w;
    if (note > 127u) return;
    for (w = 0; w < TRACKS; w++) {
        if (note_trk[note][w]) rs_post(2u, TRK_TAG(w, note_trk[note][w] - 1u), 0u, 0u, 0u, 0u, 0u, 0u, 0u);
        note_trk[note][w] = 0;
    }
}
static void trk_notes_clear(void)               /* (all off: nothing is held) */
{
    uint32_t i, w;
    for (i = 0; i < 128u; i++) for (w = 0; w < TRACKS; w++) note_trk[i][w] = 0;
}

/* one step of the loops: each track that sounds strikes its ring number step (mod its length), at its level. The rings are left
 * to ring out. A loop sounds only the first TRK_PARTS partials, so five tracks fit the voices' budget. */
static uint32_t trk_fire_step(uint32_t step)
{
    uint32_t w, n = 0, heard = set.heard < TRK_PARTS ? set.heard : TRK_PARTS;
    for (w = 0; w < TRACKS; w++) {
        const sp_mem *q = trk_loop_member(w, step);
        if (!q) continue;
        rs_post(1u, TRK_LOOP_TAG(w, q->ring), trk_vel(w, 100u), q->ring, sp_ratio(q), heard, set.dscale, 0u, q->cut);
        n++;
    }
    return n;
}

#endif
