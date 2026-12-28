// SPDX-License-Identifier: GPL-3.0-only
// Set codes: one way's settings as a few bytes, the same on Set-maker's site and on the FM-1 (firmware 2.6 and later).
// The firmware's own code is firmware/src/setcode.h; this file is its twin. tests/setcode_check.py runs the firmware's C
// against this file: the same settings make the same bytes both ways, and a code the C makes reads back here to the same
// settings. Nothing here needs a library. Only types that Node 22 can strip (node --experimental-strip-types) are used.
//
// The bytes (big-endian numbers), then a CRC-16/CCITT-FALSE (poly 0x1021, init 0xFFFF) of everything before it:
//   0  version (1)
//   1  way: 0 Control, 1 Correction, 2 Gathering, 3 Ordering
//   Control     target in millihertz (4), tolerance in cents (2)
//   Correction  target in millihertz (4), tolerance (2), range in cents (2), n (1: rings 0..n-1 are given, the rest are not
//               cut), then 3 bits a ring (the cut, 0..5), the first ring in the lowest bits, the last byte padded with 0
//   Gathering   layers, registers, decays, overtones, sections (one byte each, each a set of choices as bits)
//   Ordering    sort by, descending, origin, register, decay, scale, duplicates, steps (one byte each), width (2), gap (2)
// A ring's number is its place in rings.json (0..199), the same as on the FM-1.

export const SC_VER = 1;
export const SC_MAX = 96;
export const RINGS = 200;

export type Way = 0 | 1 | 2 | 3;
export type Control = { way: 0; target_mhz: number; tol: number };
export type Correction = { way: 1; target_mhz: number; tol: number; range: number; cuts: number[] };
export type Gathering = { way: 2; layers: number; reg: number; dec: number; ovt: number; sec: number };
export type Ordering = {
  way: 3; sort_by: number; desc: number; origin: number; reg: number; dec: number; scale: number; dup: number;
  max_idx: number; width: number; gap: number;
};
export type Fm1Settings = Control | Correction | Gathering | Ordering;

// what a code can be wrong in: the numbers the firmware answers a PUT with
export const SC_OK = 0, SC_LEN = 1, SC_SUM = 2, SC_VERSION = 3, SC_RANGE = 4;
export class SetCodeError extends Error {
  rc: number;
  constructor(rc: number, message: string) { super(message); this.rc = rc; this.name = 'SetCodeError'; }
}
export const RC_TEXT = ['ok', 'the code has the wrong length', 'the code was damaged (checksum)',
  'not a code this FM-1 knows (version or way)', 'a value is out of range'];

export function crc16(p: ArrayLike<number>): number {
  let c = 0xffff;
  for (let i = 0; i < p.length; i++) {
    c ^= p[i] << 8;
    for (let b = 0; b < 8; b++) c = c & 0x8000 ? ((c << 1) ^ 0x1021) & 0xffff : (c << 1) & 0xffff;
  }
  return c;
}

const cutBytes = (n: number) => Math.floor((3 * n + 7) / 8);

export function encode(s: Fm1Settings): Uint8Array {
  const o: number[] = [SC_VER, s.way];
  const put = (v: number, n: number) => { for (let k = n - 1; k >= 0; k--) o.push(Math.floor(v / 2 ** (8 * k)) & 255); };
  if (s.way === 0) { put(s.target_mhz, 4); put(s.tol, 2); }
  else if (s.way === 1) {
    let n = 0;
    for (let i = 0; i < RINGS; i++) if (s.cuts[i]) n = i + 1;
    put(s.target_mhz, 4); put(s.tol, 2); put(s.range, 2); o.push(n);
    const bits = new Array(cutBytes(n)).fill(0);
    for (let i = 0; i < n; i++) {
      const b = 3 * i, v = s.cuts[i] & 7;
      bits[b >> 3] |= (v << (b & 7)) & 255;
      if ((b & 7) > 5) bits[(b >> 3) + 1] |= v >> (8 - (b & 7));
    }
    o.push(...bits);
  } else if (s.way === 2) o.push(s.layers, s.reg, s.dec, s.ovt, s.sec);
  else { o.push(s.sort_by, s.desc, s.origin, s.reg, s.dec, s.scale, s.dup, s.max_idx); put(s.width, 2); put(s.gap, 2); }
  const c = crc16(o);
  o.push(c >> 8, c & 255);
  return Uint8Array.from(o);
}

export function decode(p: ArrayLike<number>): Fm1Settings {
  const n = p.length, get = (at: number, k: number) => { let v = 0; for (let i = 0; i < k; i++) v = v * 256 + p[at + i]; return v; };
  if (n < 5 || n > SC_MAX) throw new SetCodeError(SC_LEN, RC_TEXT[SC_LEN]);
  if (crc16(Array.from(p).slice(0, n - 2)) !== get(n - 2, 2)) throw new SetCodeError(SC_SUM, RC_TEXT[SC_SUM]);
  if (p[0] !== SC_VER || p[1] > 3) throw new SetCodeError(SC_VERSION, RC_TEXT[SC_VERSION]);
  const w = p[1] as Way, range = (what: string) => new SetCodeError(SC_RANGE, 'out of range: ' + what);
  if (w === 0) {
    if (n !== 10) throw new SetCodeError(SC_LEN, RC_TEXT[SC_LEN]);
    const s: Control = { way: 0, target_mhz: get(2, 4), tol: get(6, 2) };
    if (s.target_mhz < 20000 || s.target_mhz > 20000000 || s.tol > 300) throw range('Control');
    return s;
  }
  if (w === 1) {
    if (n < 13) throw new SetCodeError(SC_LEN, RC_TEXT[SC_LEN]);
    const cn = p[10];
    if (cn > RINGS) throw range('more than 200 rings');
    if (n !== 13 + cutBytes(cn)) throw new SetCodeError(SC_LEN, RC_TEXT[SC_LEN]);
    const s: Correction = { way: 1, target_mhz: get(2, 4), tol: get(6, 2), range: get(8, 2), cuts: new Array(RINGS).fill(0) };
    if (s.target_mhz < 20000 || s.target_mhz > 20000000 || s.tol < 5 || s.tol > 200 || s.range < 40 || s.range > 400) throw range('Correction');
    for (let i = 0; i < cn; i++) {
      const b = 3 * i;
      let v = p[11 + (b >> 3)] >> (b & 7);
      if ((b & 7) > 5) v |= p[11 + (b >> 3) + 1] << (8 - (b & 7));
      v &= 7;
      if (v > 5) throw range('a cut deeper than 5');
      s.cuts[i] = v;
    }
    if (cn && ((3 * cn) & 7) && (p[11 + cutBytes(cn) - 1] >> ((3 * cn) & 7))) throw range('padding');
    return s;
  }
  if (w === 2) {
    if (n !== 9) throw new SetCodeError(SC_LEN, RC_TEXT[SC_LEN]);
    const s: Gathering = { way: 2, layers: p[2], reg: p[3], dec: p[4], ovt: p[5], sec: p[6] };
    if (s.layers > 3 || s.reg > 15 || s.dec > 7 || s.ovt > 7 || s.sec > 15) throw range('Gathering');
    return s;
  }
  if (n !== 16) throw new SetCodeError(SC_LEN, RC_TEXT[SC_LEN]);
  const s: Ordering = { way: 3, sort_by: p[2], desc: p[3], origin: p[4], reg: p[5], dec: p[6], scale: p[7], dup: p[8], max_idx: p[9],
    width: get(10, 2), gap: get(12, 2) };
  if (s.sort_by > 2 || s.desc > 1 || s.origin > 2 || s.reg > 4 || s.dec > 3 || s.scale > 3 || s.dup > 2 || s.max_idx > 4
      || s.width > 100 || s.gap < 50 || s.gap > 400) throw range('Ordering');
  return s;
}

// ---- text: "SM1-" and the bytes in base32 (A-Z 2-7), five letters to a group. Case, spaces and dashes do not matter.
const B32 = 'ABCDEFGHIJKLMNOPQRSTUVWXYZ234567';
export function toText(code: Uint8Array): string {
  let bits = 0, acc = 0, s = '';
  for (const b of code) { acc = (acc << 8) | b; bits += 8; while (bits >= 5) { s += B32[(acc >> (bits - 5)) & 31]; bits -= 5; } acc &= (1 << bits) - 1; }
  if (bits) s += B32[(acc << (5 - bits)) & 31];
  return 'SM1-' + (s.match(/.{1,5}/g) ?? []).join('-');
}
export function fromText(text: string): Uint8Array {
  const t = text.toUpperCase().replace(/[\s\-_.]/g, '');
  if (!t.startsWith('SM1')) throw new SetCodeError(SC_VERSION, 'a set code starts with SM1');
  const out: number[] = [];
  let bits = 0, acc = 0;
  for (const ch of t.slice(3)) {
    const v = B32.indexOf(ch);
    if (v < 0) throw new SetCodeError(SC_LEN, 'a letter that is not in a set code: ' + ch);
    acc = (acc << 5) | v; bits += 5;
    if (bits >= 8) { out.push((acc >> (bits - 8)) & 255); bits -= 8; acc &= (1 << bits) - 1; }
  }
  if (acc) throw new SetCodeError(SC_LEN, 'the code ends in the middle of a letter');
  return Uint8Array.from(out);
}

// ---- SysEx: F0 7D 'S' 'M' cmd ... F7. Bytes of 7 bits only (pack7: groups of up to 7 bytes after one byte with their top bits).
export function pack7(p: ArrayLike<number>): number[] {
  const o: number[] = [];
  for (let i = 0; i < p.length; i += 7) {
    const k = Math.min(7, p.length - i);
    let hi = 0;
    for (let j = 0; j < k; j++) hi |= (p[i + j] >> 7) << j;
    o.push(hi);
    for (let j = 0; j < k; j++) o.push(p[i + j] & 0x7f);
  }
  return o;
}
export function unpack7(p: ArrayLike<number>): number[] {
  const o: number[] = [];
  let i = 0;
  while (i < p.length) {
    const hi = p[i++], k = Math.min(7, p.length - i);
    for (let j = 0; j < k; j++) o.push(p[i + j] | (((hi >> j) & 1) << 7));
    i += k;
  }
  return o;
}
const HEAD = [0xf0, 0x7d, 0x53, 0x4d];
export const sysexHello = () => Uint8Array.from([...HEAD, 0, 0xf7]);       // is there an FM-1 that knows set codes? reply: protocol 1
export const sysexGet = () => Uint8Array.from([...HEAD, 1, 0xf7]);         // the working way's code
export const sysexPut = (code: Uint8Array) => Uint8Array.from([...HEAD, 2, ...pack7(code), 0xf7]);
// a reply from the FM-1: { cmd, rc, data } (data: the code, for a GET; protocol and longest code, for a HELLO). null: not ours.
export function parseReply(m: ArrayLike<number>): { cmd: number; rc: number; data: number[] } | null {
  if (m.length < 7 || m[0] !== 0xf0 || m[1] !== 0x7d || m[2] !== 0x53 || m[3] !== 0x4d || m[m.length - 1] !== 0xf7) return null;
  const cmd = m[4], rc = m[5], body = Array.from(m).slice(6, m.length - 1);
  if (cmd > 2) return null;
  return { cmd, rc, data: cmd === 1 ? unpack7(body) : body };
}

// ---- the site's settings objects <-> the FM-1's. The FM-1 has less than the site: the site's sources, sets, places, kinds
// (Gathering) and excluded rings (Correction) are not carried; a code leaves them as they are on the other side.
export const LISTS = {
  layers: ['set', 'synthetic'], registers: ['low', 'mid', 'high', 'very-high'], decays: ['short', 'medium', 'long'],
  overtones: ['simple', 'layered', 'rich'], sections: ['bass', 'tenor', 'alto', 'treble'],
  sortBy: ['pitch', 'decay', 'partials'], origin: ['all', 'measured', 'synthetic'], register: ['all', 'low', 'mid', 'high', 'very-high'],
  decay: ['all', 'short', 'medium', 'long'], scale: ['all', 'major', 'pentatonic', 'whole-tone'],
  duplicates: ['first', 'measured-first', 'longest-decay'], maxSteps: [0, 8, 12, 20, 40],
};
export type SiteSettings = {
  control?: { targetHz: number; toleranceCents: number };
  correction?: { targetHz: number; toleranceCents: number; rangeCents: number; cutIndexByRing: Record<string, number>; excludedRingIds?: string[] };
  gathering?: { layers: string[]; sources?: string[]; sets?: string[]; places?: string[]; kinds?: string[]; registers: string[]; decays: string[]; overtones: string[]; sections: string[] };
  ordering?: { sortBy: string; sortDirection: string; originFilter: string; registerFilter: string; decayFilter: string; scaleFilter: string;
    stepWidthCents: number; gapSizeCents: number; duplicateStrategy: string; maxSteps: number };
};
const mask = (all: string[], chosen: string[]) => all.reduce((m, id, k) => m | (chosen.includes(id) ? 1 << k : 0), 0);
const pick = (all: string[], m: number) => all.filter((_, k) => (m >> k) & 1);
const idx = (all: (string | number)[], v: string | number, fallback = 0) => { const k = all.indexOf(v); return k < 0 ? fallback : k; };
const clamp = (v: number, lo: number, hi: number) => Math.min(hi, Math.max(lo, v));

// the site's settings for one way -> the FM-1's, and what had to change to fit (each a short sentence, for the page to show).
// ringIds: the 200 ring ids in rings.json's order (a Correction code names rings by their number).
export function fm1FromSite(way: Way, site: SiteSettings, ringIds: string[]): { fm1: Fm1Settings; notes: string[] } {
  const notes: string[] = [];
  const fit = (what: string, v: number, lo: number, hi: number, fine = false) => {   // fine: a part of a millihertz is not worth a note
    const r = clamp(Math.round(v), lo, hi);
    if (r !== v && !(fine && Math.abs(r - v) < 1)) notes.push(`${what} ${v} becomes ${r} (the FM-1 takes ${lo} to ${hi})`);
    return r;
  };
  if (way === 0) {
    const c = site.control!;
    return { fm1: { way: 0, target_mhz: fit('the target (mHz)', c.targetHz * 1000, 20000, 20000000, true), tol: fit('the tolerance', c.toleranceCents, 0, 300) }, notes };
  }
  if (way === 1) {
    const c = site.correction!, cuts = new Array(RINGS).fill(0);
    ringIds.forEach((id, i) => { const v = c.cutIndexByRing[id] ?? 0; if (v) cuts[i] = fit('a cut', v, 0, 5); });
    if (c.excludedRingIds?.length) notes.push(`${c.excludedRingIds.length} excluded rings are not carried (the FM-1 has no exclusions)`);
    return { fm1: { way: 1, target_mhz: fit('the target (mHz)', c.targetHz * 1000, 20000, 20000000, true), tol: fit('the tolerance', c.toleranceCents, 5, 200),
      range: fit('the range', c.rangeCents, 40, 400), cuts }, notes };
  }
  if (way === 2) {
    const g = site.gathering!;
    for (const [k, v] of [['sources', g.sources], ['sets', g.sets], ['places', g.places], ['kinds', g.kinds]] as const)
      if (v?.length) notes.push(`the ${k} you chose are not carried (the FM-1 has no ${k} filter)`);
    return { fm1: { way: 2, layers: mask(LISTS.layers, g.layers), reg: mask(LISTS.registers, g.registers), dec: mask(LISTS.decays, g.decays),
      ovt: mask(LISTS.overtones, g.overtones), sec: mask(LISTS.sections, g.sections) }, notes };
  }
  const o = site.ordering!;
  const steps = idx(LISTS.maxSteps, o.maxSteps, -1);
  if (steps < 0) notes.push(`${o.maxSteps} steps becomes 0 (the FM-1 has 0, 8, 12, 20 or 40)`);
  return { fm1: { way: 3, sort_by: idx(LISTS.sortBy, o.sortBy), desc: o.sortDirection === 'desc' ? 1 : 0, origin: idx(LISTS.origin, o.originFilter),
    reg: idx(LISTS.register, o.registerFilter), dec: idx(LISTS.decay, o.decayFilter), scale: idx(LISTS.scale, o.scaleFilter),
    dup: idx(LISTS.duplicates, o.duplicateStrategy), max_idx: Math.max(0, steps), width: fit('the step width', o.stepWidthCents, 0, 100),
    gap: fit('the gap', o.gapSizeCents, 50, 400) }, notes };
}

// the FM-1's settings for one way -> the site's object for it (the parts the FM-1 does not have are the page's to keep as they are)
export function siteFromFm1(s: Fm1Settings, ringIds: string[]): SiteSettings {
  if (s.way === 0) return { control: { targetHz: s.target_mhz / 1000, toleranceCents: s.tol } };
  if (s.way === 1) {
    const cut: Record<string, number> = {};
    ringIds.forEach((id, i) => { if (s.cuts[i]) cut[id] = s.cuts[i]; });
    return { correction: { targetHz: s.target_mhz / 1000, toleranceCents: s.tol, rangeCents: s.range, cutIndexByRing: cut } };
  }
  if (s.way === 2) return { gathering: { layers: pick(LISTS.layers, s.layers), registers: pick(LISTS.registers, s.reg), decays: pick(LISTS.decays, s.dec),
    overtones: pick(LISTS.overtones, s.ovt), sections: pick(LISTS.sections, s.sec) } };
  return { ordering: { sortBy: LISTS.sortBy[s.sort_by], sortDirection: s.desc ? 'desc' : 'asc', originFilter: LISTS.origin[s.origin],
    registerFilter: LISTS.register[s.reg], decayFilter: LISTS.decay[s.dec], scaleFilter: LISTS.scale[s.scale], stepWidthCents: s.width,
    gapSizeCents: s.gap, duplicateStrategy: LISTS.duplicates[s.dup], maxSteps: LISTS.maxSteps[s.max_idx] } };
}
