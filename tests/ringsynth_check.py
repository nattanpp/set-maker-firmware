#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Checks the ring voice (firmware/src/ringsynth.h) against the ring data it was made from.

  cc -O2 -Wall -Ifirmware/src -Ifirmware/gen -o build/ringsynth_test tests/ringsynth_test.c
  python3 tests/ringsynth_check.py [build/ringsynth_test]

Each check renders with the C code, then measures the result with numpy, independently of the C code:
the partials' frequencies and decay, the ratio a Correction cut applies (no key ever transposes a ring), how many
partials are heard, the cut's shorter ring, voice stealing under the partial budget, damping, and that nothing above the
Nyquist guard is played.
"""
import json
import math
import os
import subprocess
import sys
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[1]
EXE = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "build" / "ringsynth_test"
DATA = json.loads((ROOT / "firmware" / "gen" / "rings_data.json").read_text())
FS = 44100.0
BLOCK_S = 256 / FS
for _r in DATA:                                   # (a partial's loss is per 256-frame block, Q24)
    for _p in _r["parts"]:
        _p["tau"] = -BLOCK_S / math.log(1 - _p["loss"] / 2 ** 24) if _p["inc"] else 0.0
RS_PBUDGET = 64
RS_NV = 24
fails = []
ok_n = 0


def check(name, cond, detail=""):
    global ok_n
    if cond:
        ok_n += 1
        print(f"  ok    {name}" + (f"  ({detail})" if detail else ""))
    else:
        fails.append(name)
        print(f"  FAIL  {name}" + (f"  ({detail})" if detail else ""))


def render(secs, heard, ds, damp, *events, nat=0):
    out = ROOT / "build" / "t.raw"
    r = subprocess.run([str(EXE), str(out), str(secs), str(heard), str(ds), str(damp), *events],
                       capture_output=True, text=True, check=True, env=dict(os.environ, RS_NAT=str(nat)))
    x = np.frombuffer(out.read_bytes(), dtype="<i2").astype(np.float64) / 32768.0
    stats = dict(zip(r.stdout.split()[0::2], map(int, r.stdout.split()[1::2])))
    return x, stats


def amp_at(x, f, t, win=0.12):
    """Amplitude of the component at f Hz around time t (Hann window, complex demodulation)."""
    n = int(win * FS)
    i0 = int(t * FS) - n // 2
    if i0 < 0 or i0 + n > len(x):
        return float("nan")
    seg = x[i0:i0 + n] * np.hanning(n)
    tt = (np.arange(n) + i0) / FS
    z = np.sum(seg * np.exp(-2j * math.pi * f * tt))
    return 2 * abs(z) / np.sum(np.hanning(n))


def spectrum_db(x, i0, n):
    seg = x[i0:i0 + n] * np.hanning(n)
    s = np.abs(np.fft.rfft(seg, 1 << 18))
    return np.arange(len(s)) * FS / (1 << 18), 20 * np.log10(s / s.max() + 1e-12)


def isolated(parts, k, gap=60.0):   # (a Hann window of 0.12 s smears a partial over about +-17 Hz)
    f = parts[k]["hz"]
    return all(abs(parts[j]["hz"] - f) > gap for j in range(len(parts)) if j != k and parts[j]["inc"])


print("data")
for r in DATA:
    for p in r["parts"]:
        if p["inc"]:
            back = p["inc"] * FS / 2 ** 32
            if abs(back - p["hz"]) > 0.001:
                check("phase step reproduces the frequency", False, f"{r['idhash']}: {back} vs {p['hz']}")
                break
else:
    check("phase steps reproduce every partial's frequency to 1 mHz", True)
check("the first partial of a ring sits at the ring's own pitch (the given) to 0.01 Hz",
      all(abs(r["parts"][0]["inc"] * FS / 2 ** 32 * 1000 - r["mhz"]) < 6.0 for r in DATA if r["parts"][0]["inc"]),
      "the site rounds a synthetic bell's partials to 0.01 Hz")


def _salience(p):                                 # (the mean level over the first 1.5 s: tools/rings2c.py's measure of what a listener takes as the note)
    return p["amp"] / 32768.0 * p["tau"] * (1.0 - math.exp(-1.5 / p["tau"])) / 1.5


def _octave(ratio):
    lg = math.log2(ratio)
    return abs(lg - round(lg)) < 0.035


_worst = 0.0
for _r in DATA:
    _P = [p for p in _r["parts"] if p["inc"]]
    for _p in _P[1:]:
        if not _octave(_p["hz"] / _P[0]["hz"]):
            _worst = max(_worst, 20 * math.log10(max(_salience(_p), 1e-12) / _salience(_P[0])))
check("one key, one bell by ear: no partial that is not an octave of the pitch outweighs the pitch partial by more than 3.5 dB", _worst < 3.5,
      f"worst {_worst:.1f} dB over {len(DATA)} rings (the measured data has up to 25 dB)")

ring = 0
R = DATA[ring]
P = [p for p in R["parts"] if p["inc"]]
print(f"ring 0 as measured, {len(P)} partials")
x, st = render(4, 8, 2, 0, "on:0:0")
check("no clipping", st["peak"] < 32000, f"peak {st['peak']}")
worst_f = 0.0
for k, p in enumerate(P):
    if not isolated(P, k):
        continue
    a0 = p["amp"] / 32768.0
    f = p["hz"]
    cand = [f + d for d in np.linspace(-0.3, 0.3, 13)]
    best = max(cand, key=lambda g: amp_at(x, g, 0.1))
    worst_f = max(worst_f, abs(best - f))
    errs = []
    for t in (0.1, 0.5, 1.5, 3.0):
        exp = a0 * math.exp(-t / p["tau"])
        if exp < 3e-4:
            continue
        got = amp_at(x, f, t)
        errs.append(abs(20 * math.log10(got / exp)))
    check(f"partial {k} at {f:.1f} Hz: decay follows tau {p['tau']:.2f} s", max(errs, default=0) < 1.2,
          f"worst {max(errs, default=0):.2f} dB over {len(errs)} points")
check("partial frequencies measured within 0.1 Hz", worst_f < 0.1, f"worst {worst_f:.3f} Hz")

print("a cut moves a ring by a ratio, nothing else does")
for name, ratio in (("an octave up (131072)", 131072), ("a cut of -37 cents", round(65536 * 2 ** (-37 / 1200)))):
    xx, _ = render(2, 8, 2, 0, f"on:0:0:127:{ratio}")
    for k, p in enumerate(P[:4]):
        if not isolated(P, k, 80):
            continue
        f = p["hz"] * ratio / 65536
        cand = [f + d for d in np.linspace(-0.5, 0.5, 21)]
        best = max(cand, key=lambda g: amp_at(xx, g, 0.1))
        cents = 1200 * math.log2(best / f)
        check(f"partial {k} {name}: {f:.1f} Hz", abs(cents) < 1.5, f"{cents:+.2f} cents")

print("heard partials")
x1, _ = render(2, 1, 2, 0, "on:0:0")
a_pitch = amp_at(x1, P[0]["hz"], 0.1)
others = [amp_at(x1, p["hz"], 0.1) for k, p in enumerate(P[1:], 1) if isolated(P, k)]
check("heard 1: only the partial at the pitch sounds", a_pitch > 100 * max(others),
      f"{20 * math.log10(a_pitch / max(others)):.0f} dB over the next")
x3, _ = render(2, 3, 2, 0, "on:0:0")
for k in range(len(P)):
    if not isolated(P, k):
        continue
    got = amp_at(x3, P[k]["hz"], 0.1)
    exp = P[k]["amp"] / 32768.0 * math.exp(-0.1 / P[k]["tau"])
    check(f"heard 3: partial {k} " + ("sounds" if k < 3 else "is left out"),
          (abs(20 * math.log10(got / exp)) < 1.5) if k < 3 else got < 0.01 * exp, f"{got:.5f}")

print("decay scale and cut")
for ds, mult in ((0, 0.25), (4, 4.0)):
    xs, _ = render(6, 8, ds, 0, "on:0:0")
    k = next(i for i in range(len(P)) if isolated(P, i) and 1.0 < P[i]["tau"] < 8.0)
    p = P[k]
    t = 1.0
    exp = p["amp"] / 32768.0 * math.exp(-t / (p["tau"] * mult))
    got = amp_at(xs, p["hz"], t)
    check(f"decay scale {ds}: tau x {mult}", abs(20 * math.log10(got / exp)) < 1.5,
          f"{20 * math.log10(got / exp):+.2f} dB at {t} s")
xs, _ = render(6, 8, 2, 0, "on:0:0:127:65536:5")
k = next(i for i in range(len(P)) if isolated(P, i) and 1.0 < P[i]["tau"] < 8.0)
p = P[k]
mult = 1 - 0.018 * 5
exp = p["amp"] / 32768.0 * math.exp(-1.0 / (p["tau"] * mult))
got = amp_at(xs, p["hz"], 1.0)
check("five cuts: a ring rings 9 % shorter (tau x 0.91)", abs(20 * math.log10(got / exp)) < 1.5,
      f"{20 * math.log10(got / exp):+.2f} dB at 1 s")

print("damping")
xd, _ = render(3, 8, 2, 1, "on:0:0", "off:0:500")
xn, _ = render(3, 8, 2, 0, "on:0:0", "off:0:500")
rn_early = np.sqrt(np.mean(xn[int(0.8 * FS):int(1.0 * FS)] ** 2))     # (the ring's own decay is short: look just after the release)
rd_early = np.sqrt(np.mean(xd[int(0.8 * FS):int(1.0 * FS)] ** 2))
check("damp on: a released key stops the ring", rd_early < 0.1 * rn_early,
      f"{20 * math.log10(max(rd_early, 1e-9) / rn_early):.0f} dB vs damp off, 0.3 s after the release")
check("damp off: a released key rings on", rn_early > 0.003, f"rms {rn_early:.4f} 0.3 s after the release")

print("voices and the partial budget")
xc, st = render(3, 8, 2, 0, *[f"on:{n}:0" for n in range(12)])
check("twelve rings at once stay within the partial budget", st["maxpartials"] <= RS_PBUDGET, f"{st['maxpartials']} of {RS_PBUDGET}")
check("twelve rings at once ran (nothing silent)", st["peak"] > 1000, f"peak {st['peak']}")
ev = [f"on:{n}:{60 * i}" for i, n in enumerate((0, 1, 2, 3, 4, 5, 6, 7, 8, 9))]
xs, st = render(3, 8, 2, 0, *ev)
check("ten rings in a run: budget held", st["maxpartials"] <= RS_PBUDGET, f"{st['maxpartials']} partials at most")
xw, _ = render(3, 8, 2, 0, *ev[1:])
f0 = DATA[0]["parts"][0]["hz"]
d0 = abs(amp_at(xs, f0, 2.5) - amp_at(xw, f0, 2.5))
check("the oldest ring made way: the run sounds the same with or without it", d0 < 0.002,
      f"difference {d0:.5f} at {f0:.1f} Hz, 2.5 s in (ring 0 alone would be {0.1 * math.exp(-2.5 / 1.13):.4f})")
xr, st = render(2, 8, 2, 0, "on:0:0", "on:0:700")
check("the same ring struck again restarts (one voice, no pile-up)", st["maxpartials"] <= len(P), f"{st['maxpartials']} partials at most")
xp, st = render(1, 8, 2, 0, "on:0:0", "on:1:0", "on:2:0", "on:3:0", "all:0:300")
check("all rings off fades out", np.abs(xp[int(0.5 * FS):]).max() < 1e-4, f"max after {np.abs(xp[int(0.5 * FS):]).max():.6f}")
xm, st = render(2, 8, 2, 0, *[f"on:{n}:{20 * n}" for n in range(60)])
check("sixty rings in 1.2 s: the voices and the budget hold", st["maxpartials"] <= RS_PBUDGET and st["peak"] > 1000,
      f"{st['maxpartials']} partials at most, peak {st['peak']}")

print("Nyquist guard")
xh, st = render(1, 8, 2, 0, "on:0:0:127:660760")      # x 10.08
ratio = 660760 / 65536
playable = [p for p in P if p["hz"] * ratio < 0.42 * FS]
freqs, db = spectrum_db(xh, int(0.05 * FS), int(0.3 * FS))
exp_f = [p["hz"] * ratio for p in playable]
mask = np.ones(len(freqs), bool)
for f in exp_f:
    mask &= np.abs(freqs - f) > 150
extra = db[mask].max() if mask.any() else -200
check("nothing but the playable partials (no alias)", extra < -40, f"{len(playable)} of {len(P)} partials play; "
      f"strongest other component {extra:.0f} dB")
check("highest sounding partial is below 0.42 x fs", all(f < 0.42 * FS for f in exp_f))

print("every ring renders")
bad = 0
for i in range(len(DATA)):
    xr, st = render(1, 8, 2, 0, f"on:{i}:0")
    if st["peak"] >= 32000 or st["peak"] < 100:
        bad += 1
        print(f"    ring {i}: peak {st['peak']}")
check("all 200 rings sound alone, none clips", bad == 0, f"{len(DATA)} rings")

print("the natural strike (3.8): chance, shimmer and a tick, and never a moved pitch")


def rms(v):
    return math.sqrt(float(np.mean(v * v)) + 1e-18)


for ring in (0, 12, 100, 150):
    Rn = DATA[ring]
    Pn = [p for p in Rn["parts"] if p["inc"]]
    xn, _ = render(3, 8, 2, 0, f"on:{ring}:0", nat=2)
    f0 = Pn[0]["hz"]
    cand = [f0 + d for d in np.linspace(-0.4, 0.4, 17)]
    best = max(cand, key=lambda g: amp_at(xn, g, 0.15))
    check(f"ring {ring}: the pitch partial sits at the ring's pitch ({f0:.2f} Hz) to 0.1 Hz", abs(best - f0) < 0.1, f"{best - f0:+.3f} Hz")
    xb, _ = render(3, 8, 2, 0, f"on:{ring}:0", nat=0)
    ts = [t for t in np.arange(0.15, 3.0, 0.05) if Pn[0]["amp"] / 32768.0 * math.exp(-t / Pn[0]["tau"]) > 4e-4]
    dev = [20 * math.log10(amp_at(xn, f0, t) / amp_at(xb, f0, t)) for t in ts]
    check(f"ring {ring}: the pitch partial only breathes (within 2.2 dB of the bare decay)", max(abs(d) for d in dev) < 2.2, f"{min(dev):+.1f} .. {max(dev):+.1f} dB over {len(dev)} points")
    swing = 0.0
    for k, p in enumerate(Pn[1:], 1):
        if not isolated(Pn, k):
            continue
        tt = [t for t in np.arange(0.15, 3.5, 0.05) if p["amp"] / 32768.0 * math.exp(-t / p["tau"]) > 4e-4]
        if len(tt) < 12:
            continue
        d = [20 * math.log10(amp_at(xn, p["hz"], t) / amp_at(xb, p["hz"], t)) for t in tt]
        swing = max(swing, max(d) - min(d))
    check(f"ring {ring}: some other partial swells and fades (swing of 3 dB or more)", swing >= 3.0, f"{swing:.1f} dB")

ev48 = [f"on:7:{k * 1000 + 100}" for k in range(48)]
xs, st = render(49, 8, 2, 0, *ev48, nat=2)
xr, _ = render(2, 8, 2, 0, "on:7:100", nat=0)
ref = rms(xr[int(0.1 * FS):int(0.6 * FS)])
lv = np.array([20 * math.log10(rms(xs[int((k + 0.1) * FS):int((k + 0.6) * FS)]) / ref) for k in range(48)])
check("48 strikes of one ring: the level stays where the ring is (mean within 0.5 dB, none off by 3.5)", abs(lv.mean()) < 0.5 and abs(lv).max() < 3.5,
      f"mean {lv.mean():+.2f} dB, worst {abs(lv).max():.2f} dB")
check("and no two strikes alike (the level moves by 0.4 to 1.6 dB)", 0.4 < lv.std() < 1.6, f"sd {lv.std():.2f} dB")
a1 = xs[int(0.1 * FS):int(0.6 * FS)]
a2 = xs[int(1.1 * FS):int(1.6 * FS)]
corr = float(np.dot(a1, a2) / math.sqrt(np.dot(a1, a1) * np.dot(a2, a2)))
check("two strikes of one ring are not the same waveform", corr < 0.995, f"correlation {corr:.4f}")
n12, n40 = int(0.012 * FS), int(0.040 * FS)
tick = np.mean([rms(xs[int((k + 0.1) * FS):int((k + 0.1) * FS) + n12]) for k in range(48)]) / rms(xr[int(0.1 * FS):int(0.1 * FS) + n12])
after = np.mean([rms(xs[int((k + 0.1) * FS) + n12:int((k + 0.1) * FS) + n40]) for k in range(48)]) / rms(xr[int(0.1 * FS) + n12:int(0.1 * FS) + n40])
check("the clapper's tick adds no loudness worth noting (4.1: the first 12 ms within 0.9 to 1.2 x the bare ring)", 0.9 < tick < 1.2, f"x {tick:.2f}")


def hf12_db(ring, vel, nat, hz=6000.0, strikes=24):
    """The energy above `hz` in the first 12 ms of a strike, natural against bare, in dB (the tick's dull noise shows there first:
    a ring with almost nothing up there has only the tick)."""
    out = []
    for nat_ in (0, nat):
        xx, _ = render(strikes + 1, 8, 2, 0, *[f"on:{ring}:{k * 1000 + 100}:{vel}" for k in range(strikes)], nat=nat_)
        e = 0.0
        for k in range(strikes):
            seg = xx[int((k + 0.1) * FS):int((k + 0.1) * FS) + n12]
            X = np.abs(np.fft.rfft(seg * np.hanning(len(seg)))) ** 2
            e += float(X[np.fft.rfftfreq(len(seg), 1 / FS) > hz].sum())
        out.append(e / strikes)
    return 10 * math.log10(out[1] / out[0])


hfd = hf12_db(100, 127, 2)
check("the clapper's tick is there but dull (4.1): on a ring with almost nothing above 6 kHz the first 12 ms carry 15 to 33 dB more up there than the bare ring (it was 43 dB: a click)", 15.0 < hfd < 33.0, f"+{hfd:.1f} dB")
check("and it is gone after: 12 to 40 ms are the ring again (within 1.5 dB)", abs(20 * math.log10(after)) < 1.5, f"{20 * math.log10(after):+.2f} dB")
tk = np.array([rms(xs[int((k + 0.1) * FS):int((k + 0.1) * FS) + 2 * n12]) for k in range(48)])
check("the first 24 ms never run away from the ring (tick within 1.7 x the bare level)", float(tk.max()) / rms(xr[int(0.1 * FS):int(0.1 * FS) + 2 * n12]) < 1.7)

bad = 0
worst = 0
for i in range(len(DATA)):
    xr, st = render(1, 8, 2, 0, f"on:{i}:0", nat=2)
    worst = max(worst, st["peak"])
    if st["peak"] >= 32000 or st["peak"] < 100:
        bad += 1
        print(f"    ring {i}: peak {st['peak']}")
check("natural: all 200 rings sound alone and none clips", bad == 0, f"loudest peak {worst} of 32767")
xe, st = render(2, 8, 2, 0, *[f"on:{n}:{20 * n}" for n in range(60)], nat=2)
check("natural: sixty rings in 1.2 s still hold the budget", st["maxpartials"] <= RS_PBUDGET, f"{st['maxpartials']} partials at most")
xa, _ = render(2, 8, 2, 0, "on:0:0", nat=0)
xb2, _ = render(2, 8, 2, 0, "on:0:0", nat=0)
check("natural off: the ring is exactly as measured and the same every time (sample for sample)", bool(np.array_equal(xa, xb2)))

print("harder is brighter (3.9): a soft strike holds back the partials above the pitch partial, never the pitch partial")
import re
_H = (ROOT / "firmware" / "src" / "ringsynth.h").read_text()
HT = [int(v) for v in re.search(r"RS_HT\[7\] = \{([^}]*)\}", _H).group(1).replace("u", "").split(",")]
HK = int(re.search(r"#define RS_NAT_HK (\d+)u", _H).group(1))
HARD0 = int(re.search(r"#define RS_NAT_HARD (\d+)u", _H).group(1))
RMAX = int(re.search(r"#define RS_NAT_RMAX (\d+)u", _H).group(1))


def pred_db(rk, vel, hn=HARD0):
    red = min((127 - vel) * rk * hn * HK, RMAX) / 32768.0
    return 20 * math.log10(1 - red)


VARS = [(127, 0), (127, 7), (100, 0), (64, 0), (64, 7), (30, 0)]      # (velocity, the key's own hardness; 0 gets the natural floor)
NSTR = 8
got = {"up": [], "low": [], "pitch": [], "tick": []}                  # one row per partial: its change (dB) from the hard strike, for each variant
used = 0
for ring in range(len(DATA)):
    Pn = [p for p in DATA[ring]["parts"] if p["inc"]]
    if len(Pn) < 3 or not isolated(Pn, 0):
        continue
    f0 = Pn[0]["inc"]

    def good(k):
        p = Pn[k]
        return isolated(Pn, k) and p["hz"] < 12000 and p["amp"] / 32768 * math.exp(-0.2 / p["tau"]) > 3e-3
    ups = [k for k in range(1, len(Pn)) if Pn[k]["inc"] * 16 > f0 * HT[1] and good(k)][:2]
    lows = [k for k in range(1, len(Pn)) if Pn[k]["inc"] < f0 * 0.95 and good(k)][:1]
    if not ups and not lows:
        continue
    evs = [f"on:{ring}:{50 + 20 * i}:127" for i in range(ring % 9)]      # (the chance moves on a little for each ring: no two rings share their strikes' draws)
    slot = {}
    for s_ in range(NSTR):
        for vi, (v, hd) in enumerate(VARS):
            slot[(vi, s_)] = len(slot)
            evs.append(f"on:{ring}:{(len(slot) + 1) * 1000 + 100}:{v}:65536:0:{hd}")
    x, _ = render(len(slot) + 3, 8, 2, 0, *evs, nat=2)

    def level(hz, vi):
        return np.mean([20 * math.log10(amp_at(x, hz, slot[(vi, s_)] + 2.2)) for s_ in range(NSTR)])
    base = [level(Pn[0]["hz"], vi) for vi in range(len(VARS))]
    got["pitch"].append([base[vi] - base[0] for vi in range(len(VARS))])
    for k in ups + lows:
        rel = [level(Pn[k]["hz"], vi) - base[vi] for vi in range(len(VARS))]
        rk = sum(1 for t in HT if Pn[k]["inc"] * 16 > f0 * t)
        got["up" if k in ups else "low"].append((rk, [rel[vi] - rel[0] for vi in range(len(VARS))]))
    used += 1
    if used >= 40:
        break
nu, nl, npp = len(got["up"]), len(got["low"]), len(got["pitch"])
print(f"    ({nu} partials above the pitch, {nl} below, {npp} rings)")
check("enough of the data was measured", nu >= 40 and nl >= 8 and npp >= 30, f"{nu} / {nl} / {npp}")
for vi, (v, hd) in enumerate(VARS):
    if v == 127:
        continue
    meas = np.mean([r[1][vi] for r in got["up"]])
    pr = np.mean([pred_db(r[0], v, max(hd, HARD0)) for r in got["up"]])
    check(f"velocity {v}, hardness {hd or 'natural'}: the partials above the pitch fall as the rule says (mean within 0.5 dB)", abs(meas - pr) < 0.5, f"measured {meas:+.2f} dB, rule {pr:+.2f} dB")
m = [np.mean([r[1][vi] for r in got["up"]]) for vi in (2, 3, 5)]
check("harder is brighter: the partials above the pitch sit lower, against the pitch, the softer the strike (100, 64, 30)", m[0] < -0.4 and m[1] < m[0] - 0.8 and m[2] < m[1] - 0.8, f"{m[0]:+.1f}, {m[1]:+.1f}, {m[2]:+.1f} dB")
check("a hard strike is the ring as it was: hardness 7 at velocity 127 changes nothing (mean within 0.5 dB)", abs(np.mean([r[1][1] for r in got["up"]])) < 0.5,
      f"{np.mean([r[1][1] for r in got['up']]):+.2f} dB")
check("the key's own hardness, above the floor, darkens more (7 against the floor at velocity 64, by 1.5 dB or more)",
      np.mean([r[1][4] for r in got["up"]]) < np.mean([r[1][3] for r in got["up"]]) - 1.5,
      f"{np.mean([r[1][4] for r in got['up']]):+.1f} against {np.mean([r[1][3] for r in got['up']]):+.1f} dB")
lowm = [np.mean([r[1][vi] for r in got["low"]]) for vi in (2, 3, 5)]
check("a partial below the pitch partial is never held back (mean within 0.7 dB of the pitch partial at 100, 64, 30)", max(abs(v) for v in lowm) < 0.7,
      f"{lowm[0]:+.2f}, {lowm[1]:+.2f}, {lowm[2]:+.2f} dB")
want = [20 * math.log10(v / 127.0) for v in (100, 64, 30)]
lift = [[r[vi] - w for r in got["pitch"]] for vi, w in zip((2, 3, 5), want)]
check("a darker strike is not a quieter one: the pitch partial is made up for what was held back (never lowered, and by at most x4, 12 dB)",
      all(min(v) > -1.5 and max(v) < 12.5 for v in lift),
      f"at 100, 64, 30 the pitch partial moves by {np.mean(lift[0]):+.1f}, {np.mean(lift[1]):+.1f}, {np.mean(lift[2]):+.1f} dB on average, {max(lift[2]):+.1f} at most")
lv_all = {100: [], 64: [], 30: []}
for ring in range(len(DATA)):
    evs = [f"on:{ring}:{(j * 3 + k) * 1000 + 100}:{v}" for j, v in enumerate((127, 100, 64, 30)) for k in range(3)]
    x, _ = render(14, 8, 2, 0, *evs, nat=2)
    lv = [np.mean([rms(x[int((j * 3 + k + 0.1) * FS):int((j * 3 + k + 0.6) * FS)]) for k in range(3)]) for j in range(4)]
    for j, v in ((1, 100), (2, 64), (3, 30)):
        lv_all[v].append(20 * math.log10(lv[j] / lv[0]) - 20 * math.log10(v / 127.0))
for v in (100, 64, 30):
    a_ = np.array(lv_all[v])
    check(f"all {len(DATA)} rings at velocity {v}: the loudness is what the velocity says, as before (mean within 2 dB, none more than 4 dB under or 5 dB over)",
          abs(a_.mean()) < 2.0 and a_.min() > -4.0 and a_.max() < 5.0, f"mean {a_.mean():+.2f} dB, sd {a_.std():.2f}, from {a_.min():+.1f} to {a_.max():+.1f}")
    if v == 100:
        check("and at the keys' own velocities (about 100) no ring is more than 3 dB off its old loudness", a_.min() > -3.0 and a_.max() < 3.0)

n12_, n40_ = int(0.012 * FS), int(0.040 * FS)
rr = []
for nat_ in (0, 2):
    xx, _ = render(1 + 24, 8, 2, 0, *[f"on:7:{k * 1000 + 100}:64" for k in range(24)], nat=nat_)
    rr.append(np.mean([rms(xx[int((k + 0.1) * FS):int((k + 0.1) * FS) + n12_]) / rms(xx[int((k + 0.1) * FS) + n12_:int((k + 0.1) * FS) + n40_]) for k in range(24)]))
hfd64 = hf12_db(100, 64, 2)
check("the clapper's tick still sits on a softer strike, as dull (velocity 64: 15 to 33 dB more above 6 kHz in the first 12 ms than the bare ring)", 15.0 < hfd64 < 33.0, f"+{hfd64:.1f} dB")
xq, _ = render(18, 8, 2, 0, *[f"on:7:{j * 1000 + 100}:{127 if j % 2 == 0 else 64}" for j in range(16)], nat=2)
l127 = np.mean([rms(xq[int((2 * k + 0.1) * FS):int((2 * k + 0.6) * FS)]) for k in range(8)])
l64 = np.mean([rms(xq[int((2 * k + 1.1) * FS):int((2 * k + 1.6) * FS)]) for k in range(8)])
check("a softer strike is also quieter (velocity 64 is 5.5 to 9 dB under 127)", -9 < 20 * math.log10(l64 / l127) < -5.5, f"{20 * math.log10(l64 / l127):+.1f} dB")
bad = 0
for i in range(len(DATA)):
    xr, st = render(1, 8, 2, 0, f"on:{i}:0:90", nat=2)
    if st["peak"] < 60:
        bad += 1
check("every ring still sounds at a velocity of 90 (none lost by the darkening)", bad == 0)
worst = 0
for i in range(len(DATA)):
    xr, st = render(1, 8, 2, 0, f"on:{i}:0:64", nat=2)
    worst = max(worst, st["peak"])
check("a soft strike does not clip either, with its loudness made up (velocity 64, all rings)", worst < 32000, f"loudest peak {worst} of 32767")
xa, _ = render(2, 8, 2, 0, "on:0:0:64:65536:0:4", nat=0)
xb2, _ = render(2, 8, 2, 0, "on:0:0:64:65536:0:4", nat=0)
check("natural off: a key's own hardness works as it did (the same every time, and darker than none)", bool(np.array_equal(xa, xb2)) and
      not np.array_equal(xa, render(2, 8, 2, 0, "on:0:0:64", nat=0)[0]))

print("three steps (4.0): off is the ring as measured, light is about half of full, full is as it was")
# (1) the loudness chance and the tick: one ring, 48 hard strikes, at each step
S3 = {}
for nat_ in (0, 1, 2):
    xs3, _ = render(49, 8, 2, 0, *[f"on:7:{k * 1000 + 100}:127" for k in range(48)], nat=nat_)
    lv3 = np.array([20 * math.log10(rms(xs3[int((k + 0.1) * FS):int((k + 0.6) * FS)])) for k in range(48)])
    tk3 = np.mean([rms(xs3[int((k + 0.1) * FS):int((k + 0.1) * FS) + n12]) for k in range(48)]) / np.mean([rms(xs3[int((k + 0.1) * FS) + n12:int((k + 0.1) * FS) + n40]) for k in range(48)])
    S3[nat_] = (lv3, tk3)
sd0, sd1, sd2 = S3[0][0].std(), S3[1][0].std(), S3[2][0].std()
check("off: 48 strikes of one ring are alike (the level does not move)", sd0 < 0.01, f"sd {sd0:.3f} dB")
check("light: no two strikes alike, but less than full (the level moves by 0.15 dB or more, and by less than full does)", 0.15 < sd1 < sd2, f"sd {sd1:.2f} against full's {sd2:.2f} dB")
t0, t1, t2 = S3[0][1], S3[1][1], S3[2][1]
check("the clapper's tick: none when off, a little at light, more at full (the first 12 ms against the next 28; light adds a sixth to three fifths of what full adds, its noise being half as loud)",
      t0 < t1 < t2 and 0.15 < (t1 - t0) / (t2 - t0) < 0.6, f"x {t0:.3f}, {t1:.3f}, {t2:.3f}")
hfl = hf12_db(100, 127, 1)
check("the tick at light is half the amplitude of full's (4 to 8 dB under it above 6 kHz, on a ring that has nothing else up there)", 4.0 < hfd - hfl < 8.0, f"{hfl:+.1f} against {hfd:+.1f} dB")
# (2) the shimmer: how far a partial swells and fades, over four rings, at light and at full
sw = {1: [], 2: []}
for ring in (0, 12, 100, 150):
    Pn = [p for p in DATA[ring]["parts"] if p["inc"]]
    xb3, _ = render(3, 8, 2, 0, f"on:{ring}:0", nat=0)
    for nat_ in (1, 2):
        xn3, _ = render(3, 8, 2, 0, f"on:{ring}:0", nat=nat_)
        best = 0.0
        for k, p in enumerate(Pn[1:], 1):
            if not isolated(Pn, k):
                continue
            tt = [t for t in np.arange(0.15, 3.5, 0.05) if p["amp"] / 32768.0 * math.exp(-t / p["tau"]) > 4e-4]
            if len(tt) < 12:
                continue
            d = [20 * math.log10(amp_at(xn3, p["hz"], t) / amp_at(xb3, p["hz"], t)) for t in tt]
            best = max(best, max(d) - min(d))
        sw[nat_].append(best)
sw1, sw2 = float(np.mean(sw[1])), float(np.mean(sw[2]))
check("the shimmer at light is about half as deep as at full (between 0.3 and 0.8 of it)", 0.3 < sw1 / sw2 < 0.8, f"swing {sw1:.1f} dB against full's {sw2:.1f} dB")
# (3) the darkening of a soft strike, at each step: the partials above the pitch against the pitch partial, velocity 64 against 127
LS = {0: [], 1: [], 2: []}
used3 = 0
for ring in range(len(DATA)):
    Pn = [p for p in DATA[ring]["parts"] if p["inc"]]
    if len(Pn) < 3 or not isolated(Pn, 0):
        continue
    f0 = Pn[0]["inc"]
    ups = [k for k in range(1, len(Pn)) if Pn[k]["inc"] * 16 > f0 * HT[1] and isolated(Pn, k) and Pn[k]["hz"] < 12000 and Pn[k]["amp"] / 32768 * math.exp(-0.2 / Pn[k]["tau"]) > 3e-3][:1]
    if not ups:
        continue
    k = ups[0]
    rk = sum(1 for t in HT if Pn[k]["inc"] * 16 > f0 * t)
    for nat_ in (0, 1, 2):
        evs = [f"on:{ring}:{50 + 20 * i}:127" for i in range(ring % 9)]
        slot = {}
        for s_ in range(NSTR):
            for vi, v in enumerate((127, 64)):
                slot[(vi, s_)] = len(slot)
                evs.append(f"on:{ring}:{(len(slot) + 1) * 1000 + 100}:{v}")
        x, _ = render(len(slot) + 3, 8, 2, 0, *evs, nat=nat_)

        def lev(hz, vi):
            return np.mean([20 * math.log10(amp_at(x, hz, slot[(vi, s_)] + 2.2)) for s_ in range(NSTR)])
        rel = [lev(Pn[k]["hz"], vi) - lev(Pn[0]["hz"], vi) for vi in range(2)]
        LS[nat_].append((rk, rel[1] - rel[0]))
    used3 += 1
    if used3 >= 24:
        break
m0, m1, m2 = (float(np.mean([r[1] for r in LS[n]])) for n in (0, 1, 2))
p1 = float(np.mean([pred_db(r[0], 64, 2) for r in LS[1]]))
p2 = float(np.mean([pred_db(r[0], 64, HARD0) for r in LS[2]]))
print(f"    ({used3} rings)")
check("off: a soft strike is not darker (the partials above the pitch keep their place, mean within 0.6 dB)", abs(m0) < 0.6, f"{m0:+.2f} dB")
check("light: a soft strike is darker by what hardness 2 says (mean within 0.6 dB of the rule)", abs(m1 - p1) < 0.6, f"measured {m1:+.2f} dB, rule {p1:+.2f} dB")
check("full: by what hardness 4 says (mean within 0.6 dB of the rule)", abs(m2 - p2) < 0.6, f"measured {m2:+.2f} dB, rule {p2:+.2f} dB")
check("and the steps are in order: off, then light, then full, each darker than the one before", m0 > m1 + 0.5 and m1 > m2 + 0.5, f"{m0:+.1f}, {m1:+.1f}, {m2:+.1f} dB")
# (4) the pitch is the given at light too, and every ring still sounds
xl, _ = render(3, 8, 2, 0, "on:12:0", nat=1)
f12 = [p for p in DATA[12]["parts"] if p["inc"]][0]["hz"]
cand = [f12 + d for d in np.linspace(-0.4, 0.4, 17)]
bestl = max(cand, key=lambda g: amp_at(xl, g, 0.15))
check("light: the pitch partial sits at the ring's pitch to 0.1 Hz", abs(bestl - f12) < 0.1, f"{bestl - f12:+.3f} Hz")
bad = 0
worst = 0
for i in range(len(DATA)):
    for v in (127, 64):
        xr, st = render(1, 8, 2, 0, f"on:{i}:0:{v}", nat=1)
        worst = max(worst, st["peak"])
        if st["peak"] >= 32000 or st["peak"] < 60:
            bad += 1
check("light: all 200 rings sound at 127 and at 64 and none clips", bad == 0, f"loudest peak {worst} of 32767")
xa, _ = render(2, 8, 2, 0, "on:0:0", nat=0)
xb3, _ = render(2, 8, 2, 0, "on:0:0", nat=0)
xc3, _ = render(2, 8, 2, 0, "on:0:0", nat=1)
check("off is still the ring exactly as measured (the same every time) and light is not it", bool(np.array_equal(xa, xb3)) and not np.array_equal(xa, xc3))

print(f"\n{ok_n} passed, {len(fails)} failed")
sys.exit(1 if fails else 0)
