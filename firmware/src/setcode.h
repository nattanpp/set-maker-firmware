/* SPDX-License-Identifier: GPL-3.0-only */
/* A set code: one way's settings as a few bytes, the same on the FM-1 and on the site. What Set-maker makes is decided by
 * these settings alone (the rings are the same on both), so a code is all that has to travel for the other side to make the
 * same set: copy it from the site, send it to the FM-1; ask the FM-1 for its working way's code, paste it into the site.
 * The pitch rule is not touched: a code carries a target, a tolerance, which rings to cut and how far; it never moves a ring.
 *
 * The bytes (big-endian numbers), then a CRC-16/CCITT-FALSE (poly 0x1021, init 0xFFFF) of everything before it:
 *   0   version (1)
 *   1   way: 0 Control, 1 Correction, 2 Gathering, 3 Ordering
 *   Control     target in millihertz (4), tolerance in cents (2)
 *   Correction  target in millihertz (4), tolerance (2), range in cents (2), n (1: the rings 0..n-1 are given, the rest are
 *               not cut), then 3 bits a ring (the cut, 0..5), the first ring in the lowest bits, the last byte padded with 0
 *   Gathering   layers, registers, decays, overtones, sections (one byte each, each a set of choices as bits)
 *   Ordering    sort by, descending, origin, register, decay, scale, duplicates, steps (one byte each), width (2), gap (2)
 * The longest (Correction with a cut on the 200th ring) is 88 bytes. Over SysEx (kit_setcode.h) they travel 7 bits to the byte.
 * What a code leaves out, the other side keeps as it was: the site's sources, sets, places, kinds and excluded rings are not
 * the FM-1's, and the FM-1's workshop keeps everything a code does not name (its other three ways).
 * Include after setapp.h. Integers only; tests/setcode_test.c, tests/setcode_check.py (against the JavaScript in docs/setcode). */
#ifndef SETCODE_H
#define SETCODE_H

#define SC_VER 1u
#define SC_MAX 96u                              /* a code is never longer than this */
enum { SC_OK, SC_LEN, SC_SUM, SC_VERSION, SC_RANGE };   /* what a code can be wrong in (the reply's code over SysEx) */

static uint16_t sc_crc(const uint8_t *p, uint32_t n)
{
    uint32_t c = 0xFFFFu, i, b;
    for (i = 0; i < n; i++) {
        c ^= (uint32_t)p[i] << 8;
        for (b = 0; b < 8u; b++) c = c & 0x8000u ? ((c << 1) ^ 0x1021u) & 0xFFFFu : (c << 1) & 0xFFFFu;
    }
    return (uint16_t)c;
}
static uint8_t *sc_put(uint8_t *o, uint32_t v, uint32_t n) { while (n--) *o++ = (uint8_t)(v >> (8u * n)); return o; }
static uint32_t sc_get(const uint8_t *p, uint32_t n) { uint32_t v = 0; while (n--) v = v << 8 | *p++; return v; }
static uint32_t sc_cutbytes(uint32_t n) { return (3u * n + 7u) / 8u; }

/* the way's settings as a code: its length (the bytes are in o, which holds SC_MAX) */
static uint32_t sc_encode(const sm_all_t *a, uint32_t way, uint8_t *o)
{
    uint8_t *q = o;
    uint32_t i, n = 0, c;
    *q++ = SC_VER; *q++ = (uint8_t)way;
    if (way == WAY_CONTROL) { q = sc_put(q, a->ctl.target_mhz, 4); q = sc_put(q, a->ctl.tol, 2); }
    else if (way == WAY_CORRECTION) {
        for (i = 0; i < SM_N; i++) if (a->cor.cut[i]) n = i + 1u;
        q = sc_put(q, a->cor.target_mhz, 4); q = sc_put(q, a->cor.tol, 2); q = sc_put(q, a->cor.range, 2);
        *q++ = (uint8_t)n;
        for (i = 0; i < sc_cutbytes(n); i++) q[i] = 0;
        for (i = 0; i < n; i++) { uint32_t b = 3u * i; q[b >> 3] |= (uint8_t)((a->cor.cut[i] & 7u) << (b & 7u)); if ((b & 7u) > 5u) q[(b >> 3) + 1u] |= (uint8_t)((a->cor.cut[i] & 7u) >> (8u - (b & 7u))); }
        q += sc_cutbytes(n);
    } else if (way == WAY_GATHERING) {
        *q++ = a->gat.layers; *q++ = a->gat.reg; *q++ = a->gat.dec; *q++ = a->gat.ovt; *q++ = a->gat.sec;
    } else {
        *q++ = a->ord.sort_by; *q++ = a->ord.desc; *q++ = a->ord.origin; *q++ = a->ord.reg; *q++ = a->ord.dec;
        *q++ = a->ord.scale; *q++ = a->ord.dup; *q++ = a->ord.max_idx;
        q = sc_put(q, a->ord.width, 2); q = sc_put(q, a->ord.gap, 2);
    }
    c = sc_crc(o, (uint32_t)(q - o));
    q = sc_put(q, c, 2);
    return (uint32_t)(q - o);
}

/* a code read: SC_OK, and its way's settings put into a (the rest of a is left as it was), or what was wrong and a untouched */
static uint32_t sc_decode(const uint8_t *p, uint32_t n, sm_all_t *a, uint32_t *way)
{
    sm_all_t t = *a;
    uint32_t w, i, want;
    const uint8_t *q = p + 2;
    if (n < 5u || n > SC_MAX) return SC_LEN;
    if (sc_crc(p, n - 2u) != sc_get(p + n - 2u, 2)) return SC_SUM;
    if (p[0] != SC_VER || p[1] >= WAYS) return SC_VERSION;
    w = p[1];
    if (w == WAY_CONTROL) {
        want = 10u;
        if (n != want) return SC_LEN;
        t.ctl.target_mhz = sc_get(q, 4); t.ctl.tol = (uint16_t)sc_get(q + 4, 2);
        if (t.ctl.target_mhz < 20000u || t.ctl.target_mhz > 20000000u || t.ctl.tol > 300u) return SC_RANGE;
    } else if (w == WAY_CORRECTION) {
        uint32_t cn;
        if (n < 13u) return SC_LEN;
        cn = q[8];
        want = 13u + sc_cutbytes(cn);
        if (cn > SM_N || n != want) return cn > SM_N ? SC_RANGE : SC_LEN;
        t.cor.target_mhz = sc_get(q, 4); t.cor.tol = (uint16_t)sc_get(q + 4, 2); t.cor.range = (uint16_t)sc_get(q + 6, 2);
        if (t.cor.target_mhz < 20000u || t.cor.target_mhz > 20000000u || t.cor.tol < 5u || t.cor.tol > 200u
            || t.cor.range < 40u || t.cor.range > 400u) return SC_RANGE;
        for (i = 0; i < SM_N; i++) t.cor.cut[i] = 0;
        for (i = 0; i < cn; i++) {
            uint32_t b = 3u * i, v = (uint32_t)q[9u + (b >> 3)] >> (b & 7u);
            if ((b & 7u) > 5u) v |= (uint32_t)q[9u + (b >> 3) + 1u] << (8u - (b & 7u));
            v &= 7u;
            if (v > 5u) return SC_RANGE;
            t.cor.cut[i] = (uint8_t)v;
        }
        if (cn && ((3u * cn) & 7u) && (q[9u + sc_cutbytes(cn) - 1u] >> ((3u * cn) & 7u))) return SC_RANGE;   /* (the padding is 0) */
    } else if (w == WAY_GATHERING) {
        want = 9u;
        if (n != want) return SC_LEN;
        t.gat.layers = q[0]; t.gat.reg = q[1]; t.gat.dec = q[2]; t.gat.ovt = q[3]; t.gat.sec = q[4];
        if (t.gat.layers > 3u || t.gat.reg > 15u || t.gat.dec > 7u || t.gat.ovt > 7u || t.gat.sec > 15u) return SC_RANGE;
    } else {
        want = 16u;
        if (n != want) return SC_LEN;
        t.ord.sort_by = q[0]; t.ord.desc = q[1]; t.ord.origin = q[2]; t.ord.reg = q[3]; t.ord.dec = q[4];
        t.ord.scale = q[5]; t.ord.dup = q[6]; t.ord.max_idx = q[7];
        t.ord.width = (uint16_t)sc_get(q + 8, 2); t.ord.gap = (uint16_t)sc_get(q + 10, 2);
        if (t.ord.sort_by > 2u || t.ord.desc > 1u || t.ord.origin > 2u || t.ord.reg > 4u || t.ord.dec > 3u || t.ord.scale > 3u
            || t.ord.dup > 2u || t.ord.max_idx > 4u || t.ord.width > 100u || t.ord.gap < 50u || t.ord.gap > 400u) return SC_RANGE;
    }
    *a = t;
    *way = w;
    return SC_OK;
}

/* the workshop takes a code: that way's settings, and that way is the working one (its set is made at once) */
static uint32_t sc_apply(const uint8_t *p, uint32_t n)
{
    sm_all_t t = set.cur;
    uint32_t w = 0, rc = sc_decode(p, n, &t, &w);
    if (rc) return rc;
    set.cur = t;
    set.way = (uint8_t)w; set.bank = 0; mk_cursor = 0;
    recompute();
    return SC_OK;
}

/* ---- over SysEx: F0 7D 'S' 'M' cmd ... F7 (the bytes between F0 and F7 come in; a reply of F0 .. F7 goes out)
 *   0 HELLO              -> 0, 0, protocol (1), longest code (SC_MAX)
 *   1 GET                -> 1, 0, pack7 (the working way's code)
 *   2 PUT pack7 (a code) -> 2, rc (0 SC_OK, 1 length, 2 checksum, 3 version or way, 4 a value out of range)
 * pack7: groups of up to 7 bytes, each after one byte with their top bits (bit j = bit 7 of byte j), as backup (kit_backup.h). */
static uint32_t sc_pack7(uint8_t *o, const uint8_t *p, uint32_t n)
{
    uint32_t w = 0, i, j;
    for (i = 0; i < n; i += 7u) {
        uint32_t k = n - i < 7u ? n - i : 7u, hi = 0;
        for (j = 0; j < k; j++) hi |= (uint32_t)(p[i + j] >> 7) << j;
        o[w++] = (uint8_t)hi;
        for (j = 0; j < k; j++) o[w++] = p[i + j] & 0x7Fu;
    }
    return w;
}
static int sc_unpack7(uint8_t *o, uint32_t max, const uint8_t *p, uint32_t n)   /* the bytes, or -1 */
{
    uint32_t w = 0, i = 0, j;
    while (i < n) {
        uint32_t hi = p[i++], k = n - i < 7u ? n - i : 7u;
        for (j = 0; j < k; j++) {
            if (w >= max) return -1;
            o[w++] = (uint8_t)(p[i + j] | (hi >> j & 1u) << 7);
        }
        i += k;
    }
    return (int)w;
}

/* one request: the length of the reply (0: not for this handler), and event: SC_TOOK when a code changed the workshop, SC_GAVE
 * when the working way's code was sent (what the screen says). out holds SC_REPLY bytes. */
#define SC_TOOK 1u
#define SC_GAVE 2u
#define SC_REPLY 112u
static uint32_t sc_handle(const uint8_t *p, uint32_t n, uint8_t *out, uint32_t *event)
{
    uint32_t w = 0;
    uint8_t code[SC_MAX];
    if (n < 4u || p[0] != 0x7Du || p[1] != 'S' || p[2] != 'M' || p[3] > 2u) return 0;
    out[w++] = 0xF0; out[w++] = 0x7D; out[w++] = 'S'; out[w++] = 'M'; out[w++] = p[3];
    if (p[3] == 0u) {
        if (n != 4u) return 0;
        out[w++] = 0; out[w++] = 1; out[w++] = SC_MAX;
    } else if (p[3] == 1u) {
        if (n != 4u) return 0;
        out[w++] = 0;
        w += sc_pack7(out + w, code, sc_encode(&set.cur, set.way, code));
        *event = SC_GAVE;
    } else {
        int len = sc_unpack7(code, SC_MAX, p + 4, n - 4u);
        uint32_t rc = len < 1 ? (uint32_t)SC_LEN : sc_apply(code, (uint32_t)len);
        if (!rc) *event = SC_TOOK;
        out[w++] = (uint8_t)rc;
    }
    out[w++] = 0xF7;
    return w;
}

#endif
