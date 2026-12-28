#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Checks the integer port of Set-maker's four ways (firmware/src/setlogic.h, setlabel.h) two ways.

1. setmath: sm_lg() (pitch to cents) and sm_shift_mhz() (a cut's new pitch) against floating-point maths.
2. setlogic: 368 sets, each made by the C port and, in advance, by Set-maker's own functions (the site's code, run in a
   browser by tests/site_oracle.js against the same 200 rings). Both sides hash the same canonical text: which rings are
   in the set (in order) and which are left out, the counts (cuts, lost, in tune, gaps, spread) and the whole label, word
   for word. tests/data/setlogic_expected.txt holds the site's hashes; they were made from the site build of 2026-12-08.

  python3 tests/setlogic_check.py            (needs a C compiler)
"""
import math
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CC = ["cc", "-O2", f"-I{ROOT / 'firmware/src'}", f"-I{ROOT / 'firmware/gen'}"]
BUILD = ROOT / "build"


def build(src, out):
    BUILD.mkdir(exist_ok=True)
    subprocess.run(CC + ["-o", str(BUILD / out), str(ROOT / "tests" / src)], check=True)
    return subprocess.run([str(BUILD / out)], check=True, capture_output=True, text=True).stdout


def check_math():
    worst_lg, bad_shift = 0.0, 0
    rows = build("setmath_test.c", "setmath_test").split("\n")
    n = 0
    for ln in rows:
        if not ln:
            continue
        mhz, lg, c, sh = map(int, ln.split())
        n += 1
        exact = 1200 * math.log2(mhz) * 4096
        worst_lg = max(worst_lg, abs(lg - exact) / 4096)
        want = round(max(20.0, mhz / 1000 * 2 ** (c / 4096 / 1200)) * 100) * 10     # toFixed(2), in millihertz
        if abs(sh - want) > 10:
            bad_shift += 1
        elif sh != want:
            bad_shift += 0.001                                                          # a rounding tie, one step off
    print(f"setmath: {n} values, worst log error {worst_lg:.5f} cent, {int(bad_shift)} cut pitches off by more than 0.01 Hz")
    return worst_lg < 0.002 and int(bad_shift) == 0


def check_logic():
    got = build("setlogic_test.c", "setlogic_test").split("\n")[0].strip()
    want = (ROOT / "tests/data/setlogic_expected.txt").read_text().strip()
    bad = [i for i in range(len(want) // 8) if got[i * 8:i * 8 + 8] != want[i * 8:i * 8 + 8]]
    print(f"setlogic: {len(want) // 8} sets, {len(bad)} differ from the site's own" + (f" (cases {bad[:20]})" if bad else ""))
    return not bad and len(got) == len(want)


if __name__ == "__main__":
    ok = check_math()
    ok = check_logic() and ok
    sys.exit(0 if ok else 1)
