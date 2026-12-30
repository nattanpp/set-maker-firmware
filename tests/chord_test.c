/* SPDX-License-Identifier: GPL-3.0-only */
/* The hidden features' logic (firmware/src/setchord.h) with made-up passes: the page picker, SEL's pick and pin, the two octave
 * buttons, the lowest and highest key, EDIT, SEQ and LFO held, and that a plain press still means what it did. No hardware.
 *
 *   cc -O2 -Wall -Ifirmware/src -o build/chord_test tests/chord_test.c && build/chord_test */
#include <stdint.h>
#include <stdio.h>

enum { BTN_OCT_DOWN = 0, BTN_OCT_UP = 1, BTN_FX = 2, BTN_SEL = 3, BTN_ENV = 4, BTN_LFO = 5, BTN_EDIT = 6,
       BTN_GLO = 7, BTN_HOME = 8, BTN_SAVE = 9, BTN_ARP = 10, BTN_SEQ = 11, BTN_PLAY = 12, BTN_REC = 13 };
#include "setchord.h"

static unsigned fails, checks;
#define CHECK(c) do { checks++; if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static ch_t C;
static ch_out_t O;
static uint32_t held, keys, now;
/* one pass: press and release are the buttons that change this pass; the held set follows */
static void pass(uint32_t press, uint32_t rel, uint32_t kdown, uint32_t kup, int32_t es, uint32_t chord_sel, uint32_t dt)
{
    now += dt;
    held |= press; held &= ~rel;
    keys |= kdown; keys &= ~kup;
    ch_step(&C, &O, held, press, rel, keys, kdown, es, chord_sel, now);
}
#define B(x) (1u << (x))

int main(void)
{
    ch_iv v;
    uint32_t i, got;

    /* HOME: a tap acts on release, once */
    ch_init(&C);
    pass(B(BTN_HOME), 0, 0, 0, 0, 0, 10);
    CHECK(O.ev == 0);
    pass(0, 0, 0, 0, 0, 0, 100);
    CHECK(O.ev == 0);
    pass(0, B(BTN_HOME), 0, 0, 0, 0, 10);
    CHECK(O.ev == CH_HOME_TAP);
    pass(0, 0, 0, 0, 0, 0, 10);
    CHECK(O.ev == 0);

    /* HOME held and SELECT turned: the picker steps, and letting go commits (no tap) */
    pass(B(BTN_HOME), 0, 0, 0, 0, 0, 10);
    pass(0, 0, 0, 0, 2, 0, 10);
    CHECK(O.ev == CH_PICK_STEP && O.pick == 2);
    pass(0, 0, 0, 0, -1, 0, 10);
    CHECK(O.ev == CH_PICK_STEP && O.pick == -1);
    pass(0, B(BTN_HOME), 0, 0, 0, 0, 10);
    CHECK(O.ev == CH_PICK_COMMIT);
    pass(0, 0, 0, 0, 3, 0, 10);                      /* SELECT alone is not a picker step */
    CHECK(O.ev == 0);
    CHECK(ch_pick_wrap(18, 1) == 0 && ch_pick_wrap(0, -1) == 18 && ch_pick_wrap(3, 4) == 7 && CH_PAGES == 19u);

    /* SEL where it only strikes: acts at once, once */
    ch_init(&C);
    pass(B(BTN_SEL), 0, 0, 0, 0, 0, 10);
    CHECK(O.ev == CH_SEL_TAP);
    pass(0, B(BTN_SEL), 0, 0, 0, 0, 10);
    CHECK(O.ev == 0);

    /* SEL where it strikes, picks and pins: a tap acts on release */
    pass(B(BTN_SEL), 0, 0, 0, 0, 1, 10);
    CHECK(O.ev == 0);
    pass(0, B(BTN_SEL), 0, 0, 0, 1, 100);
    CHECK(O.ev == CH_SEL_TAP);

    /* SEL held, a key: pick (and no strike on release); the key is named */
    pass(B(BTN_SEL), 0, 0, 0, 0, 1, 10);
    pass(0, 0, B(5), 0, 0, 1, 20);
    CHECK(O.ev == CH_SEL_KEY && O.key == 5);
    pass(0, B(BTN_SEL), 0, B(5), 0, 1, 20);
    CHECK(O.ev == 0);
    CHECK(keys == 0);

    /* SEL held 0.7 s: pin, once; no strike on release; a second long press pins again */
    pass(B(BTN_SEL), 0, 0, 0, 0, 1, 10);
    pass(0, 0, 0, 0, 0, 1, 600);
    CHECK(O.ev == 0);
    pass(0, 0, 0, 0, 0, 1, 150);
    CHECK(O.ev == CH_SEL_LONG);
    pass(0, 0, 0, 0, 0, 1, 500);
    CHECK(O.ev == 0);
    pass(0, B(BTN_SEL), 0, 0, 0, 1, 10);
    CHECK(O.ev == 0);
    pass(B(BTN_SEL), 0, 0, 0, 0, 1, 10);
    pass(0, 0, 0, 0, 0, 1, 700);
    CHECK(O.ev == CH_SEL_LONG);
    pass(0, B(BTN_SEL), 0, 0, 0, 1, 10);

    /* a key held before SEL does not pick: only a key that goes down while SEL is held */
    pass(0, 0, B(2), 0, 0, 1, 10);
    pass(B(BTN_SEL), 0, 0, 0, 0, 1, 10);
    CHECK(O.ev == 0);
    pass(0, B(BTN_SEL), 0, B(2), 0, 1, 10);
    CHECK(O.ev == CH_SEL_TAP);

    /* the octave buttons: together once, not while either stays down */
    ch_init(&C);
    pass(B(BTN_OCT_DOWN), 0, 0, 0, 0, 0, 10);
    CHECK(!(O.ev & CH_BANK_HOME));
    pass(B(BTN_OCT_UP), 0, 0, 0, 0, 0, 10);
    CHECK(O.ev & CH_BANK_HOME);
    pass(0, 0, 0, 0, 0, 0, 10);
    CHECK(!(O.ev & CH_BANK_HOME));
    pass(0, B(BTN_OCT_UP), 0, 0, 0, 0, 10);
    pass(B(BTN_OCT_UP), 0, 0, 0, 0, 0, 10);          /* still holding OCT-: OCT+ again does not repeat the chord (the latch holds) */
    CHECK(!(O.ev & CH_BANK_HOME));
    pass(0, B(BTN_OCT_UP) | B(BTN_OCT_DOWN), 0, 0, 0, 0, 10);
    pass(B(BTN_OCT_UP), 0, 0, 0, 0, 0, 10);          /* alone: not a chord */
    CHECK(!(O.ev & CH_BANK_HOME));

    /* the lowest and highest key: silence, once */
    ch_init(&C); keys = 0;
    pass(0, 0, B(0), 0, 0, 0, 10);
    CHECK(!(O.ev & CH_PANIC));
    pass(0, 0, B(26), 0, 0, 0, 10);
    CHECK(O.ev & CH_PANIC);
    pass(0, 0, 0, 0, 0, 0, 10);
    CHECK(!(O.ev & CH_PANIC));
    pass(0, 0, 0, B(0) | B(26), 0, 0, 10);
    pass(0, 0, B(13), 0, 0, 0, 10);
    CHECK(!(O.ev & CH_PANIC));
    pass(0, 0, 0, B(13), 0, 0, 10);

    /* EDIT and SEQ: a tap on release, held 0.7 s the shortcut (and then no tap) */
    ch_init(&C);
    pass(B(BTN_EDIT), 0, 0, 0, 0, 0, 10);
    pass(0, B(BTN_EDIT), 0, 0, 0, 0, 200);
    CHECK(O.ev == CH_EDIT_TAP);
    pass(B(BTN_EDIT), 0, 0, 0, 0, 0, 10);
    pass(0, 0, 0, 0, 0, 0, 720);
    CHECK(O.ev == CH_EDIT_LONG);
    pass(0, B(BTN_EDIT), 0, 0, 0, 0, 10);
    CHECK(O.ev == 0);
    pass(B(BTN_SEQ), 0, 0, 0, 0, 0, 10);
    pass(0, B(BTN_SEQ), 0, 0, 0, 0, 200);
    CHECK(O.ev == CH_SEQ_TAP);
    pass(B(BTN_SEQ), 0, 0, 0, 0, 0, 10);
    pass(0, 0, 0, 0, 0, 0, 720);
    CHECK(O.ev == CH_SEQ_LONG);
    pass(0, B(BTN_SEQ), 0, 0, 0, 0, 10);
    CHECK(O.ev == 0);
    pass(B(BTN_LFO), 0, 0, 0, 0, 0, 10);                    /* LFO: a tap is the VOICE page (on release), held 0.7 s the help cards */
    CHECK(O.ev == 0);
    pass(0, B(BTN_LFO), 0, 0, 0, 0, 200);
    CHECK(O.ev == CH_LFO_TAP);
    pass(B(BTN_LFO), 0, 0, 0, 0, 0, 10);
    pass(0, 0, 0, 0, 0, 0, 690);
    CHECK(O.ev == 0);
    pass(0, 0, 0, 0, 0, 0, 30);
    CHECK(O.ev == CH_LFO_LONG);
    pass(0, 0, 0, 0, 0, 0, 300);
    CHECK(O.ev == 0);                                       /* (once while held) */
    pass(0, B(BTN_LFO), 0, 0, 0, 0, 10);
    CHECK(O.ev == 0);                                       /* (and no tap after it) */
    pass(B(BTN_LFO), B(BTN_EDIT), 0, 0, 0, 0, 10);          /* the other buttons' timers do not touch it */
    pass(0, B(BTN_LFO), 0, 0, 0, 0, 100);
    CHECK(O.ev == CH_LFO_TAP);

    /* the intervals */
    v = ch_interval(702);  CHECK(v.oct == 0 && v.num == 3 && v.den == 2);
    v = ch_interval(-702); CHECK(v.oct == 0 && v.num == 3 && v.den == 2);
    v = ch_interval(386);  CHECK(v.num == 5 && v.den == 4);
    v = ch_interval(1902); CHECK(v.oct == 1 && v.num == 3 && v.den == 2);
    v = ch_interval(1200); CHECK(v.oct == 1 && v.num == 1 && v.den == 1);
    v = ch_interval(2400); CHECK(v.oct == 2 && v.num == 1 && v.den == 1);
    v = ch_interval(1195); CHECK(v.oct == 1 && v.num == 1 && v.den == 1);        /* (5 cents short of an octave is an octave) */
    v = ch_interval(0);    CHECK(v.oct == 0 && v.num == 1 && v.den == 1);
    v = ch_interval(250);  CHECK(v.num == 0 && v.den == 0);                      /* (between a whole tone and a minor third: no simple ratio) */
    v = ch_interval(714);  CHECK(v.num == 3 && v.den == 2);                      /* (12 cents off still says 3:2) */
    v = ch_interval(715);  CHECK(v.num == 0);                                    /* (13 does not) */
    got = 0;
    for (i = 0; i < 1200u; i++) { v = ch_interval((int32_t)i); if (v.num) got++; CHECK(v.rem < 1200u); }
    CHECK(got > 100u && got < 400u);

    printf("%u checks, %u failed\n", checks, fails);
    return fails != 0;
}
