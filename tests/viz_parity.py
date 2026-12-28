#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Draws every case of tests/viz_cases.txt twice, in C (firmware/src/setviz.h, the FM-1's) and in JavaScript (tools/ringviz.js, the
site's), and compares every pixel. They must be identical: the picture on the site is the picture on the FM-1.

  python3 tests/viz_parity.py            (needs a C compiler and node)
"""
import struct
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
B = ROOT / "build"
B.mkdir(exist_ok=True)
subprocess.run(["cc", "-O2", "-Wall", "-Wno-unused-function", f"-I{ROOT / 'firmware/src'}", f"-I{ROOT / 'firmware/gen'}",
                "-o", str(B / "viz_test"), str(ROOT / "tests/viz_test.c")], check=True)
subprocess.run([str(B / "viz_test"), str(B / "viz_c.bin")], check=True, cwd=ROOT, stdout=subprocess.DEVNULL)
subprocess.run(["node", str(ROOT / "tests/viz_js.mjs"), str(B / "viz_js.bin")], check=True, cwd=ROOT, stdout=subprocess.DEVNULL)


def pictures(path):
    d = path.read_bytes()
    o, out = 0, []
    while o < len(d):
        w, h = struct.unpack_from("<II", d, o)
        o += 8
        out.append((w, h, d[o:o + w * h * 2]))
        o += w * h * 2
    return out


c, j = pictures(B / "viz_c.bin"), pictures(B / "viz_js.bin")
bad = 0
if len(c) != len(j):
    print(f"FAIL: C drew {len(c)} pictures, JavaScript {len(j)}")
    sys.exit(1)
pix = 0
for i, (a, b) in enumerate(zip(c, j)):
    pix += a[0] * a[1]
    if a[:2] != b[:2]:
        print(f"FAIL picture {i}: size {a[:2]} vs {b[:2]}")
        bad += 1
        continue
    diff = [k for k in range(a[0] * a[1]) if a[2][2 * k:2 * k + 2] != b[2][2 * k:2 * k + 2]]
    if diff:
        k = diff[0]
        print(f"FAIL picture {i} ({a[0]} x {a[1]}): {len(diff)} pixels differ, first at x {k % a[0]} y {k // a[0]}: "
              f"C {a[2][2 * k] | a[2][2 * k + 1] << 8:04x} JS {b[2][2 * k] | b[2][2 * k + 1] << 8:04x}")
        bad += 1
print(f"viz parity: {len(c)} pictures, {pix} pixels, {bad} pictures differ")

# the live partials: the ring voice's own state against the model the site uses (ringPartialsAfter)
subprocess.run(["cc", "-O2", "-Wall", "-Wno-unused-function", f"-I{ROOT / 'firmware/src'}", f"-I{ROOT / 'firmware/gen'}",
                "-o", str(B / "viz_voice_test"), str(ROOT / "tests/viz_voice_test.c")], check=True)
vcases = [(0, 8, 2, 1), (0, 3, 0, 50), (0, 8, 4, 400), (33, 8, 2, 172), (120, 5, 3, 1000), (199, 8, 1, 30), (77, 1, 2, 2000)]
vbad = 0
for ring, heard, ds, blocks in vcases:
    cv = subprocess.run([str(B / "viz_voice_test"), str(ring), str(heard), str(ds), str(blocks)], capture_output=True, text=True, check=True).stdout.split("\n")
    js = subprocess.run(["node", "--input-type=module", "-e",
                         "import fs from 'node:fs';import * as V from './tools/ringviz.js';"
                         "const r=JSON.parse(fs.readFileSync('firmware/gen/rings_data.json'));"
                         f"for(const p of V.ringPartialsAfter(r[{ring}],{heard},{ds},{blocks}))console.log(p.mhz+' '+p.a)"],
                        capture_output=True, text=True, check=True, cwd=ROOT).stdout.split("\n")
    if [l for l in cv if l] != [l for l in js if l]:
        print(f"FAIL voice ring {ring} heard {heard} dscale {ds} after {blocks} blocks:\n  C  {cv}\n  JS {js}")
        vbad += 1
print(f"viz voice: {len(vcases)} cases, {vbad} differ")
sys.exit(1 if bad or vbad else 0)
