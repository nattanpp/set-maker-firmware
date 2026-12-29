/* SPDX-License-Identifier: GPL-3.0-only */
/* The hidden features: what two buttons, a held button, or two keys do together. Pure logic, no hardware: dinghy.c gives it the
 * buttons and keys each pass and does what the events say; tests/chord_test.c runs it with made-up passes.
 *
 *   HOME held + SELECT turned    the page picker: SELECT walks all the pages, HOME let go goes to the one chosen
 *   SEL held + a key             pick: the cursor goes to that key's ring (and the key sounds, so you hear what you picked)
 *   SEL held for 0.7 s           pin: the ring under the cursor becomes the one the others are measured from
 *   OCT- and OCT+ together       back to the first bank
 *   the lowest and highest key   silence: everything stops
 *   EDIT held for 0.7 s          the scope, straight away (again: back to the bars)
 *   SEQ held for 0.7 s           the lanes, straight away (again: back to the exhibition)
 *   LFO held for 0.7 s           the help cards (again: back); a tap is the VOICE page, again the LFO page, again back
 *
 * A plain press of HOME, EDIT, SEQ, LFO or (on the pages that strike) SEL acts when the button is let go, so that holding it can
 * mean something else; the keys and the knobs act at once. */
#ifndef SETCHORD_H
#define SETCHORD_H
#include "setinterval.h"

#define CH_LONG_MS 700u
enum {
    CH_HOME_TAP = 1u << 0, CH_PICK_STEP = 1u << 1, CH_PICK_COMMIT = 1u << 2,
    CH_SEL_TAP = 1u << 3, CH_SEL_LONG = 1u << 4, CH_SEL_KEY = 1u << 5,
    CH_BANK_HOME = 1u << 6, CH_PANIC = 1u << 7,
    CH_EDIT_TAP = 1u << 8, CH_EDIT_LONG = 1u << 9, CH_SEQ_TAP = 1u << 10, CH_SEQ_LONG = 1u << 11,
    CH_LFO_TAP = 1u << 12, CH_LFO_LONG = 1u << 13
};
typedef struct {
    uint8_t home_down, home_used, sel_down, sel_used, edit_down, edit_used, seq_down, seq_used, lfo_down, lfo_used, bank_latch, panic_latch;
    uint32_t sel_t0, edit_t0, seq_t0, lfo_t0;
} ch_t;
typedef struct { uint32_t ev; int32_t pick; int32_t key; } ch_out_t;      /* pick: SELECT's steps while HOME is held; key: the key that was picked */

#define CH_BIT(b) (1u << (b))
static void ch_init(ch_t *c) { uint32_t i; uint8_t *p = (uint8_t *)c; for (i = 0; i < sizeof *c; i++) p[i] = 0; }

/* one pass. held: the buttons down now; press, rel: those that went down / came up since the last pass (bit = button id);
 * keys, kdown: the keys down now / that went down (bit k); es: SELECT's steps; chord_sel: SEL strikes on this page, so a long
 * press and a key can mean something else; now: milliseconds. */
static void ch_step(ch_t *c, ch_out_t *o, uint32_t held, uint32_t press, uint32_t rel, uint32_t keys, uint32_t kdown, int32_t es,
                    uint32_t chord_sel, uint32_t now)
{
    o->ev = 0; o->pick = 0; o->key = -1;

    /* HOME: a tap acts on release; SELECT turned while it is held walks the pages instead */
    if (press & CH_BIT(BTN_HOME)) { c->home_down = 1; c->home_used = 0; }
    if (c->home_down && es) { c->home_used = 1; o->ev |= CH_PICK_STEP; o->pick = es; }
    if (rel & CH_BIT(BTN_HOME)) {
        if (c->home_down) o->ev |= c->home_used ? CH_PICK_COMMIT : CH_HOME_TAP;
        c->home_down = c->home_used = 0;
    }

    /* SEL: on the pages that strike, a tap acts on release; a key meanwhile picks; held 0.7 s it pins. Elsewhere it acts at once. */
    if (!chord_sel) {
        c->sel_down = c->sel_used = 0;
        if (press & CH_BIT(BTN_SEL)) o->ev |= CH_SEL_TAP;
    } else {
        if (press & CH_BIT(BTN_SEL)) { c->sel_down = 1; c->sel_used = 0; c->sel_t0 = now; }
        if (c->sel_down && kdown) {
            uint32_t k;
            for (k = 0; k < 27u; k++) if (kdown >> k & 1u) { o->ev |= CH_SEL_KEY; o->key = (int32_t)k; break; }
            c->sel_used = 1;
        }
        if (c->sel_down && !c->sel_used && (held & CH_BIT(BTN_SEL)) && now - c->sel_t0 >= CH_LONG_MS) { c->sel_used = 1; o->ev |= CH_SEL_LONG; }
        if (rel & CH_BIT(BTN_SEL)) {
            if (c->sel_down && !c->sel_used) o->ev |= CH_SEL_TAP;
            c->sel_down = c->sel_used = 0;
        }
    }

    /* EDIT, SEQ and LFO: a tap on release, held 0.7 s a shortcut */
    if (press & CH_BIT(BTN_EDIT)) { c->edit_down = 1; c->edit_used = 0; c->edit_t0 = now; }
    if (c->edit_down && !c->edit_used && (held & CH_BIT(BTN_EDIT)) && now - c->edit_t0 >= CH_LONG_MS) { c->edit_used = 1; o->ev |= CH_EDIT_LONG; }
    if (rel & CH_BIT(BTN_EDIT)) { if (c->edit_down && !c->edit_used) o->ev |= CH_EDIT_TAP; c->edit_down = c->edit_used = 0; }
    if (press & CH_BIT(BTN_SEQ)) { c->seq_down = 1; c->seq_used = 0; c->seq_t0 = now; }
    if (c->seq_down && !c->seq_used && (held & CH_BIT(BTN_SEQ)) && now - c->seq_t0 >= CH_LONG_MS) { c->seq_used = 1; o->ev |= CH_SEQ_LONG; }
    if (rel & CH_BIT(BTN_SEQ)) { if (c->seq_down && !c->seq_used) o->ev |= CH_SEQ_TAP; c->seq_down = c->seq_used = 0; }

    if (press & CH_BIT(BTN_LFO)) { c->lfo_down = 1; c->lfo_used = 0; c->lfo_t0 = now; }
    if (c->lfo_down && !c->lfo_used && (held & CH_BIT(BTN_LFO)) && now - c->lfo_t0 >= CH_LONG_MS) { c->lfo_used = 1; o->ev |= CH_LFO_LONG; }
    if (rel & CH_BIT(BTN_LFO)) { if (c->lfo_down && !c->lfo_used) o->ev |= CH_LFO_TAP; c->lfo_down = c->lfo_used = 0; }

    /* both octave buttons at once: the first bank (the octave, in the free mode) */
    if ((held & CH_BIT(BTN_OCT_DOWN)) && (held & CH_BIT(BTN_OCT_UP))) {
        if (!c->bank_latch) { c->bank_latch = 1; o->ev |= CH_BANK_HOME; }
    } else if (!(held & (CH_BIT(BTN_OCT_DOWN) | CH_BIT(BTN_OCT_UP)))) c->bank_latch = 0;

    /* the lowest and the highest key together: silence */
    if ((keys & 1u) && (keys >> 26 & 1u)) {
        if (!c->panic_latch) { c->panic_latch = 1; o->ev |= CH_PANIC; }
    } else if (!(keys & 1u) && !(keys >> 26 & 1u)) c->panic_latch = 0;
}

/* the page picker's order, and what SELECT does to it */
#define CH_PAGES 15u
static uint32_t ch_pick_wrap(uint32_t i, int32_t d) { int32_t c = ((int32_t)i + d) % (int32_t)CH_PAGES; return (uint32_t)(c < 0 ? c + (int32_t)CH_PAGES : c); }

#endif
