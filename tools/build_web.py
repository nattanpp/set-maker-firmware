#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Build the FM-1 emulator for a web page: the firmware's own app (firmware/src/dinghy.c) compiled to WebAssembly with
the browser host (firmware/web/host_web.c), and the page module that drives it (web/fm1emu.js).

  python3 tools/build_web.py                    build/web/fm1.wasm, build/web/fm1emu.js
  python3 tools/build_web.py --release 3.11.0    build/web/fm1-3.11.0.wasm, build/web/fm1emu-3.11.0.js (the module names its wasm)

Needs clang with the wasm32 target and wasm-ld (the packages clang and lld). No libc, no emscripten: the firmware needs none.
The checks here: the module imports nothing (it is a closed machine), exports what the page calls, fits the size limit."""
import argparse
import hashlib
import json
import os
import shutil
import subprocess
import sys
from pathlib import Path

SRC = Path(__file__).resolve().parents[1]
FW = SRC / "firmware"
OUT = SRC / "build" / "web"
MAX_WASM = 448 * 1024
EXPORTS = ["fm1_step", "fm1_ms_now", "fm1_fb", "fm1_key", "fm1_button", "fm1_knob", "fm1_knob_pos", "fm1_midi", "fm1_leds_lo",
           "fm1_leds_hi", "fm1_glow_lo", "fm1_glow_hi", "fm1_audio", "fm1_audio_w", "fm1_audio_cap", "fm1_store", "fm1_store_n",
           "fm1_store_gen", "fm1_persist_n", "fm1_midi_out_w", "fm1_midi_out", "fm1_tap_kind", "fm1_rows_n", "fm1_row_y", "fm1_row_h",
           "fm1_row_cur", "fm1_chips_n", "fm1_chip_x", "fm1_chip_y", "fm1_chip_w", "fm1_chip_on", "fm1_chip_kind", "fm1_chip_id", "fm1_chip_n", "memory"]


def tool(*names):
    for n in names:
        p = shutil.which(n)
        if p:
            return p
    sys.exit("build_web: %s not found (install clang and lld)" % "/".join(names))


def leb(b, i):
    v = s = 0
    while True:
        c = b[i]; i += 1
        v |= (c & 0x7F) << s; s += 7
        if not c & 0x80:
            return v, i


def sections(b):
    """(id, payload offset, payload end) of every section of a wasm module."""
    if b[:8] != b"\0asm\1\0\0\0":
        sys.exit("build_web: not a wasm module")
    i, out = 8, []
    while i < len(b):
        sid = b[i]; n, j = leb(b, i + 1)
        out.append((sid, j, j + n)); i = j + n
    return out


def export_names(b):
    for sid, a, e in sections(b):
        if sid == 7:
            n, i = leb(b, a); names = []
            for _ in range(n):
                l, i = leb(b, i); names.append(b[i:i + l].decode()); i += l + 1
                _, i = leb(b, i)
            return names
    return []


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--release", help="X.Y.Z: names the files with the version")
    a = ap.parse_args()
    ver = a.release or "dev"
    sfx = "-" + a.release if a.release else ""
    cc = tool("clang", "clang-18", "clang-17", "clang-16", "clang-15")
    ld = tool("wasm-ld", "wasm-ld-18", "wasm-ld-17", "wasm-ld-16", "wasm-ld-15")
    OUT.mkdir(parents=True, exist_ok=True)
    obj = OUT / "dinghy.o"
    subprocess.run([cc, "--target=wasm32", "-Os", "-ffreestanding", "-nostdlib", "-mbulk-memory", "-Wall",
                    "-Wno-unused-function", "-Wno-unused-variable", "-DDINGHY_HOST", "-DDINGHY_WEB", '-DAPP_VER="%s"' % ver,
                    "-I%s/hal" % FW, "-I%s/src" % FW, "-I%s/gen" % FW, "-I%s/web" % FW, "-c", str(FW / "src" / "dinghy.c"),
                    "-o", str(obj)], check=True)
    wasm = OUT / ("fm1%s.wasm" % sfx)
    subprocess.run([ld, "--no-entry", "--gc-sections", "--strip-all", "-z", "stack-size=262144", "--initial-memory=4194304",
                    "--max-memory=16777216", "-o", str(wasm), str(obj)], check=True)
    obj.unlink()
    b = wasm.read_bytes()
    for sid, s, e in sections(b):
        if sid == 2 and leb(b, s)[0]:
            sys.exit("build_web: the module imports something: it must be a closed machine")
    have = set(export_names(b))
    missing = [x for x in EXPORTS if x not in have]
    if missing:
        sys.exit("build_web: not exported: " + ", ".join(missing))
    if len(b) > MAX_WASM:
        sys.exit("build_web: %d bytes, the limit is %d" % (len(b), MAX_WASM))
    js = (SRC / "web" / "fm1emu.js").read_text()
    if "__FM1_WASM__" not in js:
        sys.exit("build_web: web/fm1emu.js does not name its wasm (__FM1_WASM__)")
    (OUT / ("fm1emu%s.js" % sfx)).write_text(js.replace("__FM1_WASM__", wasm.name).replace("__FM1_VERSION__", ver))
    man = {"version": ver, "wasm": wasm.name, "bytes": len(b), "sha256": hashlib.sha256(b).hexdigest(), "module": "fm1emu%s.js" % sfx}
    (OUT / "manifest.json").write_text(json.dumps(man, indent=2) + "\n")
    print("build_web: %s %d bytes (%d gzipped), imports none, %d exports" % (wasm.name, len(b), len(__import__("gzip").compress(b, 9)), len(have)))


if __name__ == "__main__":
    main()
