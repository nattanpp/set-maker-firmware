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
                "-o", str(ROOT / "build/setui_test"), str(ROOT / "tests/setui_test.c")], check=True)
r = subprocess.run([str(ROOT / "build/setui_test"), str(OUT / "ui")], capture_output=True, text=True)
print(r.stdout.strip())
files = sorted(OUT.glob("ui-*.ppm"))
ims = []
for f in files:
    im = Image.open(f).resize((480, 480), Image.NEAREST)
    im.save(f.with_suffix(".png"))
    ims.append(im.resize((240, 240), Image.LANCZOS))
    f.unlink()
cols = 7
rows = (len(ims) + cols - 1) // cols
sheet = Image.new("RGB", (cols * 244, rows * 244), (30, 30, 30))
for i, im in enumerate(ims):
    sheet.paste(im, ((i % cols) * 244 + 2, (i // cols) * 244 + 2))
sheet.save(OUT / "contact-sheet.png")
print(f"{len(ims)} screens -> {OUT}")
sys.exit(r.returncode)
