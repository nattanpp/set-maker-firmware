/* SPDX-License-Identifier: GPL-3.0-only */
/* HANDS (2.9): what the hands can do with a key besides strike it. Integers only, nothing of the platform: dinghy.c uses it,
 * tests/hands_test.c runs it on a computer.
 *
 *   HOLD    a key let go keeps ringing; the next press of the same key lets it go. (With VOICE's sustain at 8 a held ring never
 *           dies: a drone.) Turning HOLD off lets everything go.
 *   CHORD   one key sounds more rings. In the set mode they are the members next to it in the set's own list (the ring the key
 *           plays, then the one or two or three above it), each ring exactly as measured: a chord never moves a ring's pitch.
 *           In the free mode, where pitch moves, they are semitones above the key: a fifth, an octave, major, minor, suspended,
 *           sevenths.
 *   GLIDE   the free mode only: a key slides to its pitch from the note before it (if that was struck in the last few seconds).
 *           The set mode never glides: a ring's pitch is given.
 *   KEYS    (3.0) the whole keyboard: a set of fewer than 27 rings (or the last bank of a longer one) leaves keys with no ring;
 *           with KEYS on they play the set again from its start, each ring exactly as measured (never moved, never an octave
 *           up: a key does not transpose a ring). Off: a key with no ring is silent, and the lights show the set's size.
 * RAM: 4 bytes of settings. */
#ifndef SETHANDS_H
#define SETHANDS_H
#include <stdint.h>

typedef struct {
    uint8_t hold;                               /* 0 off, 1 latch */
    uint8_t chord;                              /* 0..7: 0 off; the shape (see HD_SET and HD_FREE) */
    uint8_t glide;                              /* 0 off, 1..7 slower */
    uint8_t fill;                               /* 0 keys past the set's end are silent, 1 they play the set again (the whole keyboard) */
} hd_t;
enum { HD_CHORDS = 8, HD_ROWS = 4 };            /* the page's rows: hold, chord, glide, keys */
enum { HDR_HOLD, HDR_CHORD, HDR_GLIDE, HDR_KEYS };

/* the extra rings of a chord, by their places above the key's own in the set's list (0 ends it) */
static const uint8_t HD_SET[HD_CHORDS][3] = {{0, 0, 0}, {1, 0, 0}, {2, 0, 0}, {1, 2, 0}, {2, 4, 0}, {1, 2, 3}, {2, 4, 6}, {3, 6, 0}};
/* and in the free mode, the semitones above the key (0 ends it): off, fifth, octave, major, minor, suspended, major seventh, minor seventh */
static const uint8_t HD_FREE[HD_CHORDS][3] = {{0, 0, 0}, {7, 0, 0}, {12, 0, 0}, {4, 7, 0}, {3, 7, 0}, {5, 7, 0}, {4, 7, 11}, {3, 7, 10}};
static const char *const HD_FREE_TXT[HD_CHORDS] = {"Off", "5th", "Oct", "Maj", "Min", "Sus", "Maj7", "Min7"};
static const uint32_t HD_GLIDE_MS = 2500u;      /* a note struck longer ago than this does not glide the next one */

static void hd_defaults(hd_t *h) { h->hold = 0; h->chord = 0; h->glide = 0; h->fill = 1; }
static void hd_check(hd_t *h)                   /* settings from flash that cannot be right become the defaults */
{
    if (h->hold > 1u || h->chord >= HD_CHORDS || h->glide > 7u || h->fill > 1u) hd_defaults(h);
}
static uint32_t hd_adjust(hd_t *h, uint32_t row, int32_t d)
{
    uint8_t *p = row == HDR_HOLD ? &h->hold : row == HDR_CHORD ? &h->chord : row == HDR_GLIDE ? &h->glide : &h->fill;
    int32_t hi = row == HDR_HOLD || row == HDR_KEYS ? 1 : row == HDR_CHORD ? (int32_t)HD_CHORDS - 1 : 7, x = (int32_t)*p + d;
    if (row >= HD_ROWS || !d) return 0;
    x = x < 0 ? 0 : x > hi ? hi : x;
    if (x == (int32_t)*p) return 0;
    *p = (uint8_t)x;
    return 1;
}

/* the chord's extra rings in the set mode: their places in a list of n, for the key whose own place is m. A place past the
 * top of the list is left out. Returns how many. */
static uint32_t hd_extras_set(const hd_t *h, uint32_t m, uint32_t n, uint32_t out[3])
{
    uint32_t k, c = 0;
    for (k = 0; k < 3u; k++) {
        uint32_t o = HD_SET[h->chord % HD_CHORDS][k];
        if (!o) break;
        if (m + o < n) out[c++] = m + o;
    }
    return c;
}
/* and in the free mode: the semitones above the key. Returns how many. */
static uint32_t hd_extras_free(const hd_t *h, int32_t out[3])
{
    uint32_t k, c = 0;
    for (k = 0; k < 3u; k++) {
        uint32_t o = HD_FREE[h->chord % HD_CHORDS][k];
        if (!o) break;
        out[c++] = (int32_t)o;
    }
    return c;
}
static uint32_t hd_extra_vel(uint32_t vel)      /* the added rings a little softer than the key's own: 13/16, never silent */
{
    uint32_t v = (vel * 13u) >> 4;
    return v < 1u ? 1u : v;
}

/* the glide's part of an event's touch word: speed in bits 9..11, the start (the note before, less this one, in semitones,
 * clamped to four octaves) in bits 12..19 as a signed byte. 0 when there is nothing to glide. */
static uint32_t hd_glide_bits(const hd_t *h, int32_t from_semis, int32_t to_semis)
{
    int32_t d = from_semis - to_semis;
    if (!h->glide || !d) return 0;
    d = d < -48 ? -48 : d > 48 ? 48 : d;
    return ((uint32_t)h->glide << 9) | (((uint32_t)d & 255u) << 12);
}

/* HOLD's two moments. latch[4] is the notes kept after their key came up (a bit each); held[4] the notes struck and not yet
 * let go (what the lights show). */
static uint32_t hd_press(const hd_t *h, uint32_t latch[4], uint32_t note)
{
    uint32_t b = 1u << (note & 31u);
    if (!h->hold || !(latch[(note >> 5) & 3u] & b)) return 0;
    latch[(note >> 5) & 3u] &= ~b;
    return 1;                                   /* the note was kept: this press lets it go, and strikes nothing */
}
static uint32_t hd_release(const hd_t *h, uint32_t latch[4], const uint32_t held[4], uint32_t note)
{
    uint32_t b = 1u << (note & 31u);
    if (!h->hold || !(held[(note >> 5) & 3u] & b)) return 0;
    latch[(note >> 5) & 3u] |= b;
    return 1;                                   /* the key is up and the note is kept */
}
static uint32_t hd_latched(const uint32_t latch[4])
{
    uint32_t i, n = 0, x;
    for (i = 0; i < 4u; i++) for (x = latch[i]; x; x &= x - 1u) n++;
    return n;
}
#endif
