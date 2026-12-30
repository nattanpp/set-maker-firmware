/* SPDX-License-Identifier: GPL-3.0-only */
/* The tools of firmware/src/settools.h, setscope.h and setlights.h, with the real ring voice (nothing of the hardware).
 *
 *   cc -O2 -Wall -Wno-unused-function -Ifirmware/src -Ifirmware/gen -o build/tools_test tests/tools_test.c
 *   build/tools_test
 *
 * It checks that: HOME and SEQ step through their pages and come back; the tuner names the notes and gives the cents the way
 * a floating-point calculation does, for every ring; the scope finds a rising zero crossing, shows the right number of waves for
 * 440 Hz, reports the peak in dB, and shows silence as nothing; the tuner reads the ring that sounds (and the pitch a Correction
 * cut moved it to) from the voices; the lights are a glow for a key with a ring and full for a key whose ring sounds (held,
 * ringing out, struck by a loop, on the tracks, in another bank), and go out when the ring dies away; SEL's and ENV's lights;
 * the loops' cycle is the least common multiple of the sounding tracks' lengths. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define APP_VER "dev"
#define BOARD_SMK37 0
static volatile uint32_t fm1_ms = 1000;
static uint8_t link_mode;
static void lcd_sync(void) {}
static void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c) { (void)x; (void)y; (void)w; (void)h; (void)c; }
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *px) { (void)x; (void)y; (void)w; (void)h; (void)px; }
#define CV_MAX (240u * 112u)
#include "gfx.c"
#include "ringsynth.h"
#include "setapp.h"
#include "settracks.h"
static volatile uint32_t trk_on;
static uint32_t latch[4];                     /* (dinghy.c's: the notes HOLD keeps) */
static uint32_t held_notes[4];                /* (and the keys that are down) */
static uint32_t play_vel_last = 100;           /* (dinghy.c's: the last key's velocity, which TOUCH's strip shows) */
static uint32_t ui_bpm(void) { return 120; }
#include "setui.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL: " __VA_ARGS__); printf("\n"); } } while (0)

static int32_t mix[RS_BLOCK_MAX * 2];
static void run_blocks(uint32_t n) { while (n--) rs_audio(mix, RS_BLOCK_MAX); }
static void silence_all(void) { uint32_t i; for (i = 0; i < RS_NV; i++) rs_v[i].live = 0; }
static void strike(uint32_t tag, const sp_mem *q, uint32_t vel, uint32_t damp)
{
    rs_post(1u, tag, vel, q->ring, sp_ratio(q), set.heard, set.dscale, damp, q->cut);
    run_blocks(2);
}

int main(void)
{
    uint32_t i, w;
    app_tables();
    set_defaults();
    recompute();
    ex_refresh();

    /* ---- the help text still fits the wrapped-line store, and the new pages are in it */
    {                                           /* the help is four cards of pictures now; the label's words still wrap into the store */
        uint32_t it, most = 0;
        CHECK(HELP_CARDS == 4u, "the help has %u cards", HELP_CARDS);
        for (it = 0; it < LAB_ITEMS; it++) {
            wrap(label_text(it));
            CHECK(wl_cnt < 128u, "label item %u wraps to %u lines and the store holds 127", it, wl_cnt);
            if (wl_cnt > most) most = wl_cnt;
        }
        printf("label: the longest item wraps to %u lines\n", most);
    }

    /* ---- the buttons that step through views */
    CHECK(ui_home_next(PG_MAKE) == PG_MAP && ui_home_next(PG_MAP) == PG_KEYS && ui_home_next(PG_KEYS) == PG_MAKE, "HOME does not go make, map, keyboard, make");
    for (i = 0; i < PGS; i++) if (i != PG_MAKE && i != PG_MAP && i != PG_KEYS) CHECK(ui_home_next(i) == PG_MAKE, "HOME from page %u does not go to MAKE", i);
    CHECK(ui_seq_next(PG_EXHIB) == PG_MIX && ui_seq_next(PG_MIX) == PG_LANES && ui_seq_next(PG_LANES) == PG_EXHIB, "SEQ does not go exhibition, tracks, lanes, exhibition");
    for (i = 0; i < PGS; i++) if (i != PG_EXHIB && i != PG_MIX && i != PG_LANES) CHECK(ui_seq_next(i) == PG_EXHIB, "SEQ from page %u does not go to the exhibition", i);

    /* ---- the tuner: the notes and cents of every ring, against a float calculation (here only) */
    {
        uint32_t bad = 0, checked = 0;
        for (i = 0; i < SM_N; i++) {
            int32_t semi, cents;
            double c = 1200.0 * log2((double)RS_RINGS[i].mhz / 440000.0), n = floor(c / 100.0 + 0.5), cc = c - 100.0 * n;
            tn_note(RS_RINGS[i].mhz, &semi, &cents);
            if (fabs(fabs(cc) - 50.0) < 1.0) continue;           /* (next to the half-way point either note is right) */
            checked++;
            if (semi != (int32_t)n || fabs((double)cents - cc) > 1.0) { if (!bad) printf("  ring %u: %u mhz gave %d %+d, float %0.f %+.1f\n", i, RS_RINGS[i].mhz, semi, cents, n, cc); bad++; }
        }
        CHECK(!bad, "%u of %u rings: the tuner and the float calculation differ", bad, checked);
        printf("tuner: %u rings agree with the float calculation to a cent\n", checked);
    }
    {
        static const struct { uint32_t mhz; const char *name; } T[] = {{440000u, "A4"}, {261626u, "C4"}, {329628u, "E4"}, {466164u, "A#4"}, {55000u, "A1"}, {27500u, "A0"}, {277183u, "C#4"}};
        for (i = 0; i < sizeof T / sizeof T[0]; i++) {
            int32_t semi, cents;
            char buf[16];
            lb_t b;
            tn_note(T[i].mhz, &semi, &cents);
            lb_start(&b, buf, sizeof buf); tn_name(&b, semi);
            CHECK(!strcmp(buf, T[i].name) && cents >= -1 && cents <= 1, "%u mhz is %s %+d, expected %s", T[i].mhz, buf, cents, T[i].name);
        }
        CHECK(tn_cents(440000u, 220000u) == 1200 && tn_cents(220000u, 440000u) == -1200, "an octave is not 1200 cents");
        {
            char buf[16];
            lb_t b;
            lb_start(&b, buf, sizeof buf); tn_signed(&b, 14); CHECK(!strcmp(buf, "+14"), "signed +14: %s", buf);
            lb_start(&b, buf, sizeof buf); tn_signed(&b, -3); CHECK(!strcmp(buf, "-3"), "signed -3: %s", buf);
            lb_start(&b, buf, sizeof buf); tn_signed(&b, 0); CHECK(!strcmp(buf, "0"), "signed 0: %s", buf);
        }
    }

    /* ---- the scope */
    {
        uint32_t n, up, k;
        double peak_expect;
        memset(sc_buf, 0, sizeof sc_buf); sc_wp = 0; sc_acc = 0; sc_cnt = 0;
        for (n = 0; n < 3000u; n++) sc_push((int32_t)(16000.0 * sin(6.283185307179586 * 440.0 * n / 44100.0)));
        sc_read(&ui_sc);
        for (k = 1, up = 0; k < SC_W; k++) if (ui_sc.y[k - 1u] < 0 && ui_sc.y[k] >= 0) up++;
        peak_expect = 16000.0;
        CHECK(ui_sc.locked, "440 Hz: the trace did not lock");
        CHECK(ui_sc.y[0] >= 0 && ui_sc.y[0] <= 12, "440 Hz: the trace starts at %d, not just after a rising zero crossing", ui_sc.y[0]);
        CHECK(up >= 8u && up <= 9u, "440 Hz: %u waves in 20 ms, expected 8 or 9", up);
        CHECK(ui_sc.peak > 15500 && ui_sc.peak < 16100, "440 Hz: peak %d, expected about %.0f", ui_sc.peak, peak_expect);
        CHECK(ui_sc.db == -6, "440 Hz at 16000: %d dB, expected -6", ui_sc.db);
        printf("scope: 440 Hz gives %u waves in 20 ms, peak %d (%d dB)\n", up, ui_sc.peak, ui_sc.db);

        for (n = 0; n < 3000u; n++) sc_push((int32_t)(328.0 * sin(6.283185307179586 * 220.0 * n / 44100.0)));
        sc_read(&ui_sc);
        CHECK(ui_sc.db >= -41 && ui_sc.db <= -39, "220 Hz at 328: %d dB, expected -40", ui_sc.db);

        for (n = 0; n < 3000u; n++) {           /* a bell's shimmer: a tone and a tenth partial a quarter as loud, still one trigger per wave or so */
            double ph = 6.283185307179586 * n / 44100.0;
            sc_push((int32_t)(12000.0 * sin(ph * 330.0) + 3000.0 * sin(ph * 3300.0 + 1.0)));
        }
        sc_read(&ui_sc);
        CHECK(ui_sc.locked, "tone and partial: the trace did not lock");

        for (n = 0; n < 3000u; n++) sc_push(0);
        sc_read(&ui_sc);
        for (k = 0, up = 0; k < SC_W; k++) up += ui_sc.y[k] != 0;
        CHECK(ui_sc.db == -99 && !up && !ui_sc.locked, "silence: %d dB, %u nonzero pixels, locked %d", ui_sc.db, up, ui_sc.locked);

        sc_wp = 0xFFFFFF00u;                    /* the store's counter wraps past 2^32 (it would take two weeks): the trace must not notice */
        for (n = 0; n < 3000u; n++) sc_push((int32_t)(8000.0 * sin(6.283185307179586 * 1000.0 * n / 44100.0)));
        sc_read(&ui_sc);
        CHECK(ui_sc.locked && ui_sc.db == -12, "wrapped counter: locked %d, %d dB", ui_sc.locked, ui_sc.db);
        sc_wp = 0;
    }

    /* ---- the tuner reads the voices */
    {
        tn_src src;
        const sp_mem *q;
        uint32_t mhz_ok;
        silence_all();
        CHECK(!tn_loudest(&src), "nothing sounds but the tuner has a ring");
        q = &list.m[2];
        strike(q->ring + 1u, q, 100u, 0u);
        CHECK(tn_loudest(&src) && src.ring == (int32_t)q->ring, "the tuner has ring %d, struck %u", src.ring, q->ring);
        mhz_ok = src.mhz > q->mhz - q->mhz / 1000u && src.mhz < q->mhz + q->mhz / 1000u;
        CHECK(mhz_ok, "the tuner's pitch %u, the ring's %u", src.mhz, q->mhz);
        printf("tuner source: ring %d at %u mHz, the ring's %u\n", src.ring, src.mhz, q->mhz);
        strike(list.m[6].ring + 1u, &list.m[6], 30u, 0u);       /* a quiet ring beside it */
        CHECK(tn_loudest(&src) && src.ring == (int32_t)q->ring, "the quieter ring was taken for the loudest");
        silence_all();
        {                                                       /* a Correction cut moves the pitch: the tuner follows the sound, not the ring's table */
            sp_mem cut = list.m[4];
            cut.cut = 1u; cut.mhz = cut.mhz + cut.mhz / 50u;    /* 2 % higher, about 34 cents */
            strike(cut.ring + 1u, &cut, 100u, 0u);
            CHECK(tn_loudest(&src) && src.mhz > cut.mhz - cut.mhz / 1000u && src.mhz < cut.mhz + cut.mhz / 1000u, "a cut ring: tuner %u, expected %u", src.mhz, cut.mhz);
        }
        silence_all();
    }

    /* ---- the lights */
    {
        uint32_t has, on, expect_has;
        silence_all();
        way_pick(WAY_ORDERING); set.cur.ord.max_idx = 0; recompute();       /* a long list: the Ordering way with every ring */
        CHECK(list.n >= 60u, "the Ordering set has %u rings, the test needs 60 or more", list.n);
        lt_scan(); lt_keys(&has, &on);
        expect_has = list.n >= 27u ? 0x7FFFFFFu : (1u << list.n) - 1u;
        CHECK(has == expect_has && on == 0u, "silent: has %08x (expected %08x), on %08x", has, expect_has, on);

        strike(list.m[3].ring + 1u, &list.m[3], 100u, 0u);                      /* a key's ring */
        lt_scan(); lt_keys(&has, &on);
        CHECK(on == 1u << 3, "a key's ring: on %08x, expected bit 3", on);
        strike(TRK_LOOP_TAG(1u, list.m[5].ring), &list.m[5], 100u, 0u);        /* a loop's ring, on the tracks' tags */
        lt_scan(); lt_keys(&has, &on);
        CHECK(on == (1u << 3 | 1u << 5), "a loop's ring: on %08x, expected bits 3 and 5", on);
        silence_all();

        strike(list.m[8].ring + 1u, &list.m[8], 100u, 1u);                      /* it keeps lit while it rings out, and goes out when it is gone */
        rs_post(2u, list.m[8].ring + 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u);
        run_blocks(2);
        lt_scan(); lt_keys(&has, &on);
        CHECK(on >> 8 & 1u, "released and damped: the light went out at once (it should last while the bell sounds)");
        run_blocks(200);
        lt_scan(); lt_keys(&has, &on);
        CHECK(!(on >> 8 & 1u), "released and damped: still lit after 1.2 s");

        silence_all();
        set.bank = 1;                                                           /* another bank: key 2 is member 29 */
        lt_scan(); lt_keys(&has, &on);
        CHECK(on == 0u, "bank 2, silent: on %08x", on);
        strike(list.m[29].ring + 1u, &list.m[29], 100u, 0u);
        lt_scan(); lt_keys(&has, &on);
        CHECK(on == 1u << 2, "bank 2: member 29 is key 2, on %08x", on);
        CHECK(lt_key_mem(2, 0) == &list.m[29] && !lt_key_mem(2, 1), "lt_key_mem in the set's mode");
        set.bank = 0;
        silence_all();

        {                                                                       /* the whole keyboard (HANDS, 3.0): a set of 12 under all 27 keys */
            uint32_t k, ok = 1;
            way_pick(WAY_CONTROL); recompute();
            CHECK(list.n == 12u, "the Control set has %u rings, the test needs 12", list.n);
            set.hands.fill = 1;
            lt_scan(); lt_keys(&has, &on);
            CHECK(has == 0x7FFFFFFu, "12 rings, the whole keyboard: every key has a ring (has %08x)", has);
            for (k = 0; k < BANK_KEYS; k++) if (lt_key_mem(k, 0) != &list.m[k % 12u]) ok = 0;
            CHECK(ok, "key k reaches member k mod 12, the same ring as measured");
            strike(list.m[0].ring + 1u, &list.m[0], 100u, 0u);
            lt_scan(); lt_keys(&has, &on);
            CHECK(on == (1u | 1u << 12 | 1u << 24), "the ring of member 0 lights the three keys that reach it (on %08x)", on);
            silence_all();
            set.hands.fill = 0;
            lt_scan(); lt_keys(&has, &on);
            CHECK(has == 0xFFFu, "the set's own keys only: 12 keys have a ring (has %08x)", has);
            set.hands.fill = 1;
            way_pick(WAY_ORDERING); set.cur.ord.max_idx = 0; recompute();
        }
        for (w = 0; w < WAYS; w++) { way_pick(w); ex_collect(); }               /* the tracks: four sets of different lengths */
        way_pick(WAY_CONTROL); recompute();
        set.trk_keys = 1;
        lt_scan(); lt_keys(&has, &on);
        CHECK(has == 0x7FFFFFFu, "keys on the tracks: has %08x", has);
        {
            const sp_mem *t2 = lt_key_mem(4, 2);
            CHECK(t2 != 0, "keys on the tracks: track 2 reaches no ring at key 4");
            strike(TRK_TAG(2u, t2->ring), t2, 100u, 0u);
            lt_scan(); lt_keys(&has, &on);
            CHECK(on >> 4 & 1u, "track 2's ring at key 4 did not light key 4 (on %08x)", on);
        }
        set.trk_keys = 0;
        silence_all();

        /* SEL and ENV */
        way_pick(WAY_CONTROL); recompute(); ui_tone_i = 3;
        lt_scan(); ui_page = PG_TONE; CHECK(!lt_sel(), "TONE: SEL lit with nothing sounding");
        strike(list.m[3].ring + 1u, &list.m[3], 100u, 0u);
        lt_scan();
        ui_page = PG_TONE; CHECK(lt_sel(), "TONE: SEL not lit while the cursor's ring sounds");
        ui_page = PG_MAP; CHECK(lt_sel(), "MAP: SEL not lit while the cursor's ring sounds");
        ui_tone_i = 4; CHECK(!lt_sel(), "MAP: SEL lit for another ring");
        ui_page = PG_KEYS; ui_key_i = 3; CHECK(lt_sel(), "KEYBOARD: SEL not lit on the key whose ring sounds");
        ui_key_i = 4; CHECK(!lt_sel(), "KEYBOARD: SEL lit on another key");
        ui_page = PG_MIX; ui_mix_sel = 1; set.trk_mute = 1u << 1; CHECK(lt_sel(), "TRACKS: SEL not lit for a muted track");
        ui_page = PG_LANES; set.trk_mute = 0; CHECK(!lt_sel(), "LANES: SEL lit for a track that is not muted");
        set.trk_solo = 1u << 1; CHECK(lt_env(), "LANES: ENV not lit for a soloed track");
        ui_page = PG_MIX; set.trk_solo = 0; CHECK(!lt_env(), "TRACKS: ENV lit with nothing soloed");
        ui_page = PG_EXHIB; ui_ex_sel = 2; CHECK(lt_sel() && lt_env(), "EXHIBITION: SEL and ENV not lit for a made way");
        ex_clear(2); CHECK(!lt_sel() && !lt_env(), "EXHIBITION: SEL or ENV lit for a way that is not made");
        ui_page = PG_FX; set.fx.bypass = 1; CHECK(lt_sel(), "FX: SEL not lit while bypassed"); set.fx.bypass = 0; CHECK(!lt_sel(), "FX: SEL lit while not bypassed");
        ui_page = PG_MAKE; pb_on = 1; pb_kind = 2; CHECK(lt_env(), "MAKE: ENV not lit while all-as-one plays");
        pb_kind = 1; CHECK(!lt_env(), "MAKE: ENV lit while the set plays"); pb_on = 0; pb_kind = 0;
        silence_all();
        ex_collect(); ex_refresh();
    }

    /* ---- the lanes: when the loops meet again */
    {
        uint32_t expect = 1, n, found;
        for (w = 0; w < WAYS; w++) { way_pick(w); ex_collect(); }
        way_pick(WAY_CONTROL); recompute();
        set.trk_mute = 0; set.trk_solo = 0; trk_reset();
        for (w = 0; w < WAYS; w++) printf("  track %u: %u rings\n", w, xl[w].n);
        for (found = 0, n = 1; !found && n < 5000000u; n++) {
            uint32_t ok = 1;
            for (w = 0; w < WAYS; w++) if (trk_audible(w) && n % xl[w].n) ok = 0;
            if (ok) { expect = n; found = 1; }
        }
        CHECK(found && tl_cycle() == expect, "cycle %u, brute force %u", tl_cycle(), expect);
        printf("lanes: four tracks meet every %u steps\n", tl_cycle());
        set.trk_mute = 0xFu;
        CHECK(tl_cycle() == 0u, "all muted: cycle %u", tl_cycle());
        set.trk_mute = 0; set.trk_solo = 1u << 3;
        CHECK(tl_cycle() == xl[3].n, "one soloed track: cycle %u, its length %u", tl_cycle(), xl[3].n);
        set.trk_solo = 0;
        set.trk_rate = 0; CHECK(tl_step_ms() == 125u, "a sixteenth at 120 BPM: %u ms", tl_step_ms());
        set.trk_rate = 1; CHECK(tl_step_ms() == 250u, "an eighth at 120 BPM: %u ms", tl_step_ms());
        set.trk_rate = 2; CHECK(tl_step_ms() == 500u, "a quarter at 120 BPM: %u ms", tl_step_ms());
        set.trk_rate = 1;
        CHECK(tl_gcd(12u, 18u) == 6u && tl_gcd(7u, 13u) == 1u && tl_gcd(40u, 60u) == 20u, "gcd");
    }

    if (fails) { printf("tools_test: %d failed\n", fails); return 1; }
    printf("tools_test: all passed\n");
    return 0;
}
