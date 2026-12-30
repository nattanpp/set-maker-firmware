#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Draws every screen of SET-MAKER on a computer (tests/setui_test.c, the real font) and writes them as PNG files and a
contact sheet in build/ui/. The C program fails if a page draws over the header or the status line.

  python3 tests/setui_check.py
"""
import subprocess
import sys
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "build" / "ui"
OUT.mkdir(parents=True, exist_ok=True)
for old in OUT.glob("*"):
    old.unlink()
subprocess.run(["cc", "-O2", "-Wall", "-Wno-unused-function", "-I", str(ROOT / "firmware/src"), "-I", str(ROOT / "firmware/gen"),
                "-o", str(ROOT / "build/setui_test"), str(ROOT / "tests/setui_test.c"), "-lm"], check=True)
r = subprocess.run([str(ROOT / "build/setui_test"), str(OUT / "ui")], capture_output=True, text=True)
print(r.stdout.strip())
code = r.returncode
for look, name in ((1, "ink"), (2, "sand")):          # every page again in the other two looks: the same checks (header, status line, edges), no pictures kept
    tmp = ROOT / "build" / ("ui-" + name)
    tmp.mkdir(parents=True, exist_ok=True)
    for old in tmp.glob("*"):
        old.unlink()
    r2 = subprocess.run([str(ROOT / "build/setui_test"), str(tmp / "ui"), str(look)], capture_output=True, text=True)
    lines = r2.stdout.strip().splitlines()
    print("look " + name + ": " + (lines[-1] if lines else "no output"))
    code = code or r2.returncode
    for old in tmp.glob("*"):
        old.unlink()
    tmp.rmdir()
files = sorted(OUT.glob("ui-*.ppm"))
ims = []
for f in files:
    im = Image.open(f).resize((480, 480), Image.NEAREST)
    im.save(f.with_suffix(".png"))
    ims.append(im.resize((240, 240), Image.LANCZOS))
    f.unlink()
# the picture of the three looks (a guide page): the bowl picture in each look and the settings card in the sand look, four screens in a square
def shot_named(name):
    found = sorted(OUT.glob("ui-*-" + name + ".png"))
    return Image.open(found[0]).convert("RGB").resize((240, 240), Image.NEAREST)
sq = Image.new("RGB", (480, 480), (255, 255, 255))
for k, nm in enumerate(("pool-look-teal", "pool-look-ink", "pool-look-sand", "global-pool-custom")):
    sq.paste(shot_named(nm), ((k % 2) * 240, (k // 2) * 240))
for k in range(480):                            # a hairline between the four (every screen's own edge is paper)
    sq.putpixel((239, k), (214, 212, 202)); sq.putpixel((k, 239), (214, 212, 202))
sq.resize((480, 480)).save(OUT / "ui-999-looks-sheet.png")
cols = 7
rows = (len(ims) + cols - 1) // cols
sheet = Image.new("RGB", (cols * 244, rows * 244), (30, 30, 30))
for i, im in enumerate(ims):
    sheet.paste(im, ((i % cols) * 244 + 2, (i // cols) * 244 + 2))
sheet.save(OUT / "contact-sheet.png")
print(f"{len(ims)} screens -> {OUT}")
sys.exit(code)
