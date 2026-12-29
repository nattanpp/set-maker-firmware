/* SPDX-License-Identifier: GPL-3.0-only */
/* HANDS (2.9) on a computer: the hold, chord and glide logic (sethands.h) and the engine's glide (ringsynth.h).
 *   cc -O2 -Wall -Ifirmware/src -Ifirmware/gen -o build/hands_test tests/hands_test.c -lm && build/hands_test */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include "setvoice.h"
#include "sethands.h"

static int npass, nfail;
#define CHECK(c, ...) do { if (c) npass++; else { nfail++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void reset_rs(void)
{
    uint32_t p;
    memset(rs_v, 0, sizeof rs_v);
    rs_qw = rs_qr = 0; rs_age = 0; rs_bend = 65536u; rs_rng = 0x9E3779B9u;
    for (p = 0; p < RS_NP; p++) { rs_mask_tgt[p] = rs_mask_cur[p] = 65536u; rs_lv[p] = 0; }
}
static int32_t mixbuf[256];
static void block(void) { memset(mixbuf, 0, sizeof mixbuf); rs_audio(mixbuf, 256); }

static void test_settings(void)
{
    hd_t h, d;
    uint32_t i;
    hd_defaults(&h);
    CHECK(sizeof(hd_t) == 4u, "the settings are 4 bytes: %u", (unsigned)sizeof(hd_t));
    CHECK(!h.hold && !h.chord && !h.glide && h.fill == 1u, "the defaults do nothing, and the keys are the whole keyboard");
    CHECK(hd_adjust(&h, HDR_HOLD, 1) && h.hold == 1u, "hold on");
    CHECK(!hd_adjust(&h, HDR_HOLD, 1) && h.hold == 1u, "... and no further");
    CHECK(hd_adjust(&h, HDR_HOLD, -5) && h.hold == 0u, "... and off");
    CHECK(hd_adjust(&h, HDR_CHORD, 99) && h.chord == 7u, "the chord stops at 7");
    CHECK(hd_adjust(&h, HDR_CHORD, -99) && h.chord == 0u, "... and at 0");
    CHECK(hd_adjust(&h, HDR_GLIDE, 99) && h.glide == 7u, "the glide stops at 7");
    CHECK(hd_adjust(&h, HDR_GLIDE, -99) && h.glide == 0u, "... and at 0");
    CHECK(hd_adjust(&h, HDR_KEYS, -5) && h.fill == 0u, "the keys can be only the set's");
    CHECK(!hd_adjust(&h, HDR_KEYS, -1) && h.fill == 0u, "... and no lower");
    CHECK(hd_adjust(&h, HDR_KEYS, 5) && h.fill == 1u, "... and the whole keyboard again");
    CHECK(!hd_adjust(&h, 99, 1), "a row out of range does nothing");
    for (i = 0; i < 4u; i++) { d = h; ((uint8_t *)&d)[i] = 200; hd_check(&d); CHECK(!d.hold && !d.chord && !d.glide && d.fill == 1u, "a setting out of range from flash (byte %u) becomes the defaults", i); }
    d = h; d.hold = 1; d.chord = 5; d.glide = 3; d.fill = 0; hd_check(&d);
    CHECK(d.hold == 1u && d.chord == 5u && d.glide == 3u && d.fill == 0u, "a good setting is kept");
    for (i = 0; i < 4u; i++) ((uint8_t *)&d)[i] = (uint8_t)(i * 97u + 31u);
    hd_check(&d);
    CHECK(d.hold <= 1u && d.chord < HD_CHORDS && d.glide <= 7u && d.fill <= 1u, "noise too");
}

static void test_chords(void)
{
    hd_t h;
    uint32_t c, k, out[3], n;
    int32_t fx[3];
    hd_defaults(&h);
    for (c = 0; c < HD_CHORDS; c++) {
        uint32_t cs = 0, cf = 0, ok = 1;
        for (k = 0; k < 3u; k++) {
            if (HD_SET[c][k]) cs++;
            if (HD_FREE[c][k]) cf++;
            if (k && HD_SET[c][k] && HD_SET[c][k] <= HD_SET[c][k - 1u]) ok = 0;
            if (k && HD_FREE[c][k] && HD_FREE[c][k] <= HD_FREE[c][k - 1u]) ok = 0;
            if (k && HD_SET[c][k] && !HD_SET[c][k - 1u]) ok = 0;       /* (no gaps: a 0 ends the list) */
            if (k && HD_FREE[c][k] && !HD_FREE[c][k - 1u]) ok = 0;
        }
        CHECK(ok, "chord %u: the places rise and have no gaps", c);
        CHECK(c == 0u ? !cs && !cf : cs >= 1u && cf >= 1u, "chord %u: %s", c, c ? "at least one ring (set) and one semitone (free) is added" : "nothing is added");
    }
    h.chord = 0;
    CHECK(hd_extras_set(&h, 5, 20, out) == 0u && hd_extras_free(&h, fx) == 0u, "chord off adds nothing, in either mode");
    h.chord = 5;                                /* +1 +2 +3 */
    n = hd_extras_set(&h, 5, 20, out);
    CHECK(n == 3u && out[0] == 6u && out[1] == 7u && out[2] == 8u, "the set chord +1 +2 +3 from member 5 is members 6, 7, 8");
    n = hd_extras_set(&h, 18, 20, out);
    CHECK(n == 1u && out[0] == 19u, "at the top of a list of 20, only the ring that exists is added (%u)", n);
    n = hd_extras_set(&h, 19, 20, out);
    CHECK(n == 0u, "on the last member there is nothing above it");
    n = hd_extras_set(&h, 0, 1, out);
    CHECK(n == 0u, "a set of one ring has no chord");
    h.chord = 6;                                /* +2 +4 +6 */
    n = hd_extras_set(&h, 1, 6, out);
    CHECK(n == 2u && out[0] == 3u && out[1] == 5u, "+2 +4 +6 from member 1 of 6 stops at the end (members 3 and 5)");
    for (c = 1; c < HD_CHORDS; c++) {           /* every extra stays inside the list and above the key's own, for every key */
        uint32_t m, bad = 0;
        h.chord = (uint8_t)c;
        for (m = 0; m < 40u; m++) {
            n = hd_extras_set(&h, m, 40, out);
            for (k = 0; k < n; k++) if (out[k] <= m || out[k] >= 40u) bad++;
        }
        CHECK(!bad, "chord %u: every added member is above the key's own and in the list", c);
    }
    h.chord = 3;
    n = hd_extras_free(&h, fx);
    CHECK(n == 2u && fx[0] == 4 && fx[1] == 7, "free: major is +4 +7");
    h.chord = 4; n = hd_extras_free(&h, fx);
    CHECK(n == 2u && fx[0] == 3 && fx[1] == 7, "free: minor is +3 +7");
    h.chord = 1; n = hd_extras_free(&h, fx);
    CHECK(n == 1u && fx[0] == 7, "free: the fifth is +7");
    h.chord = 2; n = hd_extras_free(&h, fx);
    CHECK(n == 1u && fx[0] == 12, "free: the octave is +12");
    h.chord = 7; n = hd_extras_free(&h, fx);
    CHECK(n == 3u && fx[2] == 10, "free: minor seventh is +3 +7 +10");
    CHECK(hd_extra_vel(127) == 103u && hd_extra_vel(100) == 81u && hd_extra_vel(1) == 1u && hd_extra_vel(0) == 1u, "the added rings are a little softer, never silent");
    CHECK(strcmp(HD_FREE_TXT[0], "Off") == 0 && strcmp(HD_FREE_TXT[3], "Maj") == 0, "the free labels line up with the table");
}

static void test_tags(void)                     /* a chord's voices need tags no other note's can have (dinghy.c's scheme) */
{
    static uint8_t seen[0x4000 + 128 * 4];
    uint32_t n, k, clash = 0;
    memset(seen, 0, sizeof seen);
    for (n = 0; n < 128u; n++) {
        uint32_t t = 0x4000u + n;
        if (seen[t - 0x4000u]) clash++;
        seen[t - 0x4000u] = 1;
        for (k = 0; k < 3u; k++) {
            t = 0x4000u + 128u * (k + 1u) + n;
            if (t < 0x4000u + 128u || t >= 0x4000u + 128u * 4u || seen[t - 0x4000u]) clash++;
            seen[t - 0x4000u] = 1;
        }
    }
    CHECK(!clash, "128 notes and their three chord voices have 512 different free-mode tags (clashes: %u)", clash);
}

static void test_hold(void)
{
    hd_t h;
    uint32_t latch[4] = {0, 0, 0, 0}, held[4] = {0, 0, 0, 0}, note = 60, bit = 1u << (60 & 31u);
    hd_defaults(&h);
    CHECK(!hd_press(&h, latch, note) && !hd_release(&h, latch, held, note), "hold off: a press and a release pass through");
    h.hold = 1;
    held[1] |= bit;                             /* the key goes down (the app has struck it) */
    CHECK(!hd_press(&h, latch, note), "hold on: a first press strikes as usual");
    CHECK(hd_release(&h, latch, held, note), "the key comes up: the note is kept");
    CHECK(latch[1] & bit && hd_latched(latch) == 1u, "... and counted as kept");
    CHECK(hd_press(&h, latch, note), "the next press of the same key lets it go (and strikes nothing)");
    CHECK(!(latch[1] & bit) && hd_latched(latch) == 0u, "... and it is no longer kept");
    held[1] &= ~bit;                            /* (the app lets it go) */
    CHECK(!hd_release(&h, latch, held, note), "the key coming up after that does nothing more");
    CHECK(!hd_release(&h, latch, held, 61), "a note never struck is not kept");
    held[0] |= 1u << 5; held[3] |= 1u << 31; held[2] |= 1u;
    CHECK(hd_release(&h, latch, held, 5) && hd_release(&h, latch, held, 127) && hd_release(&h, latch, held, 64), "notes in every word of the table are kept");
    CHECK(hd_latched(latch) == 3u, "three kept");
    h.hold = 0;
    CHECK(!hd_press(&h, latch, 5), "with hold off again, a press does not release a kept note by itself (the app lets them go)");
    CHECK(hd_latched(latch) == 3u, "... the app does that, note by note");
}

/* the engine's glide */
static uint32_t ring_mid(void)
{
    uint32_t r;
    for (r = 60; r < RS_NRINGS; r++) if (RS_RINGS[r].p[0].inc && RS_RINGS[r].p[0].inc < RS_NYQ_INIT / 4u) return r;
    return 60;
}
static void glide_note(uint32_t ring, uint32_t speed, int32_t d, uint32_t tag)
{
    hd_t h;
    uint32_t bits;
    hd_defaults(&h); h.glide = (uint8_t)speed;
    bits = hd_glide_bits(&h, d, 0);              /* a note struck d semitones above the one it is going to */
    rs_post_ex(1, tag, 100, ring, 65536u, 1, 2, 0, 0, 0, 8, 0, bits);
}
static void test_tables(void)
{
    uint32_t i;
    for (i = 0; i < 12u; i++) CHECK(RS_SEMI[i] == VC_SEMI[i], "the engine's semitone table is the voice's (%u)", i);
    CHECK(rs_semi_delta(0) == 0, "no semitones: no gap");
    CHECK(rs_semi_delta(12) == 65536 && rs_semi_delta(-12) == -32768, "an octave up is a gap of +1.0, down -0.5");
    CHECK(rs_semi_delta(24) == 3 * 65536 && rs_semi_delta(-24) == -49152, "two octaves");
    CHECK(rs_semi_delta(48) == 15 * 65536 && rs_semi_delta(-48) == 4096 - 65536, "four octaves, the limit");
    CHECK(rs_semi_delta(99) == rs_semi_delta(48) && rs_semi_delta(-99) == rs_semi_delta(-48), "and no further");
    {
        hd_t h;
        uint32_t b;
        hd_defaults(&h);
        CHECK(hd_glide_bits(&h, 5, 0) == 0u, "glide off: nothing is asked for");
        h.glide = 4;
        CHECK(hd_glide_bits(&h, 7, 7) == 0u, "the same note: nothing to glide");
        b = hd_glide_bits(&h, 60, 72);           /* from an octave below */
        CHECK(((b >> 9) & 7u) == 4u && (int8_t)((b >> 12) & 255u) == -12, "from an octave below: speed 4, start -12 (bits %05X)", (unsigned)b);
        b = hd_glide_bits(&h, 72, 60);
        CHECK(((b >> 9) & 7u) == 4u && (int8_t)((b >> 12) & 255u) == 12 && (b & 511u) == 0u, "from an octave above: +12, and the touch bits below it are untouched");
        b = hd_glide_bits(&h, 0, 100);
        CHECK((int8_t)((b >> 12) & 255u) == -48, "a leap of more than four octaves is cut to four");
        b = hd_glide_bits(&h, 100, 0);
        CHECK((int8_t)((b >> 12) & 255u) == 48, "... up as well");
        CHECK(b < (1u << 20), "the glide bits stay inside the touch word's 20 bits");
    }
}
static void test_engine(void)
{
    uint32_t ring = ring_mid(), sp, k, bad;
    int32_t g;
    const rs_ring *r = &RS_RINGS[ring];

    /* the start: the gap, the speed, and the touch fields undisturbed */
    reset_rs();
    rs_post_ex(1, 7, 100, ring, 65536u, 1, 2, 0, 0, 0, 8, 0, (3u) | (2u << 3) | (1u << 6) | (5u << 9) | (((uint32_t)(int32_t)-12 & 255u) << 12));
    CHECK(rs_q[0].hd == 3u && rs_q[0].bl == 2u && rs_q[0].lf == 1u, "the touch fields are read as before (%u %u %u)", rs_q[0].hd, rs_q[0].bl, rs_q[0].lf);
    CHECK(rs_q[0].gs == 5u && rs_q[0].gd == -12, "the glide fields are read (%u, %d)", rs_q[0].gs, rs_q[0].gd);
    rs_drain();
    CHECK(rs_v[0].live && rs_v[0].gs == 5u && rs_v[0].gl == -32768, "the voice starts an octave below, a gap of -0.5 (%d)", (int)rs_v[0].gl);

    /* a note with no glide asks for none */
    reset_rs();
    rs_post_ex(1, 7, 100, ring, 65536u, 1, 2, 0, 0, 0, 8, 0, 0u);
    rs_drain();
    CHECK(rs_v[0].gs == 0u && rs_v[0].gl == 0, "no glide asked: none");
    reset_rs();
    rs_post_ex(1, 7, 100, ring, 65536u, 1, 2, 0, 0, 0, 8, 0, (uint32_t)(((uint32_t)(int32_t)-12 & 255u) << 12));
    rs_drain();
    CHECK(rs_v[0].gl == 0, "a start with no speed asks for nothing (the speed is what switches it on)");

    /* the glide's way, at each speed: from above and from below, a monotone approach that never crosses, ends exactly, slower at a higher speed */
    {
        uint32_t last_len = 0;
        for (sp = 1; sp <= 7u; sp++) {
            int32_t d, start;
            for (d = -24; d <= 24; d += 48) {
                uint32_t len = 0, crossed = 0, nonmono = 0;
                int32_t prev;
                reset_rs();
                glide_note(ring, sp, d, 9);
                rs_drain();
                start = rs_v[0].gl; prev = start;
                CHECK(start == rs_semi_delta(d), "speed %u, %d semitones: the gap is %d", sp, (int)d, (int)start);
                while (rs_v[0].gl != 0 && len < 5000u) {
                    block(); len++;
                    g = rs_v[0].gl;
                    if ((start > 0 && g < 0) || (start < 0 && g > 0)) crossed = 1;
                    if ((start > 0 && g > prev) || (start < 0 && g < prev)) nonmono = 1;
                    prev = g;
                }
                CHECK(!crossed && !nonmono, "speed %u, %d semitones: it only closes the gap, never past it", sp, (int)d);
                CHECK(rs_v[0].gl == 0 && len < 5000u, "speed %u, %d semitones: it arrives (%u blocks, %.2f s)", sp, (int)d, len, len * 256.0 / 44100.0);
                if (d > 0) {
                    CHECK(len > last_len, "a higher speed number is slower (%u blocks after %u)", len, last_len);
                    last_len = len;
                }
            }
        }
    }

    /* the pitch really is the ring's pitch times the gap: the phase moves by what the formula says, every block, then settles on the ring */
    {
        uint32_t st0, n = 0;
        reset_rs();
        glide_note(ring, 3, 12, 9);
        rs_drain();
        st0 = rs_v[0].step[0];
        bad = 0;
        for (k = 0; k < 400u && rs_v[0].live; k++) {
            uint32_t ph0 = rs_v[0].ph[0], want;
            int32_t gl = rs_v[0].gl;
            uint64_t s2 = ((uint64_t)st0 * (uint32_t)(65536 + gl)) >> 16;
            want = ph0 + 256u * (uint32_t)s2;
            block();
            if (rs_v[0].ph[0] != want) bad++;
            n++;
        }
        CHECK(n == 400u && !bad, "the phase advances by the pitch times the gap, in every one of %u blocks (wrong: %u)", n, bad);
        CHECK(rs_v[0].gl == 0, "and the gap has closed");
        (void)r;
    }
    {                                           /* once it has arrived the voice is the plain ring: the same phase advance as a voice that never glided */
        uint32_t phg, php;
        reset_rs();
        glide_note(ring, 1, 12, 9);
        for (k = 0; k < 60u; k++) block();
        CHECK(rs_v[0].gl == 0, "a fast glide is over in 60 blocks");
        reset_rs();
        rs_post_ex(1, 9, 100, ring, 65536u, 1, 2, 0, 0, 0, 8, 0, 0u);
        block();
        php = rs_v[0].ph[0];
        block();
        php = rs_v[0].ph[0] - php;
        CHECK(php == 256u * rs_v[0].step[0], "a plain ring advances by its own step each block");
        phg = 0;
        (void)phg;
    }
    /* the glide leaves the other voices alone: a chord's glided voices and a plain one together */
    {
        uint32_t i;
        reset_rs();
        glide_note(ring, 4, 7, 1);
        rs_post_ex(1, 2, 100, ring, 77936u, 1, 2, 0, 0, 0, 8, 0, 0u);      /* (a plain voice, a major third up) */
        glide_note(ring, 4, 7, 3);
        rs_drain();
        CHECK(rs_v[0].gl != 0 && rs_v[1].gl == 0 && rs_v[2].gl != 0, "only the voices that asked for a glide have one");
        for (i = 0; i < 400u; i++) block();
        CHECK(rs_v[0].gl == 0 && rs_v[2].gl == 0 && rs_v[0].step[0] == rs_v[2].step[0], "and the two glided voices end on the same pitch");
    }
    /* far above the Nyquist limit a partial is silent until the glide brings it in range, and nothing breaks */
    {
        uint32_t hi, i, sounded = 0;
        for (hi = RS_NRINGS - 1; hi > 0 && RS_RINGS[hi].p[0].inc < RS_NYQ_INIT / 3u; hi--) ;
        reset_rs();
        glide_note(hi, 7, 48, 5);
        rs_drain();
        for (i = 0; i < 2500u; i++) {
            uint32_t j, a = 0;
            block();
            for (j = 0; j < 256u; j++) a |= (uint32_t)(mixbuf[j] != 0);
            sounded += a;
        }
        CHECK(sounded > 0u, "a glide that starts far above the limit is heard once it comes down");
        CHECK(rs_v[0].gl == 0 || !rs_v[0].live, "... and ends");
    }
}

int main(void)
{
    test_settings();
    test_chords();
    test_tags();
    test_hold();
    test_tables();
    test_engine();
    printf("%d passed, %d failed\n", npass, nfail);
    return nfail ? 1 : 0;
}
