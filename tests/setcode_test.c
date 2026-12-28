/* SPDX-License-Identifier: GPL-3.0-only */
/* Set codes (firmware/src/setcode.h): one way's settings as bytes, and the SysEx that carries them.
 *   cc -O1 -g -Wall -Wno-unused-function -fsanitize=address,undefined -Ifirmware/src -Ifirmware/gen -o build/setcode_test tests/setcode_test.c
 *   build/setcode_test            the checks
 *   build/setcode_test --vectors  also print the cases tests/setcode_check.py gives the JavaScript (one per line:
 *                                 way, the code in hex, then the fields as key=value) */
#include <stdio.h>
#include <string.h>
#include "setapp.h"
#include "setcode.h"

static int passes, fails, vectors;
static void check(const char *name, int ok, const char *detail)
{
    if (ok) passes++; else { fails++; printf("  FAIL  %s  (%s)\n", name, detail); }
    if (ok && !vectors) { printf("  ok    %s", name); if (*detail) printf("  (%s)", detail); printf("\n"); }
}
#define CK(name, cond, ...) do { char d_[160]; snprintf(d_, sizeof d_, "" __VA_ARGS__); check(name, (cond), d_); } while (0)

static uint32_t rng = 20261228u;
static uint32_t rnd(uint32_t n) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng % n; }

static int same_way(const sm_all_t *a, const sm_all_t *b, uint32_t way)
{
    if (way == WAY_CONTROL) return a->ctl.target_mhz == b->ctl.target_mhz && a->ctl.tol == b->ctl.tol;
    if (way == WAY_CORRECTION) return a->cor.target_mhz == b->cor.target_mhz && a->cor.tol == b->cor.tol && a->cor.range == b->cor.range && !memcmp(a->cor.cut, b->cor.cut, SM_N);
    if (way == WAY_GATHERING) return !memcmp(&a->gat, &b->gat, sizeof a->gat);
    return !memcmp(&a->ord, &b->ord, sizeof a->ord);
}
static void with_crc(uint8_t *c, uint32_t n)     /* (the last two bytes of c[0..n) become the checksum of the rest) */
{
    uint32_t k = sc_crc(c, n - 2u);
    c[n - 2u] = (uint8_t)(k >> 8); c[n - 1u] = (uint8_t)k;
}
static void rand_all(sm_all_t *a, uint32_t dens)  /* settings that are in range, all over their ranges */
{
    uint32_t i;
    a->ctl.target_mhz = 20000u + rnd(19980001u); a->ctl.tol = (uint16_t)rnd(301u);
    a->cor.target_mhz = 20000u + rnd(19980001u); a->cor.tol = (uint16_t)(5u + rnd(196u)); a->cor.range = (uint16_t)(40u + rnd(361u));
    for (i = 0; i < SM_N; i++) a->cor.cut[i] = rnd(4u) < dens ? (uint8_t)rnd(6u) : 0u;
    a->gat.layers = (uint8_t)rnd(4u); a->gat.reg = (uint8_t)rnd(16u); a->gat.dec = (uint8_t)rnd(8u); a->gat.ovt = (uint8_t)rnd(8u); a->gat.sec = (uint8_t)rnd(16u);
    a->ord.sort_by = (uint8_t)rnd(3u); a->ord.desc = (uint8_t)rnd(2u); a->ord.origin = (uint8_t)rnd(3u); a->ord.reg = (uint8_t)rnd(5u);
    a->ord.dec = (uint8_t)rnd(4u); a->ord.scale = (uint8_t)rnd(4u); a->ord.dup = (uint8_t)rnd(3u); a->ord.max_idx = (uint8_t)rnd(5u);
    a->ord.width = (uint16_t)rnd(101u); a->ord.gap = (uint16_t)(50u + rnd(351u));
}
static void print_vector(const sm_all_t *a, uint32_t way)
{
    uint8_t c[SC_MAX];
    uint32_t n = sc_encode(a, way, c), i;
    printf("V %u ", way);
    for (i = 0; i < n; i++) printf("%02x", c[i]);
    if (way == WAY_CONTROL) printf(" target_mhz=%u tol=%u", a->ctl.target_mhz, a->ctl.tol);
    else if (way == WAY_CORRECTION) {
        printf(" target_mhz=%u tol=%u range=%u cuts=", a->cor.target_mhz, a->cor.tol, a->cor.range);
        for (i = 0; i < SM_N; i++) printf("%u", a->cor.cut[i]);
    } else if (way == WAY_GATHERING) printf(" layers=%u reg=%u dec=%u ovt=%u sec=%u", a->gat.layers, a->gat.reg, a->gat.dec, a->gat.ovt, a->gat.sec);
    else printf(" sort_by=%u desc=%u origin=%u reg=%u dec=%u scale=%u dup=%u max_idx=%u width=%u gap=%u", a->ord.sort_by, a->ord.desc, a->ord.origin, a->ord.reg, a->ord.dec, a->ord.scale, a->ord.dup, a->ord.max_idx, a->ord.width, a->ord.gap);
    printf("\n");
}

int main(int argc, char **argv)
{
    uint32_t w, i, k, c;
    vectors = argc > 1 && !strcmp(argv[1], "--vectors");
    app_tables();
    set_defaults();
    recompute();

    printf("the checksum and the packing\n");
    {
        static const uint8_t v[9] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
        uint8_t raw[SC_MAX], packed[SC_MAX * 2], back[SC_MAX];
        uint32_t n, ok = 1, at;
        CK("CRC-16/CCITT-FALSE of \"123456789\" is 0x29B1 (the standard check value)", sc_crc(v, 9) == 0x29B1u, "%04x", sc_crc(v, 9));
        for (n = 0; n <= SC_MAX; n++) {
            int got;
            for (i = 0; i < n; i++) raw[i] = (uint8_t)rnd(256u);
            at = sc_pack7(packed, raw, n);
            for (i = 0; i < at; i++) if (packed[i] > 0x7Fu) ok = 0;
            got = sc_unpack7(back, SC_MAX, packed, at);
            if (got != (int)n || memcmp(raw, back, n)) ok = 0;
        }
        CK("pack7 and back: every length 0..96, bytes of all values, nothing over 0x7F on the wire", ok);
        raw[0] = 0x80; raw[1] = 0x01; at = sc_pack7(packed, raw, 2);
        CK("pack7's layout: a byte of top bits, then the low 7 bits of each", at == 3u && packed[0] == 1u && packed[1] == 0u && packed[2] == 1u);
        CK("a packed run longer than the room is refused", sc_unpack7(back, 3, packed, sc_pack7(packed, raw, 10)) == -1);
    }

    printf("each way, as it starts\n");
    {
        static const uint32_t LEN[4] = {10u, 0u, 9u, 16u};   /* (Correction's default has cuts: its length is the last cut's) */
        sm_all_t d, t;
        sm_defaults(&d);
        for (w = 0; w < WAYS; w++) {
            uint8_t code[SC_MAX];
            uint32_t n = sc_encode(&d, w, code), way = 9;
            t = d;
            memset(&t, 0xA5, sizeof t); sm_defaults(&t);
            CK("the default settings make a code of the stated length", w == WAY_CORRECTION ? (n >= 13u && n <= 88u) : n == LEN[w], "way %u: %u bytes", w, n);
            CK("and read back as they were", sc_decode(code, n, &t, &way) == SC_OK && way == w && same_way(&t, &d, w));
        }
    }

    printf("settings all over their ranges, 4,000 of each way\n");
    {
        uint32_t good[4] = {0, 0, 0, 0}, longest = 0, checked = 0;
        for (c = 0; c < 4000u; c++) {
            sm_all_t a, b, keep;
            rand_all(&a, c % 4u);
            for (w = 0; w < WAYS; w++) {
                uint8_t code[SC_MAX];
                uint32_t n = sc_encode(&a, w, code), way = 9;
                sm_all_t chk;
                sm_defaults(&b);
                keep = b;
                if (n > longest) longest = n;
                if (sc_decode(code, n, &b, &way) != SC_OK || way != w || !same_way(&b, &a, w)) continue;
                chk = b; all_check(&chk);               /* what a code gives, the app's own range check leaves alone */
                if (!same_way(&chk, &b, w)) continue;
                for (i = 0; i < WAYS; i++) if (i != w && !same_way(&b, &keep, i)) break;   /* the other ways are as they were */
                if (i != WAYS) continue;
                good[w]++;
                if (c < 40u && vectors) print_vector(&a, w);
            }
            checked++;
        }
        CK("every code reads back to the same settings, keeps the other three ways, and passes the app's range check", good[0] == checked && good[1] == checked && good[2] == checked && good[3] == checked, "%u %u %u %u of %u", good[0], good[1], good[2], good[3], checked);
        CK("the longest code is 88 bytes (Correction with a cut on the last ring)", longest == 88u, "%u", longest);
    }

    printf("Correction's cuts\n");
    {
        sm_all_t a, b;
        uint8_t code[SC_MAX];
        uint32_t n, way;
        sm_defaults(&a);
        for (i = 0; i < SM_N; i++) a.cor.cut[i] = 0;
        n = sc_encode(&a, WAY_CORRECTION, code);
        CK("no cuts: n = 0 and no cut bytes (13 bytes)", n == 13u && code[10] == 0u);
        a.cor.cut[0] = 5; n = sc_encode(&a, WAY_CORRECTION, code);
        CK("one cut on ring 0: n = 1, one byte, the cut in its low bits", n == 14u && code[10] == 1u && code[11] == 5u);
        a.cor.cut[0] = 0; a.cor.cut[199] = 1; n = sc_encode(&a, WAY_CORRECTION, code);
        CK("one cut on the last ring: n = 200, 75 bytes", n == 88u && code[10] == 200u);
        sm_defaults(&b);
        CK("and it comes back on ring 199 only", sc_decode(code, n, &b, &way) == SC_OK && b.cor.cut[199] == 1u && ({ uint32_t z = 1; for (i = 0; i < 199u; i++) if (b.cor.cut[i]) z = 0; z; }));
        for (i = 0; i < SM_N; i++) a.cor.cut[i] = 5;
        n = sc_encode(&a, WAY_CORRECTION, code);
        sm_defaults(&b);
        CK("every ring at the deepest cut (5) reads back", sc_decode(code, n, &b, &way) == SC_OK && ({ uint32_t z = 1; for (i = 0; i < SM_N; i++) if (b.cor.cut[i] != 5u) z = 0; z; }));
        for (k = 1; k <= 8u; k++) {                     /* n = 1..8: the bits cross byte boundaries at every offset */
            uint32_t ok = 1;
            sm_defaults(&a);
            for (i = 0; i < SM_N; i++) a.cor.cut[i] = 0;
            for (i = 0; i < k; i++) a.cor.cut[i] = (uint8_t)(1u + (i * 2u) % 5u);
            n = sc_encode(&a, WAY_CORRECTION, code);
            sm_defaults(&b);
            if (sc_decode(code, n, &b, &way) != SC_OK || !same_way(&b, &a, WAY_CORRECTION)) ok = 0;
            if (!ok) CK("short cut runs", 0, "n %u", k);
        }
        CK("(cut runs of 1 to 8 rings cross the byte boundaries and come back)", 1);
    }

    printf("a code that is wrong is refused, and the workshop is not touched\n");
    {
        uint8_t code[SC_MAX], bad[SC_MAX];
        sm_all_t a, b, t;
        uint32_t n, way = 0, flips_ok = 1, tot = 0;
        sm_defaults(&a);
        for (w = 0; w < WAYS; w++) {
            n = sc_encode(&a, w, code);
            for (i = 0; i < n * 8u; i++) {              /* any one bit wrong */
                memcpy(bad, code, n); bad[i >> 3] ^= (uint8_t)(1u << (i & 7u));
                b = a; tot++;
                if (sc_decode(bad, n, &b, &way) == SC_OK) flips_ok = 0;
            }
        }
        CK("a single wrong bit anywhere in a code is never accepted", flips_ok, "%u flips", tot);
        for (w = 0; w < WAYS; w++) {                    /* wrong lengths with a good checksum */
            uint32_t okl = 1, m;
            n = sc_encode(&a, w, code);
            for (m = 0; m <= SC_MAX + 2u; m++) {
                if (m == n) continue;
                memset(bad, 0, sizeof bad); memcpy(bad, code, m < n ? m : n);
                if (m >= 5u && m <= SC_MAX) with_crc(bad, m);
                b = a;
                if (m < 2u) continue;
                if (sc_decode(bad, m, &b, &way) == SC_OK) okl = 0;
            }
            CK("a code of the wrong length is refused, even with a good checksum", okl, "way %u", w);
        }
        n = sc_encode(&a, WAY_CONTROL, code); memcpy(bad, code, n);
        bad[1] = 4; with_crc(bad, n); t = a;
        CK("way 4 is refused as a way it does not know (3)", sc_decode(bad, n, &t, &way) == SC_VERSION);
        bad[1] = 0; bad[0] = 2; with_crc(bad, n);
        CK("version 2 is refused (3)", sc_decode(bad, n, &t, &way) == SC_VERSION);
        bad[0] = 1; bad[6] = 0xFF; bad[7] = 0xFF; with_crc(bad, n);    /* tolerance 65535 */
        CK("a tolerance of 65535 cents is out of range (4)", sc_decode(bad, n, &t, &way) == SC_RANGE);
        memcpy(bad, code, n); bad[2] = 0; bad[3] = 0; bad[4] = 0; bad[5] = 5; with_crc(bad, n);   /* 5 mHz */
        CK("a target of 5 mHz is out of range (4)", sc_decode(bad, n, &t, &way) == SC_RANGE);
        n = sc_encode(&a, WAY_CORRECTION, code); memcpy(bad, code, n);
        bad[10] = 1; bad[11] = 6; n = 14u; with_crc(bad, n);
        CK("a cut of 6 is out of range (4)", sc_decode(bad, n, &t, &way) == SC_RANGE);
        bad[11] = 5 | 0x08; with_crc(bad, n);
        CK("padding bits that are not 0 are refused (4)", sc_decode(bad, n, &t, &way) == SC_RANGE);
        memcpy(bad, code, 13u); bad[10] = 201; with_crc(bad, 13u);
        CK("201 rings is out of range (4)", sc_decode(bad, 13u, &t, &way) == SC_RANGE);
        n = sc_encode(&a, WAY_ORDERING, code); memcpy(bad, code, n);
        bad[12] = 0; bad[13] = 10; with_crc(bad, n);    /* gap 10 cents */
        CK("an Ordering gap of 10 cents is out of range (4)", sc_decode(bad, n, &t, &way) == SC_RANGE);
        n = sc_encode(&a, WAY_GATHERING, code); memcpy(bad, code, n);
        bad[2 + 1] = 16; with_crc(bad, n);
        CK("a Gathering register of 16 is out of range (4)", sc_decode(bad, n, &t, &way) == SC_RANGE);
        CK("a short run of nothing is too short (1), 97 bytes too long (1)", sc_decode(code, 3, &t, &way) == SC_LEN && sc_decode(code, 97, &t, &way) == SC_LEN);
    }

    printf("noise never gets in\n");
    {
        uint32_t accepted = 0, tried = 0, n;
        uint8_t junk[SC_MAX + 8];
        sm_all_t a, b;
        uint32_t way;
        sm_defaults(&a);
        for (k = 0; k < 200000u; k++) {
            n = rnd(SC_MAX + 6u);
            for (i = 0; i < n; i++) junk[i] = (uint8_t)rnd(256u);
            if (k & 1u) { if (n >= 2u) { junk[0] = 1; junk[1] = (uint8_t)rnd(4u); } if (n >= 5u) with_crc(junk, n); }
            b = a; tried++;
            if (sc_decode(junk, n, &b, &way) == SC_OK) {
                sm_all_t chk = b; all_check(&chk);
                if (!same_way(&chk, &b, way)) accepted += 1000u;   /* (accepted and out of range: wrong) */
                accepted++;
            }
        }
        CK("200,000 random byte runs (half with a good header and checksum): none is taken, none crashes it (and what were taken would be in range)", accepted == 0u, "%u accepted of %u", accepted, tried);
    }

    printf("the workshop takes a code\n");
    {
        sm_all_t src;
        uint8_t code[SC_MAX];
        uint32_t n, rc;
        sm_res want;
        set_defaults(); recompute();
        way_pick(WAY_CONTROL);
        sm_defaults(&src);
        src.cor.target_mhz = 261626u; src.cor.tol = 20; src.cor.range = 200;
        for (i = 0; i < SM_N; i++) src.cor.cut[i] = (uint8_t)(i % 3u);
        n = sc_encode(&src, WAY_CORRECTION, code);
        rc = sc_apply(code, n);
        CK("applying a Correction code: its settings in the workshop, Correction the working way", rc == SC_OK && set.way == WAY_CORRECTION && same_way(&set.cur, &src, WAY_CORRECTION));
        sm_make(&src, WAY_CORRECTION, &want);
        CK("and the set made is the set the same settings make", res.nset == want.nset && !memcmp(res.set, want.set, want.nset) && list.n == want.nset);
        {
            sm_all_t d;
            sm_defaults(&d);
            CK("(Control, Gathering and Ordering still at their own)", same_way(&set.cur, &d, WAY_CONTROL) && same_way(&set.cur, &d, WAY_GATHERING) && same_way(&set.cur, &d, WAY_ORDERING));
        }
        code[3] ^= 1u;
        set.bank = 3; mk_cursor = 2;
        rc = sc_apply(code, n);
        CK("a damaged code changes nothing (the cursor, the bank, the way stay)", rc == SC_SUM && set.way == WAY_CORRECTION && set.bank == 3u && mk_cursor == 2u);
        code[3] ^= 1u;
        sm_defaults(&src);
        src.ord.max_idx = 2; src.ord.sort_by = 1;
        n = sc_encode(&src, WAY_ORDERING, code);
        rc = sc_apply(code, n);
        CK("an Ordering code: Ordering is the working way, back at the first bank and row; 12 steps keep 12", rc == SC_OK && set.way == WAY_ORDERING && set.bank == 0u && mk_cursor == 0u && res.nset == 12u, "%u", res.nset);
    }

    printf("over SysEx\n");
    {
        uint8_t out[SC_REPLY], req[SC_REPLY], code[SC_MAX], back[SC_MAX];
        uint32_t event, n, i2, r;
        int got;
        sm_all_t src;
        static const uint8_t hello[4] = {0x7D, 'S', 'M', 0};
        static const uint8_t get[4] = {0x7D, 'S', 'M', 1};
        set_defaults(); recompute();
        event = 0; n = sc_handle(hello, 4, out, &event);
        CK("HELLO: F0 7D S M 0 | 0, protocol 1, the longest code (96) | F7", n == 9u && out[0] == 0xF0 && out[4] == 0u && out[5] == 0u && out[6] == 1u && out[7] == SC_MAX && out[8] == 0xF7, "%u bytes", n);
        way_pick(WAY_GATHERING);
        set.cur.gat.reg = 5; set.cur.gat.sec = 9;
        event = 0;
        n = sc_handle(get, 4, out, &event);
        got = n > 7u ? sc_unpack7(back, SC_MAX, out + 6, n - 7u) : -1;
        CK("GET: the working way's code, packed", n > 7u && out[0] == 0xF0 && out[4] == 1u && out[5] == 0u && out[n - 1u] == 0xF7 && got == 9 && back[1] == WAY_GATHERING, "%u bytes", n);
        CK("and it is the code of the workshop's settings", ({ sm_all_t t; uint32_t wy = 0; sm_defaults(&t); sc_decode(back, (uint32_t)got, &t, &wy) == SC_OK && wy == WAY_GATHERING && t.gat.reg == 5u && t.gat.sec == 9u; }));
        r = 1; for (i2 = 1; i2 + 1u < n; i2++) if (out[i2] > 0x7Fu) r = 0;
        CK("nothing between F0 and F7 is over 0x7F", r);
        CK("a GET changes nothing in the workshop, and says it gave its code", event == SC_GAVE && set.way == WAY_GATHERING && set.cur.gat.reg == 5u);
        sm_defaults(&src);
        for (i = 0; i < SM_N; i++) src.cor.cut[i] = 5;     /* the longest code */
        src.cor.tol = 30;
        k = sc_encode(&src, WAY_CORRECTION, code);
        req[0] = 0x7D; req[1] = 'S'; req[2] = 'M'; req[3] = 2;
        n = 4u + sc_pack7(req + 4, code, k);
        event = 0;
        r = sc_handle(req, n, out, &event);
        CK("PUT of the longest code: reply 2, 0 (ok), the workshop took it", r == 7u && out[4] == 2u && out[5] == 0u && out[6] == 0xF7 && event == SC_TOOK && set.way == WAY_CORRECTION && set.cur.cor.tol == 30u);
        CK("and the reply is within what the handler allows for the longest GET", sc_handle(get, 4, out, &event) <= SC_REPLY && out[0] == 0xF0);
        req[8] ^= 1u; event = 0;
        r = sc_handle(req, n, out, &event);
        CK("PUT of a damaged code: reply 2, 2 (checksum), nothing taken", r == 7u && out[5] == SC_SUM && !event);
        req[8] ^= 1u;
        event = 0; r = sc_handle(req, 4, out, &event);
        CK("PUT of nothing: reply 2, 1 (length)", r == 7u && out[5] == SC_LEN && !event);
        {
            static const uint8_t other[][5] = {{0x7D, 'D', 'Y', 0, 0}, {0x7D, 'F', 'S', 1, 0}, {0x7D, 'S', 'M', 3, 0}, {0x7D, 'S', 'N', 1, 0}, {0x7E, 'S', 'M', 1, 0}, {0x7D, 'S', 'M', 1, 7}};
            uint32_t ok = 1, z;
            for (z = 0; z < 6u; z++) if (sc_handle(other[z], z == 5u ? 5u : 4u, out, &event)) ok = 0;
            CK("frames for others (backup, mirror, the OTA, another firmware's) are left alone: no reply", ok);
            CK("so is a frame too short to be one", !sc_handle(other[0], 3, out, &event) && !sc_handle(other[0], 0, out, &event));
        }
    }

    if (vectors) {                                      /* the corner cases for the JavaScript, as well */
        sm_all_t a;
        uint8_t raw[SC_MAX], packed[SC_MAX * 2], req[SC_REPLY], out[SC_REPLY];
        uint32_t n, ev = 0, j;
        for (n = 0; n <= 30u; n++) {                    /* pack7: raw bytes and the same packed */
            for (i = 0; i < n; i++) raw[i] = (uint8_t)rnd(256u);
            printf("P ");
            for (i = 0; i < n; i++) printf("%02x", raw[i]);
            printf(" ");
            k = sc_pack7(packed, raw, n);
            for (i = 0; i < k; i++) printf("%02x", packed[i]);
            printf("\n");
        }
        for (i = 0; i < SM_N; i++) set.cur.cor.cut[i] = (uint8_t)(i % 6u);      /* the replies of the handler: HELLO, GET, a PUT's frame */
        way_pick(WAY_CORRECTION);
        req[0] = 0x7D; req[1] = 'S'; req[2] = 'M'; req[3] = 0;
        n = sc_handle(req, 4, out, &ev);
        printf("R hello "); for (j = 0; j < n; j++) printf("%02x", out[j]); printf("\n");
        req[3] = 1;
        n = sc_handle(req, 4, out, &ev);
        printf("R get "); for (j = 0; j < n; j++) printf("%02x", out[j]); printf("\n");
        n = sc_encode(&set.cur, set.way, raw);
        printf("S put F0"); printf("7D534D02"); k = sc_pack7(packed, raw, n); for (j = 0; j < k; j++) printf("%02x", packed[j]); printf("F7 "); for (j = 0; j < n; j++) printf("%02x", raw[j]); printf("\n");
        sm_defaults(&a);
        for (w = 0; w < WAYS; w++) print_vector(&a, w);
        for (i = 0; i < SM_N; i++) a.cor.cut[i] = 5;
        print_vector(&a, WAY_CORRECTION);
        for (i = 0; i < SM_N; i++) a.cor.cut[i] = 0;
        a.cor.cut[199] = 1; print_vector(&a, WAY_CORRECTION);
        a.cor.cut[199] = 0; a.cor.cut[0] = 5; print_vector(&a, WAY_CORRECTION);
    }
    printf("\n%u passed, %u failed\n", passes, fails);
    return fails ? 1 : 0;
}
