/* SPDX-License-Identifier: GPL-3.0-only */
/* A fake FM-1 in a web page: the app (firmware/src/dinghy.c) runs unchanged on it, compiled to WebAssembly with
 * -DDINGHY_HOST -DDINGHY_WEB (tools/build_web.py). platform.c includes this file instead of the hardware, as it does
 * tests/host.c on a computer. The page calls fm1_step() once for each millisecond of the fake clock (dinghy.c's
 * app_step: one pass of the main loop), tells it what the hands do (keys, buttons, knobs, MIDI), and reads back the
 * screen, the lights and the sound. There is no libc here: nothing in the firmware needs one.
 *
 *   fm1_step()                    one pass of the main loop: one millisecond of the fake clock, and its sound
 *   fm1_ms_now()                  the fake clock
 *   fm1_fb()                      the screen: 240 x 240, RGB565 (one uint16_t a pixel, as the ST7789 gets it)
 *   fm1_key(k, down)              note key k (0 = F3 .. 26 = G5)
 *   fm1_button(id, down)          a button (platform.c's BTN_*, 0..13)
 *   fm1_knob(id, n)               an encoder turned n detents (+ clockwise; platform.c's ENC_*, 0..6)
 *   fm1_midi(st, d1, d2)          a MIDI message in (USB side)
 *   fm1_leds_lo() / _hi()         the lit lights: bit id (0..13 the buttons, 14..40 the keys) in lo (0..31) and hi (32..63)
 *   fm1_glow_lo() / _hi()         the dim layer: "there is something here"
 *   fm1_audio() / fm1_audio_w()   the sound: a ring of stereo frames (int16, L R L R), and how many frames were ever written
 *   fm1_audio_cap()               the ring's size in frames (a power of two); the page keeps its own read count
 *   fm1_store() / fm1_store_n()   the settings, blobs and slots as bytes, so the page can keep them; fm1_store_gen() counts saves;
 *                                 fm1_persist_n() is how many of the first bytes (the settings and the blobs) are worth keeping
 *   fm1_midi_out_*()              what the FM-1 sent: a ring of three-byte messages
 *   fm1_knob_pos(id)              a knob's position so far (for the panel to draw)
 */
#include <stdint.h>

#if BOARD_SMK37
#error "the browser build is the FM-1's"
#endif

#define EXPORT(n) __attribute__((export_name(n)))
#define FS 44100u
#define HALF_FRAMES 256u
#define HOST_NENC 7
#define HOLD_MIN_MS 24u                         /* a key or a button is down for at least this long, however quick the click */

static volatile uint32_t fm1_ms;
static struct { uint32_t notes, buttons; } fm1_in;
static uint32_t host_edges, host_rel, host_rel_next;   /* press edges, release edges (a tap's release: the call after) */
static uint32_t fm1_input_edges(uint32_t *released)
{
    uint32_t b = host_edges;
    host_edges = 0;
    *released = host_rel;
    host_rel = host_rel_next;
    host_rel_next = 0;
    return b;
}
static uint32_t fm1_input_note_edges(void) { return 0; }
static int32_t host_enc[HOST_NENC], host_enc_pos[HOST_NENC];
static int32_t fm1_enc_take(uint32_t e) { int32_t v = host_enc[e % HOST_NENC]; host_enc[e % HOST_NENC] = 0; return v; }
static uint64_t host_leds, host_glow;
static void fm1_irq_off(void) {}
static void fm1_irq_on(void) {}
static void fm1_led_key(uint32_t id, int on) { if (on) host_leds |= (uint64_t)1 << id; else host_leds &= ~((uint64_t)1 << id); }
static void fm1_led_key_glow(uint32_t id, int on) { if (on) host_glow |= (uint64_t)1 << id; else host_glow &= ~((uint64_t)1 << id); }
static void fm1_wdt_feed(void) {}
static void fm1_delay_ms(uint32_t ms) { (void)ms; }

/* the screen: 240 x 240 RGB565 (gfx.c sends the bytes swapped; lcd_blit swaps them back) */
static uint16_t fb[240 * 240];
static void lcd_sync(void) {}
static void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c)
{
    uint32_t i, j;
    for (j = y; j < y + h && j < 240u; j++)
        for (i = x; i < x + w && i < 240u; i++)
            fb[j * 240u + i] = c;
}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *px)
{
    uint32_t i, j;
    for (j = 0; j < h; j++)
        for (i = 0; i < w; i++)
            if (x + i < 240u && y + j < 240u) {
                uint16_t c = px[j * w + i];
                fb[(y + j) * 240u + x + i] = (uint16_t)(c >> 8 | c << 8);
            }
}
#ifndef CV_MAX
#define CV_MAX (240u * 64u)
#endif
#include "gfx.c"

/* storage in RAM, one block the page can read and write (it is the page's to keep) */
#include "store.h"
#define WEB_STORE_N (SECTOR_MAX + 4u + NBLOB * (SECTOR_MAX + 4u) + NSLOT * (SLOT_MAX + 4u))
static uint8_t web_store[WEB_STORE_N];
static uint32_t web_store_gen;
static uint8_t *host_set = web_store;
#define HOST_BLOB(i) (web_store + (SECTOR_MAX + 4u) * (1u + (i)))
#define HOST_SLOT(i) (web_store + (SECTOR_MAX + 4u) * (1u + NBLOB) + (SLOT_MAX + 4u) * (i))
static void web_copy(void *d, const void *s, uint32_t n) { uint8_t *a = d; const uint8_t *b = s; while (n--) *a++ = *b++; }
static int host_load(uint8_t *a, uint32_t max, void *p, uint32_t n)   /* a[0] used, a[1..3] the length */
{
    if (!a[0] || n > max || (uint32_t)(a[1] | a[2] << 8 | a[3] << 16) != n) return -1;
    web_copy(p, a + 4, n);
    return 0;
}
static int host_save(uint8_t *a, uint32_t max, const void *p, uint32_t n)
{
    if (n > max) return -1;
    a[0] = 1; a[1] = (uint8_t)n; a[2] = (uint8_t)(n >> 8); a[3] = (uint8_t)(n >> 16);
    web_copy(a + 4, p, n);
    web_store_gen++;
    return 0;
}
static int settings_load(void *p, uint32_t n) { return host_load(host_set, SECTOR_MAX, p, n); }
static int settings_save(const void *p, uint32_t n) { return host_save(host_set, SECTOR_MAX, p, n); }
static int blob_load(uint32_t i, void *p, uint32_t n) { return i < NBLOB ? host_load(HOST_BLOB(i), SECTOR_MAX, p, n) : -1; }
static int blob_save(uint32_t i, const void *p, uint32_t n) { return i < NBLOB ? host_save(HOST_BLOB(i), SECTOR_MAX, p, n) : -1; }
static int slot_load(uint32_t i, void *p, uint32_t n) { return i < NSLOT ? host_load(HOST_SLOT(i), SLOT_MAX, p, n) : -1; }
static int slot_save(uint32_t i, const void *p, uint32_t n) { return i < NSLOT ? host_save(HOST_SLOT(i), SLOT_MAX, p, n) : -1; }

/* MIDI in (a ring of 64 messages) and out (a ring of 64, for the page) */
static uint8_t mq[64][4];                       /* status, data 1, data 2, source (1 USB, 2 TRS) */
static uint32_t mq_w, mq_r;
static int midi_get(uint8_t *st, uint8_t *d1, uint8_t *d2)
{
    int src;
    if (mq_r == mq_w) return 0;
    *st = mq[mq_r % 64u][0]; *d1 = mq[mq_r % 64u][1]; *d2 = mq[mq_r % 64u][2]; src = mq[mq_r % 64u][3] ? mq[mq_r % 64u][3] : 1;
    mq_r++;
    return src;
}
static uint8_t mo[64][3];
static uint32_t mo_w;
static void midi_send(uint32_t st, uint32_t d1, uint32_t d2)
{
    mo[mo_w % 64u][0] = (uint8_t)st; mo[mo_w % 64u][1] = (uint8_t)d1; mo[mo_w % 64u][2] = (uint8_t)d2;
    mo_w++;
}

static void app_audio(int32_t *out, uint32_t n);
static void app_step(void);

/* the hands: a key or a button stays down for at least HOLD_MIN_MS of the fake clock, so a quick click is never missed */
static uint32_t dn_ms[32], up_keys_pend, up_btns_pend;
static uint32_t btn_dn_ms[16];
static void web_release_due(void)
{
    uint32_t k;
    for (k = 0; k < 27u; k++)
        if ((up_keys_pend >> k & 1u) && fm1_ms - dn_ms[k] >= HOLD_MIN_MS) { up_keys_pend &= ~(1u << k); fm1_in.notes &= ~(1u << k); }
    for (k = 0; k < 14u; k++)
        if ((up_btns_pend >> k & 1u) && !(host_edges >> k & 1u) && fm1_ms - btn_dn_ms[k] >= HOLD_MIN_MS) {
            up_btns_pend &= ~(1u << k); host_rel |= 1u << k; fm1_in.buttons &= ~(1u << k);
        }
}
EXPORT("fm1_key") void fm1_key(uint32_t k, uint32_t down)
{
    if (k >= 27u) return;
    if (down) { fm1_in.notes |= 1u << k; up_keys_pend &= ~(1u << k); dn_ms[k] = fm1_ms; }
    else if (fm1_in.notes >> k & 1u) up_keys_pend |= 1u << k;
}
EXPORT("fm1_button") void fm1_button(uint32_t id, uint32_t down)
{
    if (id >= 14u) return;
    if (down) {
        if (fm1_in.buttons >> id & 1u) return;
        host_edges |= 1u << id; fm1_in.buttons |= 1u << id; up_btns_pend &= ~(1u << id); btn_dn_ms[id] = fm1_ms;
    } else if (fm1_in.buttons >> id & 1u) up_btns_pend |= 1u << id;
}
EXPORT("fm1_knob") void fm1_knob(uint32_t id, int32_t n)
{
    host_enc[id % HOST_NENC] += n; host_enc_pos[id % HOST_NENC] += n;
}
EXPORT("fm1_knob_pos") int32_t fm1_knob_pos(uint32_t id) { return host_enc_pos[id % HOST_NENC]; }
EXPORT("fm1_midi") void fm1_midi(uint32_t st, uint32_t d1, uint32_t d2)
{
#ifdef MIDI_RT_HOOK
    if (st >= 0xF8u) MIDI_RT_HOOK(st);          /* (as usb.c: clock and transport as they arrive) */
#endif
    mq[mq_w % 64u][0] = (uint8_t)st; mq[mq_w % 64u][1] = (uint8_t)d1; mq[mq_w % 64u][2] = (uint8_t)d2; mq[mq_w % 64u][3] = 1;
    mq_w++;
}

/* the sound: blocks of HALF_FRAMES as the ISR renders them, into a ring of 16384 frames the page reads */
#define AUDIO_CAP 16384u
static int16_t web_audio[2u * AUDIO_CAP];
static uint32_t web_audio_w;
static void platform_poll(void)                 /* one call = one millisecond */
{
    static uint32_t owed;
    static int32_t blk[2u * HALF_FRAMES];
    fm1_ms++;
    web_release_due();
    owed += FS;
    while (owed >= 1000u * HALF_FRAMES) {
        uint32_t i;
        owed -= 1000u * HALF_FRAMES;
        for (i = 0; i < 2u * HALF_FRAMES; i++) blk[i] = 0;
        app_audio(blk, HALF_FRAMES);
        for (i = 0; i < 2u * HALF_FRAMES; i++) {
            int32_t v = blk[i];                 /* (USB audio at the MASTER knob all the way up) */
            web_audio[(2u * web_audio_w + i) & (2u * AUDIO_CAP - 1u)] = (int16_t)(v > 32767 ? 32767 : v < -32767 ? -32767 : v);
        }
        web_audio_w += HALF_FRAMES;
    }
}

EXPORT("fm1_step") void fm1_step(void) { app_step(); }
EXPORT("fm1_ms_now") uint32_t fm1_ms_now(void) { return fm1_ms; }
EXPORT("fm1_fb") const uint16_t *fm1_fb(void) { return fb; }
EXPORT("fm1_leds_lo") uint32_t fm1_leds_lo(void) { return (uint32_t)host_leds; }
EXPORT("fm1_leds_hi") uint32_t fm1_leds_hi(void) { return (uint32_t)(host_leds >> 32); }
EXPORT("fm1_glow_lo") uint32_t fm1_glow_lo(void) { return (uint32_t)host_glow; }
EXPORT("fm1_glow_hi") uint32_t fm1_glow_hi(void) { return (uint32_t)(host_glow >> 32); }
EXPORT("fm1_audio") const int16_t *fm1_audio(void) { return web_audio; }
EXPORT("fm1_audio_w") uint32_t fm1_audio_w(void) { return web_audio_w; }
EXPORT("fm1_audio_cap") uint32_t fm1_audio_cap(void) { return AUDIO_CAP; }
EXPORT("fm1_store") uint8_t *fm1_store(void) { return web_store; }
EXPORT("fm1_store_n") uint32_t fm1_store_n(void) { return WEB_STORE_N; }
EXPORT("fm1_persist_n") uint32_t fm1_persist_n(void) { return (SECTOR_MAX + 4u) * (1u + NBLOB); }   /* the settings and the blobs: what a page keeps */
EXPORT("fm1_store_gen") uint32_t fm1_store_gen(void) { return web_store_gen; }
EXPORT("fm1_midi_out_w") uint32_t fm1_midi_out_w(void) { return mo_w; }
EXPORT("fm1_midi_out") const uint8_t *fm1_midi_out(void) { return &mo[0][0]; }
