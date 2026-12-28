/* SPDX-License-Identifier: GPL-3.0-only */
/* Drawing the symbols (glyph_data.h, made by tools/gen_glyphs.py) into the strip gfx.c is filling: a 16 x 16 glyph in any colour, a
 * 3 x 5 tiny type for the names printed on the panel and the knob numbers, bars and segments for levels, and the boxes the
 * chips and the picker are made of. Everything here draws into the current strip (cv_begin ... cv_blit). */
#ifndef SETGLYPH_H
#define SETGLYPH_H
#include "glyph_data.h"

static void gl_draw_s(uint32_t id, int32_t x, int32_t y, uint16_t c, int32_t sc)   /* sc: 1 is 16 x 16, 2 is 32 x 32 */
{
    uint32_t r, k;
    if (id >= GL_N) return;
    for (r = 0; r < 16u; r++) {
        uint32_t bits = GL_DATA[id][r];
        if (!bits) continue;
        for (k = 0; k < 16u; k++)
            if (bits >> (15u - k) & 1u) {
                if (sc == 1) cv_pset(x + (int32_t)k, y + (int32_t)r, c);
                else cv_rect(x + (int32_t)k * sc, y + (int32_t)r * sc, sc, sc, c);
            }
    }
}
static void gl_draw(uint32_t id, int32_t x, int32_t y, uint16_t c) { gl_draw_s(id, x, y, c, 1); }

static int32_t ty_idx(char ch)
{
    uint32_t i;
    if (ch >= 'a' && ch <= 'z' && ch != 'x') ch = (char)(ch - 32);
    for (i = 0; TN_CHARS[i]; i++) if (TN_CHARS[i] == ch) return (int32_t)i;
    return -1;
}
static int32_t ty_w(const char *s, uint32_t sc)             /* the width of tiny text at a scale */
{
    uint32_t n = 0;
    while (s[n]) n++;
    return n ? (int32_t)(n * 4u * sc - sc) : 0;
}
static int32_t ty_text(int32_t x, int32_t y, const char *s, uint16_t c, uint32_t sc)
{
    uint32_t i, a, b, p;
    for (i = 0; s[i]; i++, x += (int32_t)(4u * sc)) {
        int32_t g = ty_idx(s[i]);
        uint32_t bits;
        if (g < 0) continue;
        bits = TN_DATA[g];
        for (p = 0; p < 15u; p++)
            if (bits >> (14u - p) & 1u)
                for (b = 0; b < sc; b++)
                    for (a = 0; a < sc; a++) cv_pset(x + (int32_t)((p % 3u) * sc + a), y + (int32_t)((p / 3u) * sc + b), c);
    }
    return x;
}

/* a bar: v of max, in on over a pale track */
static void gl_bar(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t v, uint32_t max, uint16_t on)
{
    int32_t f = max ? (int32_t)((uint32_t)w * (v > max ? max : v) / max) : 0;
    cv_rect(x, y, w, h, C_BAR);
    if (f) cv_rect(x, y, f, h, on);
}
/* n of "of" segments */
static void gl_segs(int32_t x, int32_t y, uint32_t n, uint32_t of, int32_t sw, int32_t sh, int32_t pitch, uint16_t on, uint16_t off)
{
    uint32_t i;
    for (i = 0; i < of; i++) cv_rect(x + (int32_t)i * pitch, y, sw, sh, i < n ? on : off);
}
/* a box with its corners taken off: filled, or a rim only */
static void gl_box(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c, uint32_t fill)
{
    if (fill) {
        cv_rect(x + 1, y, w - 2, h, c);
        cv_rect(x, y + 1, w, h - 2, c);
    } else {
        cv_rect(x + 1, y, w - 2, 1, c); cv_rect(x + 1, y + h - 1, w - 2, 1, c);
        cv_rect(x, y + 1, 1, h - 2, c); cv_rect(x + w - 1, y + 1, 1, h - 2, c);
    }
}
static void gl_ring(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c, int32_t t)   /* a thick outline (the cursor) */
{
    cv_rect(x, y, w, t, c); cv_rect(x, y + h - t, w, t, c);
    cv_rect(x, y, t, h, c); cv_rect(x + w - t, y, t, h, c);
}
static void gl_dot(int32_t x, int32_t y, int32_t d, uint16_t c, uint32_t fill)           /* a round dot, d wide */
{
    if (d <= 3) { cv_rect(x, y, d, d, c); return; }
    if (fill) { cv_rect(x + 1, y, d - 2, d, c); cv_rect(x, y + 1, d, d - 2, c); }
    else { cv_rect(x + 1, y, d - 2, 1, c); cv_rect(x + 1, y + d - 1, d - 2, 1, c); cv_rect(x, y + 1, 1, d - 2, c); cv_rect(x + d - 1, y + 1, 1, d - 2, c); }
}

#endif
