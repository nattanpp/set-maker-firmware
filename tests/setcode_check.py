#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Set codes, both sides: the firmware's C (firmware/src/setcode.h, tests/setcode_test.c, with the address and undefined-behaviour
sanitizers) and its JavaScript twin (docs/setcode/setcode.ts, tests/setcode_check.mjs). The C makes the vectors; the JavaScript
reads them and writes them back.

  python3 tests/setcode_check.py
"""
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "build"
OUT.mkdir(exist_ok=True)
exe = OUT / "setcode_test"
cc = ["cc", "-O1", "-g", "-Wall", "-Wno-unused-function", "-Wno-format-zero-length", "-fsanitize=address,undefined",
      "-I", str(ROOT / "firmware/src"), "-I", str(ROOT / "firmware/gen"), "-o", str(exe), str(ROOT / "tests/setcode_test.c")]
subprocess.run(cc, check=True)
r = subprocess.run([str(exe)], capture_output=True, text=True)
print(r.stdout.strip().splitlines()[-1], "(C, with sanitizers)")
if r.returncode:
    print(r.stdout)
    print(r.stderr)
    sys.exit(1)
vec = OUT / "setcode_vectors.txt"
with open(vec, "w") as f:
    v = subprocess.run([str(exe), "--vectors"], stdout=f, stderr=subprocess.PIPE, text=True)
if v.returncode:
    print(v.stderr)
    sys.exit(1)
j = subprocess.run(["node", "--experimental-strip-types", "--no-warnings", str(ROOT / "tests/setcode_check.mjs"), str(vec)], capture_output=True, text=True)
print(j.stdout.strip())
if j.returncode:
    print(j.stderr)
sys.exit(j.returncode)
