/* SPDX-License-Identifier: GPL-3.0-only */
/* The chip has no FPU and no libgcc: no float, no 64-bit division. This file pulls in everything SET-MAKER adds to the
 * firmware that does not touch the hardware (the ring voice, the set logic, the labels, the plans, the app state, the
 * screens) so tests/chip_rules.py can compile it for a 32-bit soft-float target and list the helper routines the compiler
 * would need from a library that is not there. It is never run. */
#include <stdint.h>

#define APP_VER "dev"
#define BOARD_SMK37 0
volatile uint32_t fm1_ms;
uint8_t link_mode;
const char *const LINK_NAME[3] = {"OFF", "ON", "CONTROL"};
void lcd_sync(void) {}
void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c) { (void)x; (void)y; (void)w; (void)h; (void)c; }
void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *px) { (void)x; (void)y; (void)w; (void)h; (void)px; }
volatile uint32_t trk_on;
uint32_t play_vel_last;
uint32_t latch[4];
uint32_t held_notes[4];
uint32_t ui_bpm(void) { return 120; }
#define CV_MAX (240u * 112u)
#include "gfx.c"
#include "ringsynth.h"
#include "setapp.h"
#include "settracks.h"
#include "setui.h"
