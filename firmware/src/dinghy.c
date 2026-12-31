/* SPDX-License-Identifier: GPL-3.0-only */
/* SET-MAKER for the FM-1: Set-maker's idea, on the instrument. A set is what it leaves out. Pitch is given: each of 200
 * bell rings sounds at the pitch it was measured at and a key never transposes it. What is worked is which rings are in.
 * Four ways of making a set (Control, Correction, Gathering, Ordering) draw the boundary; the set plays on the keys, and
 * what it left out can be heard too. The set's label says what it kept, what it risked and what it paid, and four
 * collected sets are compared and heard together in the Exhibition.
 *
 * The rings are made from Set-maker's rings.json by tools/rings2c.py (firmware/gen/rings_data.h) and played by the
 * integer-only voice in ringsynth.h. The ways, the labels and the listening plans are ports of the site's own functions
 * (setlogic.h, setlabel.h, setplay.h), checked against them on 368 sets by tests/setlogic_check.py. setapp.h keeps the
 * state, setui.h draws it. Under it is Dinghy's platform (updates, the USB rescue, MIDI over USB and the TRS jack, USB
 * audio, keys, knobs, LEDs, the screen, flash storage) and the kit_*.h files, unchanged. The file keeps the name
 * dinghy.c so the template's build and tests still find it (docs/MAKE-IT-YOURS.md says how to rename it).
 *
 *   PRESETS    the way: 1 Control, 2 Correction, 3 Gathering, 4 Ordering
 *   keys       play the set's rings, lowest to highest, 27 to a bank; OCT- OCT+ change the bank. MIDI notes do the same
 *              (note 53 is the bank's first key). Velocity is the loudness; nothing is transposed.
 *   HOME       MAKE: the way's settings, the 200 rings as a strip (kept tall, left out low), what the set cost;
 *              again: the PITCH MAP, then the KEYBOARD, then back
 *   SAVE       LABEL: the seven fields, the common block, and the three scales of what a set leaves out
 *   EDIT       TONE: a ring's partials; KNOB 1 partials heard, 2 decay, 3 level, 4 damp; again: bowl, fade, spectrum, sand, scope and tuner
 *   SEQ        EXHIBITION: the four collected sets; REC collects, PLAY listens to all four together; again: TRACKS, then LANES
 *   ARP        hear what the set left out (the keys play the rings it did not keep)
 *   PLAY       plays the set (ENV: all as one); on GLOBAL it starts and stops the transport
 *   GLO        GLOBAL: KNOB 1 MIDI channel, 2 sync, 3 tempo, 4 click, REC tap tempo, SEL VIBE LINK; LFO is the help page
 *   MASTER     the volume (platform.c); MIDI CC 7 too
 *   USB        audio into any DAW or phone, FM-1 Mirror, the backup page
 *   SMK-37     the keys with velocity, the outer keys too, the pads (white keys F3..G5, lit while they sound)
 *
 * Rules of the road (the chip has no FPU and no libgcc): integers only, no float, no 64-bit division.
 * tests/ringsynth_check.py tests the voice on a computer, tests/setlogic_check.py the ways and labels, tests/host.c runs
 * this file. What platform.c and the kit offer: docs/API.md. The chip's rules: docs/RULES.md. */
#include <stdint.h>
static void app_idle(void);
static void clock_rt(uint32_t st);
#define APP_NAME "SET-MAKER"                    /* the rescue and the crash screen say this */
#define STORE_MAGIC 0x4D544553u                 /* "SETM": this firmware's settings, never another fork's */
#define LCD_IDLE app_idle                       /* while the screen's DMA runs: MIDI in (platform.c) */
#define MIDI_RT_HOOK(st) clock_rt(st)           /* clock and transport as they arrive (usb.c, midi_uart.c): kit_clock.h */
#define LCD_MIRROR 1                            /* what is painted also goes to FM-1 Mirror: kit_mirror.h */
#define CV_MAX (240u * 112u)                     /* the strips the screen is drawn in (the pool of water on the bowl page is 224 x 116) */
#include "platform.c"
#include "ringsynth.h"                          /* the ring voice, and the rings (gen/rings_data.h) */
#include "setapp.h"                             /* the settings, the set the way made, the exhibition (and setplay.h) */
#include "setdemo.h"                            /* exhibition mode: left alone, it plays what was collected */
#include "settracks.h"                          /* the four collected sets played together: keys and loops */
#include "setrhythm_run.h"                      /* the arpeggio and the step sequencer: the clock's ticks into strikes of the rings */
static void kp_strike(uint32_t on, uint32_t note, uint32_t vel);   /* (what the kept loop sounds, and sends out over MIDI: below) */
#define KP_ON(note, vel) kp_strike(1u, (note), (vel))
#define KP_OFF(note) kp_strike(0u, (note), 0u)
#ifdef DINGHY_WEB
#define KP_POOL                                 /* (the browser's module: plain zero memory costs it no bytes) */
#else
#define KP_POOL __attribute__((section(".pool")))   /* the chip: 32 KB of the pool, not the 96 KB of RAM */
#endif
#include "setkeep.h"                            /* KEEP (3.4): the keys as played, kept, looped, and eight places to keep a take */
#include "setscope.h"                           /* the output's last 20 ms (the audio interrupt stores them), and the tuner */

typedef char set_fits_the_sector[sizeof(set_t) <= SECTOR_MAX ? 1 : -1];

/* ---- the sound (runs in the audio ISR: keep it short, no flash, no screen) */
static volatile uint32_t click_on;              /* the click on the beat (the GLOBAL page) */
static volatile uint32_t level_g;               /* the level knob and nothing else: Q14 gain, 16384 = 1 */
static volatile uint32_t cpu_pub;               /* the slowest block of the last 64, in microseconds (0 on the host) */
static uint32_t click_left, click_wait, click_inc, click_ph, cpu_win, cpu_blk;

/* the loops (tracks): a step is due every 6, 12 or 24 ticks of the clock; the interrupt only counts them, the main loop sounds them
 * (it must not call rs_post from here). trk_q holds the steps' numbers since the transport started. */
static volatile uint32_t trk_on;                /* the loops run */
static volatile uint32_t trk_ticks = 12u;       /* ticks to a step */
static volatile uint32_t trk_qw, trk_qr;
static uint32_t trk_q[8];

/* 24 times a quarter while the transport runs (kit_clock.h, in the ISR): a beat clicks, the bar's first one higher */
static void app_tick(uint32_t tick, uint32_t ofs)
{
    rr_tick(tick);                              /* the arpeggio and the steps (setrhythm_run.h): what this tick holds, queued */
    if (trk_on) {                               /* (constants only: no division by a variable here) */
        uint32_t r = trk_ticks, st = r == 6u ? tick / 6u : r == 12u ? tick / 12u : tick / 24u;
        if (tick == st * r) { trk_q[trk_qw & 7u] = st; trk_qw++; }
    }
    if (tick % 24u || !click_on) return;
    click_wait = ofs;
    click_left = 265;                           /* 6 ms */
    click_ph = 0;
    click_inc = tick % 96u ? 155826907u : 233740360u;   /* 1.6 kHz, 2.4 kHz */
}
#define CLOCK_TICK(tick, ofs) app_tick(tick, ofs)
#include "kit_clock.h"

/* the kit's MIDI in (kit_midi.h) plays the same voices: the pedal and the channel are already applied */
static void play(uint32_t note, uint32_t vel);
static void stop(uint32_t note);
static void all_off(void);
#define MIDI_NOTE(on, note, vel) (kp_input(fm1_ms, (on), (note), (vel)), (on) ? play(note, vel) : stop(note))   /* (KEEP takes the note as played, then it sounds) */
#define MIDI_PANIC() all_off()
#define BEND_RANGE ((int32_t)VC_BEND[vc_live.mode & 3u])   /* the wheel bends in the free mode only (VOICE: 2, 7 or 12 semitones) */
#include "kit_midi.h"
static void kp_strike(uint32_t on, uint32_t note, uint32_t vel)   /* the kept loop plays a note: it sounds like a key and goes out like one, and is not kept again */
{
    note &= 127u;
    midi_send((on ? 0x90u : 0x80u) | midi_out_ch(), note, on ? vel : 0u);
    if (on) play(note, vel); else stop(note);
}

static void app_audio(int32_t *out, uint32_t n)
{
    static int32_t mix[RS_BLOCK_MAX];
    uint32_t i;
    int32_t g;
#ifndef DINGHY_HOST
    uint32_t t0 = fm1_ticks();
#endif
    clock_audio(n);                             /* the transport first: its ticks for this block */
    fx_block(clock_bpm10() / 10u);              /* (the echo follows the tempo, ours or the master's) */
    if (n > RS_BLOCK_MAX) n = RS_BLOCK_MAX;
    for (i = 0; i < n; i++)
        mix[i] = 0;
    vc_block(clock_bpm10() / 10u, n);           /* the LFOs and the filter's coefficients for this block */
    ts_block(&set.touch, vc_sweep);             /* the drawbars and the spotlight (the sweep LFO moves it) */
    {
        int32_t wheel = bend_q12();             /* (slewed every block, so a change of mode glides) */
        rs_bend = vc_live.mode ? pitch_q16(vc_bend_s(wheel)) : 65536u;   /* the set mode: pitch is given, nothing bends it */
    }
    rs_audio(mix, n);                           /* the rings */
    vc_process(mix, n);                         /* the filter, the level LFOs */
    g = (int32_t)(((uint32_t)midi_vol_q15() * level_g) >> 15);   /* MASTER's CC 7 x the level knob, Q14 */
    for (i = 0; i < n; i++) {
        int32_t s = mix[i];
        s = s > 65535 ? 65535 : s < -65535 ? -65535 : s;   /* (so s * g cannot overflow, at the loudest level) */
        s = fx_ceiling(fx_pre((s * g) >> 14));  /* the boundary and the drive, then the ceiling */
        s += fx_post(s);                        /* echo and room, added */
        s = s > 32767 ? 32767 : s < -32767 ? -32767 : s;
        sc_push(s);                             /* (the scope's store: one add a sample) */
        out[2u * i] += s;                       /* L */
        out[2u * i + 1u] += s;                  /* R */
    }
    for (i = 0; i < n && click_left; i++) {     /* the click */
        int32_t s;
        if (click_wait) { click_wait--; continue; }
        click_ph += click_inc;
        s = rs_sine(click_ph) * (int32_t)click_left / 1060;   /* (fades out) */
        out[2u * i] += s;
        out[2u * i + 1u] += s;
        click_left--;
    }
#ifndef DINGHY_HOST
    {                                           /* how long this block took: the slowest of 64, for the screen */
        uint32_t dt = fm1_ticks() - t0;
        if (dt > cpu_win) cpu_win = dt;
        if (++cpu_blk >= 64u) { cpu_pub = cpu_win / FM1_TICKS_PER_US; cpu_win = 0; cpu_blk = 0; }
    }
#endif
}

static void level_apply(void) { level_g = (uint32_t)set.level * (uint32_t)set.level * 256u; }   /* 8 = 1.0, 11 = 1.9 */

static void set_load(void)
{
    set_read(settings_load);                    /* what was saved (3.0 to 3.2.2's too), or the defaults */
    set_check();
    set.trk_keys = 0;                           /* (nor do the keys start on the tracks: one key, one bell, until the TRACKS page says otherwise) */
    set.rhythm.mode = RH_OFF;                   /* (a rhythm never starts at power on) */
    rr_apply();
    level_apply();
    nat_apply();                                /* (4.0: the natural strike's step, as saved) */
}

/* ---- notes (main loop). A key plays the member of the list its bank puts under it; the ring struck is remembered, so a
 * let-go key stops that ring even if the bank changed meanwhile. */
static uint32_t held_notes[4];                  /* bit n of note n: the key or MIDI note is down (the lights) */
static uint16_t note_tag[128];                  /* the voice tag each held note struck: ring + 1, or FREE_TAG + note in the free mode */
#define FREE_TAG 0x4000u                        /* (above the tracks' tags, track * 256 + ring + 1) */
static uint32_t play_vel_last;                  /* the velocity of the last key struck (TOUCH shows it) */
static uint32_t latch[4];                       /* HOLD: bit n of note n: the key is up, the note is kept (it is in held_notes too, for the lights) */
static uint8_t note_ex[128][3];                 /* a chord's added rings by note: the set mode keeps each one's tag (ring + 1), the free mode just a 1 */
static int32_t gl_semis;                        /* GLIDE: the free mode's last note, in semitones from the ring, and when it was struck */
static uint32_t gl_ms, gl_have;
static uint8_t rr_order[RH_ORD];                /* ARP: the held notes in the order they came down */
static uint32_t rr_nord, rr_own, rr_prev, rr_clk;   /* (their count); the rhythm started the clock; the mode and the clock as last seen */
static void stop_now(uint32_t note);
static uint32_t ts_last_down;                   /* when the FM-1's keys last went down: how fast you play is the velocity (DYNAMICS) */

/* the rhythm takes a key: in ARP it joins the pool (and starts the clock if it is stopped), in STEPS it only sets the base; neither sounds
 * it. With WRITE on the key sounds as always (it is heard as it is written), and with the keys on the tracks the rhythm stands aside. */
static uint32_t rr_take_key(uint32_t note)
{
    uint32_t m = set.rhythm.mode;
    if (set.trk_keys || m == RH_OFF || (m == RH_STEPS && rr_write)) return 0;
    held_notes[note >> 5] |= 1u << (note & 31u);
    note_tag[note] = 0;
    if (m == RH_ARP) {
        rh_ord_add(rr_order, &rr_nord, note);
        if (!clk_run) { clock_start(); rr_own = 1; }
    }
    return 1;
}
static void play(uint32_t note, uint32_t vel)
{
    int32_t m;
    const sp_mem *q;
    uint32_t k, nx, idx[3];
    if (note > 127u || !vel) return;
    if (hd_press(&set.hands, latch, note)) { stop_now(note); return; }     /* HOLD: this press lets a kept note go */
    play_vel_last = vel;
    rr_vel = vel;
    (void)rr_write_key(note);                   /* STEPS' WRITE: the key writes the step under the cursor */
    if (rr_take_key(note)) return;              /* ARP and STEPS: the rhythm has the key */
    if (set.voice.mode) {                       /* FREE: the keys are semitones of one ring, whatever the set */
        int32_t semis = vc_semis(note, set.voice.oct), ex[3];
        uint32_t tb = TOUCH_BITS(), ring = by_pitch[set.voice.ring_i % RS_NRINGS];
        if (gl_have && fm1_ms - gl_ms < HD_GLIDE_MS) tb |= hd_glide_bits(&set.hands, gl_semis, semis);   /* GLIDE: from the note before */
        gl_semis = semis; gl_ms = fm1_ms; gl_have = 1;
        held_notes[note >> 5] |= 1u << (note & 31u);
        note_tag[note] = (uint16_t)(FREE_TAG + note);
        rs_post_ex(1u, FREE_TAG + note, vel, ring, vc_ratio_q16(semis),
                   set.heard, set.dscale, set.damp, 0u, set.voice.att, set.voice.sus, set.voice.rel, tb);
        nx = hd_extras_free(&set.hands, ex);    /* CHORD: semitones above the key, each its own voice */
        for (k = 0; k < nx; k++) {
            note_ex[note][k] = 1;
            rs_post_ex(1u, FREE_TAG + 128u * (k + 1u) + note, hd_extra_vel(vel), ring, vc_ratio_q16(vc_semis(note + (uint32_t)ex[k], set.voice.oct)),
                       set.heard, set.dscale, set.damp, 0u, set.voice.att, set.voice.sus, set.voice.rel, tb);
        }
        return;
    }
    gl_have = 0;                                /* (the set mode never glides: the next free note starts where it is) */
    m = member_of(note);
    if (set.trk_keys) {                         /* one key, every track that sounds: each its own ring at its own level */
        if (trk_note_on(note, vel)) held_notes[note >> 5] |= 1u << (note & 31u);
        return;
    }
    m = wrap_member(m, list.n);                 /* THE WHOLE KEYBOARD: past the set's end, the set again */
    if (m < 0 || m >= (int32_t)list.n) return;
    q = &list.m[m];
    held_notes[note >> 5] |= 1u << (note & 31u);
    note_tag[note] = (uint16_t)(q->ring + 1u);
    rs_post_ex(1u, (uint32_t)q->ring + 1u, vel, q->ring, sp_ratio(q), set.heard, set.dscale, set.damp, q->cut,
               set.voice.att, set.voice.sus, set.voice.rel, TOUCH_BITS());
    nx = hd_extras_set(&set.hands, (uint32_t)m, list.n, idx);   /* CHORD: the members next to it, each ring as measured */
    for (k = 0; k < nx; k++) {
        const sp_mem *q2 = &list.m[idx[k]];
        note_ex[note][k] = (uint8_t)(q2->ring + 1u);
        rs_post_ex(1u, (uint32_t)q2->ring + 1u, hd_extra_vel(vel), q2->ring, sp_ratio(q2), set.heard, set.dscale, set.damp, q2->cut,
                   set.voice.att, set.voice.sus, set.voice.rel, TOUCH_BITS());
    }
}
static void stop_now(uint32_t note)
{
    uint32_t k, tag;
    if (note > 127u) return;
    tag = note_tag[note];
    held_notes[note >> 5] &= ~(1u << (note & 31u));
    latch[note >> 5] &= ~(1u << (note & 31u));
    rh_ord_del(rr_order, &rr_nord, note);
    if (tag) rs_post(2u, tag, 0u, 0u, 0u, 0u, 0u, 0u, 0u);
    for (k = 0; k < 3u; k++) {                  /* a chord's added rings go with it */
        if (note_ex[note][k]) rs_post(2u, tag >= FREE_TAG ? FREE_TAG + 128u * (k + 1u) + note : note_ex[note][k], 0u, 0u, 0u, 0u, 0u, 0u, 0u);
        note_ex[note][k] = 0;
    }
    note_tag[note] = 0;
    trk_note_off(note);                         /* (a note held while the keys changed between set and tracks stops what it struck) */
}
static void stop(uint32_t note)
{
    if (note > 127u) return;
    if (hd_release(&set.hands, latch, held_notes, note)) return;   /* HOLD: the key is up, the note stays */
    stop_now(note);
}
static void let_go(void)                        /* every kept note (HOLD turned off, or the panic) */
{
    uint32_t n;
    for (n = 0; n < 128u; n++) if (latch[n >> 5] >> (n & 31u) & 1u) stop_now(n);
}
static void all_off(void)
{
    uint32_t i;
    held_notes[0] = held_notes[1] = held_notes[2] = held_notes[3] = 0;
    latch[0] = latch[1] = latch[2] = latch[3] = 0;
    for (i = 0; i < 128u; i++) { note_tag[i] = 0; note_ex[i][0] = note_ex[i][1] = note_ex[i][2] = 0; }
    gl_have = 0;
    trk_notes_clear();
    rr_reset(); rr_nord = 0;
    rs_post(3u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u);
}
static int quiet(void)                          /* nothing sounds, not even a ring-out; no event is waiting either */
{
    return rs_alive() == 0u && rs_qr == rs_qw;
}

/* ---- the rhythm's side of the main loop: the clock it owns, the mode it is in */
static uint32_t rr_wants(void)                  /* it needs the clock: STEPS always, ARP while a key is down or kept */
{
    return set.rhythm.mode == RH_STEPS || (set.rhythm.mode == RH_ARP && rh_lowest(held_notes) >= 0);
}
static void rr_stop(void)                       /* the panic, a restore: the rhythm is off (all_off has silenced the voices) */
{
    set.rhythm.mode = RH_OFF; rr_prev = RH_OFF; rr_own = 0;
    rr_apply(); rr_reset();
}
static void rr_service(void)                    /* once a pass */
{
    uint32_t m = set.rhythm.mode;
    rr_apply();
    if (m != rr_prev) {                         /* the mode changed: what it held is let go, what it kept (ARP's HOLD) is let go */
        uint32_t was = rr_prev;
        rr_prev = m;
        rr_release_all(); rr_flush(); rr_k = 0;
        if (was == RH_ARP) let_go();
        if (m == RH_STEPS && !clk_run) { clock_start(); rr_own = 1; }   /* the steps start the clock if it is stopped, and stop it when they end */
    }
    if (rr_clk && !clk_run) { rr_release_all(); rr_flush(); rr_k = 0; }   /* the clock stopped: nothing is left sounding on a gate */
    rr_clk = clk_run;
    if (rr_own && !rr_wants() && !trk_on) { if (clk_run) clock_stop(); rr_own = 0; }   /* (the loops keep it, if they run) */
}

#include "kit_link.h"                           /* the FM-1 as the VIBE FM's controller */
#include "kit_mirror.h"                         /* FM-1 Mirror: the screen on a computer */
static void pb_stop(uint32_t silence);
static void trk_stop(uint32_t stop_clock);
#define BACKUP_STOP() (all_off(), kp_halt(fm1_ms), rr_stop(), pb_stop(0), trk_stop(1u), clock_stop())
#include "kit_backup.h"                         /* the backup page: settings, blobs, slots to a file and back */
#include "kit_setcode.h"                        /* set codes: the working way's settings to the site and back */
static uint32_t ui_bpm(void) { return clock_bpm10() / 10u; }   /* the tempo the screens show the echo against */
#include "setchord.h"                            /* the hidden features: chords, long presses, key combinations (a pure state machine) */
#include "setui.h"                              /* the screens */

/* ---- the loops: each track that sounds steps through its own set on the clock, all together. The interrupt counts the steps
 * (app_tick); here each is sounded. A ring is struck and left to ring out (the same ring again makes the old one way). The sets
 * are of 12, 40, 60 and 200 rings, so the tracks drift against one another and come back together after their common multiple. */
static uint32_t pb_changed;                     /* the screen shows what is playing: it is redrawn when this moves */
static void trk_apply(void) { trk_ticks = TRK_TICKS[set.trk_rate % 3u]; }
static void trk_stop(uint32_t stop_clock)
{
    if (!trk_on) return;
    trk_on = 0; trk_qr = trk_qw; trk_wait = 0; pb_changed = 1;
    if (stop_clock && clk_run && !rr_wants()) clock_stop();   /* (not while the rhythm needs it) */
}
static void trk_start(void)
{
    if (!trk_count()) { ui_msg = "NO SOUND"; ui_msg_until = fm1_ms + msg_ms(); pb_changed = 1; return; }
    if (pb_on) pb_stop(1);
    trk_apply();
    trk_qr = trk_qw = 0; trk_step_now = 0;
    trk_on = 1; pb_changed = 1;
    if (!clk_run) clock_start();
}
static void trk_poll(void)
{
    if (!trk_on) return;
    trk_wait = !clk_run;                        /* the clock stopped (GLOBAL's PLAY, or the master): the loops wait for it */
    if (trk_qw - trk_qr > 8u) trk_qr = trk_qw - 8u;   /* (we were away longer than the queue holds: the oldest steps are lost) */
    while (trk_qr != trk_qw && (uint32_t)(rs_qw - rs_qr) + 6u < RS_QN) {
        uint32_t st = trk_q[trk_qr & 7u];
        trk_qr++;
        trk_step_now = st; pb_changed = 1;
        (void)trk_fire_step(st);
    }
}
/* PLAY pressed while anything plays: it stops (the loops, or a plan) */
static uint32_t play_stop(void)
{
    if (trk_on) { trk_stop(1u); return 1; }
    if (pb_on) { pb_stop(1); return 1; }
    return 0;
}

/* ---- playing a plan (a set, all as one, the exhibition's listening): events as their time comes */
static struct { sp_plan plan; uint32_t t0, next; } pb;

static void pb_stop(uint32_t silence)
{
    if (!pb_on) return;
    pb_on = 0; pb_mv = 0; pb_kind = 0; pb_changed = 1;
    if (silence) all_off();
}
static void pb_start(uint32_t kind)
{
    if (!pb.plan.n) { ui_msg = "EMPTY"; ui_msg_until = fm1_ms + msg_ms(); pb_changed = 1; return; }
    trk_stop(1u);                               /* (a plan and the loops do not play together) */
    pb.t0 = fm1_ms; pb.next = 0;
    pb_on = 1; pb_kind = (uint8_t)kind; pb_mv = 0; pb_changed = 1;
}
static void pb_poll(void)
{
    uint32_t t;
    if (!pb_on) return;
    t = fm1_ms - pb.t0;
    while (pb.next < pb.plan.n && pb.plan.e[pb.next].t <= t && (uint32_t)(rs_qw - rs_qr) + 4u < RS_QN) {
        const sp_ev *e = &pb.plan.e[pb.next++];
        if (e->mv) { pb_mv = e->mv; pb_changed = 1; continue; }
        rs_post(1u, (uint32_t)e->ring + 1u, e->vel, e->ring, e->ratio, e->heard, set.dscale, 0u, e->cut);
    }
    if (pb.next >= pb.plan.n && t >= pb.plan.end_ms) pb_stop(0);
}


/* ---- MIDI in: from the main loop, and from app_idle while the screen draws (idle_ok) */
static uint32_t idle_ok;
static void app_idle(void)
{
    if (idle_ok) { midi_poll(1); pb_poll(); trk_poll(); rr_poll(held_notes, rr_order, rr_nord); kp_poll(fm1_ms); }
}

static uint32_t ui_fx_back;                     /* the page the FX page goes back to */
static uint32_t ui_vc_back;                     /* and the LFO button's: where VOICE and LFO go back to */
static uint32_t ui_ar_back;                     /* and the ARP button's, held: where ARP, STEPS, SHAPE and KEEP go back to */
static uint32_t kp_conf, kp_conf_t, kp_pend_t, kp_draw_t;   /* KEEP: what a second press confirms (1 save, 2 load) and until when; when a save began to wait; the last redraw */
/* K3 is the brightness (the filter's cutoff) on every page where it has no job of its own */
static uint32_t k3_own(uint32_t pg)
{
    return pg == PG_FX || pg == PG_VOICE || pg == PG_LFO || pg == PG_TOUCH || pg == PG_SCULPT || pg == PG_HANDS || pg == PG_ARP || pg == PG_STEPS || pg == PG_SHAPE;
}
typedef char pick_pages_agree[CH_PAGES == PICK_N ? 1 : -1];

/* ---- exhibition mode (setdemo.h): left alone for a minute, the FM-1 plays the collected sets, piece after piece; the first touch stops it */
static dm_t demo;
#ifdef DINGHY_HOST
#define ENC_PENDING(i) (host_enc[(i)] != 0)     /* (a detent turned and not yet taken) */
#else
#define ENC_PENDING(i) (fm1_in.enc_steps[(i)] != 0)
#endif
static uint32_t touch_ext;                      /* a touch the loop does not see in the panel: a set code, the SMK's extra keys and pads */
static uint8_t demo_shown, demo_page, demo_view;   /* it took the screen over from this page (and TONE view) */
static void notice(const char *m) { ui_msg = m; ui_msg_until = fm1_ms + msg_ms(); pb_changed = 1; }
#ifdef DINGHY_HOST
static void screen_backlight(uint32_t on) { (void)on; }
#else
static void screen_backlight(uint32_t on) { fm1_lcd_backlight(on); }   /* (hal: the FM-1's is PA2, active low; the SMK-37's is always on) */
#endif
static void leds_out(void)                      /* every button and key light out (standby) */
{
    uint32_t id;
    for (id = 0; id <= KEY_LED(26u); id++) { fm1_led_key(id, 0); fm1_led_key_glow(id, 0); }
}

#ifdef DINGHY_WEB                               /* the browser build (web/host_web.c): one pass of the loop per call, so what lives */
#define APP_L static                            /* from one pass to the next is static; the chip's build is the loop as it was */
static void app_step(void)
#else
#define APP_L
static void app_main(void)
#endif
{
    APP_L uint32_t prev = 0, k, t_change = 0, dirty = 0, status_drawn = ~0u, redraw = 1, clear = 1, t_budget = 0, t_live = 0, pb_seen = 0;
    APP_L uint8_t held[27] = {0};               /* the note each key plays */
    APP_L uint32_t fx_t0 = 0, fx_armed = 0, fx_short = 0, fx_long = 0;     /* the FX button: a short press opens the page, a held one resets this page */
    APP_L uint32_t ar_t0 = 0, ar_armed = 0, ar_short = 0, ar_long = 0, rr_draw_t = 0;   /* the ARP button: a short press acts, a held one walks ARP and STEPS */
    APP_L uint32_t gl_t0 = 0, gl_armed = 0, gl_short = 0, gl_long = 0;    /* the GLO button: a short press is GLOBAL, a held one the standby */
    APP_L uint32_t asleep = 0, splash_t0, splash_on = 1, splash_step = 0; /* the standby screen; the start-up screen and its bar */
    APP_L uint32_t sl_last = 0;                 /* the last touch, or the last time anything sounded: the screen's sleep counts from it (3.2.2) */
    APP_L uint32_t splash_f = 0, sb_on = 0, sb_t0 = 0, sb_i = 0;        /* the bell's last frame; the standby's shutter: running, its step and when (3.2.0) */
    APP_L ch_t ch;                              /* the chords and long presses (setchord.h) */
    APP_L uint32_t pick_on = 0, pick_i = 0, pick_dirty = 0;                /* the page picker: HOME held, SELECT turned */
#ifdef DINGHY_WEB
    static uint32_t started;
    if (!started) {
    started = 1;
#endif
    ch_init(&ch);
#if BOARD_SMK37
    static const uint8_t WHITE[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};   /* white key -> key */
    uint8_t pad_note[16] = {0}, ext_note[FM1_NKEY] = {0};
    smk_pad_events = 1;                         /* the pads as events (smk_pad_take): they play here, lit while they sound */
#endif
    app_tables();
    set_load();
    ui_page = PICK_PAGE[set.start % PICK_N];   /* (3.2.2: the page it opens on) */
    recompute();
    ex_refresh();
    midi_ch = set.ch;
    clk_tempo = set.tempo;
    clock_set_sync(set.sync_int);
    click_on = set.click;
    link_set(set.link);
    fx_publish(&set.fx);
    vc_publish(&set.voice);
    trk_apply();
    rr_apply();
    rr_prev = set.rhythm.mode; rr_clk = clk_run;

    splash_t0 = fm1_ms;
    ui_splash(0);                               /* (the start-up screen: the page's own drawing waits for it) */
    dm_init(&demo, fm1_ms);
#ifdef DINGHY_WEB
    }
    do {
#else
    for (;;) {
#endif
        uint32_t keys, down, up, rel, b, lt_has = 0, lt_on = 0, st, cpu, sel_tap, chord_sel, kvel = 100;
        int32_t e, es0;
        ch_out_t co;
        uint32_t chg = 0;
        if (mirror_poll() && !asleep && !splash_on) {   /* FM-1 Mirror opened (or rows were lost): everything drawn again */
            ui_head();
            status_drawn = ~0u; clear = redraw = 1;
        }
        if (backup_poll()) { (void)dm_touch(&demo, fm1_ms); platform_poll(); continue; }   /* a restore from the backup page: nothing else runs */
        switch (setcode_poll()) {               /* a set code from the site (or asked for by it) */
        case SC_TOOK: dirty = 1; t_change = fm1_ms; clear = redraw = 1; status_drawn = ~0u; touch_ext = 1; notice("CODE IN"); break;
        case SC_GAVE: touch_ext = 1; notice("CODE OUT"); break;
        default: break;
        }
        platform_poll();
        clock_poll();
        pb_poll();
        trk_poll();
        rr_poll(held_notes, rr_order, rr_nord);
        kp_poll(fm1_ms);
        rr_service();

        if (link_mode == 2u) {                  /* VIBE LINK CONTROL: the panel is the VIBE's */
            int32_t o = 0;
            if (link_control(&o)) { ui_head(); status_drawn = ~0u; clear = redraw = 1; prev = fm1_in.notes; }
            set.link = link_mode;
            midi_poll(0);                       /* (MIDI in still plays nothing here: the voices were stopped) */
            all_off(); kp_halt(fm1_ms); pb_stop(0);
            (void)dm_touch(&demo, fm1_ms);      /* (the panel is the VIBE's: not idle) */
            continue;
        }

        if (asleep) {                           /* the standby: nothing sounds, nothing lights; any new touch wakes it, and only wakes it */
            uint32_t i2, woke = (fm1_in.notes & ~prev) != 0u;
            if (sb_on && fm1_ms - sb_t0 >= SB_MS) {     /* the shutter: one step every 40 ms; the backlight goes out when it has shut */
                sb_t0 = fm1_ms;
                ui_standby_step(++sb_i);
                if (sb_i >= SB_STEPS) { sb_on = 0; screen_backlight(0); }
            }
            midi_poll(0);                       /* (a message that comes in is a touch; the clock is not) */
            woke |= midi_act != 0u;
            midi_act = touch_ext = 0;
            prev = fm1_in.notes;
            b = fm1_input_edges(&rel);
            woke |= b != 0u;
            for (i2 = 0; i2 < 7u; i2++) if (ENC_PENDING(i2)) { woke = 1; (void)link_enc_take(i2); }
            if (woke) {
                asleep = 0; gl_armed = 0; sb_on = 0; sl_last = fm1_ms;
                all_off();                      /* (a note that came by MIDI stops with the waking) */
                screen_backlight(1);
                ui_head();
                status_drawn = ~0u; clear = redraw = 1;
                (void)dm_touch(&demo, fm1_ms);
                continue;
            }
            (void)dm_touch(&demo, fm1_ms);
            if (dirty && quiet() && fm1_ms - t_change > 500u) { set_check(); settings_save(&set, sizeof set); dirty = 0; }   /* (switched off from here: it is saved) */
            continue;
        }

        keys = fm1_in.notes;                    /* bit k: key k (0 = F3 .. 26 = G5) */
        down = keys & ~prev;
        up = prev & ~keys;
        prev = keys;
#if !BOARD_SMK37
        kvel = 100;
        if (down) {                             /* the FM-1's keys feel no velocity: how soon they follow the last is the touch (DYNAMICS) */
            kvel = ts_speed_vel(fm1_ms - ts_last_down, set.touch.dyn);
            ts_last_down = fm1_ms;
        }
#endif
        for (k = 0; k < 27u; k++) {             /* (a key stops the note it started) */
#if BOARD_SMK37
            uint32_t vel = fm1_in.key_vel[SMK_KEY_F3 + k];   /* the SMK's keys feel the velocity */
#else
            uint32_t vel = kvel;
#endif
            if (down >> k & 1u) { held[k] = (uint8_t)(PAGE_NOTE0 + k); key_note(1, held[k], vel); }
            if (up >> k & 1u) key_note(0, held[k], 0);
        }
#if BOARD_SMK37
        while ((e = smk_extkey_take()) >= 0) {  /* the keys left and right of the FM-1's 27: key << 8 | velocity */
            uint32_t key = (uint32_t)e >> 8, vel = (uint32_t)e & 0x7Fu;
            touch_ext = 1;
            int32_t n = (int32_t)PAGE_NOTE0 + (int32_t)key - (int32_t)SMK_KEY_F3;
            if (key >= FM1_NKEY || n < 0 || n > 127) continue;
            if (vel) { ext_note[key] = (uint8_t)n; key_note(1, ext_note[key], vel); }
            else if (ext_note[key]) { key_note(0, ext_note[key], 0); ext_note[key] = 0; }
        }
        while ((e = smk_pad_take()) >= 0) {     /* a pad: hardware pad << 8 | velocity (0 = let go) */
            uint32_t pad = ((uint32_t)e >> 8) & 15u, vel = (uint32_t)e & 0x7Fu;
            touch_ext = 1;
            uint32_t w = pad < 8u ? pad + 8u : pad - 8u;   /* bottom row = white keys 1-8, top row 9-16 */
            if (vel) { pad_note[pad] = (uint8_t)(PAGE_NOTE0 + WHITE[w]); key_note(1, pad_note[pad], vel); }
            else if (pad_note[pad]) { key_note(0, pad_note[pad], 0); pad_note[pad] = 0; }
        }
#endif

        b = fm1_input_edges(&rel);              /* buttons pressed since the last call (bit = button id) */
        {                                       /* exhibition mode: a touch of any kind stops it, and that touch only wakes the FM-1 (keys sound as always) */
            uint32_t i2, touched = (keys | fm1_in.buttons | b | rel | midi_act | touch_ext) != 0u;
            for (i2 = 0; i2 < 7u; i2++) if (ENC_PENDING(i2)) touched = 1;
            midi_act = touch_ext = 0;
            if (touched) sl_last = fm1_ms;
            if (touched && splash_on) { splash_on = 0; ui_head(); status_drawn = ~0u; clear = redraw = 1; }   /* (a touch ends the start-up screen, and acts as usual) */
            if (touched && dm_touch(&demo, fm1_ms)) {
                pb_stop(0);                     /* (what rings fades out on its own) */
                if (demo_shown) { ui_page = demo_page; ui_tone_view = demo_view; demo_shown = 0; clear = redraw = 1; }
                notice("STOPPED");
                b = rel = 0;
                for (i2 = 0; i2 < 7u; i2++) (void)link_enc_take(i2);
            }
        }
        link_buttons(b, rel);                   /* (VIBE LINK ON: they go out as well) */
        link_master();

        es0 = link_enc_take(ENC_SELECT);        /* SELECT is read here: held with HOME it walks the pages (the picker), else the page has it */
        chord_sel = (ui_page == PG_TONE || ui_page == PG_MAP || ui_page == PG_KEYS || (ui_page == PG_MAKE && set.way == WAY_CORRECTION)) && !pick_on;   /* (3.2.1: on Correction SEL held takes the cuts back, so a tap acts on release) */
        ch_step(&ch, &co, fm1_in.buttons, b, rel, keys, down, es0, chord_sel, fm1_ms);
        sel_tap = chord_sel ? (co.ev & CH_SEL_TAP) != 0u : (b >> BTN_SEL & 1u);
        if (co.ev & CH_PICK_STEP) {
            if (!pick_on) {
                uint32_t n;
                pick_on = 1; pick_i = 0;
                for (n = 0; n < CH_PAGES; n++) if (PICK_PAGE[n] == ui_page) pick_i = n;
            }
            pick_i = ch_pick_wrap(pick_i, co.pick); pick_dirty = 1; es0 = 0;
        }
        if (co.ev & CH_PICK_COMMIT) {
            if (PICK_PAGE[pick_i % CH_PAGES] == PG_HELP && ui_page != PG_HELP) ui_help_for = (uint8_t)(ui_help_id() + 1u);   /* (HELP opens on this page's controls) */
            pick_on = 0; ui_page = PICK_PAGE[pick_i % CH_PAGES]; ui_lab_scroll = 0; ui_help_scroll = 0; clear = redraw = 1;
        }

        {                                       /* FX: let go quickly = the FX page; held 0.7 s = reset this page (once, while held) */
            fx_short = fx_long = 0;
            if (b & (1u << BTN_FX)) { fx_t0 = fm1_ms; fx_armed = 1; }
            if (fx_armed && (fm1_in.buttons >> BTN_FX & 1u) && fm1_ms - fx_t0 >= 700u) { fx_armed = 0; fx_long = 1; }
            if (rel & (1u << BTN_FX)) { if (fx_armed) fx_short = 1; fx_armed = 0; }
        }
        {                                       /* ARP: let go quickly = its job on this page; held 0.7 s = the ARP, STEPS, SHAPE and KEEP pages (and back) */
            ar_short = ar_long = 0;
            if (b & (1u << BTN_ARP)) { ar_t0 = fm1_ms; ar_armed = 1; }
            if (ar_armed && (fm1_in.buttons >> BTN_ARP & 1u) && fm1_ms - ar_t0 >= 700u) { ar_armed = 0; ar_long = 1; }
            if (rel & (1u << BTN_ARP)) { if (ar_armed) ar_short = 1; ar_armed = 0; }
        }
        {                                       /* GLO: let go quickly = GLOBAL; held 0.7 s = the standby */
            gl_short = gl_long = 0;
            if (b & (1u << BTN_GLO)) { gl_t0 = fm1_ms; gl_armed = 1; }
            if (gl_armed && (fm1_in.buttons >> BTN_GLO & 1u) && fm1_ms - gl_t0 >= 700u) { gl_armed = 0; gl_long = 1; }
            if (rel & (1u << BTN_GLO)) { if (gl_armed) gl_short = 1; gl_armed = 0; }
        }

        /* the bank of keys (on GLOBAL, OCT- and OCT+ are the screen's sleep: below) */
        if (ui_page == PG_GLOBAL) {}
        else if (set.voice.mode) {                   /* FREE: OCT- and OCT+ are octaves of the one ring (both together: the middle) */
            if (co.ev & CH_BANK_HOME) { if (set.voice.oct != 3u) chg |= 4u; set.voice.oct = 3; }
            else {
                if (b & (1u << BTN_OCT_DOWN) && set.voice.oct > 0u) { set.voice.oct--; chg |= 4u; }
                if (b & (1u << BTN_OCT_UP) && set.voice.oct < 6u) { set.voice.oct++; chg |= 4u; }
            }
        } else if (co.ev & CH_BANK_HOME) { if (set.bank) chg |= 2u; set.bank = 0; }   /* (both together: the first bank) */
        else {
            if (b & (1u << BTN_OCT_DOWN) && set.bank > 0u) { set.bank--; chg = 2; }
            if (b & (1u << BTN_OCT_UP) && (uint32_t)set.bank + 1u < banks()) { set.bank++; chg = 2; }
        }
        if (co.ev & CH_PANIC) { BACKUP_STOP(); notice("SILENCE"); }            /* (the lowest and the highest key together) */

        /* the pages */
        if (co.ev & CH_HOME_TAP) { ui_page = ui_home_next(ui_page); clear = redraw = 1; }   /* (again: the pitch map, the keyboard; a tap acts when HOME is let go) */
        if (b & (1u << BTN_SAVE)) { ui_page = PG_LABEL; ui_lab_scroll = 0; clear = redraw = 1; }
        if (co.ev & CH_EDIT_TAP) { if (ui_page == PG_TONE) ui_tone_view = (ui_tone_view + 1u) % TONE_VIEWS; ui_page = PG_TONE; clear = redraw = 1; }   /* (again: the next view) */
        if (co.ev & CH_EDIT_LONG) {             /* held: the scope at once, and back to the bars */
            if (ui_page == PG_TONE && ui_tone_view == 5u) ui_tone_view = 0; else { ui_page = PG_TONE; ui_tone_view = 5u; }
            clear = redraw = 1;
        }
        if (co.ev & CH_SEQ_TAP) { ui_page = ui_seq_next(ui_page); clear = redraw = 1; }   /* (again: the tracks, then the lanes) */
        if (co.ev & CH_SEQ_LONG) { ui_page = ui_page == PG_LANES ? PG_EXHIB : PG_LANES; clear = redraw = 1; }   /* held: the lanes at once, and back */
        if (fx_short) {                         /* the FX page, and back to where it was left */
            if (ui_page == PG_FX) ui_page = ui_fx_back % PGS;
            else { ui_fx_back = ui_page; ui_page = PG_FX; }
            clear = redraw = 1;
        }
        if (co.ev & CH_LFO_TAP) {               /* the VOICE page; again the LFO, TOUCH, SCULPT and HANDS pages; again back to where it was left */
            if (ui_page == PG_VOICE) ui_page = PG_LFO;
            else if (ui_page == PG_LFO) ui_page = PG_TOUCH;
            else if (ui_page == PG_TOUCH) ui_page = PG_SCULPT;
            else if (ui_page == PG_SCULPT) ui_page = PG_HANDS;
            else if (ui_page == PG_HANDS) ui_page = ui_vc_back % PGS;
            else { ui_vc_back = ui_page; ui_page = PG_VOICE; }
            clear = redraw = 1;
        }
        if (ar_long && ui_page == PG_GLOBAL && ui_gl2) {   /* held on the personal settings: all five back as they came (STAY auto, WAVES normal, LOOK teal, NOTICE normal, NATURAL full) */
            set.pool = 0;
            set.made &= (uint8_t)~0x30u; nat_apply();
            ui_head(); status_drawn = ~0u; dirty = 1; t_change = fm1_ms; clear = redraw = 1;
            notice("SETTINGS RESET");
        } else if (ar_long) {                   /* held: the arpeggio page; again the steps, the shape, the keep; again back to where it was left */
            if (ui_page == PG_ARP) ui_page = PG_STEPS;
            else if (ui_page == PG_STEPS) ui_page = PG_SHAPE;
            else if (ui_page == PG_SHAPE) ui_page = PG_KEEP;
            else if (ui_page == PG_KEEP) ui_page = ui_ar_back % PGS;
            else { ui_ar_back = ui_page; ui_page = PG_ARP; }
            clear = redraw = 1;
        }
        if (co.ev & CH_LFO_LONG) {                  /* held: the help cards, first this page's controls (4.0) */
            if (ui_page != PG_HELP) ui_help_for = (uint8_t)(ui_help_id() + 1u);
            ui_page = ui_page == PG_HELP ? PG_MAKE : PG_HELP; ui_help_scroll = 0; clear = redraw = 1;
        }
        if (gl_short) { ui_page = ui_page == PG_GLOBAL ? PG_MAKE : PG_GLOBAL; clear = redraw = 1; }
        if (gl_long) {                          /* held: the standby (the sound and the clock stop, the lights and the screen go out) */
            BACKUP_STOP();
            leds_out();
            sb_on = 1; sb_i = 0; sb_t0 = fm1_ms - SB_MS;       /* (the screen shuts like a shutter, then the standby page: below) */
            asleep = 1;
            prev = fm1_in.notes;
            continue;
        }

        /* the way: PRESETS */
        if ((e = link_enc_take(ENC_PRESETS)) != 0) {
            int32_t w = (int32_t)set.way + e;
            way_pick((uint32_t)(w < 0 ? 0 : w > 3 ? 3 : w));
            if (ui_page == PG_GLOBAL) ui_page = PG_MAKE;
            chg = 1; clear = redraw = 1;
        }

        if (ui_page == PG_GLOBAL) {             /* GLOBAL: the template's page */
            int32_t c;
            uint32_t g = 0;
            if (ar_short) { ui_gl2 = (uint8_t)((ui_gl2 + 1u) % 3u); clear = redraw = 1; }     /* ARP: the second card, the personal settings (3.7), the third, NATURAL (4.0), and back */
            if (b & (1u << BTN_PLAY)) clock_toggle();
            if (fx_long && !ui_gl2) {                                                         /* FX held: everything back to basic, a new selection at once (4.0) */
                if (pb_on || trk_on) (void)play_stop();
                app_basic();
                recompute(); bank_clamp(); fx_publish(&set.fx); vc_publish(&set.voice); trk_apply(); rr_apply();
                chg |= 5u; clear = redraw = 1;
                notice("BACK TO BASIC");
            }
            if (ui_gl2 == 2u) {                                                               /* the third card (4.0): K1 NATURAL, off, light or full; nothing else acts while it shows */
                if ((e = link_enc_take(ENC_KNOB1)) != 0) g |= nat_turn(e);
                (void)link_enc_take(ENC_KNOB2); (void)link_enc_take(ENC_KNOB3); (void)link_enc_take(ENC_KNOB4);
                (void)link_enc_take(ENC_ALGORITHM);
                if (fx_long) {                                                                /* FX held: the bells back to their original sound (4.1) */
                    app_original_bells();
                    fx_publish(&set.fx); vc_publish(&set.voice);
                    chg |= 4u; g = 1;
                    notice("ORIGINAL BELLS");
                }
                if (g) { dirty = 1; t_change = fm1_ms; redraw = 1; }
            } else if (ui_gl2) {                                                              /* K1 STAY, K2 WAVES, K3 LOOK, K4 NOTICE; nothing else acts while it shows */
                if ((e = link_enc_take(ENC_KNOB1)) != 0) g |= pl_turn(0u, e);
                if ((e = link_enc_take(ENC_KNOB2)) != 0) g |= pl_turn(2u, e);
                if ((e = link_enc_take(ENC_KNOB3)) != 0) { c = (int32_t)PL_LOOK(set.pool) + e; c = c < 0 ? 0 : c > 2 ? 2 : c; if ((uint32_t)c != PL_LOOK(set.pool)) { set.pool = (uint8_t)((set.pool & ~0x30u) | (uint32_t)c << 4); g = 1; ui_head(); status_drawn = ~0u; clear = 1; } }          /* (a new look: the header and the page are drawn again in its colours) */
                if ((e = link_enc_take(ENC_KNOB4)) != 0) { uint32_t nl = e > 0; if (nl != PL_NOTICE(set.pool)) { set.pool = (uint8_t)((set.pool & ~0x40u) | nl << 6); g = 1; } }
                (void)link_enc_take(ENC_ALGORITHM);
                if (g) { dirty = 1; t_change = fm1_ms; redraw = 1; }
            } else {
            if ((e = link_enc_take(ENC_KNOB1)) != 0) { c = (int32_t)set.ch + e; set.ch = (uint8_t)(c < 0 ? 0 : c > 16 ? 16 : c); g = 1; }
            if ((e = link_enc_take(ENC_KNOB2)) != 0) { set.sync_int = e > 0; clock_set_sync(set.sync_int); g = 1; }
            if ((e = link_enc_take(ENC_KNOB3)) != 0) { c = (int32_t)set.tempo + e; set.tempo = (uint8_t)(c < 40 ? 40 : c > 240 ? 240 : c); clk_tempo = set.tempo; g = 1; }
            if ((e = link_enc_take(ENC_KNOB4)) != 0) { set.click = e > 0; click_on = set.click; g = 1; }
            if (b & (1u << BTN_REC)) { clock_tap(); set.tempo = (uint8_t)clk_tempo; g = 1; }
            if (b & (1u << BTN_SEL)) { link_set(link_mode + 1u); set.link = link_mode; g = 1; }
            if (b & (1u << BTN_ENV)) { set.demo ^= 1u; g = 1; notice(set.demo ? "EXHIBITION ON" : "EXHIBITION OFF"); }
            if ((e = link_enc_take(ENC_ALGORITHM)) != 0) { c = (int32_t)set.level + e; set.level = (uint8_t)(c < 0 ? 0 : c > 11 ? 11 : c); level_apply(); g = 1; }   /* the software level: ALGORITHM, here only */
            (void)link_enc_take(ENC_SELECT);
            if (es0 && set_pick(&set.start, es0, SET_STARTS)) g = 1;                          /* SELECT: the page it opens on (3.2.2) */
            if (b & (1u << BTN_OCT_DOWN) && set_pick(&set.sleep, -1, SET_SLEEPS)) g = 1;      /* OCT- and OCT+: how long the quiet lasts before the screen sleeps */
            if (b & (1u << BTN_OCT_UP) && set_pick(&set.sleep, 1, SET_SLEEPS)) g = 1;
            if (g) { dirty = 1; t_change = fm1_ms; redraw = 1; status_drawn = ~0u; }
            if (link_mode == 2u) { all_off(); continue; }
            }
        } else {
            int32_t es = es0, ea = link_enc_take(ENC_ALGORITHM);
            ui_gl2 = 0;                         /* (GLOBAL always opens on its first card) */
            int32_t k1 = link_enc_take(ENC_KNOB1), k2 = link_enc_take(ENC_KNOB2), k3 = link_enc_take(ENC_KNOB3), k4 = link_enc_take(ENC_KNOB4);

            /* K3 is the brightness (the filter's cutoff) on every page where it has no job of its own; the level lives on GLOBAL, and the
             * panel's MASTER knob is the volume. From fully open (the filter off), turning it down closes the low-pass; turning it up
             * does nothing there. */
            if (k3 && !k3_own(ui_page)) {
                static char k3t[24];
                lb_t kb;
                if (!set.voice.ftype && k3 < 0) { set.voice.ftype = 1; set.voice.cut = 31; }
                if (set.voice.ftype && vc_adjust(&set.voice, VCR_CUT, k3)) { vc_publish(&set.voice); chg |= 4u; redraw = 1; }
                lb_start(&kb, k3t, sizeof k3t);  /* (it says what it did, so a turn is never silent: where the filter is open, up changes nothing) */
                lb_s(&kb, "BRIGHTNESS "); lb_u(&kb, set.voice.ftype ? 1u + (uint32_t)set.voice.cut * 99u / 31u : 100u); lb_c(&kb, '%');
                notice(k3t);
            }

            if ((co.ev & CH_SEL_KEY) && ui_page != PG_MAKE) {   /* SEL held, a key: the cursor goes to that key's ring (the key sounds as well) */
                if (ui_page == PG_KEYS) ui_key_i = (uint32_t)co.key;
                else if (list.n) { uint32_t mi = (uint32_t)set.bank * BANK_KEYS + (uint32_t)co.key; ui_tone_i = mi < list.n ? mi : list.n - 1u; }
                redraw = 1;
            }
            if ((co.ev & CH_SEL_LONG) && ui_page == PG_MAKE) {   /* SEL held on Correction: every cut taken back */
                if (mk_uncut()) { recompute(); chg |= 1u; redraw = 1; notice("CUTS TAKEN BACK"); }
                else notice("NO CUTS TO TAKE BACK");
            } else if (co.ev & CH_SEL_LONG) {   /* SEL held: pin the ring under the cursor, or let it go */
                const sp_mem *pq = ui_page == PG_KEYS ? lt_key_mem(ui_key_i, 0) : list.n ? &list.m[ui_tone_i % list.n] : 0;
                if (pq) { ui_pin = ui_pin == pq->ring ? 0xFFu : pq->ring; notice(ui_pin == 0xFFu ? "UNPINNED" : "PINNED"); redraw = 1; }
            }

            if (ui_page == PG_MAKE) {
                int chd = 0;
                if (es) chd |= mk_select(es);
                if (ea) chd |= mk_algo(ea);
                if (k1) chd |= mk_knob(0, k1);
                if (k2) chd |= mk_knob(1, k2);
                if (sel_tap) chd |= mk_sel();   /* (a tap: at once, except on Correction, where it acts on release) */
                if (fx_long) { mk_reset(); chd = 1; notice("RESET"); }
                if (es || ea) redraw = 1;
                if (chd) { recompute(); chg |= 1u; redraw = 1; }
                if (b & (1u << BTN_PLAY)) {
                    if (pb_on || trk_on) (void)play_stop();
                    else { sp_plan_set(&pb.plan, &list, set.way, set.heard); pb_start(1u); }
                }
                if (b & (1u << BTN_ENV)) {
                    if (pb_on || trk_on) (void)play_stop();
                    else { sp_plan_one(&pb.plan, &list, set.way, set.heard); pb_start(2u); }
                }
            } else if (ui_page == PG_LABEL) {
                if (es) { int32_t c = (int32_t)ui_lab_item + es; c %= (int32_t)LAB_ITEMS; ui_lab_item = (uint32_t)(c < 0 ? c + (int32_t)LAB_ITEMS : c); ui_lab_scroll = 0; clear = redraw = 1; }
                if (ea) { int32_t c = (int32_t)ui_lab_scroll + ea; ui_lab_scroll = (uint32_t)(c < 0 ? 0 : c); redraw = 1; }
                if (b & (1u << BTN_PLAY)) { if (pb_on || trk_on) (void)play_stop(); else { sp_plan_set(&pb.plan, &list, set.way, set.heard); pb_start(1u); } }
                if (b & (1u << BTN_ENV)) { if (pb_on || trk_on) (void)play_stop(); else { sp_plan_one(&pb.plan, &list, set.way, set.heard); pb_start(2u); } }
            } else if (ui_page == PG_TONE) {
                int32_t c;
                if (es) { c = (int32_t)ui_tone_i + es; ui_tone_i = (uint32_t)(c < 0 ? 0 : c); redraw = 1; }
                if (ea) { c = (int32_t)ui_tone_i + 10 * ea; ui_tone_i = (uint32_t)(c < 0 ? 0 : c); redraw = 1; }
                if (list.n && ui_tone_i >= list.n) ui_tone_i = list.n - 1u;
                if (k1) { c = (int32_t)set.heard + k1; set.heard = (uint8_t)(c < 1 ? 1 : c > (int32_t)RS_NP ? (int32_t)RS_NP : c); chg |= 4u; redraw = 1; }
                if (k2) { c = (int32_t)set.dscale + k2; set.dscale = (uint8_t)(c < 0 ? 0 : c > 4 ? 4 : c); chg |= 4u; redraw = 1; }
                if (k4) { set.damp = k4 > 0; chg |= 4u; redraw = 1; }
                if (sel_tap && list.n) {   /* strike the ring: as the keys do, released a moment later by the plan's end */
                    const sp_mem *q = &list.m[ui_tone_i];
                    rs_post(1u, (uint32_t)q->ring + 1u, 100u, q->ring, sp_ratio(q), set.heard, set.dscale, 0u, q->cut);
                }
                if (fx_long) { set.heard = RS_NP; set.dscale = 2; set.damp = 0; chg |= 4u; redraw = 1; notice("RESET"); }
                if (b & (1u << BTN_PLAY)) { if (pb_on || trk_on) (void)play_stop(); else { sp_plan_set(&pb.plan, &list, set.way, set.heard); pb_start(1u); } }
                if (b & (1u << BTN_ENV)) {
                    if (ui_tone_view == 1u) { all_off(); bw_clear(); redraw = 1; notice("BELLS CLEARED"); }  /* on the bowl picture: every bell played is forgotten (3.7): the sound stops and the pool is empty */
                    else if (ui_tone_view == 5u || ui_tone_view == 6u) { ui_sc_hold ^= 1u; redraw = 1; }       /* on the scope or the waterfall: freeze, or let it run */
                    else if (pb_on || trk_on) (void)play_stop(); else { sp_plan_one(&pb.plan, &list, set.way, set.heard); pb_start(2u); }
                }
            } else if (ui_page == PG_EXHIB) {
                if (es) { int32_t c = ((int32_t)ui_ex_sel + es) % 4; ui_ex_sel = (uint32_t)(c < 0 ? c + 4 : c); redraw = 1; }
                if (ea || k1) { int32_t c = ((int32_t)set.listen + ea + k1) % (int32_t)MODES; set.listen = (uint8_t)(c < 0 ? c + (int32_t)MODES : c); chg |= 4u; redraw = 1; }
                if (b & (1u << BTN_SEL)) {      /* play the selected way's set */
                    if (!(set.made >> (ui_ex_sel % 4u) & 1u)) notice("NOT MADE");
                    else if (pb_on || trk_on) (void)play_stop();
                    else { sp_plan_set(&pb.plan, &xl[ui_ex_sel % 4u], ui_ex_sel % 4u, set.heard); pb_start(1u); }
                }
                if (b & (1u << BTN_ENV)) {      /* edit it in the workshop */
                    if (!(set.made >> (ui_ex_sel % 4u) & 1u)) notice("NOT MADE");
                    else { ex_edit(ui_ex_sel % 4u); ui_page = PG_MAKE; clear = redraw = 1; chg |= 1u; }
                }
                if (fx_long) {                  /* clear it (FX held) */
                    if (set.made >> (ui_ex_sel % 4u) & 1u) { ex_clear(ui_ex_sel % 4u); chg |= 1u; redraw = 1; notice("CLEARED"); }
                }
                if (b & (1u << BTN_PLAY)) {     /* all four together, in the chosen mode */
                    if (pb_on || trk_on) (void)play_stop();
                    else if (made_count() < 4u) { static char gate[16]; lb_t gb; lb_start(&gb, gate, sizeof gate); lb_u(&gb, made_count()); lb_s(&gb, " OF 4"); notice(gate); }
                    else { sp_plan_listen(&pb.plan, xl, set.listen, set.heard); pb_start(3u); }
                }
            } else if (ui_page == PG_MAP || ui_page == PG_KEYS) {   /* PITCH MAP and KEYBOARD: move the cursor, strike what is under it */
                if (ui_page == PG_MAP) {
                    int32_t c;
                    if (es) { c = (int32_t)ui_tone_i + es; ui_tone_i = (uint32_t)(c < 0 ? 0 : c); redraw = 1; }
                    if (ea) { c = (int32_t)ui_tone_i + 10 * ea; ui_tone_i = (uint32_t)(c < 0 ? 0 : c); redraw = 1; }
                    if (list.n && ui_tone_i >= list.n) ui_tone_i = list.n - 1u;
                    if (sel_tap && list.n) {
                        const sp_mem *q = &list.m[ui_tone_i];
                        rs_post(1u, (uint32_t)q->ring + 1u, 100u, q->ring, sp_ratio(q), set.heard, set.dscale, 0u, q->cut);
                    }
                } else {
                    int32_t c;
                    if (es) { c = (int32_t)ui_key_i + es; ui_key_i = (uint32_t)(c < 0 ? 0 : c > 26 ? 26 : c); redraw = 1; }
                    if (ea) { c = (int32_t)ui_key_i + 9 * ea; ui_key_i = (uint32_t)(c < 0 ? 0 : c > 26 ? 26 : c); redraw = 1; }
                    if (sel_tap) {  /* the key's ring (every track's, with the keys on the tracks), struck and left to ring out */
                        for (k = 0; k < LT_TRACKS(); k++) {
                            const sp_mem *q = lt_key_mem(ui_key_i, k);
                            if (!q) continue;
                            if (set.trk_keys) rs_post(1u, TRK_TAG(k, q->ring), trk_vel(k, 100u), q->ring, sp_ratio(q), set.heard, set.dscale, 0u, q->cut);
                            else rs_post(1u, (uint32_t)q->ring + 1u, 100u, q->ring, sp_ratio(q), set.heard, set.dscale, 0u, q->cut);
                        }
                    }
                }
                if (b & (1u << BTN_PLAY)) { if (pb_on || trk_on) (void)play_stop(); else { sp_plan_set(&pb.plan, &list, set.way, set.heard); pb_start(1u); } }
                if (b & (1u << BTN_ENV)) { if (pb_on || trk_on) (void)play_stop(); else { sp_plan_one(&pb.plan, &list, set.way, set.heard); pb_start(2u); } }
            } else if (ui_page == PG_MIX || ui_page == PG_LANES) {     /* TRACKS and LANES: the four collected sets, together */
                uint32_t mc = 0, sel;
                if (es) { int32_t c = ((int32_t)ui_mix_sel + es) % (int32_t)TRACKS; ui_mix_sel = (uint32_t)(c < 0 ? c + (int32_t)TRACKS : c); redraw = 1; }
                sel = ui_mix_sel % TRACKS;
                if (ea || k1) mc |= trk_level_step(sel, ea + k1);
                if (k2) { int32_t c = (int32_t)set.trk_rate + k2; set.trk_rate = (uint8_t)(c < 0 ? 0 : c > 2 ? 2 : c); trk_apply(); mc = 1; }
                if (k4) { set.trk_keys = k4 > 0; mc = 1; }
                if (b & (1u << BTN_SEL)) { set.trk_mute ^= (uint8_t)(1u << sel); mc = 1; }
                if (b & (1u << BTN_ENV)) { set.trk_solo ^= (uint8_t)(1u << sel); mc = 1; }
                if (fx_long) { trk_reset(); mc = 1; notice("RESET"); }
                if (b & (1u << BTN_PLAY)) { if (trk_on) trk_stop(1u); else trk_start(); }
                if (mc) { bank_clamp(); chg |= 4u; redraw = 1; }
            } else if (ui_page == PG_VOICE) {   /* VOICE: SELECT the row, ALGORITHM changes it; the knobs are attack, release, cutoff, resonance */
                uint32_t moved = 0;
                if (es) { int32_t c = ((int32_t)ui_vc_row + es) % 8; ui_vc_row = (uint32_t)(c < 0 ? c + 8 : c); redraw = 1; }
                if (ea) moved |= vc_adjust(&set.voice, ui_vc_row % 8u, ea);
                if (k1) moved |= vc_adjust(&set.voice, VCR_ATT, k1);
                if (k2) moved |= vc_adjust(&set.voice, VCR_REL, k2);
                if (k3) moved |= vc_adjust(&set.voice, VCR_CUT, k3);
                if (k4) moved |= vc_adjust(&set.voice, VCR_RES, k4);
                if (b & (1u << BTN_SEL)) { set.voice.mode = set.voice.mode ? 0u : 1u; moved = 1; notice(set.voice.mode ? "FREE" : "SET"); }
                if (b & (1u << BTN_ENV)) { set.voice.sus = set.voice.sus >= 8u ? 0u : 8u; moved = 1; notice(set.voice.sus ? "HOLD" : "RINGS"); }
                if (fx_long) { vc_defaults(&set.voice); set.voice.ring_i = (uint8_t)vc_ring_near(261626u); moved = 1; notice("RESET"); }
                if (b & (1u << BTN_PLAY)) { if (pb_on || trk_on) (void)play_stop(); else { sp_plan_set(&pb.plan, &list, set.way, set.heard); pb_start(1u); } }
                if (moved) { vc_publish(&set.voice); chg |= 4u; redraw = 1; }
            } else if (ui_page == PG_LFO) {     /* LFO: SELECT the row, ALGORITHM changes it; the knobs are each LFO's rate and depth */
                uint32_t moved = 0, sel = ui_lf_row % 8u, n = sel >> 2;
                if (es) { int32_t c = ((int32_t)ui_lf_row + es) % 8; ui_lf_row = (uint32_t)(c < 0 ? c + 8 : c); redraw = 1; sel = ui_lf_row % 8u; n = sel >> 2; }
                if (ea) moved |= vc_adjust(&set.voice, VCR_RATE1 + sel, ea);
                if (k1) moved |= vc_adjust(&set.voice, VCR_RATE1, k1);
                if (k2) moved |= vc_adjust(&set.voice, VCR_DEPTH1, k2);
                if (k3) moved |= vc_adjust(&set.voice, VCR_RATE2, k3);
                if (k4) moved |= vc_adjust(&set.voice, VCR_DEPTH2, k4);
                if (b & (1u << BTN_SEL)) {      /* where this LFO goes: nowhere, the level, the cutoff, (the pitch), the sweep */
                    if (set.voice.dest[n] >= 4u) set.voice.dest[n] = 0; else (void)vc_adjust(&set.voice, VCR_DEST1 + 4u * n, 1);
                    moved = 1;
                    notice(set.voice.dest[n] ? LF_DEST_TXT[set.voice.dest[n] % 5u] : "NOWHERE");
                }
                if (b & (1u << BTN_ENV)) { set.voice.shape[n] = (uint8_t)((set.voice.shape[n] + 1u) % 5u); moved = 1; }
                if (fx_long) {
                    vc_t d;
                    vc_defaults(&d);
                    for (n = 0; n < 2u; n++) { set.voice.rate[n] = d.rate[n]; set.voice.depth[n] = d.depth[n]; set.voice.shape[n] = d.shape[n]; set.voice.dest[n] = d.dest[n]; }
                    moved = 1; notice("RESET");
                }
                if (b & (1u << BTN_PLAY)) { if (pb_on || trk_on) (void)play_stop(); else { sp_plan_set(&pb.plan, &list, set.way, set.heard); pb_start(1u); } }
                if (moved) { vc_publish(&set.voice); chg |= 4u; redraw = 1; }
            } else if (ui_page == PG_TOUCH) {   /* TOUCH: SELECT the row, ALGORITHM changes it; the knobs are the four rows */
                uint32_t moved = 0;
                if (es) { int32_t c = ((int32_t)ui_ts_row + es) % 4; ui_ts_row = (uint32_t)(c < 0 ? c + 4 : c); redraw = 1; }
                if (ea) moved |= ts_adjust(&set.touch, ui_ts_row % 4u, ea);
                if (k1) moved |= ts_adjust(&set.touch, TSR_DYN, k1);
                if (k2) moved |= ts_adjust(&set.touch, TSR_HARD, k2);
                if (k3) moved |= ts_adjust(&set.touch, TSR_BLOOM, k3);
                if (k4) moved |= ts_adjust(&set.touch, TSR_LIFE, k4);
                if (b & (1u << BTN_SEL)) {      /* struck: a mallet that feels the speed of the hand */
                    set.touch.dyn = 4; set.touch.hard = 4; set.touch.bloom = 0; set.touch.life = 3; moved = 1; notice("STRUCK");
                }
                if (b & (1u << BTN_ENV)) {      /* bowed: a held key, the partials coming in one by one */
                    set.touch.dyn = 0; set.touch.hard = 0; set.touch.bloom = 5; set.touch.life = 2; set.voice.sus = 8; set.voice.att = 3; moved = 1; notice("BOWED");
                }
                if (fx_long) { set.touch.dyn = set.touch.hard = set.touch.bloom = set.touch.life = 0; moved = 1; notice("RESET"); }
                if (b & (1u << BTN_PLAY)) { if (pb_on || trk_on) (void)play_stop(); else { sp_plan_set(&pb.plan, &list, set.way, set.heard); pb_start(1u); } }
                if (moved) { vc_publish(&set.voice); chg |= 4u; redraw = 1; }
            } else if (ui_page == PG_HANDS) {   /* HANDS: SELECT the row, ALGORITHM changes it; the knobs: hold, chord, glide, keys */
                uint32_t moved = 0, was = set.hands.hold;
                if (es) { int32_t c = ((int32_t)ui_hd_row + es) % (int32_t)HD_ROWS; ui_hd_row = (uint32_t)(c < 0 ? c + (int32_t)HD_ROWS : c); redraw = 1; }
                if (ea) moved |= hd_adjust(&set.hands, ui_hd_row % HD_ROWS, ea);
                if (k1) moved |= hd_adjust(&set.hands, HDR_HOLD, k1);
                if (k2) moved |= hd_adjust(&set.hands, HDR_CHORD, k2);
                if (k3) moved |= hd_adjust(&set.hands, HDR_GLIDE, k3);
                if (k4) moved |= hd_adjust(&set.hands, HDR_KEYS, k4);
                if (b & (1u << BTN_SEL)) { set.hands.hold ^= 1u; moved = 1; notice(set.hands.hold ? "HOLD" : "FREE HANDS"); }
                if (b & (1u << BTN_ENV)) { let_go(); redraw = 1; notice("LET GO"); }   /* every kept note */
                if (fx_long) { hd_defaults(&set.hands); moved = 1; notice("RESET"); }
                if (b & (1u << BTN_PLAY)) { if (pb_on || trk_on) (void)play_stop(); else { sp_plan_set(&pb.plan, &list, set.way, set.heard); pb_start(1u); } }
                if (was && !set.hands.hold) let_go();      /* (HOLD turned off lets what it kept go) */
                if (moved) { chg |= 4u; redraw = 1; }
            } else if (ui_page == PG_ARP) {     /* ARP: SELECT the row, ALGORITHM changes it; the knobs: pattern, rate, range, gate */
                uint32_t moved = 0, was = set.hands.hold;
                if (es) { int32_t c = ((int32_t)ui_ar_row + es) % (int32_t)RH_ROWS; ui_ar_row = (uint32_t)(c < 0 ? c + (int32_t)RH_ROWS : c); redraw = 1; }
                if (ea) moved |= rh_adjust(&set.rhythm, ui_ar_row % RH_ROWS, ea);
                if (k1) moved |= rh_adjust(&set.rhythm, RHR_PAT, k1);
                if (k2) moved |= rh_adjust(&set.rhythm, RHR_RATE, k2);
                if (k3) moved |= rh_adjust(&set.rhythm, RHR_RANGE, k3);
                if (k4) moved |= rh_adjust(&set.rhythm, RHR_GATE, k4);
                if (b & (1u << BTN_SEL)) { set.rhythm.swing = (uint8_t)((set.rhythm.swing + 1u) % 5u); moved = 1; notice(set.rhythm.swing ? "SWING" : "STRAIGHT"); }
                if (b & (1u << BTN_ENV)) { set.hands.hold ^= 1u; moved = 1; notice(set.hands.hold ? "HOLD" : "FREE HANDS"); }   /* HOLD: the arpeggio plays on its own */
                if (fx_long) { set.rhythm.pat = 0; set.rhythm.rate = 1; set.rhythm.range = 1; set.rhythm.gate = 0; set.rhythm.swing = 0; moved = 1; notice("RESET"); }
                if (b & (1u << BTN_PLAY)) { if (pb_on || trk_on) (void)play_stop(); else { sp_plan_set(&pb.plan, &list, set.way, set.heard); pb_start(1u); } }
                if (was && !set.hands.hold) let_go();
                if (moved) { chg |= 4u; redraw = 1; }
            } else if (ui_page == PG_STEPS) {   /* STEPS: SELECT the step, ALGORITHM its place; the knobs: length, rate, gate, swing */
                uint32_t moved = 0;
                if (es) { rr_cur = (uint32_t)((int32_t)rr_cur + es) & 15u; redraw = 1; }
                if (ea) moved |= rh_step_adjust(&set.rhythm, rr_cur, ea);
                if (k1) moved |= rh_len_adjust(&set.rhythm, k1);
                if (k2) moved |= rh_adjust(&set.rhythm, RHR_RATE, k2);
                if (k3) moved |= rh_adjust(&set.rhythm, RHR_GATE, k3);
                if (k4) moved |= rh_adjust(&set.rhythm, RHR_SWING, k4);
                if (b & (1u << BTN_SEL)) { rh_step_accent(&set.rhythm, rr_cur); moved = 1; }
                if (b & (1u << BTN_ENV)) { rh_step_rest(&set.rhythm, rr_cur); moved = 1; }
                if (b & (1u << BTN_REC)) { rr_write ^= 1u; redraw = 1; notice(rr_write ? "WRITE ON" : "WRITE OFF"); }   /* the keys write the steps */
                if (fx_long) { rh_pattern_default(&set.rhythm); moved = 1; notice("RESET"); }
                if (b & (1u << BTN_PLAY)) { set.rhythm.mode = set.rhythm.mode == RH_STEPS ? RH_OFF : RH_STEPS; moved = 1; notice(set.rhythm.mode == RH_STEPS ? "RUN" : "STOP"); }
                if (moved) { chg |= 4u; redraw = 1; }
            } else if (ui_page == PG_SHAPE) {   /* SHAPE: SELECT the step, ALGORITHM its chance; the knobs: Euclid hits, spin, the roll's strikes, the accent every n */
                uint32_t moved = 0;
                if (es) { rr_cur = (uint32_t)((int32_t)rr_cur + es) & 15u; redraw = 1; }
                if (ea) moved |= rx_chance_adjust(&set.rx, rr_cur, ea);
                if (k1) moved |= rx_adjust(&set.rx, RXR_HITS, k1);
                if (k2) moved |= rx_adjust(&set.rx, RXR_SPIN, k2);
                if (k3) moved |= rx_adjust(&set.rx, RXR_ROLL, k3);
                if (k4) moved |= rx_adjust(&set.rx, RXR_EVERY, k4);
                if (b & (1u << BTN_SEL)) { rx_roll_toggle(&set.rx, rr_cur); moved = 1; notice(rx_rolls_step(&set.rx, rr_cur) ? "ROLLS" : "NO ROLL"); }
                if (fx_long) { rx_defaults(&set.rx); moved = 1; notice("RESET"); }
                if (b & (1u << BTN_PLAY)) { set.rhythm.mode = set.rhythm.mode == RH_STEPS ? RH_OFF : RH_STEPS; moved = 1; notice(set.rhythm.mode == RH_STEPS ? "RUN" : "STOP"); }
                if (moved) { chg |= 4u; redraw = 1; }
            } else if (ui_page == PG_KEEP) {    /* KEEP: REC takes, again overdubs; PLAY loops; SELECT the slot, K1 the level; ARP undoes, FX held clears, SEL loads the slot, ENV saves into it */
                static char kn[24];
                lb_t kb;
                if (kp_conf && fm1_ms - kp_conf_t > 3000u) kp_conf = 0;
                if (es) { kp_sel = (uint8_t)((uint32_t)((int32_t)kp_sel + es) & 7u); kp_conf = 0; redraw = 1; }
                if (k1 && kp_level_adjust(k1)) redraw = 1;
                if (b & (1u << BTN_REC)) { kp_rec_press(fm1_ms); kp_conf = 0; redraw = 1; if (kp.st == KP_ARM) notice("PLAY A KEY"); }
                if (b & (1u << BTN_PLAY)) { if (!kp_play_press(fm1_ms)) notice("NOTHING KEPT"); redraw = 1; }
                if (fx_long) { kp_clear(); kp_pend = 0; kp_conf = 0; redraw = 1; notice("CLEARED"); }
                if (b & (1u << BTN_SEL)) {      /* load the chosen slot: it is the take, stopped (a take not kept yet asks first) */
                    uint32_t sl = kp_sel & 7u;
                    if (kp_busy()) (void)kp_play_press(fm1_ms);
                    if (kp.dirty && kp_take.h.n && kp_conf != 2u) { kp_conf = 2; kp_conf_t = fm1_ms; notice("SEL AGAIN TO REPLACE"); }
                    else {
                        kp_conf = 0;
                        lb_start(&kb, kn, sizeof kn);
                        if (kp_load(slot_load, sl)) { lb_s(&kb, "LOADED "); lb_u(&kb, sl + 1u); }
                        else { lb_s(&kb, "SLOT "); lb_u(&kb, sl + 1u); lb_s(&kb, " IS EMPTY"); }
                        notice(kn);
                    }
                    redraw = 1;
                }
                if (b & (1u << BTN_ENV)) {      /* save the take into the chosen slot, once the sound has died away (a slot that holds one asks first) */
                    uint32_t sl = kp_sel & 7u;
                    if (kp_busy() && (kp_take.h.n || kp.st == KP_REC)) (void)kp_play_press(fm1_ms);
                    if (!(kp_known >> sl & 1u)) (void)kp_scan(slot_load, sl);
                    if (!kp_take.h.n || !kp_take.h.len) notice("NOTHING KEPT");
                    else if (clk_run || pb_on || trk_on) notice("STOP PLAYING FIRST");
                    else if (kp_info[sl].n && kp_conf != 1u) { kp_conf = 1; kp_conf_t = fm1_ms; notice("ENV AGAIN TO REPLACE"); }
                    else { kp_pend = (uint8_t)(sl + 1u); kp_pend_t = fm1_ms; kp_conf = 0; notice("SAVES WHEN QUIET"); }
                    redraw = 1;
                }
            } else if (ui_page == PG_SCULPT) {  /* SCULPT: SELECT the drawbar, ALGORITHM moves it; the knobs: slope, where the light stands, how hard, how wide */
                uint32_t moved = 0;
                if (es) { int32_t c = ((int32_t)ui_sc_bar + es) % 8; ui_sc_bar = (uint32_t)(c < 0 ? c + 8 : c); redraw = 1; }
                if (ea) moved |= ts_adjust(&set.touch, TSR_BAR0 + ui_sc_bar % 8u, ea);
                if (k1) moved |= ts_adjust(&set.touch, TSR_SLOPE, k1);
                if (k2) moved |= ts_adjust(&set.touch, TSR_SWPOS, k2);
                if (k3) moved |= ts_adjust(&set.touch, TSR_SWDEP, k3);
                if (k4) moved |= ts_adjust(&set.touch, TSR_SWWID, k4);
                if (b & (1u << BTN_SEL)) {      /* mute this drawbar, or bring it back */
                    uint8_t *bar = &set.touch.bar[ui_sc_bar % 8u];
                    *bar = *bar ? 0u : 8u; moved = 1; notice(*bar ? "BACK" : "MUTED");
                }
                if (b & (1u << BTN_ENV)) {      /* alone: every other drawbar muted; again, all back */
                    uint32_t i, others = 0, me = ui_sc_bar % 8u;
                    for (i = 0; i < 8u; i++) if (i != me && set.touch.bar[i]) others = 1;
                    for (i = 0; i < 8u; i++) set.touch.bar[i] = (uint8_t)(!others || i == me ? 8u : 0u);
                    moved = 1; notice(others ? "ALONE" : "ALL");
                }
                if (fx_long) { ts_t d; ts_defaults(&d); d.dyn = set.touch.dyn; d.hard = set.touch.hard; d.bloom = set.touch.bloom; d.life = set.touch.life; set.touch = d; moved = 1; notice("RESET"); }
                if (b & (1u << BTN_PLAY)) { if (pb_on || trk_on) (void)play_stop(); else { sp_plan_set(&pb.plan, &list, set.way, set.heard); pb_start(1u); } }
                if (moved) { chg |= 4u; redraw = 1; }
            } else if (ui_page == PG_FX) {      /* FX: boundary, drive, echo, room */
                uint32_t moved = 0;
                if (es) { int32_t c = ((int32_t)ui_fx_row + es) % (int32_t)FX_ROWS; ui_fx_row = (uint32_t)(c < 0 ? c + (int32_t)FX_ROWS : c); redraw = 1; }
                if (ea) moved |= fx_adjust(&set.fx, ui_fx_row % FX_ROWS, ea);
                if (k1) moved |= fx_adjust(&set.fx, FXR_PITCH, k1);
                if (k2) moved |= fx_adjust(&set.fx, FXR_DRIVE, k2);
                if (k3) moved |= fx_adjust(&set.fx, FXR_ECHO, k3);
                if (k4) moved |= fx_adjust(&set.fx, FXR_ROOM, k4);
                if (b & (1u << BTN_SEL)) { set.fx.bypass ^= 1u; moved = 1; notice(set.fx.bypass ? "BYPASSED" : "ON"); }
                if (fx_long) { fx_defaults(&set.fx); moved = 1; notice("ALL OFF"); }
                if (b & (1u << BTN_PLAY)) { if (pb_on || trk_on) (void)play_stop(); else { sp_plan_set(&pb.plan, &list, set.way, set.heard); pb_start(1u); } }
                if (moved) { fx_publish(&set.fx); chg |= 4u; redraw = 1; }
            } else {                            /* HELP */
                int32_t c = (int32_t)ui_help_scroll + ea + es;
                ui_help_scroll = (uint32_t)(c < 0 ? 0 : c);
                if (ea || es) clear = redraw = 1;     /* (the next card is not the same size: the page is wiped first) */
            }
            if (ar_short) {
                if (ui_page == PG_ARP) {        /* the arpeggio, on or off */
                    set.rhythm.mode = set.rhythm.mode == RH_ARP ? RH_OFF : RH_ARP;
                    chg |= 4u; redraw = 1; notice(set.rhythm.mode == RH_ARP ? "ARP ON" : "ARP OFF");
                } else if (ui_page == PG_KEEP) {   /* the last pass of notes goes */
                    notice(kp_undo(fm1_ms) ? "UNDONE" : "NOTHING TO UNDO");
                    redraw = 1;
                } else if (ui_page == PG_STEPS || ui_page == PG_SHAPE) {   /* the dice: a new pattern */
                    rh_dice(&set.rhythm, &rr_rng);
                    chg |= 4u; redraw = 1; notice("DICE");
                } else {                        /* hear what the set left out */
                    uint32_t was = set.left_out;
                    set.left_out ^= 1u; set.bank = 0; recompute();   /* (recompute turns it back off when nothing was left out) */
                    notice(set.left_out ? "LEFT OUT" : was ? "KEPT" : "NOTHING LEFT OUT");
                    chg |= 1u; clear = redraw = 1;
                }
            }
            if ((b & (1u << BTN_REC)) && ui_page != PG_STEPS && ui_page != PG_KEEP) {          /* collect this way's set in the exhibition (on STEPS REC is WRITE, on KEEP it takes) */
                ex_collect();
                chg |= 1u; redraw = 1;
                notice("COLLECTED");
            }
        }
        if (rr_edited) { rr_edited = 0; chg |= 4u; redraw = 1; }   /* a key wrote a step */
        if (ui_page != PG_STEPS) rr_write = 0;
        if (rr_moved) { rr_moved = 0; if ((ui_page == PG_STEPS || ui_page == PG_SHAPE) && fm1_ms - rr_draw_t >= 80u) { rr_draw_t = fm1_ms; redraw = 1; } }   /* the step that sounds, followed on the screen */
        if (kp_pend) {                          /* KEEP: a save waits for the sound to die away (it erases flash: nothing may play) */
            if (kp_busy() || clk_run || pb_on || trk_on) { kp_pend = 0; notice("NOT SAVED"); redraw = 1; }
            else if (quiet()) {
                static char kn[24];
                lb_t kb;
                uint32_t sl = (uint32_t)kp_pend - 1u;
                kp_pend = 0;
                lb_start(&kb, kn, sizeof kn);
                if (kp_save(slot_save, sl)) { lb_s(&kb, "KEPT IN "); lb_u(&kb, sl + 1u); } else lb_s(&kb, "NOT SAVED");
                notice(kn); redraw = 1;
            } else if (fm1_ms - kp_pend_t > 10000u) { kp_pend = 0; notice("NOT SAVED"); redraw = 1; }
        }
        if (ui_page == PG_KEEP) {
            if (kp_known != 0xFFu) { uint32_t i = 0; while (kp_known >> i & 1u) i++; (void)kp_scan(slot_load, i); redraw = 1; }   /* (what the slots hold, one a pass) */
            if ((kp_busy() || kp_pend) && fm1_ms - kp_draw_t >= 100u) { kp_draw_t = fm1_ms; redraw = 1; }   /* the playhead */
        }
        if (chg) { dirty = 1; t_change = fm1_ms; status_drawn = ~0u; redraw = 1; }
        midi_ch = set.ch;
        nat_apply();
        vc_publish(&set.voice);                 /* (a change that did not come from the panel: a restore, a set code) */

        switch (dm_step(&demo, fm1_ms, set.demo, made_count(), pb_on, trk_on | clk_run, !quiet())) {
        case DM_START:                          /* a quiet minute: the next piece, in the next way of listening, on the sand */
            sp_plan_listen(&pb.plan, xl, dm_mode(&demo, set.listen, MODES), set.heard);
            if (!pb.plan.n) { dm_abort(&demo, fm1_ms); break; }
            pb_start(3u);
            if (!demo_shown) { demo_shown = 1; demo_page = (uint8_t)ui_page; demo_view = (uint8_t)ui_tone_view; }
            bw_exh_set(&pb.plan);                  /* (3.2.2) a piece in the odd turns shows its rings as bowls, the even turns the sand */
            ui_page = PG_TONE; ui_tone_view = (demo.runs & 1u) ? 1u : 4u;
            clear = redraw = 1; status_drawn = ~0u;
            if (demo.runs == 1u) notice("EXHIBITION");
            break;
        case DM_STOP:                           /* switched off, or nothing left collected */
            pb_stop(0);
            if (demo_shown) { ui_page = demo_page; ui_tone_view = demo_view; demo_shown = 0; clear = redraw = 1; }
            break;
        default: break;
        }
        ui_exh = demo_shown;                                                                  /* (the exhibition's bowls are drawn while it plays) */
        if (kp_busy()) (void)dm_touch(&demo, fm1_ms);                                          /* (a loop that plays is not a panel left alone) */
        if (pb_on || trk_on || clk_run || kp_busy() || !quiet() || dm_active(&demo)) sl_last = fm1_ms;     /* (not quiet while anything plays, sounds, or the exhibition runs) */
        else if (sleep_due(set.sleep, sl_last, fm1_ms)) {                                     /* left alone as long as chosen: the standby, as GLO held does */
            BACKUP_STOP();
            leds_out();
            sb_on = 1; sb_i = 0; sb_t0 = fm1_ms - SB_MS;
            asleep = 1;
            prev = fm1_in.notes;
            continue;
        }

        midi_poll(0);

        (void)lt_scan();                        /* the lights (setlights.h): a key that has a ring glows; it is full while that ring sounds */
        lt_keys(&lt_has, &lt_on);               /* (held, still ringing, or struck by a loop or a plan) */
        if (set.voice.mode) {                   /* FREE: every key sounds, and glows while it is held */
            lt_has = (1u << BANK_KEYS) - 1u; lt_on = 0;
            for (k = 0; k < BANK_KEYS; k++) lt_on |= (held_notes[(PAGE_NOTE0 + k) >> 5] >> ((PAGE_NOTE0 + k) & 31u) & 1u) << k;
        }
        for (k = 0; k < 27u; k++) {
            fm1_led_key_glow(KEY_LED(k), lt_has >> k & 1u);
            fm1_led_key(KEY_LED(k), lt_on >> k & 1u);
        }
        fm1_led_key(BTN_OCT_DOWN, ui_page == PG_GLOBAL ? set.sleep > 0u : set.voice.mode ? set.voice.oct > 0u : set.bank > 0u);
        fm1_led_key(BTN_OCT_UP, ui_page == PG_GLOBAL ? set.sleep + 1u < SET_SLEEPS : set.voice.mode ? set.voice.oct < 6u : (uint32_t)set.bank + 1u < banks());
        fm1_led_key(BTN_GLO, ui_page == PG_GLOBAL);
        fm1_led_key(BTN_HOME, ui_page == PG_MAKE || ui_page == PG_MAP || ui_page == PG_KEYS);
        fm1_led_key(BTN_SAVE, ui_page == PG_LABEL);
        fm1_led_key(BTN_EDIT, ui_page == PG_TONE);
        fm1_led_key(BTN_SEQ, ui_page == PG_EXHIB || ui_page == PG_MIX || ui_page == PG_LANES);
        fm1_led_key(BTN_SEL, lt_sel());         /* what SEL acts on is on / what ENV acts on is on (setlights.h) */
        fm1_led_key(BTN_ENV, lt_env());
        fm1_led_key(BTN_FX, ui_page == PG_FX || fx_active(&set.fx));
        fm1_led_key(BTN_LFO, ui_page == PG_VOICE || ui_page == PG_LFO || ui_page == PG_TOUCH || ui_page == PG_SCULPT || ui_page == PG_HANDS || ui_page == PG_ARP || ui_page == PG_STEPS || ui_page == PG_SHAPE || ui_page == PG_KEEP || (set.voice.depth[0] && set.voice.dest[0]) || (set.voice.depth[1] && set.voice.dest[1]));
        fm1_led_key(BTN_ARP, set.left_out || (ui_page == PG_GLOBAL && ui_gl2) || set.rhythm.mode == RH_ARP || ui_page == PG_ARP || ui_page == PG_STEPS || ui_page == PG_SHAPE || ui_page == PG_KEEP);
        fm1_led_key(BTN_REC, ui_page == PG_KEEP ? (kp.st == KP_REC || kp.st == KP_DUB || (kp.st == KP_ARM && (fm1_ms / 350u & 1u))) : ui_page != PG_GLOBAL && (set.made >> set.way & 1u));
        {
            static uint32_t beat_seen, beat_t;   /* PLAY: lit while it runs, out for a moment on each beat */
            if (clk_ui_beat != beat_seen) { beat_seen = clk_ui_beat; beat_t = fm1_ms; }
            fm1_led_key(BTN_PLAY, pb_on || trk_on || kp_playing() || (clk_run && fm1_ms - beat_t > 90u));
        }
#if BOARD_SMK37
        for (k = 0; k < 16u; k++) {             /* a pad glows lilac while it has a member, brighter while its key is held */
            uint32_t w = k < 8u ? k + 8u : k - 8u, kk = WHITE[w], has = lt_has >> kk & 1u, on = lt_on >> kk & 1u;
            padled_set(k, on ? 90 : has ? 16 : 2, on ? 60 : has ? 10 : 1, on ? 128 : has ? 40 : 4);
        }
        padled_flush();                         /* (sends only what changed) */
#endif

        if (ui_msg && ui_msg_until && fm1_ms >= ui_msg_until) { ui_msg = 0; ui_msg_until = 0; redraw = 1; }
        if (pb_changed) { pb_changed = 0; redraw = 1; }
        if (pb_seen != (uint32_t)(pb_on | pb_mv << 1)) { pb_seen = (uint32_t)(pb_on | pb_mv << 1); redraw = 1; }

        cpu = (cpu_pub * 100u + 2902u) / 5805u;   /* percent of the 5.8 ms a block gets; 0 on the host */
        if (cpu && fm1_ms - t_budget > 400u) {  /* the voice's partial budget follows the load: a slow block never reaches the DAC */
            t_budget = fm1_ms;
            if (cpu >= 80u && rs_budget > 16u) { rs_budget = rs_budget * 3u / 4u; if (rs_budget < 16u) rs_budget = 16u; status_drawn = ~0u; }
            else if (cpu < 45u && rs_budget < RS_PBUDGET) { rs_budget += 2u; if (rs_budget > RS_PBUDGET) rs_budget = RS_PBUDGET; }
        }

        if (!(ui_page == PG_TONE && (ui_tone_view == 5u || ui_tone_view == 6u))) ui_sc_hold = 0;   /* (a frozen scope or waterfall thaws when you leave it) */
        mo_poll(fm1_ms);                        /* the rings struck since the last pass: the ripples and the marks start */
        idle_ok = 1;                            /* the drawing below may read MIDI meanwhile (LCD_IDLE) */
        if (splash_on) {                        /* the start-up screen: its bar fills, then the page is drawn */
            uint32_t n = (fm1_ms - splash_t0) * 8u / SPLASH_MS;
            if (n >= 8u) { splash_on = 0; ui_head(); status_drawn = ~0u; clear = redraw = 1; }
            else {
                if (n != splash_step) { splash_step = n; ui_splash(n); }
                if (fm1_ms - splash_f >= 50u) { splash_f = fm1_ms; ui_splash_bell(fm1_ms - splash_t0); }   /* (the rings go out from the bell) */
            }
        } else if (pick_on) {                   /* the picker is over the page: nothing else draws until HOME is let go */
            if (pick_dirty) { pick_dirty = 0; ui_picker(pick_i); }
        } else if (!mo_wipe_run(fm1_ms, clear)) {   /* (another page: the old one is rubbed out from the left first, then it is drawn) */
            if (clear) { clear = 0; lcd_fill(0, 24, 240, 198, C_BG); redraw = 1; }
            if (redraw) { redraw = 0; t_live = fm1_ms; ui_draw_page(); mo_key = mo_page_key(); }
            else if (fm1_ms - t_live >= 50u) { t_live = fm1_ms; ui_tone_live(); }   /* the live spectrum moves on its own, 20 times a second */
            (void)mo_ripple_tick(fm1_ms);       /* a struck ring: a spot of teal runs along the rule under the tabs */
        }
        if (!splash_on && (st = (uint32_t)set.bank | (uint32_t)set.ch << 4 | (cpu / 5u) << 9 | (rs_budget < RS_PBUDGET ? 1u << 20 : 0u)
                  | (uint32_t)(pb_on | trk_on << 1 | trk_wait << 2 | pb_mv << 3) << 21 | (uint32_t)(set.voice.mode ? 1u + set.voice.oct : 0u) << 25 | (kb_bells() > 7u ? 7u : kb_bells()) << 29) != status_drawn) {
            status_drawn = st;
            ui_status(cpu);
        }
        idle_ok = 0;

        if (dirty && quiet() && !clk_run && !pb_on && !trk_on && fm1_ms - t_change > 2000u) {   /* 2 s after the change, silent and stopped
                                                 * (an erase stalls the sound and the clock) */
            set_check();
            settings_save(&set, sizeof set);
            dirty = 0;
        }
#ifdef DINGHY_WEB
    } while (0);
#else
    }
#endif
}
#ifdef DINGHY_WEB
/* a click on the screen (the page's fm1emu.js turns it into SELECT and ALGORITHM turns): where the rows of this page are, and
 * which one the cursor is on (setui.h's web_row_note). The kind: 1 a page of rows, 2 HELP (its cards turn with SELECT), 0 none. */
EXPORT("fm1_tap_kind") uint32_t fm1_tap_kind(void) { return ui_page == PG_HELP ? 2u : web_nrows ? 1u : 0u; }
EXPORT("fm1_rows_n") uint32_t fm1_rows_n(void) { return ui_page == PG_HELP ? 0u : web_nrows; }
EXPORT("fm1_row_y") uint32_t fm1_row_y(uint32_t i) { return i < web_nrows ? web_row_y[i] : 0u; }
EXPORT("fm1_row_h") uint32_t fm1_row_h(uint32_t i) { return i < web_nrows ? web_row_h[i] : 0u; }
EXPORT("fm1_row_cur") uint32_t fm1_row_cur(uint32_t i) { return i < web_nrows ? web_row_cur[i] : 0u; }
EXPORT("fm1_chips_n") uint32_t fm1_chips_n(void) { return ui_page == PG_GLOBAL ? web_nchips : 0u; }          /* the option chips of GLOBAL: where, and what a click on one does */
EXPORT("fm1_chip_x") uint32_t fm1_chip_x(uint32_t i) { return i < web_nchips ? web_chip_x[i] : 0u; }
EXPORT("fm1_chip_y") uint32_t fm1_chip_y(uint32_t i) { return i < web_nchips ? web_chip_y[i] : 0u; }
EXPORT("fm1_chip_w") uint32_t fm1_chip_w(uint32_t i) { return i < web_nchips ? web_chip_w[i] : 0u; }
EXPORT("fm1_chip_on") uint32_t fm1_chip_on(uint32_t i) { return i < web_nchips ? web_chip_on[i] : 0u; }
EXPORT("fm1_chip_kind") uint32_t fm1_chip_kind(uint32_t i) { return i < web_nchips ? web_chip_kind[i] : 0u; }
EXPORT("fm1_chip_id") uint32_t fm1_chip_id(uint32_t i) { return i < web_nchips ? web_chip_id[i] : 0u; }
EXPORT("fm1_chip_n") int32_t fm1_chip_n(uint32_t i) { return i < web_nchips ? web_chip_n[i] : 0; }
EXPORT("fm1_voices") uint32_t fm1_voices(void)    /* the rings that sound now (a test counts them: one key, one ring) */
{
    uint32_t i, n = 0;
    for (i = 0; i < RS_NV; i++) n += rs_v[i].live ? 1u : 0u;
    return n;
}
EXPORT("fm1_bowls") uint32_t fm1_bowls(void)      /* the bowls in the pool of the bowl page (setbowl.h) */
{
    uint32_t i, n = 0;
    for (i = 0; i < BW_NS; i++) n += bw_sl[i].st == 1u ? 1u : 0u;
    return n;
}
#endif
