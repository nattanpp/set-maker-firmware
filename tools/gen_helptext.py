#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The words of the FM-1's own HELP card for each page (tools/helptext.py) as firmware/gen/helptext_data.h.

  python3 tools/gen_helptext.py            write firmware/gen/helptext_data.h
  python3 tools/gen_helptext.py --check    fail if the header is not what this makes, if a line cannot be drawn or does not fit the
                                           screen, or if a page's controls are not the ones its button cards (tools/gen_buttons.py) list

The text has no pointers: one block of characters (a string after a string, each ending in a 0) and tables of where each begins, so the
chip keeps all of it in flash and none in RAM (a table of pointers is data that something must set up)."""
import importlib.util
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "firmware" / "gen" / "helptext_data.h"
sys.path.insert(0, str(ROOT / "tools"))
import helptext  # noqa: E402

OK_CHARS = set("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789/:+-. ")     # what the tiny type of the screen can draw (setglyph.h, TN_CHARS) and a space
LINE_MAX = 46                                                    # the screen has room for 47 (190 px of 4 each, from x 46)
CONTROL_MAX = 9
HEAD_MAX = 36
ROW_H1, ROW_H2 = 12, 16                                          # a control with one line, with two (pixels; the plate is one less)
BODY_Y, BODY_H = 60, 140                                         # where the rows begin (under the heading) and how much room the screen leaves (to y 200)
# the cards of gen_buttons.py that are not a page of their own here, and why
CARD_IGNORED = {
    "everywhere-pages": "the buttons the HELP card of the panel and of what is hidden show",
    "everywhere-sound": "the same",
    "scope": "TONE: its pictures differ only in what ENV does, which the TONE card's line says",
    "waterfall": "the same",
    "orbit": "the same",
    "lanes": "TRACKS has the same controls",
    "looks": "the pictures of LOOK, on the personal card",
}


def load_cards():
    spec = importlib.util.spec_from_file_location("gen_buttons", ROOT / "tools" / "gen_buttons.py")
    gb = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(gb)
    return {c[0]: [r[0] for r in c[5]] for c in gb.CARDS}


def problems():
    bad = []
    ids = [p[0] for p in helptext.PAGES]
    if len(set(ids)) != len(ids):
        bad.append("a page id is used twice")
    for pid, head, cards, rows in helptext.PAGES:
        if not re.fullmatch(r"[A-Z][A-Z0-9]*", pid):
            bad.append(f"{pid}: the id is not a C name")
        if set(head) - OK_CHARS or len(head) > HEAD_MAX:
            bad.append(f"{pid}: the heading {head!r} cannot be drawn or is too long")
        ctl = [r[0] for r in rows]
        if len(set(ctl)) != len(ctl):
            bad.append(f"{pid}: a control is listed twice")
        for k, a, b in rows:
            for what, t, mx in (("control", k, CONTROL_MAX), ("line", a, LINE_MAX), ("second line", b, LINE_MAX)):
                if set(t) - OK_CHARS:
                    bad.append(f"{pid} {k}: the {what} {t!r} has {sorted(set(t) - OK_CHARS)}, which the screen cannot draw")
                if len(t) > mx:
                    bad.append(f"{pid} {k}: the {what} {t!r} is {len(t)} characters, at most {mx}")
            if not a:
                bad.append(f"{pid} {k}: no first line")
            if "  " in a + b or a != a.strip() or b != b.strip():
                bad.append(f"{pid} {k}: stray spaces")
        if len(rows) > 255:
            bad.append(f"{pid}: too many rows")
    for pid, head, cs, rows in helptext.PAGES:
        sc = screens(rows) + [len(rows)]
        for a, b in zip(sc, sc[1:]):
            used = sum(row_h(r) for r in rows[a:b])
            if used > BODY_H or b <= a:
                bad.append(f"{pid}: a screen of {used} pixels does not fit in {BODY_H}")
        if len(sc) - 1 > 5:
            bad.append(f"{pid}: {len(sc) - 1} screens, at most 5 (the dots of the title)")
    cards = load_cards()
    mapped = set()
    for pid, head, cs, rows in helptext.PAGES:
        for slug in cs:
            mapped.add(slug)
            if slug not in cards:
                bad.append(f"{pid}: there is no card {slug!r}")
                continue
            want, have = set(cards[slug]), {r[0] for r in rows}
            if want != have:
                bad.append(f"{pid}: against the card {slug!r}, missing {sorted(want - have)}, not on the card {sorted(have - want)}")
    for slug in cards:
        if slug not in mapped and slug not in CARD_IGNORED:
            bad.append(f"the card {slug!r} has no page here and is not in CARD_IGNORED")
    for slug in CARD_IGNORED:
        if slug not in cards:
            bad.append(f"CARD_IGNORED names a card that is gone: {slug!r}")
    return bad


def row_h(row):
    return ROW_H2 if row[2] else ROW_H1


def screens(rows):
    """The first row of each screen of a page: as few screens as it takes, and as even as it can make them."""
    hs = [row_h(r) for r in rows]

    def split(limit):
        out, used = [0], 0
        for i, h in enumerate(hs):
            if used + h > limit:
                out.append(i)
                used = 0
            used += h
        return out

    k = len(split(BODY_H))
    limit = -(-sum(hs) // k)
    while len(split(limit)) > k:
        limit += 1
    return split(limit)


def make():
    text, offs = [], []                                           # pieces of the block; where each string begins
    pos = 0

    def add(s):
        nonlocal pos
        offs.append(pos)
        text.append(s)
        pos += len(s) + 1

    name_at, row_at, page_first, page_scr, scr_at = [], [], [], [], []
    for pid, head, cs, rows in helptext.PAGES:
        add(head)
        name_at.append(offs[-1])
        page_first.append(len(row_at))
        page_scr.append(len(scr_at))
        scr_at += [len(row_at) + i for i in screens(rows)]
        for k, a, b in rows:
            add(k)
            row_at.append(offs[-1])
            add(a)
            add(b)
    page_first.append(len(row_at))
    page_scr.append(len(scr_at))
    scr_at.append(len(row_at))
    if pos > 65535:
        raise SystemExit("the text is more than 65535 characters")
    o = ["/* SPDX-License-Identifier: GPL-3.0-only */",
         "/* Made by tools/gen_helptext.py from tools/helptext.py: what each control does on each page, for the HELP card. Do not edit. */",
         "#ifndef HELPTEXT_DATA_H", "#define HELPTEXT_DATA_H", "#include <stdint.h>", ""]
    o.append("enum {")
    for i, p in enumerate(helptext.PAGES):
        o.append(f"    HT_{p[0]} = {i},")
    o.append(f"    HT_N = {len(helptext.PAGES)}")
    o.append("};")
    o.append(f"#define HT_ROWS {len(row_at)}u")
    o.append(f"#define HT_TEXT_LEN {pos}u")
    o.append(f"#define HT_ROW_H1 {ROW_H1}")
    o.append(f"#define HT_ROW_H2 {ROW_H2}")
    o.append(f"#define HT_BODY_Y {BODY_Y}")
    o.append(f"#define HT_SCREENS {len(scr_at) - 1}u")
    o.append("/* the characters: each string ends in a 0. A page is its heading, then for each of its controls: the control, the first line, the second (maybe empty) */")
    o.append("static const char HT_TEXT[] =")
    for s in text:
        o.append(f'    "{s}" "\\0"')
    o[-1] += ";"
    o.append("static const uint16_t HT_NAME_AT[HT_N] = {" + ", ".join(map(str, name_at)) + "};     /* where each page's heading begins */")
    o.append("static const uint16_t HT_ROW_AT[HT_ROWS] = {" + ", ".join(map(str, row_at)) + "};   /* where each control's string begins (its two lines follow) */")
    o.append("static const uint16_t HT_PAGE_FIRST[HT_N + 1] = {" + ", ".join(map(str, page_first)) + "};     /* the first control of each page: its rows are up to the next's */")
    o.append("static const uint16_t HT_PAGE_SCR[HT_N + 1] = {" + ", ".join(map(str, page_scr)) + "};     /* the first screen of each page */")
    o.append("static const uint16_t HT_SCR_AT[HT_SCREENS + 1] = {" + ", ".join(map(str, scr_at)) + "};     /* the first control of each screen: its controls are up to the next's */")
    o.append("")
    o.append("#endif")
    return "\n".join(o) + "\n"


def main():
    bad = problems()
    if bad:
        print("\n".join(bad))
        return 1
    new = make()
    if "--check" in sys.argv:
        if not OUT.exists() or OUT.read_text() != new:
            print("firmware/gen/helptext_data.h is not what tools/helptext.py makes: run python3 tools/gen_helptext.py")
            return 1
        n = sum(len(p[3]) for p in helptext.PAGES)
        sn = sum(len(screens(p[3])) for p in helptext.PAGES)
        print(f"helptext: {len(helptext.PAGES)} pages, {n} controls on {sn} screens, all lines fit and every card's controls are here")
        return 0
    OUT.write_text(new)
    print(f"wrote {OUT.relative_to(ROOT)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
