#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Pack Set-maker's rings.json into the small binary tools/rings2c.py reads: 72 bytes a ring, no floats to parse.

  python3 tools/pack_rings.py rings.json tools/data/rings_packed.bin     # rings.json: https://set-maker.eu/data/rings.json

One record, little endian:
    u32 id hash         FNV-1a (32 bit) of the ring's id: the site's own, it decides each ring's cuts in Correction
    u32 pitch           millihertz (the site's pitchHz, up to 3 decimals, exact)
    u16 decay           centiseconds (the site's decayS, 2 decimals, exact)
    u8  partials        how many partials the ring has in all
    u8  bell            the Lurie bell number (bellNumber, else derivedFromBell for a synthetic ring), 255 = none
    u8  flags           bit 0 synthetic, bit 1 the pitch rule was not met (no partial between 200 and 2000 Hz)
    u8  syn index       SYN number of a synthetic ring, else 0
    u8  energy          percent of the ring's energy (amplitude^2 x decay time) the 8 kept partials carry
    u8  pad
    8 x { u24 hz x 100, u16 (log2 amp + 24) x 2048, u16 (log2 tau + 10) x 2048 }    the 8 kept partials: the one at the
                                                                                     ring's pitch first, then by energy

tools/data/rings_packed.bin, the file this firmware is built from, was packed in a browser from the live
rings.json (built 2026-12-08, 200 rings, CRC-32 of the 14400 bytes 83dad570), because the build environment could not
reach the site. This script writes the same format from the file itself; tools/rings2c.py decodes both, and
tests/ringsynth_check.py checks the rings it makes against firmware/gen/rings_data.json.
"""
import json
import math
import struct
import sys
from pathlib import Path

NP = 8
REC = 72


def fnv1a(s):
    """The site's own hash (its Ue): FNV-1a over the id's UTF-16 code units, 32 bits."""
    h = 0x811C9DC5
    raw = s.encode("utf-16-le")
    for u in struct.unpack("<%dH" % (len(raw) // 2), raw):
        h ^= u
        h = (h * 16777619) & 0xFFFFFFFF
    return h


def pick_partials(r):
    f, a = r["partialsHz"], r["partialAmps"]
    tau = r.get("partialTauS") or [2.0] * len(f)  # (a ring with no measured decay: 2 s, as the older builds did)
    t = [max(float(x), 1e-3) for x in tau]
    n = len(f)
    energy = [a[i] ** 2 * t[i] for i in range(n)]
    pitch = float(r["pitchHz"])
    ip = min(range(n), key=lambda i: abs(math.log(f[i] / pitch)))
    rest = sorted((i for i in range(n) if i != ip), key=lambda i: -energy[i])
    order = ([ip] + rest)[:NP]
    share = sum(energy[i] for i in order) / sum(energy)
    return order, t, share


def pack_ring(r):
    order, t, share = pick_partials(r)
    f, a = r["partialsHz"], r["partialAmps"]
    bell = r.get("bellNumber")
    if not isinstance(bell, int):
        bell = r.get("derivedFromBell")
    if not isinstance(bell, int):
        bell = 255
    flags = (1 if r.get("origin") == "synthetic" else 0) | (2 if r.get("pitchRuleMet") is False else 0)
    out = struct.pack("<IIHBBBBBB", fnv1a(r["id"]), int(round(float(r["pitchHz"]) * 1000)),
                      int(round(float(r.get("decayS", 0)) * 100)), min(255, len(f)), bell, flags,
                      int(r.get("synIndex", 0)) & 255, int(round(share * 100)), 0)
    for i in order:
        hz = int(round(float(f[i]) * 100))
        q_a = int(round((math.log2(max(a[i], 1e-9)) + 24) * 2048))
        q_t = int(round((math.log2(t[i]) + 10) * 2048))
        out += struct.pack("<I", hz)[:3] + struct.pack("<HH", max(0, min(65535, q_a)), max(0, min(65535, q_t)))
    out += b"\0" * (REC - len(out))               # (a ring with fewer than 8 partials: silent fillers)
    assert len(out) == REC
    return out


def main():
    if len(sys.argv) != 3:
        raise SystemExit(__doc__)
    data = json.loads(Path(sys.argv[1]).read_text())
    if isinstance(data, dict):
        data = data.get("rings", data)
    blob = b"".join(pack_ring(r) for r in data)
    Path(sys.argv[2]).parent.mkdir(parents=True, exist_ok=True)
    Path(sys.argv[2]).write_bytes(blob)
    print(f"{len(data)} rings, {len(blob)} bytes -> {sys.argv[2]}")


if __name__ == "__main__":
    main()
