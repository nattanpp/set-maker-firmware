/* SPDX-License-Identifier: GPL-3.0-only */
/* What the panel's lights say. The lights are the one picture that is always in view, so they show what the screen's tools
 * show, without a page being open:
 *
 *   keys     a glow: this key has a ring. Full: that ring sounds now, because a finger holds the key, or it is still ringing
 *            out, or a loop or a plan struck it. With loops on, the full lights run along the keys as the tracks step.
 *   SEL      the thing SEL acts on is on: the ring under the cursor sounds (TONE, pitch map, keyboard), the selected track is
 *            muted (tracks), the selected way is made (exhibition), the effects are bypassed (FX)
 *   ENV      the same for ENV: all as one is playing, the selected track is soloed, the selected way can be edited
 *
 * No platform in here: dinghy.c reads these bits and sets the LEDs, tests/tools_test.c reads the same bits with voices struck
 * by the real synth. Include after setui.h (the page ids) and settracks.h. */
#ifndef SETLIGHTS_H
#define SETLIGHTS_H

#define LT_WORDS ((RS_NRINGS + 31u) / 32u)
static uint32_t lt_snd[LT_WORDS];               /* bit r of the rings: ring r sounds (its voice is live and not being faded away) */

/* read the voices: which rings sound. Returns a number that changes when the set of sounding rings does (for the screens that
 * redraw when it moves). */
static uint32_t lt_scan(void)
{
    uint32_t i, sig = 0;
    for (i = 0; i < LT_WORDS; i++) lt_snd[i] = 0;
    for (i = 0; i < RS_NV; i++) {
        const rs_voice *v = &rs_v[i];
        uint32_t r = v->tag & 255u;             /* a key's, a track's and a loop's tags all end in ring + 1 (settracks.h) */
        if (!v->live || v->fade || r < 1u || r > RS_NRINGS) continue;
        r--;
        lt_snd[r >> 5] |= 1u << (r & 31u);
    }
    for (i = 0; i < LT_WORDS; i++) sig = sig * 31u + lt_snd[i] + 1u;
    return sig;
}
static uint32_t lt_ring(uint32_t r) { return r < RS_NRINGS && (lt_snd[r >> 5] >> (r & 31u) & 1u); }

/* the member key k (0..26) of the bank reaches in track w (0: none). In the working set's mode only w = 0 reaches anything. */
static const sp_mem *lt_key_mem(uint32_t k, uint32_t w)
{
    int32_t m = (int32_t)((uint32_t)set.bank * BANK_KEYS + k);
    if (set.trk_keys) return trk_member(w, m);
    m = wrap_member(m, list.n);
    return w == 0u && m >= 0 && (uint32_t)m < list.n ? &list.m[m] : 0;
}
#define LT_TRACKS() (set.trk_keys ? TRACKS : 1u)

/* the keys: bit k of has (the key reaches a ring) and of on (one of its rings sounds) */
static void lt_keys(uint32_t *has, uint32_t *on)
{
    uint32_t k, w, h = 0, o = 0;
    for (k = 0; k < BANK_KEYS; k++)
        for (w = 0; w < LT_TRACKS(); w++) {
            const sp_mem *q = lt_key_mem(k, w);
            if (!q) continue;
            h |= 1u << k;
            if (lt_ring(q->ring)) o |= 1u << k;
        }
    *has = h; *on = o;
}

static uint32_t lt_sel(void)
{
    switch (ui_page) {
    case PG_TONE: case PG_MAP: return list.n && lt_ring(list.m[ui_tone_i % list.n].ring);
    case PG_KEYS: { uint32_t h, o; lt_keys(&h, &o); return o >> (ui_key_i % BANK_KEYS) & 1u; }
    case PG_MIX: case PG_LANES: return set.trk_mute >> (ui_mix_sel % TRACKS) & 1u;
    case PG_EXHIB: return set.made >> (ui_ex_sel % WAYS) & 1u;
    case PG_FX: return set.fx.bypass;
    case PG_VOICE: return set.voice.mode != 0u;              /* FREE */
    case PG_LFO: return set.voice.dest[(ui_lf_row >> 2) & 1u] != 0u;   /* this LFO goes somewhere */
    case PG_TOUCH: return set.touch.dyn && set.touch.hard;      /* struck */
    case PG_SCULPT: return set.touch.bar[ui_sc_bar % 8u] == 0u;  /* this drawbar is muted */
    case PG_HANDS: return set.hands.hold != 0u;                 /* HOLD is on */
    case PG_ARP: return set.rhythm.swing != 0u;                 /* swung */
    case PG_STEPS: return rh_step_acc(set.rhythm.step[rr_cur & 15u]);   /* the step under the cursor is accented */
    case PG_SHAPE: return rx_rolls_step(&set.rx, rr_cur);               /* the step under the cursor rolls */
    case PG_KEEP: return kp_info[kp_sel & 7u].n != 0u;                   /* the chosen slot holds a take (SEL loads it) */
    default: return 0;
    }
}
static uint32_t lt_env(void)
{
    switch (ui_page) {
    case PG_MIX: case PG_LANES: return set.trk_solo >> (ui_mix_sel % TRACKS) & 1u;
    case PG_EXHIB: return set.made >> (ui_ex_sel % WAYS) & 1u;
    case PG_VOICE: return set.voice.sus >= 8u;               /* HOLD */
    case PG_LFO: return 0;
    case PG_TOUCH: return set.touch.bloom != 0u;               /* bowed */
    case PG_HANDS: return hd_latched(latch) != 0u;             /* something is kept */
    case PG_ARP: return set.hands.hold != 0u;                  /* HOLD: it plays on its own */
    case PG_STEPS: return !rh_step_on(set.rhythm.step[rr_cur & 15u]);   /* the step under the cursor is a rest */
    case PG_SHAPE: return !rx_on(&set.rhythm, &set.rx, rr_cur);          /* the step under the cursor does not sound now (a rest, or no hit) */
    case PG_KEEP: return kp_take.h.n != 0u && kp.dirty;                  /* a take not kept yet (ENV saves it) */
    case PG_SCULPT: { uint32_t i, n = 0; for (i = 0; i < 8u; i++) n += set.touch.bar[i] != 0u; return n == 1u && set.touch.bar[ui_sc_bar % 8u]; }   /* this one alone */
    case PG_TONE: if (ui_tone_view == 5u || ui_tone_view == 6u) return ui_sc_hold != 0u;   /* the trace is frozen */
        return pb_on && pb_kind == 2u;
    default: return pb_on && pb_kind == 2u;
    }
}

#endif
