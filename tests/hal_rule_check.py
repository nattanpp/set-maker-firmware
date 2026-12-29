#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The build's hardware rule, run on its own: every register access lives in firmware/hal/. Nothing in firmware/src/ or
firmware/loader/ may name a register address, cast to a volatile pointer, use inline asm or use a HAL register macro.
tools/build.py fails the real build on any of these, after the compile; this runs the same check in seconds, without
the JieLi toolchain.

  python3 tests/hal_rule_check.py
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "tools"))
import build  # noqa: E402  (the build's own check, not a copy of it)

errors = build.mmio_check()
for e in errors:
    print("FAIL", e)
if errors:
    sys.exit(f"hal_rule_check: {len(errors)} register access(es) outside hal/")
print("hal_rule_check: src/ and loader/ reach the hardware only through hal/")
