#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Compiles what SET-MAKER adds to the firmware (tests/chip_rules.c) for a 32-bit soft-float target, with every function
made visible, and lists the helper routines the compiler would call from a library the chip does not have: float and
double helpers, 64-bit division and remainder, shifts of 64 bits that need a call. Fails if there are any. Needs clang
and llvm-nm.

  python3 tests/chip_rules.py
"""
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "build" / "chip"
OUT.mkdir(parents=True, exist_ok=True)
obj = OUT / "chip_rules.o"
cmd = ["clang", "-target", "i386-none-elf", "-m32", "-O2", "-ffreestanding", "-fno-builtin", "-msoft-float", "-mno-sse", "-mno-mmx",
       "-Wall", "-Wno-unused-function", "-Dstatic=", "-Dinline=",
       "-I", str(ROOT / "firmware/src"), "-I", str(ROOT / "firmware/gen"), "-c", str(ROOT / "tests/chip_rules.c"), "-o", str(obj)]
r = subprocess.run(cmd, capture_output=True, text=True)
if r.returncode:
    print(r.stderr)
    sys.exit(1)
warn = [l for l in r.stderr.splitlines() if "warning" in l]
nm = subprocess.run(["llvm-nm", "-u", str(obj)], capture_output=True, text=True, check=True).stdout.split()
helpers = sorted(s for s in nm if s.startswith("__") or "float" in s or "double" in s)
libc = sorted(s for s in nm if s not in helpers and s != "U" and not s.startswith("."))
sizes = subprocess.run(["llvm-size", str(obj)], capture_output=True, text=True).stdout.strip().splitlines()
print("compiled for i386 soft-float, %d warnings" % len(warn))
for w in warn[:10]:
    print("  ", w)
print("library routines it needs besides libc.c's:", ", ".join(libc) or "none")
print("float / 64-bit helpers it needs:", ", ".join(helpers) or "none")
if sizes:
    print(sizes[-1])
sys.exit(1 if helpers or warn else 0)
