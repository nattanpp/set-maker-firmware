#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Turn Set-maker's rings into firmware/gen/rings_data.h: the integer tables the FM-1 plays and sorts by.

The chip has no FPU, so everything the audio interrupt and the set logic need is worked out here, once:

  * for each ring: its pitch in millihertz and the site's id hash (what Correction's cuts are drawn from), its decay,
    the bell it comes from, whether it is synthetic, and the 8 partials it keeps (the one at the ring's pitch first)
  * per partial: the phase step per frame at 44.1 kHz for the ring as measured, the amplitude (Q15), the decay per
    audio block (Q24) and where its bar goes on the screen

  python3 tools/rings2c.py                                 # the packed rings in tools/data (the live site's, 200 rings)
  python3 tools/rings2c.py --rings rings.json              # or straight from a rings.json (packs it first)
  python3 tools/rings2c.py --check                         # print what would be written, write nothing

The same numbers go to a JSON next to the header (rings_data.json) so tests can read them back.
"""
import argparse
import json
import math
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import pack_rings  # noqa: E402

NP = 8                      # partials kept per ring (RS_NP in ringsynth.h)
FS = 44100.0
BLOCK = 256                 # frames per audio block (the platform's)
RMS_TARGET = 0.10           # full scale RMS of a ring's kept partials, all at their starting level
PEAK_MAX = 0.5              # the partials' amplitudes may not add up to more than this (one voice's worst case)
F_LO, F_HI = 60.0, 20000.0  # the screen's frequency axis
BAR_X0, BAR_X1 = 4, 235     # x range of a bar on the 240 px wide screen
BAR_H = 56                  # tallest bar, pixels
BAR_DB = 48.0               # dB range below the strongest partial that gets a bar
NYQ_GUARD = 0.42            # a partial above this x the sample rate is not played (ringsynth.h)
REC = pack_rings.REC
FOCUS_T = 1.5               # the pitch focus: a partial's salience is its mean level over the first 1.5 s (what a listener takes as the note)
FOCUS_K = 1.0               # a partial that is not an octave of the pitch may not be more salient than the pitch partial ...
FOCUS_N = 8.0               # ... above that its excess, in dB, is cut to an eighth


def unpack(blob):
    """The packed records back to numbers (the inverse of pack_rings.pack_ring)."""
    if len(blob) % REC:
        raise SystemExit(f"rings2c: {len(blob)} bytes is not a whole number of {REC}-byte records")
    out = []
    for o in range(0, len(blob), REC):
        idh, mhz, dec, total, bell, flags, syn, energy, _ = struct.unpack_from("<IIHBBBBBB", blob, o)
        parts = []
        for k in range(NP):
            q = o + 16 + k * 7
            hz100 = blob[q] | blob[q + 1] << 8 | blob[q + 2] << 16
            qa, qt = struct.unpack_from("<HH", blob, q + 3)
            parts.append(dict(hz=hz100 / 100.0, amp=2.0 ** (qa / 2048.0 - 24) if hz100 else 0.0,
                              tau=2.0 ** (qt / 2048.0 - 10) if hz100 else 0.0))
        out.append(dict(idhash=idh, mhz=mhz, decay_cs=dec, total=total, bell=bell, flags=flags, syn=syn,
                        energy=energy, parts=parts))
    return out


def salience(p):
    """The mean level of a partial over its first FOCUS_T seconds: its start level and how long it lasts, in one number."""
    tau = max(p["tau"], 1e-3)
    return p["amp"] * tau * (1.0 - math.exp(-FOCUS_T / tau)) / FOCUS_T


def is_octave(ratio):
    lg = math.log2(ratio)
    return abs(lg - round(lg)) < 0.035


def focus(r):
    """One key, one bell, by ear. A measured bell can carry a partial that outweighs its own pitch partial (a ring whose
    pitch partial sits 20 dB under another sounds at that other pitch, with its own pitch as a murmur under it: two bells
    for one key). So no partial that is not an octave of the pitch may be more salient than the pitch partial; what is above
    that is cut to an eighth of its excess in dB. Octaves of the pitch are left alone (they strengthen the note), and so is
    everything under the limit: the bell keeps its colour, it just no longer rings as another note. Returns the ring with the
    partials' amplitudes changed (the pitch partial, and the frequencies and decays, are never touched)."""
    parts = [dict(p) for p in r["parts"]]
    act = [p for p in parts if p["hz"] > 0]
    if len(act) < 2:
        return dict(r, parts=parts)
    s0 = salience(act[0])
    for p in act[1:]:
        if is_octave(p["hz"] / act[0]["hz"]):
            continue
        s = salience(p)
        if s > FOCUS_K * s0 > 0:
            p["amp"] *= (FOCUS_K * s0 * (s / (FOCUS_K * s0)) ** (1.0 / FOCUS_N)) / s
    return dict(r, parts=parts)


def encode_ring(r):
    r = focus(r)
    parts = [p for p in r["parts"] if p["hz"] > 0]
    amps = [p["amp"] for p in parts]
    rms = math.sqrt(sum(x * x for x in amps) / 2.0)
    g = RMS_TARGET / rms if rms > 0 else 0.0
    if g * sum(amps) > PEAK_MAX:
        g = PEAK_MAX / sum(amps)
    amax = max(amps)
    enc = []
    for p in r["parts"]:
        if p["hz"] <= 0:                                # (a ring with fewer than 8 partials: silent fillers)
            enc.append(dict(inc=0, loss=1, amp=0, bx=0, bh=0, hz=0.0))
            continue
        inc = int(round(p["hz"] / FS * 2 ** 32))
        if inc >= int(NYQ_GUARD * 2 ** 32):
            inc = 0                                     # (never on a ring as measured: the highest is 19.7 kHz)
        amp_q15 = max(0, min(32767, int(round(p["amp"] * g * 32768))))
        gblock = math.exp(-BLOCK / (FS * p["tau"]))
        loss = max(1, int(round((1.0 - gblock) * 2 ** 24)))
        x = BAR_X0 + (math.log10(p["hz"]) - math.log10(F_LO)) / (math.log10(F_HI) - math.log10(F_LO)) * (BAR_X1 - BAR_X0)
        db = 20 * math.log10(max(p["amp"], 1e-12) / amax)
        bh = int(round(max(0.0, min(1.0, (db + BAR_DB) / BAR_DB)) * BAR_H))
        enc.append(dict(inc=inc, loss=loss, amp=amp_q15, bx=int(round(max(BAR_X0, min(BAR_X1, x)))), bh=max(2, bh),
                        hz=p["hz"]))
    return dict(mhz=r["mhz"], idhash=r["idhash"], decay_cs=r["decay_cs"], total=r["total"], bell=r["bell"],
                flags=r["flags"], syn=r["syn"], energy=r["energy"], parts=enc)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--packed", type=Path, default=Path(__file__).resolve().parent / "data" / "rings_packed.bin")
    ap.add_argument("--rings", type=Path, help="a rings.json from the site (packed with tools/pack_rings.py first)")
    ap.add_argument("--out", type=Path, default=Path(__file__).resolve().parents[1] / "firmware" / "gen" / "rings_data.h")
    ap.add_argument("--check", action="store_true", help="print the summary, write nothing")
    args = ap.parse_args()

    if args.rings:
        data = json.loads(args.rings.read_text())
        if isinstance(data, dict):
            data = data.get("rings", data)
        blob = b"".join(pack_rings.pack_ring(r) for r in data)
    else:
        blob = args.packed.read_bytes()
    rings = unpack(blob)
    if not rings or len(rings) > 255:
        raise SystemExit(f"rings2c: {len(rings)} rings: the firmware carries 1..255")
    enc = [encode_ring(r) for r in rings]
    syn = sum(1 for e in enc if e["flags"] & 1)
    pmin, pmax = min(e["mhz"] for e in enc), max(e["mhz"] for e in enc)
    oct_x10 = int(math.floor(math.log2(pmax / pmin) * 10 + 0.5))
    print(f"{len(enc)} rings: {len(enc) - syn} measured, {syn} synthetic, {pmin / 1000:.2f} .. {pmax / 1000:.2f} Hz, "
          f"span {oct_x10 / 10:.1f} octaves")
    if args.check:
        return 0

    L = []
    w = L.append
    w("/* SPDX-License-Identifier: GPL-3.0-only */")
    w("/* Generated by tools/rings2c.py from the packed rings (tools/data): do not edit. The rings the FM-1 carries. */")
    w("#ifndef RINGS_DATA_H")
    w("#define RINGS_DATA_H")
    w("#include <stdint.h>")
    w(f"#define RS_NP {NP}u")
    w(f"#define RS_NRINGS {len(enc)}u")
    w(f"#define RS_OCT_X10 {oct_x10}u               /* the pool's span in tenths of an octave (the label's \"3.6 octaves\") */")
    w("typedef struct {")
    w("    uint32_t inc;       /* phase step per frame at 44.1 kHz for the ring as measured; 0 = unused */")
    w("    uint32_t loss;      /* what one 256-frame block takes off the amplitude, Q24 (1 - e^(-256 / (44100 tau))) */")
    w("    uint16_t amp;       /* starting amplitude, Q15 */")
    w("    uint8_t bx, bh;     /* the bar on the screen: x, height in pixels */")
    w("} rs_part;")
    w("typedef struct {")
    w("    uint32_t mhz;       /* the pitch in millihertz, as the site has it (up to 3 decimals) */")
    w("    uint32_t idhash;    /* the site's FNV-1a of the ring's id: it draws Correction's cuts */")
    w("    uint16_t decay_cs;  /* decay time in centiseconds */")
    w("    uint8_t total;      /* partials in the ring */")
    w("    uint8_t bell;       /* Lurie bell number (a synthetic ring: the one it is built from), 255 = none */")
    w("    uint8_t flags;      /* bit 0 synthetic, bit 1 the pitch rule was not met */")
    w("    uint8_t syn;        /* SYN number of a synthetic ring */")
    w("    uint8_t energy;     /* percent of its energy (amplitude^2 x decay time) the 8 kept partials carry */")
    w("    uint8_t pad;")
    w("    rs_part p[RS_NP];")
    w("} rs_ring;")
    w("static const rs_ring RS_RINGS[RS_NRINGS] = {")
    for e in enc:
        w(f"    {{{e['mhz']}u, 0x{e['idhash']:08X}u, {e['decay_cs']}, {e['total']}, {e['bell']}, {e['flags']}, {e['syn']}, "
          f"{e['energy']}, 0, {{")
        for p in e["parts"]:
            w(f"        {{{p['inc']}u, {p['loss']}u, {p['amp']}, {p['bx']}, {p['bh']}}},")
        w("    }},")
    w("};")
    w("#endif")
    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text("\n".join(L) + "\n")
    js = args.out.with_suffix(".json")
    js.write_text(json.dumps(enc, indent=1))
    print(f"wrote {args.out} ({args.out.stat().st_size} B) and {js.name}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
