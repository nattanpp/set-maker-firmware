/* SPDX-License-Identifier: GPL-3.0-only */
/* What SET-MAKER on the FM-1 keeps and does, apart from the sound and the screen: the settings that survive a power-off,
 * the set the working way made, what the four collected sets are (the Exhibition), and what each control does to them.
 * Integers only, nothing of the platform: dinghy.c wires it to the panel, setui.h draws it, tests/setapp_test.c runs it on
 * a computer.
 *
 * The idea, in the device's terms. A set is what it leaves out. Pitch is given (a ring sounds at the pitch it was measured
 * at, a key never transposes it); what is worked is which rings are in, so every control here is a way of drawing a
 * boundary: Control tightens a tolerance, Correction cuts rings toward a target, Gathering draws a boundary, Ordering
 * accepts the differences and keeps an order. What is left out is kept in view and can be heard. */
#ifndef SETAPP_H
#define SETAPP_H
#include "setplay.h"
#include "setfx.h"
#include "setvoice.h"
#include "settouch.h"
#include "sethands.h"
#include "setrhythm.h"

#define SET_VER 10u
#define TRACKS (WAYS + 1u)                      /* the four collected sets, and a fifth: the rings none of them kept */
#define TRK_LEFT WAYS                           /* its number */
#define SET_STARTS 20u                          /* the pages it can open on: the page picker's list (setui.h checks they agree) */
#define SET_SLEEPS 6u
static const uint16_t SET_SLEEP_S[SET_SLEEPS] = {0, 60, 120, 300, 600, 1800};   /* quiet seconds before the screen sleeps: never, 1, 2, 5, 10, 30 minutes */
/* the personal settings (3.7), one saved byte (what was spare before: a saved 3.6 blob has 0 there, which is every default below). They are the
 * whole instrument's, not one page's: LOOK colours every screen, STAY is how long a ring stays shown (its bowl in the pool, its bars on the bars
 * picture), NOTICES is how long a message stays on every page, WAVES is how high the water rises.
 * bits 0..1 STAY: 0 until the ring is 40 dB down, 1 30 dB (short), 2 60 dB (long), 3 until it is cleared (the bars take it as long)
 * bits 2..3 WAVES: 0 normal, 1 calm, 2 strong, 3 wild; bits 4..5 LOOK: 0 teal, 1 ink, 2 sand; bit 6 NOTICES: 1 the messages stay twice as long
 * (bit 7 is always 0). The knobs turn STAY and WAVES through PL_ORD (short, auto, long, hold and calm, normal, strong, wild: 1, 0, 2, 3 stored; its own inverse). */
#define PL_STAY(p) ((uint32_t)(p) & 3u)
#define PL_WAVES(p) ((uint32_t)(p) >> 2 & 3u)
#define PL_LOOK(p) ((uint32_t)(p) >> 4 & 3u)
#define PL_NOTICE(p) ((uint32_t)(p) >> 6 & 1u)
static const uint8_t PL_ORD[4] = {1, 0, 2, 3};
static const uint8_t PL_WV[4] = {4, 2, 6, 8};                    /* how lively the water and the sand are by WAVES as stored (normal, calm, strong, wild), in quarters */
/* (4.0) NATURAL, the natural strike's step for the whole instrument: off (the ring as measured), light or full. It is kept in the two spare
 * bits above the four of `made` (bits 4..5), so a saved set of an older version has 0 there and keeps what it had, and nothing saved before is lost.
 * Stored 0 is full (what 3.8 and 3.9 always did), 1 light, 2 off: the step as rs_nat has it (0 off, 1 light, 2 full) is 2 minus what is stored. */
#define NAT_STORED(m) ((uint32_t)(m) >> 4 & 3u)
#define NAT_LEVEL() (2u - NAT_STORED(set.made))
#define PAGE_NOTE0 53u                          /* key 0 = F3: the first key of a bank */
#define BANK_KEYS 27u

typedef struct {
    uint8_t ver, bank, ch, sync_int, tempo, click, link, way;
    uint8_t heard, dscale, level, damp, listen, left_out, made, pool;   /* made: bit w = way w is collected; pool: the personal settings (3.7), see PL_ below */
    uint8_t trk_lvl[TRACKS];                    /* the tracks (the four collected sets, and the left-out): each one's level, 0..8 */
    uint8_t trk_mute, trk_solo;                 /* bit w: track w is muted / soloed */
    uint8_t trk_keys;                           /* 0 the keys play the working set, 1 they play every track that sounds */
    uint8_t trk_rate;                           /* the loops' step: 0 a sixteenth, 1 an eighth, 2 a quarter */
    fx_t fx;                                    /* the FX page */
    uint8_t demo;                               /* exhibition mode: 0 off, 1 the FM-1 plays what was collected when it is left alone */
    uint8_t start, sleep;                       /* (3.2.2) the page it opens on at power-on (a place in the page picker); the screen sleeps after this many quiet minutes (a place in SET_SLEEP_S, 0 never) */
    vc_t voice;                                 /* the VOICE and LFO pages: the free mode, the envelope, the filter, the two LFOs */
    ts_t touch;                                 /* the TOUCH and SCULPT pages (2.8): how a key is struck, the drawbars, the spotlight */
    hd_t hands;                                 /* the HANDS page (2.9): hold, chords, glide, the whole keyboard */
    rh_t rhythm;                                /* the ARP and STEPS pages (3.0): the arpeggiator and the step sequencer */
    sm_all_t cur;                               /* the four ways' settings as the workshop has them */
    sm_all_t slot[WAYS];                        /* the settings each collected way had when it was collected */
    rx_t rx;                                    /* (3.3) the SHAPE page: Euclid, chance, rolls, the accent. Last, so a 3.0 to 3.2.2 blob is this one without its tail (set_read) */
} set_t;
#define SET_V10_SIZE 1284u                      /* what 3.0 to 3.2.2 saved: every byte of set_t before rx */
typedef char set_tail_agrees[sizeof(set_t) - sizeof(rx_t) == SET_V10_SIZE ? 1 : -1];
static set_t set;
static void nat_apply(void) { rs_nat = NAT_LEVEL(); }     /* the saved step is the engine's */
static uint32_t nat_turn(int32_t e)             /* NATURAL turned by e (off, light, full): it stops at its ends; says whether it moved */
{
    int32_t c = (int32_t)NAT_LEVEL() + e;
    c = c < 0 ? 0 : c > 2 ? 2 : c;
    if ((uint32_t)c == NAT_LEVEL()) return 0;
    set.made = (uint8_t)((set.made & ~0x30u) | (2u - (uint32_t)c) << 4);
    nat_apply();
    return 1;
}
static uint32_t pl_turn(uint32_t shift, int32_t e)      /* the choice at this shift (0 STAY, 2 WAVES), turned by e: it stops at its ends; says whether it moved */
{
    int32_t c = (int32_t)PL_ORD[set.pool >> shift & 3u] + e;
    uint32_t v;
    c = c < 0 ? 0 : c > 3 ? 3 : c;
    v = PL_ORD[c];
    if (v == (set.pool >> shift & 3u)) return 0;
    set.pool = (uint8_t)((set.pool & ~(3u << shift)) | v << shift);
    return 1;
}

static uint8_t by_pitch[SM_N];                  /* ring numbers, lowest pitch first */
static uint16_t chart_x[SM_N];                  /* where each ring sits on the strip chart (0..231), by log pitch */
static int32_t chart_lo, chart_hi;              /* the chart's ends, Q12 cents */

static sm_res res;                              /* what the working way made */
static sp_list list;                            /* what the keys play: the set, or the left out rings */
static uint8_t in_set[SM_N];
static sm_ents ents;                            /* (Correction's detail, for "cut all") */
static uint32_t res_gen;                        /* counts changes: what draws can tell the set changed */

static sm_res xres;                             /* scratch: a collected way, made again */
static sp_list xl[TRACKS];                      /* each collected way's set, sorted (what the Exhibition plays), and the left-out rings, lowest first */
static uint16_t ex_kept[WAYS], ex_left[WAYS];
static sm_label lab;                            /* the label last built; lab_key says whose */
static uint8_t lab_key = 0xFFu;                 /* 0..3 the workshop's way, 0x80 | w a collected way, 0xFF none */

static uint32_t vc_ring_near(uint32_t mhz)       /* a ring's place in the pitch order (0 = lowest) for the first ring at or above this pitch */
{
    uint32_t r, n = 0;
    for (r = 0; r < RS_NRINGS; r++) n += RS_RINGS[r].mhz < mhz;
    return n < RS_NRINGS ? n : RS_NRINGS - 1u;
}

static void set_defaults(void)
{
    uint32_t i;
    for (i = 0; i < sizeof set; i++) ((uint8_t *)&set)[i] = 0;
    set.ver = SET_VER; set.tempo = 120; set.heard = RS_NP; set.dscale = 2; set.level = 8;
    for (i = 0; i < TRACKS; i++) set.trk_lvl[i] = 6;
    set.trk_rate = 1;
    fx_defaults(&set.fx);
    vc_defaults(&set.voice);
    ts_defaults(&set.touch);
    hd_defaults(&set.hands);
    rh_defaults(&set.rhythm);
    rx_defaults(&set.rx);
    set.voice.ring_i = (uint8_t)vc_ring_near(261626u);   /* (middle C: the free mode starts on the ring nearest it) */
    sm_defaults(&set.cur);
    for (i = 0; i < WAYS; i++) set.slot[i] = set.cur;
}

static uint32_t clamp_u(uint32_t v, uint32_t lo, uint32_t hi) { return v < lo ? lo : v > hi ? hi : v; }

/* a choice turned by a knob or a pair of buttons: it stops at its ends (no wrap), and says whether it moved */
static uint32_t set_pick(uint8_t *v, int32_t e, uint32_t n)
{
    int32_t c = (int32_t)*v + e;
    c = c < 0 ? 0 : c > (int32_t)n - 1 ? (int32_t)n - 1 : c;
    if ((uint32_t)c == *v) return 0;
    *v = (uint8_t)c;
    return 1;
}

/* the screen's sleep: the quiet has lasted as long as chosen (the unsigned difference holds across the 32-bit clock's turn) */
static uint32_t sleep_due(uint32_t choice, uint32_t last, uint32_t now)
{
    return choice && choice < SET_SLEEPS && now - last >= (uint32_t)SET_SLEEP_S[choice] * 1000u;
}

static void all_check(sm_all_t *a)              /* settings from flash that cannot be right become the defaults */
{
    sm_all_t d;
    uint32_t i, bad = 0;
    sm_defaults(&d);
    if (a->ctl.target_mhz < 20000u || a->ctl.target_mhz > 20000000u || a->ctl.tol > 300u) a->ctl = d.ctl;
    if (a->cor.target_mhz < 20000u || a->cor.target_mhz > 20000000u || a->cor.tol < 5u || a->cor.tol > 200u
        || a->cor.range < 40u || a->cor.range > 400u) a->cor = d.cor;
    for (i = 0; i < SM_N; i++) if (a->cor.cut[i] > 5u) bad = 1;
    if (bad) for (i = 0; i < SM_N; i++) a->cor.cut[i] = 0;
    if (a->gat.layers > 3u || a->gat.reg > 15u || a->gat.dec > 7u || a->gat.ovt > 7u || a->gat.sec > 15u) a->gat = d.gat;
    if (a->ord.sort_by > 2u || a->ord.desc > 1u || a->ord.origin > 2u || a->ord.reg > 4u || a->ord.dec > 3u
        || a->ord.scale > 3u || a->ord.dup > 2u || a->ord.max_idx > 4u || a->ord.width > 100u
        || a->ord.gap < 50u || a->ord.gap > 400u) a->ord = d.ord;
}

static void set_check(void)
{
    uint32_t i;
    if (set.ch > 16u) set.ch = 0;
    if (set.tempo < 40u || set.tempo > 240u) set.tempo = 120;
    set.sync_int &= 1u; set.click &= 1u; set.damp &= 1u; set.left_out &= 1u;
    if (set.link > 1u) set.link = 0;            /* (CONTROL is never where a power-on starts) */
    if (set.way >= WAYS) set.way = 0;
    if (set.heard < 1u || set.heard > RS_NP) set.heard = RS_NP;
    if (set.dscale > 4u) set.dscale = 2;
    if (set.level > 11u) set.level = 8;
    if (set.listen >= MODES) set.listen = 0;
    set.made &= 0x3Fu; set.demo &= 1u;
    if (NAT_STORED(set.made) > 2u) set.made &= (uint8_t)~0x30u;
    set.pool &= 0x7Fu;
    if (PL_LOOK(set.pool) > 2u) set.pool &= (uint8_t)~0x30u;
    if (set.start >= SET_STARTS) set.start = 0;
    if (set.sleep >= SET_SLEEPS) set.sleep = 0;
    for (i = 0; i < TRACKS; i++) if (set.trk_lvl[i] > 8u) set.trk_lvl[i] = 6;
    set.trk_mute &= 31u; set.trk_solo &= 31u; set.trk_keys &= 1u;
    if (set.trk_rate > 2u) set.trk_rate = 1;
    fx_check(&set.fx);
    vc_check(&set.voice);
    ts_check(&set.touch);
    hd_check(&set.hands);
    rh_check(&set.rhythm);
    rx_check(&set.rx);
    all_check(&set.cur);
    for (i = 0; i < WAYS; i++) all_check(&set.slot[i]);
}

/* The settings as they were saved, or the defaults. load() is the platform's (it reads exactly n bytes of what was saved, or says
 * no). 3.0 to 3.2.2 saved SET_V10_SIZE bytes, 3.3 saves them and the SHAPE bytes: a blob of the older size is read as far as it
 * goes and the SHAPE bytes start as the defaults, so what was collected and set up survives the update. */
static void set_read(int (*load)(void *, uint32_t))
{
    if (load(&set, sizeof set)) {
        if (load(&set, SET_V10_SIZE) || set.ver != SET_VER) set_defaults();
        else {
            rx_defaults(&set.rx);
            if (set.start >= 15u) set.start++;  /* (3.3 put SHAPE in the picker after STEPS: the pages from FX on are one place further) */
        }
    } else if (set.ver != SET_VER) set_defaults();
}

static void app_tables(void)                    /* once, at power-on: the pitch order and the chart's scale */
{
    uint32_t i, j;
    sm_init();
    for (i = 0; i < SM_N; i++) {                /* by pitch (insertion; ties keep the ring order) */
        uint8_t r = (uint8_t)i;
        for (j = i; j > 0 && RS_RINGS[by_pitch[j - 1u]].mhz > RS_RINGS[r].mhz; j--) by_pitch[j] = by_pitch[j - 1u];
        by_pitch[j] = r;
    }
    chart_lo = sm_rlg[by_pitch[0]];
    chart_hi = sm_rlg[by_pitch[SM_N - 1u]];
    for (i = 0; i < SM_N; i++) {
        uint32_t d = (uint32_t)(sm_rlg[i] - chart_lo) >> 8, span = (uint32_t)(chart_hi - chart_lo) >> 8;
        chart_x[i] = (uint16_t)(span ? d * 231u / span : 0u);
    }
}

/* ---- the tracks: the four collected sets, one each, and a fifth, the left-out (every ring that none of the collected sets
 * kept), played together. A track sounds when it has rings, it is not muted, its level is above 0, and (when any track that
 * has rings is soloed) it is one of the soloed. */
static const uint8_t TRK_GAIN[9] = {0, 11, 16, 22, 32, 45, 64, 90, 127};   /* a level as the loudness of its rings: 3 dB a step */
static const uint8_t TRK_TICKS[3] = {6, 12, 24};                           /* the loops' step in clock ticks (24 to a quarter) */
#define TRK_PARTS 4u                            /* a loop sounds a ring's first four partials, so five tracks fit the voices' budget */

static uint32_t trk_has(uint32_t w)             /* the track has rings (a way is collected and kept some; the left-out is not empty) */
{
    return w < TRACKS && xl[w].n && (w == TRK_LEFT || (set.made >> w & 1u));
}
static uint32_t trk_solo_now(void)              /* the soloed tracks that have rings (a solo on an empty track silences nothing) */
{
    uint32_t w, m = 0;
    for (w = 0; w < TRACKS; w++) if (trk_has(w) && (set.trk_solo >> w & 1u)) m |= 1u << w;
    return m;
}
static uint32_t trk_audible(uint32_t w)
{
    return trk_has(w) && set.trk_lvl[w] && !(set.trk_mute >> w & 1u) && (!trk_solo_now() || (set.trk_solo >> w & 1u));
}
static uint32_t trk_count(void)                 /* how many tracks sound */
{
    uint32_t w, n = 0;
    for (w = 0; w < TRACKS; w++) n += trk_audible(w);
    return n;
}
static uint32_t trk_vel(uint32_t w, uint32_t vel)   /* a key's velocity (or the loop's) at the track's level */
{
    uint32_t v = vel * TRK_GAIN[set.trk_lvl[w] > 8u ? 8u : set.trk_lvl[w]] / 127u;
    return v < 1u ? 1u : v;
}
static uint32_t key_total(void)                 /* how many members the keys reach: the working set's, or the longest track that sounds */
{
    uint32_t w, n = 0;
    if (!set.trk_keys) return list.n;
    for (w = 0; w < TRACKS; w++) if (trk_audible(w) && xl[w].n > n) n = xl[w].n;
    return n;
}
/* THE WHOLE KEYBOARD (HANDS, 3.0): a key past the end of a list of n plays the list again from its start (and a MIDI note below the
 * bank's first key plays it from the end). The ring is the same one, as measured: nothing is transposed. */
static int32_t wrap_member(int32_t m, uint32_t n)
{
    if (!set.hands.fill || !n) return m;
    m %= (int32_t)n;
    return m < 0 ? m + (int32_t)n : m;
}
static const sp_mem *trk_member(uint32_t w, int32_t idx)   /* the member a key's index reaches in track w (0: none) */
{
    if (!trk_audible(w)) return 0;
    idx = wrap_member(idx, xl[w].n);
    return idx >= 0 && (uint32_t)idx < xl[w].n ? &xl[w].m[idx] : 0;
}
static const sp_mem *trk_loop_member(uint32_t w, uint32_t step)   /* what track w sounds on a loop's step: its set, lowest to highest, round */
{
    return trk_audible(w) ? &xl[w].m[step % xl[w].n] : 0;
}
/* how many bells one key strikes now: 1 unless the chord is on, or the keys are on the tracks (then one for every track that
 * sounds). The status line shows it when it is more than one, so a key that strikes several is never a surprise. */
static uint32_t kb_bells(void)
{
    uint32_t w, n = 0, idx[3];
    int32_t ex[3];
    if (set.voice.mode) return 1u + hd_extras_free(&set.hands, ex);
    if (set.trk_keys) {
        for (w = 0; w < TRACKS; w++) if (trk_member(w, 0)) n++;
        return n ? n : 1u;
    }
    return 1u + hd_extras_set(&set.hands, 0u, list.n, idx);
}
static uint32_t trk_level_step(uint32_t w, int32_t d)
{
    int32_t v;
    if (w >= TRACKS) return 0;
    v = (int32_t)set.trk_lvl[w] + d;
    v = v < 0 ? 0 : v > 8 ? 8 : v;
    if ((uint32_t)v == set.trk_lvl[w]) return 0;
    set.trk_lvl[w] = (uint8_t)v;
    return 1;
}
static void trk_reset(void)
{
    uint32_t w;
    for (w = 0; w < TRACKS; w++) set.trk_lvl[w] = 6;
    set.trk_mute = set.trk_solo = 0;
}

static uint32_t banks(void) { uint32_t n = key_total(); return n ? (n + BANK_KEYS - 1u) / BANK_KEYS : 1u; }
static void bank_clamp(void) { if (set.bank >= banks()) set.bank = (uint8_t)(banks() - 1u); }

static void recompute(void)                     /* the working way made again: its set, the keys' list, what is in */
{
    uint32_t i;
    sm_make(&set.cur, set.way, &res);
    sp_make_list(&list, &res, &set.cur, set.left_out);
    if (set.left_out && !list.n) {              /* (3.0.2) nothing was left out: hearing it would silence the keys and blank EDIT, so the set is heard */
        set.left_out = 0;
        sp_make_list(&list, &res, &set.cur, 0);
    }
    for (i = 0; i < SM_N; i++) in_set[i] = 0;
    for (i = 0; i < res.nset; i++) in_set[res.set[i]] = 1;
    bank_clamp();
    lab_key = 0xFFu;
    res_gen++;
}

/* the member a note plays: the bank's keys follow the list in order (negative: none) */
static int32_t member_of(uint32_t note) { return (int32_t)note - (int32_t)PAGE_NOTE0 + (int32_t)(BANK_KEYS * set.bank); }

/* ---- the Exhibition: four slots, each the settings a way had when it was collected */
static uint32_t made_count(void)
{
    uint32_t w, n = 0;
    for (w = 0; w < WAYS; w++) n += set.made >> w & 1u;
    return n;
}

static void ex_refresh(void)
{
    uint32_t w, i, n = 0;
    uint8_t kept[SM_N];
    for (i = 0; i < SM_N; i++) kept[i] = 0;
    for (w = 0; w < WAYS; w++) {
        if (!(set.made >> w & 1u)) { xl[w].n = 0; ex_kept[w] = ex_left[w] = 0; continue; }
        sm_make(&set.slot[w], w, &xres);
        sp_make_list(&xl[w], &xres, &set.slot[w], 0);
        ex_kept[w] = xres.nset; ex_left[w] = xres.ntray;
        for (i = 0; i < xl[w].n; i++) kept[xl[w].m[i].ring] = 1;
    }
    if (made_count())                           /* the fifth track: every ring none of the collected sets kept, lowest first, as measured */
        for (i = 0; i < SM_N; i++) {
            uint32_t r = by_pitch[i];
            if (kept[r]) continue;
            xl[TRK_LEFT].m[n].ring = (uint8_t)r; xl[TRK_LEFT].m[n].cut = 0; xl[TRK_LEFT].m[n].mhz = RS_RINGS[r].mhz;
            n++;
        }
    xl[TRK_LEFT].n = (uint16_t)n;
    lab_key = 0xFFu;
    bank_clamp();                               /* (the keys may reach fewer members now) */
}

static void ex_collect(void)                    /* REC: the working way's set goes to its slot */
{
    set.slot[set.way] = set.cur;
    set.made |= (uint8_t)(1u << set.way);
    ex_refresh();
}

static void ex_clear(uint32_t w)
{
    set.made &= (uint8_t)~(1u << w);
    set.trk_mute &= (uint8_t)~(1u << w);        /* (a cleared slot is not a muted or soloed track) */
    set.trk_solo &= (uint8_t)~(1u << w);
    ex_refresh();
}

static void ex_edit(uint32_t w)                 /* the slot's settings come back to the workshop */
{
    if (w == WAY_CONTROL) set.cur.ctl = set.slot[w].ctl;
    else if (w == WAY_CORRECTION) set.cur.cor = set.slot[w].cor;
    else if (w == WAY_GATHERING) set.cur.gat = set.slot[w].gat;
    else set.cur.ord = set.slot[w].ord;
    set.way = (uint8_t)w; set.bank = 0;
    recompute();
}

static const sm_label *label_of_work(void)      /* the working way's label (built when asked) */
{
    if (lab_key != set.way) { sm_label_build(&lab, &res, &set.cur); lab_key = set.way; }
    return &lab;
}
static const sm_label *label_of_slot(uint32_t w)
{
    if (lab_key != (uint8_t)(0x80u | w)) {
        sm_make(&set.slot[w], w, &xres);
        sm_label_build(&lab, &xres, &set.slot[w]);
        lab_key = (uint8_t)(0x80u | w);
    }
    return &lab;
}

/* ---- the working way's controls */
#define GAT_CHIPS 16u
#define ORD_ROWS 9u
static const uint8_t ORD_MAXN[5] = {0, 8, 12, 20, 40};

static uint32_t target_step(uint32_t t, int32_t n)   /* to the next ring's pitch up (n > 0) or down (n < 0), n times */
{
    int32_t k, dir = n > 0 ? 1 : -1;
    for (n = n < 0 ? -n : n; n > 0; n--) {
        if (dir > 0) {
            for (k = 0; k < (int32_t)SM_N; k++) if (RS_RINGS[by_pitch[k]].mhz > t) break;
            if (k == (int32_t)SM_N) break;
            t = RS_RINGS[by_pitch[k]].mhz;
        } else {
            for (k = (int32_t)SM_N; k > 0; k--) if (RS_RINGS[by_pitch[k - 1]].mhz < t) break;
            if (k == 0) break;
            t = RS_RINGS[by_pitch[k - 1]].mhz;
        }
    }
    return t;
}
static uint32_t target_cents(uint32_t t, int32_t c)  /* c cents up or down, kept between the lowest and the highest ring */
{
    uint32_t lo = RS_RINGS[by_pitch[0]].mhz, hi = RS_RINGS[by_pitch[SM_N - 1u]].mhz;
    int32_t cq = c * CQ;
    t = sm_shift_mhz(t, cq);
    return clamp_u(t, lo, hi);
}

static uint32_t chip_get(uint32_t c)
{
    const sm_gat_t *g = &set.cur.gat;
    return c < 2u ? g->layers >> c & 1u : c < 6u ? g->reg >> (c - 2u) & 1u : c < 9u ? g->dec >> (c - 6u) & 1u
         : c < 12u ? g->ovt >> (c - 9u) & 1u : g->sec >> (c - 12u) & 1u;
}
static void chip_toggle(uint32_t c)
{
    sm_gat_t *g = &set.cur.gat;
    uint8_t *m = c < 2u ? &g->layers : c < 6u ? &g->reg : c < 9u ? &g->dec : c < 12u ? &g->ovt : &g->sec;
    uint32_t bit = c < 2u ? c : c < 6u ? c - 2u : c < 9u ? c - 6u : c < 12u ? c - 9u : c - 12u;
    *m ^= (uint8_t)(1u << bit);
}

/* the Ordering row's value, stepped by n (rows 0..8 as the screen lists them); returns 1 when it changed */
static int ord_step(uint32_t row, int32_t n)
{
    sm_ord_t *o = &set.cur.ord;
    int32_t v, was;
    switch (row) {
    case 0: v = was = (int32_t)o->sort_by * 2 + o->desc; v = (int32_t)clamp_u((uint32_t)(v + n < 0 ? 0 : v + n), 0, 5);
            o->sort_by = (uint8_t)(v / 2); o->desc = (uint8_t)(v % 2); return v != was;
    case 1: v = was = o->scale; o->scale = (uint8_t)(v = (int32_t)clamp_u((uint32_t)(v + n < 0 ? 0 : v + n), 0, 3)); return v != was;
    case 2: v = was = o->origin; o->origin = (uint8_t)(v = (int32_t)clamp_u((uint32_t)(v + n < 0 ? 0 : v + n), 0, 2)); return v != was;
    case 3: v = was = o->reg; o->reg = (uint8_t)(v = (int32_t)clamp_u((uint32_t)(v + n < 0 ? 0 : v + n), 0, 4)); return v != was;
    case 4: v = was = o->dec; o->dec = (uint8_t)(v = (int32_t)clamp_u((uint32_t)(v + n < 0 ? 0 : v + n), 0, 3)); return v != was;
    case 5: v = was = o->dup; o->dup = (uint8_t)(v = (int32_t)clamp_u((uint32_t)(v + n < 0 ? 0 : v + n), 0, 2)); return v != was;
    case 6: v = was = o->width; o->width = (uint16_t)(v = (int32_t)clamp_u((uint32_t)(v + 5 * n < 0 ? 0 : v + 5 * n), 0, 100)); return v != was;
    case 7: v = was = o->gap; o->gap = (uint16_t)(v = (int32_t)clamp_u((uint32_t)(v + 10 * n < 0 ? 0 : v + 10 * n), 50, 400)); return v != was;
    default: v = was = o->max_idx; o->max_idx = (uint8_t)(v = (int32_t)clamp_u((uint32_t)(v + n < 0 ? 0 : v + n), 0, 4)); return v != was;
    }
}

/* SELECT turned by n: the target steps from ring to ring (Control, Correction), or the cursor moves (Gathering, Ordering) */
static uint32_t mk_cursor;                      /* Gathering: the chip 0..15; Ordering: the row 0..8 */
static int mk_select(int32_t n)
{
    uint32_t w = set.way;
    if (w == WAY_CONTROL) { uint32_t t = target_step(set.cur.ctl.target_mhz, n); int ch = t != set.cur.ctl.target_mhz; set.cur.ctl.target_mhz = t; return ch; }
    if (w == WAY_CORRECTION) { uint32_t t = target_step(set.cur.cor.target_mhz, n); int ch = t != set.cur.cor.target_mhz; set.cur.cor.target_mhz = t; return ch; }
    {
        int32_t m = (int32_t)(w == WAY_GATHERING ? GAT_CHIPS : ORD_ROWS), c = ((int32_t)mk_cursor + n) % m;
        mk_cursor = (uint32_t)(c < 0 ? c + m : c);
        return 0;                               /* (the cursor moved: the screen, not the set, changes) */
    }
}
/* ALGORITHM turned by n: the target in cents (Control, Correction), the cursor's value (Ordering), the cursor (Gathering) */
static int mk_algo(int32_t n)
{
    uint32_t w = set.way;
    if (w == WAY_CONTROL) { uint32_t t = target_cents(set.cur.ctl.target_mhz, n); int ch = t != set.cur.ctl.target_mhz; set.cur.ctl.target_mhz = t; return ch; }
    if (w == WAY_CORRECTION) { uint32_t t = target_cents(set.cur.cor.target_mhz, n); int ch = t != set.cur.cor.target_mhz; set.cur.cor.target_mhz = t; return ch; }
    if (w == WAY_ORDERING) return ord_step(mk_cursor, n);
    return mk_select(n);
}
/* KNOB 1 and 2: Control tolerance; Correction tolerance and range; Ordering duplicate width and gap */
static int mk_knob(uint32_t k, int32_t n)
{
    uint32_t w = set.way, v;
    if (w == WAY_CONTROL && k == 0u) { v = clamp_u((uint32_t)((int32_t)set.cur.ctl.tol + n < 0 ? 0 : (int32_t)set.cur.ctl.tol + n), 0, 300); set.cur.ctl.tol = (uint16_t)v; return 1; }
    if (w == WAY_CORRECTION && k == 0u) { v = clamp_u((uint32_t)((int32_t)set.cur.cor.tol + n < 0 ? 0 : (int32_t)set.cur.cor.tol + n), 5, 200); set.cur.cor.tol = (uint16_t)v; return 1; }
    if (w == WAY_CORRECTION && k == 1u) { v = clamp_u((uint32_t)((int32_t)set.cur.cor.range + 5 * n < 0 ? 0 : (int32_t)set.cur.cor.range + 5 * n), 40, 400); set.cur.cor.range = (uint16_t)v; return 1; }
    if (w == WAY_ORDERING && k == 0u) return ord_step(6u, n);
    if (w == WAY_ORDERING && k == 1u) return ord_step(7u, n);
    return 0;
}
/* SEL: Correction cuts every ring that needs it; Gathering toggles the chip; Ordering flips the order's direction */
static int mk_sel(void)
{
    uint32_t w = set.way;
    if (w == WAY_CORRECTION) {
        sm_correction(&set.cur.cor, &res, &ents);
        sm_cut_all(&set.cur.cor, &ents);
        return 1;
    }
    if (w == WAY_GATHERING) { chip_toggle(mk_cursor); return 1; }
    if (w == WAY_ORDERING) { set.cur.ord.desc ^= 1u; return 1; }
    return 0;
}
/* SEL held on Correction (3.2.1): every cut taken back, so the rings are as measured again; the target, tolerance and range stay.
 * Returns how many rings had a cut (0: there was nothing to take back). */
static uint32_t mk_uncut(void)
{
    uint32_t i, n = 0;
    if (set.way != WAY_CORRECTION) return 0;
    for (i = 0; i < SM_N; i++) if (set.cur.cor.cut[i]) { n++; set.cur.cor.cut[i] = 0; }
    return n;
}
/* FX: back to where the way started (Correction: the cuts only) */
static void mk_reset(void)
{
    sm_all_t d;
    uint32_t i;
    sm_defaults(&d);
    if (set.way == WAY_CONTROL) set.cur.ctl = d.ctl;
    else if (set.way == WAY_CORRECTION) for (i = 0; i < SM_N; i++) set.cur.cor.cut[i] = 0;
    else if (set.way == WAY_GATHERING) set.cur.gat = d.gat;
    else set.cur.ord = d.ord;
}

static void way_pick(uint32_t w)
{
    if (w >= WAYS || w == set.way) return;
    set.way = (uint8_t)w; set.bank = 0; mk_cursor = 0;
    recompute();
}

/* (4.0) Everything back to basic, to begin a new selection at once (GLOBAL, FX held): the four ways' own settings, the way (Control), what is
 * heard, the voice, TOUCH and SCULPT, HANDS, the arpeggio, the steps and the shape, the effects and the tracks. What stays is what was made or
 * is the instrument's own: the sets collected in the exhibition (and what each way had when it was collected), the keep slots, and the MIDI
 * channel, tempo, sync, click, link, software level, exhibition mode, start page, sleep, the personal settings and NATURAL. The caller
 * publishes it (the effects, the voice, the tracks, the rhythm) and makes the set again. No copy of the settings is made: it is field by field. */
static void app_basic(void)
{
    uint32_t i;
    for (i = 0; i < sizeof set.cur; i++) ((uint8_t *)&set.cur)[i] = 0;      /* (as set_defaults has it: the gaps between its fields are 0 too) */
    sm_defaults(&set.cur);
    set.way = WAY_CONTROL; set.bank = 0; mk_cursor = 0; set.left_out = 0;
    set.heard = RS_NP; set.dscale = 2; set.damp = 0;
    fx_defaults(&set.fx);
    vc_defaults(&set.voice);
    ts_defaults(&set.touch);
    hd_defaults(&set.hands);
    rh_defaults(&set.rhythm);
    rx_defaults(&set.rx);
    set.voice.ring_i = (uint8_t)vc_ring_near(261626u);
    trk_reset();
    set.trk_keys = 0; set.trk_rate = 1;
}

/* (4.1) The bells back to their original sound (GLOBAL's third card, FX held): the ring exactly as measured, struck as it was. NATURAL goes off
 * (no chance, no shimmer, no tick, no darkening: a hard strike and a soft one are the same bell, only louder or softer), and everything that
 * shapes a ring after it is struck goes back to nothing: what is heard (all the partials), the decay and the damping, the envelope, the filter
 * and the LFOs of VOICE and LFO, TOUCH and SCULPT, and the effects. What stays is how the instrument is played and what was made: the mode and the
 * ring of the free mode and its octave, the sets and the way, HANDS, the arpeggio, the steps and the shape, the tracks, and the instrument's own
 * settings. The caller publishes it (the effects, the voice) and says it. */
static void app_original_bells(void)
{
    vc_t d;
    vc_defaults(&d);
    (void)nat_turn(-2);
    set.heard = RS_NP; set.dscale = 2; set.damp = 0;
    fx_defaults(&set.fx);
    ts_defaults(&set.touch);
    set.voice.att = d.att; set.voice.sus = d.sus; set.voice.rel = d.rel;
    set.voice.ftype = d.ftype; set.voice.cut = d.cut; set.voice.res = d.res;
    {
        uint32_t i;
        for (i = 0; i < 2u; i++) { set.voice.rate[i] = d.rate[i]; set.voice.depth[i] = d.depth[i]; set.voice.shape[i] = d.shape[i]; set.voice.dest[i] = d.dest[i]; }
    }
}

#endif
