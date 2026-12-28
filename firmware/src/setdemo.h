/* SPDX-License-Identifier: GPL-3.0-only */
/* EXHIBITION MODE. Left alone for a minute, the FM-1 plays what was collected, one piece after another, and stops at the
 * first touch. This is the clock of it and nothing else: no sound, no screen, no hardware. The main loop (dinghy.c) tells
 * it what it sees each pass and does what it answers; tests/demo_test.c runs it through every case on a computer.
 *
 *   dm_touch  a button, a key, a knob or a MIDI message: it stops, and says whether it was playing so the caller can give
 *             the screen back and take that touch as the waking one
 *   dm_step   once a pass: DM_START when it is time for a piece, DM_STOP when the mode was switched off or the sets went
 *   dm_mode   which way of listening the n-th piece uses (it turns through all five, starting at the one chosen)
 *
 * It never starts over something somebody else began (a set they play, the loops, a note still ringing): that holds the
 * minute back, the same as a touch does. Pitch is not its business: the pieces are the exhibition's own plans. */
#ifndef SETDEMO_H
#define SETDEMO_H
#include <stdint.h>

#define DM_IDLE_MS 60000u                       /* untouched for this long, and it begins */
#define DM_GAP_MS 6000u                         /* the silence between two pieces */

enum { DM_NONE, DM_START, DM_STOP };

typedef struct {
    uint32_t last;                              /* the last touch, or the last time something else sounded */
    uint32_t ended;                             /* when its piece ended */
    uint32_t runs;                              /* pieces begun since it woke (1 is the first) */
    uint8_t on;                                 /* its piece is playing */
    uint8_t wait;                               /* between two pieces */
} dm_t;

static void dm_init(dm_t *d, uint32_t now)
{
    d->last = now; d->ended = 0; d->runs = 0; d->on = 0; d->wait = 0;
}

static uint32_t dm_active(const dm_t *d) { return (uint32_t)(d->on | d->wait); }

/* a touch: the minute starts again. Returns 1 if the mode was playing (or waiting): the caller stops it, gives the screen
 * back, and does not let this touch do anything else. */
static uint32_t dm_touch(dm_t *d, uint32_t now)
{
    uint32_t was = dm_active(d);
    d->last = now; d->on = 0; d->wait = 0; d->runs = 0;
    return was;
}

/* a piece could not be made (nothing in the collected sets): it gives up until the next quiet minute */
static void dm_abort(dm_t *d, uint32_t now)
{
    d->last = now; d->on = 0; d->wait = 0; d->runs = 0;
}

/* once a pass. enabled: the switch. made: how many ways are collected. playing: a plan is playing. loops: the loops run.
 * ringing: something still sounds. (The unsigned differences hold across the 32-bit clock's turn.) */
static uint32_t dm_step(dm_t *d, uint32_t now, uint32_t enabled, uint32_t made, uint32_t playing, uint32_t loops, uint32_t ringing)
{
    if (!enabled || !made) {                    /* switched off, or nothing is collected any more */
        uint32_t was = dm_active(d);
        d->last = now; d->on = 0; d->wait = 0; d->runs = 0;
        return was ? DM_STOP : DM_NONE;
    }
    if (loops) {                                /* the loops took over: not idle, and nothing of ours plays */
        d->last = now; d->on = 0; d->wait = 0; d->runs = 0;
        return DM_NONE;
    }
    if (d->on) {
        if (playing) return DM_NONE;
        d->on = 0; d->wait = 1; d->ended = now; /* its piece ended: a silence, then the next */
        return DM_NONE;
    }
    if (d->wait) {
        if (playing) { d->last = now; d->wait = 0; d->runs = 0; return DM_NONE; }   /* (somebody began one: it gives way) */
        if (now - d->ended < DM_GAP_MS) return DM_NONE;
        d->wait = 0; d->on = 1; d->runs++;
        return DM_START;
    }
    if (playing || ringing) { d->last = now; return DM_NONE; }                      /* not idle: something else sounds */
    if (now - d->last < DM_IDLE_MS) return DM_NONE;
    d->on = 1; d->runs = 1;
    return DM_START;
}

/* the way of listening for the piece that just began: the chosen one first, then the others in turn (modes = how many) */
static uint32_t dm_mode(const dm_t *d, uint32_t chosen, uint32_t modes)
{
    return (chosen + (d->runs ? d->runs - 1u : 0u)) % modes;
}

#endif
