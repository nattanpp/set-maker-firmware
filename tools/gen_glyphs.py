#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The symbols of SET-MAKER's screens: 16 x 16 one-colour glyphs and a 3 x 5 tiny type, drawn here with a few primitives
and written to firmware/gen/glyph_data.h.

  python3 tools/gen_glyphs.py              write firmware/gen/glyph_data.h
  python3 tools/gen_glyphs.py --check      fail if the header on disk is not what this file makes
  python3 tools/gen_glyphs.py --sheet out.png    a picture of every glyph, named (needs Pillow)

A glyph is 16 rows of 16 bits, bit 15 the left pixel. The firmware draws it in any colour (setglyph.h)."""
import math
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "firmware" / "gen" / "glyph_data.h"


class C:
    def __init__(s):
        s.p = [[0] * 16 for _ in range(16)]

    def set(s, x, y, v=1):
        x, y = int(math.floor(x + 0.5)), int(math.floor(y + 0.5))
        if 0 <= x < 16 and 0 <= y < 16:
            s.p[y][x] = v

    def line(s, x0, y0, x1, y1):
        x0, y0, x1, y1 = int(x0), int(y0), int(x1), int(y1)
        dx, dy = abs(x1 - x0), -abs(y1 - y0)
        sx, sy = (1 if x0 < x1 else -1), (1 if y0 < y1 else -1)
        e = dx + dy
        while True:
            s.set(x0, y0)
            if x0 == x1 and y0 == y1:
                break
            e2 = 2 * e
            if e2 >= dy:
                e += dy
                x0 += sx
            if e2 <= dx:
                e += dx
                y0 += sy

    def rect(s, x, y, w, h, fill=False):
        for j in range(h):
            for i in range(w):
                if fill or i in (0, w - 1) or j in (0, h - 1):
                    s.set(x + i, y + j)

    def circle(s, cx, cy, r, fill=False):
        for y in range(16):
            for x in range(16):
                d = math.hypot(x - cx, y - cy)
                if (fill and d <= r + 0.3) or (not fill and abs(d - r) < 0.62):
                    s.set(x, y)

    def arc(s, cx, cy, r, a0, a1):                 # degrees, 0 = right, 90 = down
        n = int(abs(a1 - a0) * 4) + 1
        for i in range(n + 1):
            a = math.radians(a0 + (a1 - a0) * i / n)
            s.set(cx + r * math.cos(a), cy + r * math.sin(a))

    def curve(s, f, x0, x1):                      # y = f(x), joined up
        prev = None
        for x in range(x0, x1 + 1):
            y = int(math.floor(f(x) + 0.5))
            if prev is not None:
                s.line(x - 1, prev, x, y)
            prev = y

    def poly(s, pts, closed=False):
        for i in range(len(pts) - 1):
            s.line(*pts[i], *pts[i + 1])
        if closed:
            s.line(*pts[-1], *pts[0])

    def fillpoly(s, pts):
        for y in range(16):
            xs = []
            for i in range(len(pts)):
                (x0, y0), (x1, y1) = pts[i], pts[(i + 1) % len(pts)]
                if (y0 <= y < y1) or (y1 <= y < y0):
                    xs.append(x0 + (y - y0) * (x1 - x0) / (y1 - y0))
            xs.sort()
            for i in range(0, len(xs) - 1, 2):
                for x in range(int(math.ceil(xs[i] - 0.5)), int(math.floor(xs[i + 1] - 0.5)) + 1):
                    s.set(x, y)
        s.poly(pts, True)

    def arrow(s, x0, y0, x1, y1, h=3):
        s.line(x0, y0, x1, y1)
        a = math.atan2(y1 - y0, x1 - x0)
        for da in (0.7, -0.7):
            s.line(x1, y1, x1 - h * math.cos(a + da), y1 - h * math.sin(a + da))

    def art(s, rows, ox=0, oy=0):
        for j, r in enumerate(rows):
            for i, ch in enumerate(r):
                if ch == "#":
                    s.set(ox + i, oy + j)

    def tiny(s, x, y, text, scale=1):
        for ch in text:
            g = TINY.get(ch)
            if g:
                for j in range(5):
                    for i in range(3):
                        if g[j][i] == "#":
                            for b in range(scale):
                                for a in range(scale):
                                    s.set(x + i * scale + a, y + j * scale + b)
            x += 4 * scale

    def rows(s):
        return [sum(v << (15 - x) for x, v in enumerate(r)) for r in s.p]


TINY_SRC = {
    "0": "###/#.#/#.#/#.#/###", "1": ".#./##./.#./.#./###", "2": "##./..#/.#./#../###", "3": "##./..#/.#./..#/##.",
    "4": "#.#/#.#/###/..#/..#", "5": "###/#../##./..#/##.", "6": ".##/#../###/#.#/###", "7": "###/..#/.#./.#./.#.",
    "8": "###/#.#/###/#.#/###", "9": "###/#.#/###/..#/##.",
    "A": ".#./#.#/###/#.#/#.#", "B": "##./#.#/##./#.#/##.", "C": ".##/#../#../#../.##", "D": "##./#.#/#.#/#.#/##.",
    "E": "###/#../##./#../###", "F": "###/#../##./#../#..", "G": ".##/#../#.#/#.#/.##", "H": "#.#/#.#/###/#.#/#.#",
    "I": "###/.#./.#./.#./###", "J": "..#/..#/..#/#.#/.#.", "K": "#.#/#.#/##./#.#/#.#", "L": "#../#../#../#../###",
    "M": "#.#/###/###/#.#/#.#", "N": "##./#.#/#.#/#.#/#.#", "O": ".#./#.#/#.#/#.#/.#.", "P": "##./#.#/##./#../#..",
    "Q": ".#./#.#/#.#/###/.##", "R": "##./#.#/##./#.#/#.#", "S": ".##/#../.#./..#/##.", "T": "###/.#./.#./.#./.#.",
    "U": "#.#/#.#/#.#/#.#/###", "V": "#.#/#.#/#.#/#.#/.#.", "W": "#.#/#.#/###/###/#.#", "X": "#.#/#.#/.#./#.#/#.#",
    "Y": "#.#/#.#/.#./.#./.#.", "Z": "###/..#/.#./#../###",
    "/": "..#/..#/.#./#../#..", ":": ".../.#./.../.#./...", "+": ".../.#./###/.#./...", "-": ".../.../###/.../...",
    ".": ".../.../.../.../.#.", "%": "#.#/..#/.#./#../#.#", "x": ".../#.#/.#./#.#/...",
}
TINY = {k: v.split("/") for k, v in TINY_SRC.items()}
TINY_ORDER = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ/:+-.%x"

G = {}


def glyph(f):
    G[f.__name__[2:]] = f
    return f


# ---- the pages (the tabs along the top)
@glyph
def g_make(c):                                     # the pitch field: columns of dots on a baseline
    for x, ys in [(1, [11]), (4, [11, 8]), (7, [11, 8, 5, 2]), (10, [11, 8, 5]), (13, [11])]:
        for y in ys:
            c.rect(x, y, 2, 2, True)
    c.line(1, 14, 14, 14)


@glyph
def g_label(c):                                    # a tag with a hole and two lines
    c.poly([(1, 8), (5, 3), (14, 3), (14, 13), (5, 13)], True)
    c.rect(4, 7, 2, 2, True)
    c.line(8, 6, 12, 6)
    c.line(8, 8, 12, 8)
    c.line(8, 10, 11, 10)


@glyph
def g_tone(c):                                     # a bell
    c.art(["......##........", "......##........", ".....####.......", "....#....#......", "...#......#.....", "...#......#.....",
           "...#......#.....", "..#........#....", "..#........#....", ".#..........#...", ".############...",
           "......##........"][:0] or [
        ".......##.......", ".......##.......", "......####......", ".....#....#.....", "....#......#....", "....#......#....",
        "....#......#....", "...#........#...", "...#........#...", "..#..........#..", ".##############.", "................",
        ".......##.......", ".......##......."], 0, 0)


@glyph
def g_exhib(c):                                    # four sets side by side
    c.rect(1, 1, 6, 6)
    c.rect(9, 1, 6, 6, True)
    c.rect(1, 9, 6, 6, True)
    c.rect(9, 9, 6, 6)


@glyph
def g_fx(c):                                       # a large spark and a small one
    c.line(6, 1, 6, 11)
    c.line(1, 6, 11, 6)
    c.line(3, 3, 9, 9)
    c.line(9, 3, 3, 9)
    c.rect(6, 6, 1, 1, True)
    c.line(13, 10, 13, 15)
    c.line(11, 12, 15, 12)


@glyph
def g_global(c):                                   # three sliders
    for x, y in [(3, 10), (8, 4), (13, 8)]:
        c.line(x, 1, x, 14)
        c.rect(x - 2, y - 1, 5, 3, True)


@glyph
def g_help(c):                                     # a question mark
    c.circle(7.5, 7.5, 6.6)
    c.art(["..###..", ".#...#.", ".....#.", "....#..", "...#...", "...#...", ".......", "...#..."], 5, 3)


# ---- the four ways
@glyph
def g_control(c):                                  # a target
    c.circle(7.5, 7.5, 5.6)
    c.rect(7, 0, 2, 4, True)
    c.rect(7, 12, 2, 4, True)
    c.rect(0, 7, 4, 2, True)
    c.rect(12, 7, 4, 2, True)
    c.rect(7, 7, 2, 2, True)


@glyph
def g_correction(c):                               # pulled in towards a line
    c.rect(7, 1, 2, 14, True)
    c.arrow(0, 4, 5, 4)
    c.arrow(0, 11, 5, 11)
    c.arrow(15, 4, 10, 4)
    c.arrow(15, 11, 10, 11)


@glyph
def g_gathering(c):                                # dots gathered in a ring
    c.circle(7.5, 7.5, 6.6)
    for x, y in [(4, 4), (9, 4), (6, 7), (4, 10), (9, 10)]:
        c.rect(x, y, 2, 2, True)


@glyph
def g_ordering(c):                                 # steps rising
    c.rect(1, 10, 3, 5, True)
    c.rect(5, 7, 3, 8, True)
    c.rect(9, 4, 3, 11, True)
    c.rect(13, 1, 2, 14, True)


# ---- TONE's six views
@glyph
def g_bars(c):                                     # partials, falling
    for x, h in [(1, 13), (4, 9), (7, 6), (10, 4), (13, 2)]:
        c.rect(x, 15 - h, 2, h, True)


@glyph
def g_bowl(c):                                     # a bowl in section
    c.line(0, 5, 15, 5)
    c.arc(7.5, 5.5, 7, 0, 180)
    c.line(5, 14, 10, 14)
    c.rect(7, 2, 2, 2, True)


@glyph
def g_fade(c):                                     # a decay
    c.line(1, 1, 1, 14)
    c.line(1, 14, 15, 14)
    c.curve(lambda x: 13 - 11 * math.exp(-(x - 2) / 3.4), 2, 14)


@glyph
def g_spectrum(c):                                 # thin lines of different heights
    for x, h in [(1, 4), (3, 9), (5, 6), (7, 13), (9, 5), (11, 10), (13, 4)]:
        c.line(x, 14, x, 14 - h)
    c.line(0, 15, 15, 15)


@glyph
def g_sand(c):                                     # grains on a plate
    c.circle(7.5, 7.5, 6.8)
    for x, y in [(4, 4), (6, 6), (9, 9), (11, 11), (11, 4), (9, 6), (6, 9), (4, 11), (7, 3), (8, 12), (3, 7), (12, 8)]:
        c.set(x, y)


@glyph
def g_scope(c):                                    # a wave in a frame
    c.rect(0, 2, 16, 12)
    c.curve(lambda x: 8 - 3.2 * math.sin((x - 1) * 2 * math.pi / 9), 1, 14)


# ---- the tools
@glyph
def g_map(c):                                      # dots on an axis, one boxed
    for x in (1, 4, 11, 14):
        c.rect(x, 8, 2, 2, True)
    c.rect(6, 2, 5, 5)
    c.rect(8, 4, 1, 1, True)
    for y in (7, 9, 11):
        c.set(8, y)
    c.line(0, 12, 15, 12)
    for x in (2, 8, 14):
        c.line(x, 12, x, 14)


@glyph
def g_keys(c):                                     # a keyboard
    c.rect(1, 3, 14, 11)
    c.line(5, 8, 5, 13)
    c.line(10, 8, 10, 13)
    c.rect(4, 3, 3, 6, True)
    c.rect(9, 3, 3, 6, True)


@glyph
def g_keep(c):                                     # a tape in its case: two reels
    c.poly([(0, 3), (15, 3), (15, 13), (0, 13), (0, 3)])
    c.circle(4.5, 8, 2.2)
    c.circle(10.5, 8, 2.2)
    c.line(5, 11, 10, 11)


@glyph
def g_rec(c):                                      # the record dot, in a ring
    c.circle(7.5, 7.5, 6.8)
    c.circle(7.5, 7.5, 3.6, True)


@glyph
def g_undo(c):                                     # an arrow that goes back round
    c.arc(7.5, 8, 5.6, -150, 150)
    c.fillpoly([(6, 0), (6, 6), (1, 3)])


@glyph
def g_lanes(c):                                    # three lanes, a playhead across them
    for y in (3, 8, 13):
        c.line(0, y, 15, y)
    for x, y in [(2, 3), (5, 3), (12, 3), (3, 8), (8, 8), (13, 8), (4, 13), (7, 13), (14, 13)]:
        c.line(x, y, x, y - 2)
    c.rect(9, 0, 2, 16, True)


@glyph
def g_tracks(c):                                   # levels, one a track
    for y, w in [(1, 12), (5, 8), (9, 14), (13, 5)]:
        c.rect(1, y, w, 2, True)


# ---- what the buttons do
@glyph
def g_play(c):
    c.fillpoly([(4, 2), (13, 8), (4, 14)])
    for y in range(3, 14):
        for x in range(4, 13):
            pass


@glyph
def g_stop(c):
    c.rect(3, 3, 10, 10, True)


@glyph
def g_loop(c):                                     # an arrow that goes round
    c.arc(7.5, 8, 5.6, 30, 330)
    c.fillpoly([(9, 0), (9, 6), (14, 3)])


@glyph
def g_collect(c):                                  # down into a tray
    c.poly([(1, 9), (1, 14), (14, 14), (14, 9)])
    c.rect(7, 1, 2, 7, True)
    c.fillpoly([(3.5, 6), (12.5, 6), (7.5, 11.5)])


@glyph
def g_strike(c):                                   # a burst
    c.rect(7, 7, 2, 2, True)
    for a in range(0, 360, 45):
        r = math.radians(a)
        c.line(7.5 + 3.4 * math.cos(r), 7.5 + 3.4 * math.sin(r), 7.5 + 7 * math.cos(r), 7.5 + 7 * math.sin(r))


@glyph
def g_asone(c):                                    # rings drawn into one
    c.circle(7.5, 7.5, 6.8)
    c.circle(7.5, 7.5, 4.2)
    c.circle(7.5, 7.5, 1.6, True)


@glyph
def g_mute(c):                                     # a speaker, crossed
    c.rect(0, 6, 3, 4, True)
    c.fillpoly([(3, 6), (7, 3), (7, 12), (3, 10)])
    c.line(10, 5, 15, 11)
    c.line(15, 5, 10, 11)


@glyph
def g_solo(c):                                     # an S in a box
    c.rect(0, 0, 16, 16)
    c.tiny(5, 3, "S", 2)


@glyph
def g_pin(c):                                      # a pin
    c.rect(4, 1, 8, 5, True)
    c.rect(3, 6, 10, 2, True)
    c.rect(7, 8, 2, 7, True)


@glyph
def g_freeze(c):                                   # hold
    c.rect(3, 2, 4, 12, True)
    c.rect(9, 2, 4, 12, True)


@glyph
def g_bypass(c):                                   # round it
    c.rect(5, 8, 6, 6)
    c.line(0, 11, 4, 11)
    c.line(12, 11, 15, 11)
    c.poly([(2, 8), (2, 2), (13, 2), (13, 8)])
    c.fillpoly([(11, 6), (15, 6), (13, 9)])


@glyph
def g_up(c):
    c.rect(7, 4, 2, 11, True)
    c.fillpoly([(2, 7), (13, 7), (7.5, 1)])


@glyph
def g_down(c):
    c.rect(7, 1, 2, 11, True)
    c.fillpoly([(2, 8), (13, 8), (7.5, 14.5)])


@glyph
def g_check(c):
    c.line(2, 8, 6, 12)
    c.line(2, 7, 6, 11)
    c.line(6, 12, 14, 3)
    c.line(6, 11, 14, 2)


# ---- what a number is
@glyph
def g_tol(c):                                      # a band, either side of a target
    c.rect(1, 3, 2, 10, True)
    c.rect(13, 3, 2, 10, True)
    c.line(4, 8, 11, 8)
    c.line(4, 8, 6, 6)
    c.line(4, 8, 6, 10)
    c.line(11, 8, 9, 6)
    c.line(11, 8, 9, 10)


@glyph
def g_range(c):                                    # a ruler
    c.rect(0, 4, 16, 8)
    for x in (3, 6, 9, 12):
        c.line(x, 4, x, 7)


@glyph
def g_cut(c):                                      # scissors
    c.circle(3.5, 12, 2.5)
    c.circle(11.5, 12, 2.5)
    c.line(4, 10, 13, 1)
    c.line(11, 10, 2, 1)


@glyph
def g_lost(c):                                     # a ring that is gone
    for a in range(0, 360, 30):
        r = math.radians(a)
        c.set(7.5 + 6.2 * math.cos(r), 7.5 + 6.2 * math.sin(r))
    c.line(2, 14, 14, 2)


@glyph
def g_spread(c):                                   # what the set covers
    c.rect(7, 7, 2, 2, True)
    c.arrow(6, 7, 0, 7)
    c.arrow(9, 8, 15, 8)


@glyph
def g_parts(c):                                    # partials, stacked
    for y, w in [(1, 14), (4, 11), (7, 8), (10, 5), (13, 3)]:
        c.rect(1, y, w, 2, True)


@glyph
def g_level(c):                                    # a speaker with sound
    c.rect(0, 6, 3, 4, True)
    c.fillpoly([(3, 6), (7, 3), (7, 12), (3, 10)])
    c.arc(7.5, 7.5, 3.6, -50, 50)
    c.arc(7.5, 7.5, 6.6, -50, 50)


@glyph
def g_damp(c):                                     # a hand on a wave
    c.rect(0, 1, 16, 3, True)
    c.curve(lambda x: 10 + 2.4 * math.sin(x * 2 * math.pi / 7), 0, 15)


@glyph
def g_bank(c):                                     # layers
    c.poly([(7.5, 1), (15, 5), (7.5, 9), (0, 5)], True)
    c.poly([(0, 8), (7.5, 12), (15, 8)])
    c.poly([(0, 11), (7.5, 15), (15, 11)])


@glyph
def g_midi(c):                                     # a five pin plug
    c.circle(7.5, 7.5, 6.8)
    for a in (-170, -130, -90, -50, -10):
        r = math.radians(a)
        c.set(7.5 + 3.8 * math.cos(r), 7.5 + 3.8 * math.sin(r))
    c.rect(6, 11, 4, 2, True)


@glyph
def g_sync(c):                                     # two ways
    c.arrow(1, 4, 14, 4, 4)
    c.arrow(14, 11, 1, 11, 4)


@glyph
def g_tempo(c):                                    # a metronome
    c.poly([(3, 14), (6, 1), (9, 1), (12, 14)], True)
    c.line(7, 12, 11, 4)
    c.rect(10, 3, 3, 3, True)
    c.line(2, 14, 13, 14)


@glyph
def g_click(c):                                    # a tick
    c.circle(7.5, 10, 3.4, True)
    for a in (-150, -120, -90, -60, -30):
        r = math.radians(a)
        c.line(7.5 + 5.4 * math.cos(r), 10 + 5.4 * math.sin(r), 7.5 + 7.6 * math.cos(r), 10 + 7.6 * math.sin(r))


@glyph
def g_link(c):                                     # joined
    c.rect(0, 3, 10, 8)
    c.rect(6, 6, 10, 8)


@glyph
def g_boundary(c):                                 # a line that the rings cannot cross
    c.line(1, 14, 14, 14)
    for y in range(0, 14, 2):
        c.set(8, y)
    c.line(1, 4, 7, 4)
    c.poly([(9, 4), (10, 5), (11, 8), (12, 11), (13, 13), (14, 14)])


@glyph
def g_drive(c):                                    # a wave with its tops cut
    c.curve(lambda x: 7.5 - max(-4, min(4, 8 * math.sin(x * 2 * math.pi / 13))), 0, 15)
    c.line(0, 15, 15, 15)


@glyph
def g_echo(c):                                     # again, softer
    c.circle(3.5, 8, 3, True)
    c.circle(10, 8, 2.4)
    c.rect(14, 7, 2, 2, True)


@glyph
def g_room(c):                                     # a room seen from inside
    c.rect(0, 1, 16, 14)
    c.rect(4, 4, 8, 8)
    c.line(0, 1, 4, 4)
    c.line(15, 1, 11, 4)
    c.line(0, 14, 4, 11)
    c.line(15, 14, 11, 11)


@glyph
def g_size(c):                                     # growing
    c.rect(5, 5, 6, 6)
    c.arrow(4, 4, 0, 0)
    c.arrow(11, 4, 15, 0)
    c.arrow(4, 11, 0, 15)
    c.arrow(11, 11, 15, 15)


@glyph
def g_time(c):                                     # a clock
    c.circle(7.5, 7.5, 6.8)
    c.line(7, 7, 7, 3)
    c.line(8, 8, 11, 10)


@glyph
def g_pitch(c):                                    # a ladder of pitch
    c.arrow(3, 14, 3, 1)
    for y, w in [(2, 9), (6, 7), (10, 5)]:
        c.rect(6, y, w, 1, True)


@glyph
def g_dup(c):                                      # two the same
    c.circle(5.5, 7.5, 4.6)
    c.circle(10.5, 7.5, 4.6)


@glyph
def g_gap(c):                                      # the room between
    c.rect(0, 3, 4, 10, True)
    c.rect(12, 3, 4, 10, True)
    c.line(5, 8, 10, 8)
    c.line(5, 8, 7, 6)
    c.line(5, 8, 7, 10)
    c.line(10, 8, 8, 6)
    c.line(10, 8, 8, 10)


@glyph
def g_staff(c):                                    # a staff with a note
    for y in (2, 5, 8, 11, 14):
        c.line(0, y, 15, y)
    c.circle(9, 9.5, 2.2, True)
    c.line(11, 9, 11, 1)


# ---- states
@glyph
def g_kept(c):
    c.circle(7.5, 7.5, 5.2, True)


@glyph
def g_left(c):                                     # a ring of eight dots, each two pixels square (one pixel was too faint to read)
    for x, y in [(7, 1), (7, 13), (1, 7), (13, 7), (3, 3), (11, 3), (3, 11), (11, 11)]:
        c.rect(x, y, 2, 2, True)


@glyph
def g_sound(c):
    c.circle(7.5, 7.5, 2.6, True)
    c.arc(7.5, 7.5, 5.4, -50, 50)
    c.arc(7.5, 7.5, 5.4, 130, 230)
    c.arc(7.5, 7.5, 7.4, -45, 45)
    c.arc(7.5, 7.5, 7.4, 135, 225)


@glyph
def g_all(c):                                      # everything
    c.rect(0, 3, 16, 10)
    c.rect(2, 5, 12, 6, True)


@glyph
def g_beat(c):                                     # two pitches close together: a fast wave under a slow swell
    for x in range(16):
        h = max(1, int(math.floor(7 * math.sin(math.pi * (x + 0.5) / 16) + 0.5)))
        c.set(x, 8 - h)
        c.set(x, 7 + h)
        if x % 3 == 1:
            for y in range(8 - h, 8 + h):
                c.set(x, y)


@glyph
def g_demo(c):                                     # plays by itself: a play triangle inside a ring of dots
    for a in range(0, 360, 30):
        r = math.radians(a)
        c.set(7.5 + 6.8 * math.cos(r), 7.5 + 6.8 * math.sin(r))
    c.fillpoly([(6, 5), (6, 10.5), (10.5, 7.75)])


# ---- the VOICE and LFO pages (2.7)
@glyph
def g_voice(c):                                    # an envelope: up, down to a hold, away
    c.poly([(1, 13), (4, 2), (7, 7), (11, 7), (14, 13)])
    c.line(0, 14, 15, 14)


@glyph
def g_lfo(c):                                      # a slow wave, a cycle and a half
    c.curve(lambda x: 7.5 - 5.5 * math.sin((x - 1) / 14.0 * 3 * math.pi), 1, 14)


@glyph
def g_free(c):                                     # keys, and a line bent up off them: not held to the set
    for x in (1, 6, 11):
        c.rect(x, 8, 4, 7)
    c.arrow(3, 5, 12, 1)


@glyph
def g_attack(c):                                   # a rise
    c.poly([(1, 14), (13, 2), (13, 14)], True)


@glyph
def g_sustain(c):                                  # a level, held
    c.rect(1, 5, 14, 9)
    c.line(4, 9, 11, 9)


@glyph
def g_release(c):                                  # a fall
    c.poly([(2, 2), (2, 14), (14, 14)], True)


@glyph
def g_flp(c):                                      # low-pass: the top goes
    c.poly([(1, 4), (8, 4), (14, 13)])
    c.line(1, 14, 15, 14)


@glyph
def g_fbp(c):                                      # band-pass: a band stays
    c.poly([(1, 13), (5, 13), (8, 3), (11, 13), (14, 13)])


@glyph
def g_fhp(c):                                      # high-pass: the bottom goes
    c.poly([(1, 13), (8, 4), (14, 4)])
    c.line(1, 14, 15, 14)


@glyph
def g_cutoff(c):                                   # where the filter turns: a knob on the knee
    c.poly([(1, 4), (8, 4), (14, 13)])
    c.circle(8, 4, 2.4, True)


@glyph
def g_reso(c):                                     # a peak at the knee
    c.poly([(1, 9), (6, 9), (8, 2), (10, 7), (14, 13)])


@glyph
def g_rate(c):                                     # a slow wave over a fast one
    c.curve(lambda x: 4 - 2.5 * math.sin((x - 1) / 14.0 * 2 * math.pi), 1, 14)
    c.curve(lambda x: 11 - 2.5 * math.sin((x - 1) / 14.0 * 4 * math.pi), 1, 14)


@glyph
def g_depth(c):                                    # how far it swings
    c.arrow(7.5, 7, 7.5, 1)
    c.arrow(7.5, 8, 7.5, 14)
    c.line(2, 7, 13, 7)
    c.line(2, 8, 13, 8)


@glyph
def g_shape(c):                                    # a triangle and a square
    c.poly([(1, 7), (4, 2), (7, 7)])
    c.poly([(8, 14), (8, 9), (14, 9), (14, 14)])


@glyph
def g_dest(c):                                     # an arrow into a target
    c.circle(11, 7.5, 3.8)
    c.circle(11, 7.5, 1, True)
    c.arrow(0, 7.5, 6, 7.5)


@glyph
def g_bend(c):                                     # the wheel, and the way it moves
    c.rect(2, 2, 8, 12)
    for y in (5, 8, 11):
        c.line(4, y, 8, y)
    c.arrow(13, 8, 13, 2, 2)
    c.arrow(13, 8, 13, 14, 2)


@glyph
def g_octave(c):                                   # an eight and an arrow up
    c.tiny(1, 3, "8", 2)
    c.arrow(12, 13, 12, 2)


@glyph
def g_shsine(c):
    c.curve(lambda x: 7.5 - 5.5 * math.sin((x - 1) / 13.0 * 2 * math.pi), 1, 14)


@glyph
def g_shtri(c):
    c.poly([(1, 8), (4, 2), (8, 8), (11, 14), (14, 8)])


@glyph
def g_shsq(c):
    c.poly([(1, 13), (1, 3), (7, 3), (7, 13), (13, 13), (13, 3)])


@glyph
def g_shsaw(c):                                    # a saw that falls and starts again
    c.poly([(1, 2), (7, 14), (7, 2), (13, 14)])


@glyph
def g_shsteps(c):                                  # a new level each time
    c.poly([(1, 9), (4, 9), (4, 3), (8, 3), (8, 12), (11, 12), (11, 6), (14, 6)])


# ---- the TOUCH and SCULPT pages (2.8)
@glyph
def g_touch(c):                                    # a finger on a surface, and the ripples under it
    c.rect(6, 0, 4, 9)
    c.line(2, 10, 13, 10)
    c.arc(7.5, 10, 3, 20, 160)
    c.arc(7.5, 10, 6, 30, 150)


@glyph
def g_sculpt(c):                                   # drawbars: three slots, a handle on each at its own height
    for x in (3, 8, 13):
        c.line(x, 0, x, 15)
    c.rect(1, 3, 5, 3, True)
    c.rect(6, 9, 5, 3, True)
    c.rect(11, 5, 5, 3, True)


@glyph
def g_dyn(c):                                      # a crescendo: the hand speeds up, the sound grows
    c.line(14, 2, 1, 8)
    c.line(1, 8, 14, 14)
    c.line(4, 8, 14, 8)


@glyph
def g_hard(c):                                     # a mallet: a head, a handle
    c.circle(5, 5, 3.2, True)
    c.line(7, 7, 14, 14)
    c.line(8, 6, 15, 13)


@glyph
def g_bloom(c):                                    # partials coming in one after another
    for i, x in enumerate((1, 4, 7, 10, 13)):
        c.line(x, 14, x, 13 - 2 * i)
        c.line(x + 1, 14, x + 1, 13 - 2 * i)


@glyph
def g_life(c):                                     # no two alike: dots, none in line
    for x, y in ((2, 10), (5, 3), (8, 12), (11, 5), (13, 11), (7, 7)):
        c.circle(x, y, 1.1, True)


@glyph
def g_slope(c):                                    # a tilt over a baseline
    c.line(1, 2, 14, 11)
    c.line(0, 14, 15, 14)
    c.line(1, 2, 1, 7)
    c.line(14, 11, 14, 8)


@glyph
def g_sweep(c):                                    # a spotlight over some partials: the bars outside it short
    c.rect(4, 0, 7, 16)
    for x, h in ((1, 4), (6, 12), (8, 9), (13, 5)):
        c.line(x, 15, x, 15 - h)


@glyph
def g_hands(c):                                    # an open hand: four fingers over a palm
    for x, top in ((2, 3), (5, 1), (8, 0), (11, 2)):
        c.rect(x, top, 2, 9 - top, True)
    c.rect(2, 8, 11, 7)


@glyph
def g_hold(c):                                     # a key pressed down and kept: a bar with a lock line under it
    c.rect(3, 1, 10, 8, True)
    c.line(1, 12, 14, 12)
    c.line(1, 14, 14, 14)


@glyph
def g_chord(c):                                    # three notes stacked on one stem
    for y in (3, 8, 13):
        c.circle(4, y, 1.7, True)
    c.line(7, 0, 7, 14)
    c.line(8, 1, 12, 4)


@glyph
def g_glide(c):                                    # a slide from a low note to a high one
    c.circle(2, 13, 2, True)
    c.circle(13, 3, 2, True)
    c.line(4, 12, 11, 4)
    c.line(5, 13, 12, 5)

@glyph
def g_arp(c):                                      # an arpeggio: four notes, up and over, one after another
    for x, y in ((2, 11), (6, 5), (10, 1), (14, 7)):
        c.circle(x, y, 1.7, True)
    c.line(0, 15, 15, 15)


@glyph
def g_steps(c):                                    # a pattern of steps: two rows of four, some lit
    for i in range(4):
        c.rect(i * 4, 2, 3, 5, i in (0, 2))
        c.rect(i * 4, 9, 3, 5, i in (1, 3))


@glyph
def g_gate(c):                                     # a gate: a pulse that opens and closes
    c.poly([(0, 13), (4, 13), (4, 3), (11, 3), (11, 13), (15, 13)])
    c.line(5, 13, 10, 13)


@glyph
def g_swing(c):                                    # a pendulum: a rod, a weight, the way it goes
    c.line(8, 0, 4, 11)
    c.circle(4, 12, 2.4, True)
    c.arc(8, 0, 14, 62, 88)
    c.set(12, 14)


@glyph
def g_accent(c):                                   # an accent: a mark leaning in on a note
    c.poly([(1, 2), (14, 7), (1, 12)])
    c.line(1, 15, 14, 15)


@glyph
def g_rest(c):                                     # a rest: the quarter rest's zigzag
    c.poly([(7, 0), (10, 4), (6, 8), (10, 12)])
    c.line(10, 12, 7, 12)
    c.line(7, 12, 7, 15)


@glyph
def g_dice(c):                                     # a die, five pips
    c.rect(1, 1, 14, 14)
    for x, y in ((4, 4), (10, 4), (7, 7), (4, 10), (10, 10)):
        c.rect(x, y, 2, 2, True)


@glyph
def g_write(c):                                    # a pencil
    c.poly([(2, 14), (3, 9), (11, 1), (14, 4), (6, 12), (2, 14)])
    c.line(9, 3, 12, 6)
    c.line(3, 9, 6, 12)


@glyph
def g_euclid(c):                                   # a ring, three beats struck round it
    c.circle(7.5, 7.5, 6.3)
    for k in (0, 3, 6):
        a = math.radians(-90 + k * 45)
        c.circle(7.5 + 6.3 * math.cos(a), 7.5 + 6.3 * math.sin(a), 2.0, True)


@glyph
def g_roll(c):                                     # a ratchet: the same strike again, softer each time
    for i, h in enumerate((13, 10, 7, 4)):
        c.rect(1 + i * 4, 14 - h, 2, h + 1, True)


NAMES = list(G)


def build():
    out = []
    for n in NAMES:
        c = C()
        G[n](c)
        out.append(c.rows())
    tiny = []
    for ch in TINY_ORDER:
        g = TINY[ch]
        v = 0
        for j in range(5):
            for i in range(3):
                v = v << 1 | (g[j][i] == "#")
        tiny.append(v)
    return out, tiny


def header():
    out, tiny = build()
    L = ["/* SPDX-License-Identifier: GPL-3.0-only */",
         "/* Generated by tools/gen_glyphs.py: the screens' symbols. Do not edit; change the generator and run it. */",
         "#ifndef GLYPH_DATA_H", "#define GLYPH_DATA_H", "",
         "enum {"]
    L.append("    " + ", ".join("GL_" + n.upper() for n in NAMES) + ", GL_N")
    L.append("};")
    L.append("/* 16 rows, bit 15 the left pixel */")
    L.append("static const uint16_t GL_DATA[GL_N][16] = {")
    for n, rows in zip(NAMES, out):
        L.append("    {" + ",".join("0x%04X" % r for r in rows) + "},  /* " + n + " */")
    L.append("};")
    L.append("/* the tiny type, 3 x 5, row by row, 15 bits (the first pixel is bit 14), for: " + TINY_ORDER + " */")
    L.append('#define TN_CHARS "' + TINY_ORDER + '"')
    L.append("static const uint16_t TN_DATA[%d] = {" % len(tiny))
    L.append("    " + ",".join("0x%04X" % t for t in tiny))
    L.append("};")
    L.append("#endif")
    return "\n".join(L) + "\n"


def sheet(path):
    from PIL import Image, ImageDraw
    out, _ = build()
    S, cols = 8, 10
    rows = (len(NAMES) + cols - 1) // cols
    cw, ch = 16 * S + 14, 16 * S + 26
    im = Image.new("RGB", (cols * cw, rows * ch), (255, 255, 255))
    d = ImageDraw.Draw(im)
    for i, (n, r) in enumerate(zip(NAMES, out)):
        ox, oy = (i % cols) * cw + 7, (i // cols) * ch + 4
        d.rectangle([ox - 1, oy - 1, ox + 16 * S, oy + 16 * S], outline=(225, 225, 225))
        for y in range(16):
            for x in range(16):
                if r[y] >> (15 - x) & 1:
                    d.rectangle([ox + x * S, oy + y * S, ox + x * S + S - 1, oy + y * S + S - 1], fill=(58, 112, 113))
        d.text((ox, oy + 16 * S + 3), n, fill=(60, 60, 60))
    im.save(path)


if __name__ == "__main__":
    if "--sheet" in sys.argv:
        sheet(sys.argv[sys.argv.index("--sheet") + 1])
    elif "--check" in sys.argv:
        if not OUT.exists() or OUT.read_text() != header():
            sys.exit("gen_glyphs: firmware/gen/glyph_data.h is not what tools/gen_glyphs.py makes: run it")
        print("gen_glyphs: header matches the generator, %d glyphs" % len(NAMES))
    else:
        OUT.write_text(header())
        print("wrote %s: %d glyphs, %d tiny characters" % (OUT, len(NAMES), len(TINY_ORDER)))
