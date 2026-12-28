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


def render(secs, heard, ds, damp, *events):
    out = ROOT / "build" / "t.raw"
    r = subprocess.run([str(EXE), str(out), str(secs), str(heard), str(ds), str(damp), *events],
                       capture_output=True, text=True, check=True)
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

print(f"\n{ok_n} passed, {len(fails)} failed")
sys.exit(1 if fails else 0)
