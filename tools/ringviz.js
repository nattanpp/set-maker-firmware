// SPDX-License-Identifier: GPL-3.0-only
// Pictures made from a ring, with integers only. This is the same method as firmware/src/setviz.h (the FM-1's): tests/viz_parity.py
// draws the same cases in C and here and compares every pixel, so a picture on the site and one on the FM-1 are the same picture.
//
//   BOWL      a bowl in section: width from the ring's pitch (plate rule, 1 / sqrt(pitch)), depth from its decay time.
//   VIBRATE   a round plate moving in the ring's partials (a free circular plate's modes, one per partial heard, weighted by
//             level over 36 dB), sand where the surface rests. In the style of a Chladni figure; not a simulation of the bowl.
//   FADE      the ring's partials over its decay time, one row each, lowest at the bottom, brightness 0 to -60 dB.
//   SPECTRUM  the partials sounding now on 8 octaves from 100 Hz, level over 66 dB, a peak that falls slowly.
//
// A ring here is { mhz, idhash, decay_cs, parts: [{ inc, loss, amp } x 8] }, the form of firmware/gen/rings_data.json
// (inc = phase step per frame at 44.1 kHz, 2^32 = one cycle; loss = what one 256-frame block takes off, Q24; amp = Q15;
// inc 0 = no partial). ringFromSite() makes one from a ring of Set-maker's rings.json.
// A picture is a make function (a ring to a few numbers) and a px function (the colour of one pixel, RGB565).

const L2 = [0, 5732, 11136, 16248, 21098, 25711, 30109, 34312, 38336, 42196, 45904, 49472, 52911, 56229, 59434, 62534, 65535];
const tr = Math.trunc;

export function isqrt(n) {
  let r = Math.floor(Math.sqrt(n));
  while (r * r > n) r--;
  while ((r + 1) * (r + 1) <= n) r++;
  return r;
}

// log2(x) in Q16 octaves
export function log2q16(x) {
  if (!x) x = 1;
  const e = 31 - Math.clz32(x);
  const m = (x << (31 - e)) & 0x7fffffff;
  const i = m >>> 27, f = (m >>> 11) & 0xffff;
  const a = L2[i], b = i === 15 ? 65536 : L2[i + 1];
  return e * 65536 + a + (((b - a) * f) >>> 16);
}
export const dbq8 = (d) => (((d >> 4) * 1541) >> 12);

// the ring voice's sine (a refined parabola) and decay scale, as ringsynth.h has them
export function rsSine(ph) {
  const x = (ph | 0) >> 16, ax = x < 0 ? -x : x;
  let y = (x * (32768 - ax)) >> 13;
  const ay = y < 0 ? -y : y;
  y += ((((y * ay) >> 15) - y) * 7373) >> 15;
  return y > 32767 ? 32767 : y < -32767 ? -32767 : y;
}
export function scaleLoss(loss, ds) {
  const l = ds === 0 ? loss * 4 : ds === 1 ? loss * 2 : ds === 2 ? loss : ds === 3 ? loss >>> 1 : loss >>> 2;
  return l < 1 ? 1 : l > 16777216 ? 16777216 : l;
}

export const pack565 = (r, g, b) => ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3);
// colour c (0..255) laid over paper at l of 255: the site's ink on white, as VZ_MIX in setviz.h
const mixPaper = (c, l) => 255 - Math.floor(((255 - c) * l) / 255);
export function toRGB(c) {            // 565 to 8 bits a channel, filling the low bits from the high ones
  const r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
  return [(r << 3) | (r >> 2), (g << 2) | (g >> 4), (b << 3) | (b >> 2)];
}
// every pixel of a picture as RGBA (for a canvas: new ImageData(rgba, w, h))
export function renderRGBA(w, h, px) {
  const out = new Uint8ClampedArray(w * h * 4);
  for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) {
    const v = px(x, y), [r, g, b] = v === 0 ? [255, 255, 255] : toRGB(v), o = (y * w + x) * 4;   // 0 is not drawn: the paper shows
    out[o] = r; out[o + 1] = g; out[o + 2] = b; out[o + 3] = 255;
  }
  return out;
}

export function poolOf(rings) {
  let pmin = Infinity, pmax = 0, dmin = Infinity, dmax = 0;
  for (const r of rings) {
    pmin = Math.min(pmin, r.mhz); pmax = Math.max(pmax, r.mhz);
    dmin = Math.min(dmin, r.decay_cs); dmax = Math.max(dmax, r.decay_cs);
  }
  return { pmin, pmax, dmin, dmax };
}

// ------------------------------------------------------------------ BOWL
export function bowlMake(ring, P, w, h) {
  let mg = Math.floor(h / 12);
  if (mg < 1) mg = 1;
  let q = Math.floor((P.pmin * 4096) / (ring.mhz || 1));
  if (q > 4096) q = 4096;
  const fw = isqrt(q * 4096);
  const half = Math.floor(w / 2) - mg;
  let R = (half * fw) >> 12;
  if (R < 4) R = 4;
  const span = (log2q16(P.dmax) - log2q16(P.dmin)) >> 4;
  let td = span > 0 ? tr((((log2q16(ring.decay_cs || 1) - log2q16(P.dmin)) >> 4) * 4096) / span) : 2048;
  if (td < 0) td = 0;
  if (td > 4096) td = 4096;
  const asp = 1229 + ((td * 2662) >> 12);
  let Hd = (R * asp) >> 12;
  const yb = h - 1 - mg;
  if (Hd > yb - mg) Hd = yb - mg;
  let wall = Math.floor(R / 8);
  if (wall < 1) wall = 1;
  if (Hd < wall + 2) Hd = wall + 2;
  return { w, h, cx4: 2 * w, R, Hd, wall, yb, wp: (fw * 100) >> 12, dp: (td * 100) >> 12 };
}
export function bowlPx(g, x, y) {
  if (y === g.yb + 1) return pack565(212, 210, 202);
  const cy4 = 4 * (g.yb + 1 - g.Hd);
  const Ao = (4 * g.Hd) ** 2, Bo = (4 * g.R) ** 2, Co = Ao * Bo;
  const Ai = (4 * (g.Hd - g.wall)) ** 2, Bi = (4 * (g.R - g.wall)) ** 2, Ci = Ai * Bi;
  let nw = 0, nc = 0;
  for (let j = 0; j < 2; j++) for (let i = 0; i < 2; i++) {
    const dx = 4 * x + 1 + 2 * i - g.cx4, dy = 4 * y + 1 + 2 * j - cy4;
    if (dy < 0) continue;
    if (dx * dx * Ao + dy * dy * Bo > Co) continue;
    if (dx * dx * Ai + dy * dy * Bi <= Ci) nc++; else nw++;
  }
  const no = 4 - nw - nc;                                   // the four sub-samples: wall, cavity, outside
  return pack565((nw * 76 + nc * 228 + no * 255) >> 2, (nw * 139 + nc * 238 + no * 255) >> 2, (nw * 140 + nc * 238 + no * 255) >> 2);
}
// the bowl as a vector drawing (for print, or the interface): the same numbers at any size
export function bowlSVG(g, { wall = '#4c8b8c', cavity = '#e4eeee', floor = '#d4d2ca' } = {}) {
  const cx = g.w / 2, top = g.yb + 1 - g.Hd, ri = g.R - g.wall, hi = g.Hd - g.wall;
  return `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 ${g.w} ${g.h}" width="${g.w}" height="${g.h}">` +
    `<path fill="${wall}" fill-rule="evenodd" d="M${cx - g.R} ${top}A${g.R} ${g.Hd} 0 0 0 ${cx + g.R} ${top}Z M${cx - ri} ${top}A${ri} ${hi} 0 0 0 ${cx + ri} ${top}Z"/>` +
    `<path fill="${cavity}" d="M${cx - ri} ${top}A${ri} ${hi} 0 0 0 ${cx + ri} ${top}Z"/>` +
    `<rect x="0" y="${g.yb + 1}" width="${g.w}" height="1" fill="${floor}"/></svg>`;
}

// ---------------------------------------------------------------- VIBRATE
const MODE_M = [2, 0, 3, 1, 4, 2, 5, 3], MODE_N = [0, 1, 0, 1, 0, 1, 0, 1];
function byPitch(ring, heard) {
  const idx = [];
  for (let k = 0; k < heard; k++) if (ring.parts[k].inc) idx.push(k);
  for (let k = 1; k < idx.length; k++) {                    // a stable insertion, lowest first
    const t = idx[k];
    let j = k;
    for (; j > 0 && ring.parts[idx[j - 1]].inc > ring.parts[t].inc; j--) idx[j] = idx[j - 1];
    idx[j] = t;
  }
  return idx;
}
export function vibMake(ring, heard, S) {
  heard = Math.min(heard, 8);
  const idx = byPitch(ring, heard);
  let amax = 1;
  for (const k of idx) amax = Math.max(amax, ring.parts[k].amp);
  const g = { S, n: idx.length, norm: 1, m: [], nn: [], w: [], cph: [], sph: [] };
  let s2 = 0;
  idx.forEach((pk, k) => {
    const a = ring.parts[pk].amp || 1;
    const ph = ((ring.idhash >>> (4 * k)) ^ (ring.idhash >>> ((4 * k + 13) & 31))) & 15;
    let w = 4096 + tr((dbq8(log2q16(a) - log2q16(amax)) * 4) / 9);
    if (w < 0) w = 0;
    g.m.push(MODE_M[k]); g.nn.push(MODE_N[k]); g.w.push(w);
    g.cph.push(rsSine(((ph << 28) + 0x40000000) >>> 0));
    g.sph.push(rsSine((ph << 28) >>> 0));
    s2 += w * w;
  });
  g.norm = Math.max(1, isqrt(s2));
  return g;
}
export function vibPx(g, x, y) {
  const sx = 2 * x + 1 - g.S, sy = 2 * y + 1 - g.S, R2 = g.S - 2, T = 300;
  const rr = isqrt(sx * sx + sy * sy);
  if (rr > R2) return 0;
  if (rr >= R2 - 1) return pack565(154, 152, 145);
  if (g.n < 1) return pack565(244, 244, 242);
  const rq = tr((rr * 4096) / R2);
  let zc = 32768, zs = 0;
  if (rr) { zc = tr((sx * 32768) / rr); zs = tr((sy * 32768) / rr); }
  const c = [32768], s = [0], rp = [4096];
  for (let i = 1; i < 6; i++) {
    c[i] = (c[i - 1] * zc - s[i - 1] * zs) >> 15;
    s[i] = (c[i - 1] * zs + s[i - 1] * zc) >> 15;
    rp[i] = (rp[i - 1] * rq) >> 12;
  }
  let v = 0;
  for (let k = 0; k < g.n; k++) {
    const m = g.m[k], cyc = ((g.nn[k] * 4096 - 1188) * rq) >> 1;
    const cosr = rsSine((((cyc << 8) + 0x40000000) >>> 0));
    const rad = (rp[m] * cosr) >> 15, ang = (c[m] * g.cph[k] - s[m] * g.sph[k]) >> 15;
    v += (((rad * ang) >> 15) * g.w[k]) >> 12;
  }
  const vn = tr((v * 4096) / g.norm), a = vn < 0 ? -vn : vn;
  const i = a >= T ? 0 : 255 - tr((a * 255) / T);
  return pack565(244 - tr((168 * i) / 255), 244 - tr((105 * i) / 255), 242 - tr((102 * i) / 255));
}

// ------------------------------------------------------------------- FADE
export function fadeMake(ring, heard, dscale, w, h) {
  if (w > 240) w = 240;
  const idx = byPitch(ring, 8);
  let amax = 1;
  for (const k of idx) amax = Math.max(amax, ring.parts[k].amp);
  const B = Math.max(1, Math.floor((ring.decay_cs * 17227) / 10000));
  const g = { w, h, n: idx.length, kind: [], blocks: B, lev: [] };
  idx.forEach((pk, k) => {
    const p = ring.parts[pk];
    g.kind.push(pk === 0 ? 0 : pk < heard ? 1 : 2);
    let A = p.amp * 512;
    const loss = scaleLoss(p.loss, dscale), lev = new Uint8Array(w);
    for (let x = 0, b = 0; x < w; x++) {
      const target = Math.floor((x * B) / w);
      let lv = 0;
      while (b < target) { A -= Math.floor((A * loss) / 16777216); b++; }
      if (A) {
        const db = dbq8(log2q16(A) - log2q16(amax * 512));
        lv = Math.min(255, Math.max(0, 255 + tr((db * 255) / 15360)));
      }
      lev[x] = lv;
    }
    g.lev.push(lev);
  });
  return g;
}
export function fadePx(g, x, y) {
  const rh = g.n ? Math.floor(g.h / g.n) : g.h, fb = g.h - 1 - y;
  if (!g.n || x < 0 || x >= g.w || fb < 0) return 0;
  const row = Math.floor(fb / rh);
  if (row >= g.n) return 0;
  if (rh >= 3 && fb % rh === rh - 1) return 0;
  const l = g.lev[row][x], kd = g.kind[row];
  const [cr, cg, cb] = kd === 0 ? [21, 21, 21] : kd === 1 ? [76, 139, 140] : [154, 152, 145];
  return pack565(mixPaper(cr, l), mixPaper(cg, l), mixPaper(cb, l));
}

// --------------------------------------------------------------- SPECTRUM
export function specNew(w, h) {
  w = Math.min(w, 240);
  return { w, h, cur: new Uint8Array(240), pk: new Uint8Array(240) };
}
export function specBegin(s) { s.cur.fill(0); }
// one sounding partial: pitch in millihertz, amplitude in Q30 (2^30 is full scale)
export function specAdd(s, mhz, a) {
  if (a < 1) return;
  const lg = log2q16(mhz < 100000 ? 100000 : mhz) - log2q16(100000);
  let x = Math.floor((lg * s.w) / 524288);
  if (x >= s.w) x = s.w - 1;
  const db = dbq8(log2q16(a) - 30 * 65536);
  let hp = tr(((db + 78 * 256) * s.h) / (66 * 256));
  hp = Math.min(s.h, Math.max(0, hp));
  for (let k = 0; k < 2; k++) if (x + k < s.w && s.cur[x + k] < hp) s.cur[x + k] = hp;
}
export function specEnd(s) {
  for (let i = 0; i < 240; i++) {
    if (s.cur[i] >= s.pk[i]) s.pk[i] = s.cur[i];
    else if (s.pk[i]) s.pk[i]--;
  }
}
export function specPx(s, x, y) {
  const up = s.h - 1 - y;
  if (x < 0 || x >= s.w || up < 0) return 0;
  if (up === s.pk[x] && s.pk[x] > 0) return pack565(21, 21, 21);
  if (up < s.cur[x]) {
    const l = 160 + Math.floor((up * 95) / s.h);
    return pack565(mixPaper(76, l), mixPaper(139, l), mixPaper(140, l));
  }
  return 0;
}

// ------------------------------------------- a ring of Set-maker's rings.json
// The same choices as tools/pack_rings.py and tools/rings2c.py: the partial at the ring's pitch first, then the strongest by
// energy (amplitude squared x decay time), 8 in all, levels scaled so a ring's partials have RMS 0.10 and never add up to more than 0.5.
export function fnv1a(id) {
  let h = 0x811c9dc5;
  for (let i = 0; i < id.length; i++) h = Math.imul(h ^ id.charCodeAt(i), 16777619) >>> 0;
  return h;
}
export function ringFromSite(r) {
  const f = r.partialsHz, a = r.partialAmps, t = (r.partialTauS || f.map(() => 2)).map((x) => Math.max(+x, 1e-3));
  const en = f.map((_, i) => a[i] * a[i] * t[i]), pitch = +r.pitchHz;
  let ip = 0;
  for (let i = 1; i < f.length; i++) if (Math.abs(Math.log(f[i] / pitch)) < Math.abs(Math.log(f[ip] / pitch))) ip = i;
  const rest = f.map((_, i) => i).filter((i) => i !== ip).sort((x, y) => en[y] - en[x] || x - y);
  const order = [ip, ...rest].slice(0, 8);
  const amps = order.map((i) => a[i]);
  const rms = Math.sqrt(amps.reduce((s, x) => s + x * x, 0) / 2);
  let g = rms > 0 ? 0.1 / rms : 0;
  const sum = amps.reduce((s, x) => s + x, 0);
  if (g * sum > 0.5) g = 0.5 / sum;
  const parts = order.map((i) => ({
    inc: Math.round((f[i] / 44100) * 2 ** 32),
    loss: Math.max(1, Math.round((1 - Math.exp(-256 / (44100 * t[i]))) * 2 ** 24)),
    amp: Math.max(0, Math.min(32767, Math.round(a[i] * g * 32768))),
  }));
  while (parts.length < 8) parts.push({ inc: 0, loss: 1, amp: 0 });
  return { mhz: Math.round(pitch * 1000), idhash: fnv1a(r.id), decay_cs: Math.round((r.decayS || 0) * 100), parts };
}

// the live partials of a ring struck `blocks` audio blocks (256 frames at 44.1 kHz, 5.8 ms) ago, as the spectrum wants them:
// [{ mhz, a }], a in Q30. This is what the FM-1's voice holds (tests/viz_parity.py compares them).
export function ringPartialsAfter(ring, heard, dscale, blocks, vel = 100) {
  const out = [];
  for (let k = 0; k < Math.min(heard, 8); k++) {
    const p = ring.parts[k];
    if (!p.inc) continue;
    let A = Math.floor((p.amp * 32768) / 128) * vel;      // Q30 x velocity / 127, as the voice starts it
    const loss = scaleLoss(p.loss, dscale);
    for (let b = 0; b < blocks && A > 0; b++) A -= Math.floor((A * loss) / 16777216);
    out.push({ mhz: Math.floor((p.inc * 44100000) / 4294967296), a: A });
  }
  return out;
}
export const ringPartialsAt = (ring, heard, dscale, seconds, vel = 100) =>
  ringPartialsAfter(ring, heard, dscale, Math.floor((seconds * 44100) / 256), vel);
