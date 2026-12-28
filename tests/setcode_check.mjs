// SPDX-License-Identifier: GPL-3.0-only
// The JavaScript twin of the set code (docs/setcode/setcode.ts) against the firmware's C (firmware/src/setcode.h).
// tests/setcode_check.py runs the C test with --vectors into a file and runs this on it:
//   node --experimental-strip-types tests/setcode_check.mjs build/setcode_vectors.txt
// Each V line is a code the C made from settings it also printed: this decodes the bytes and compares every field, and encodes the
// fields and compares the bytes. P lines are pack7 of the C, R lines are the replies of its SysEx handler, S the frame a PUT sends.
import { readFileSync } from 'node:fs';
import * as S from '../docs/setcode/setcode.ts';

let passes = 0, fails = 0;
const ok = (name, cond, detail = '') => { if (cond) passes++; else { fails++; console.log('  FAIL  ' + name + (detail ? '  (' + detail + ')' : '')); } };
const hex = (u) => Array.from(u, (b) => b.toString(16).padStart(2, '0')).join('');
const unhex = (h) => Uint8Array.from(h.match(/../g) ?? [], (x) => parseInt(x, 16));
const same = (a, b) => a.length === b.length && a.every((v, i) => v === b[i]);

const lines = readFileSync(process.argv[2], 'utf8').split('\n').filter(Boolean);
const V = lines.filter((l) => l.startsWith('V ')), P = lines.filter((l) => l.startsWith('P ')), R = lines.filter((l) => l.startsWith('R ')), SS = lines.filter((l) => l.startsWith('S '));

// ---- the C's codes read here, and the C's settings written here
let vok = 0, vbad = 0;
for (const l of V) {
  const [, way, codeHex, ...kv] = l.split(' ');
  const f = Object.fromEntries(kv.map((x) => x.split('=')));
  const code = unhex(codeHex);
  const s = S.decode(code);
  const want = { way: Number(way) };
  for (const [k, v] of Object.entries(f)) want[k] = k === 'cuts' ? Array.from(v, Number) : Number(v);
  let good = s.way === want.way;
  for (const [k, v] of Object.entries(want)) good = good && (Array.isArray(v) ? same(s[k], v) : s[k] === v);
  if (good && same(S.encode(want), code)) vok++; else { vbad++; if (vbad < 4) console.log('  mismatch', l.slice(0, 80)); }
}
ok(`${V.length} codes made by the C read back here to the C's own settings, and those settings encode to the same bytes`, V.length >= 150 && vbad === 0, `${vok} ok, ${vbad} not`);
ok('the vectors cover all four ways, the longest code (88 bytes) and the shortest Correction', [0, 1, 2, 3].every((w) => V.some((l) => l.startsWith('V ' + w + ' '))) && V.some((l) => unhex(l.split(' ')[2]).length === 88) && V.some((l) => l.startsWith('V 1 ') && unhex(l.split(' ')[2]).length === 13));

// ---- four documented vectors: they must be what the code makes
{
  const cuts = new Array(200).fill(0); cuts[2] = 3; cuts[10] = 5; cuts[39] = 1;
  const doc = [
    [{ way: 0, target_mhz: 1866400, tol: 25 }, 'SM1-AEAAA-HD2UA-ABT3O-G'],
    [{ way: 1, target_mhz: 1745500, tol: 15, range: 140, cuts }, 'SM1-AEAQA-GVCLQ-AA6AE-MFDAA-AACAA-EAAAA-AAAAA-AAAAA-ECNW4'],
    [{ way: 2, layers: 3, reg: 15, dec: 7, ovt: 7, sec: 15 }, 'SM1-AEBAG-DYHA4-HRKOY'],
    [{ way: 3, sort_by: 0, desc: 0, origin: 0, reg: 0, dec: 0, scale: 0, dup: 0, max_idx: 0, width: 0, gap: 150 }, 'SM1-AEBQA-AAAAA-AAAAA-AAAAA-BFX62-E'],
  ];
  let g = true;
  for (const [st, text] of doc) {
    const t = S.toText(S.encode(st));
    const back = S.decode(S.fromText(text));
    if (t !== text || JSON.stringify(back) !== JSON.stringify(st)) { g = false; console.log('  vector differs:', text, t); }
  }
  ok('the four documented vectors are what the code makes, and read back to the same settings', g);
  let bad = 0;
  for (const [, text] of doc) {   // one letter changed: always caught
    const k = 8, ch = text[k] === 'A' ? 'B' : 'A';
    try { S.decode(S.fromText(text.slice(0, k) + ch + text.slice(k + 1))); bad++; } catch (e) { if (!(e instanceof S.SetCodeError)) bad++; }
  }
  ok('each vector with one letter changed is refused with a SetCodeError', bad === 0);
}

// ---- the checksum
ok('CRC-16/CCITT-FALSE of "123456789" is 0x29B1', S.crc16(Array.from('123456789', (c) => c.charCodeAt(0))) === 0x29b1);

// ---- pack7
let pk = 0;
for (const l of P) {
  const [, raw, packed] = l.split(' ');
  const r = unhex(raw ?? ''), p = unhex(packed ?? '');
  if (same(Uint8Array.from(S.pack7(r)), p) && same(Uint8Array.from(S.unpack7(p)), r)) pk++;
}
ok(`pack7 and back agree with the C for ${P.length} runs of 0 to 30 bytes`, P.length === 31 && pk === P.length, `${pk}`);

// ---- the SysEx
{
  const hello = unhex(R.find((l) => l.startsWith('R hello')).split(' ')[2]);
  const rh = S.parseReply(hello);
  ok('the C\'s HELLO reply: protocol 1, the longest code 96', rh && rh.cmd === 0 && rh.rc === 0 && rh.data[0] === 1 && rh.data[1] === S.SC_MAX);
  const get = unhex(R.find((l) => l.startsWith('R get')).split(' ')[2]);
  const rg = S.parseReply(get);
  const put = SS[0].split(' ');
  const code = unhex(put[3]);
  ok('the C\'s GET reply unpacks to a code that reads here', rg && rg.cmd === 1 && rg.rc === 0 && same(Uint8Array.from(rg.data), code) && S.decode(rg.data).way === 1);
  ok('the PUT frame made here is the C\'s byte for byte', hex(S.sysexPut(code)) === put[2].toLowerCase());
  ok('HELLO and GET requests are F0 7D 53 4D 00 F7 and F0 7D 53 4D 01 F7', hex(S.sysexHello()) === 'f07d534d00f7' && hex(S.sysexGet()) === 'f07d534d01f7');
  ok('every byte of a frame between F0 and F7 is 7 bits', Array.from(S.sysexPut(code)).slice(1, -1).every((b) => b < 128));
  ok('a reply that is not ours is not read', S.parseReply([0xf0, 0x7d, 0x44, 0x59, 1, 0, 0xf7]) === null && S.parseReply([0xf0, 0x7d, 0x53, 0x4d, 9, 0, 0xf7]) === null);
}

// ---- damaged codes: the same refusals as the C's
{
  const base = S.encode({ way: 0, target_mhz: 440000, tol: 25 });
  let all = true, n = 0;
  for (let i = 0; i < base.length * 8; i++) { const b = Uint8Array.from(base); b[i >> 3] ^= 1 << (i & 7); n++; try { S.decode(b); all = false; } catch (e) { if (!(e instanceof S.SetCodeError)) all = false; } }
  ok('any one wrong bit is refused', all, `${n} flips`);
  const fix = (b) => { const c = S.crc16(Array.from(b).slice(0, -2)); b[b.length - 2] = c >> 8; b[b.length - 1] = c & 255; return b; };
  const rc = (b) => { try { S.decode(b); return 0; } catch (e) { return e.rc; } };
  const t = (f) => fix(f(Uint8Array.from(base)));
  ok('a tolerance of 65535 is out of range (4)', rc(t((b) => { b[6] = 255; b[7] = 255; return b; })) === 4);
  ok('a target of 5 mHz is out of range (4)', rc(t((b) => { b[2] = 0; b[3] = 0; b[4] = 0; b[5] = 5; return b; })) === 4);
  ok('way 4 and version 2 are refused (3)', rc(t((b) => { b[1] = 4; return b; })) === 3 && rc(t((b) => { b[0] = 2; return b; })) === 3);
  ok('too short and too long are refused (1)', rc(base.slice(0, 3)) === 1 && rc(new Uint8Array(97)) === 1);
  const cor = S.encode({ way: 1, target_mhz: 440000, tol: 15, range: 140, cuts: [5, ...new Array(199).fill(0)] });
  ok('a cut of 6 is out of range (4)', rc(fix(Uint8Array.from(cor).map((v, i) => (i === 11 ? 6 : v)))) === 4);
  ok('padding bits that are not 0 are refused (4)', rc(fix(Uint8Array.from(cor).map((v, i) => (i === 11 ? 5 | 8 : v)))) === 4);
  ok('201 rings is out of range (4)', rc(fix(Uint8Array.from(cor).map((v, i) => (i === 10 ? 201 : v)))) === 4);
}

// ---- text
{
  let good = 0, tot = 0;
  for (const l of V) { const c = unhex(l.split(' ')[2]); tot++; const t = S.toText(c); if (same(S.fromText(t), c) && t.startsWith('SM1-') && /^SM1(-[A-Z2-7]{1,5})+$/.test(t)) good++; }
  ok('every code makes text that reads back (SM1- and groups of five letters)', good === tot, `${good} of ${tot}`);
  const c = unhex(V[0].split(' ')[2]), t = S.toText(c);
  ok('case, spaces, dashes and line breaks do not matter', same(S.fromText(t.toLowerCase().replaceAll('-', ' \n')), c));
  const bad = (f) => { try { f(); return false; } catch (e) { return e instanceof S.SetCodeError; } };
  ok('a letter that is not in a code, and a missing SM1, are refused', bad(() => S.fromText('SM1-ABC1')) && bad(() => S.fromText('XX-ABCDE')));
  ok('a damaged text is refused when read as a code (checksum)', (() => { const t2 = t.slice(0, 6) + (t[6] === 'A' ? 'B' : 'A') + t.slice(7); try { S.decode(S.fromText(t2)); return false; } catch (e) { return e instanceof S.SetCodeError; } })());
  let r = true;
  for (let n = 1; n <= 96; n++) { const b = Uint8Array.from({ length: n }, (_, i) => (i * 131 + n * 17) & 255); if (!same(S.fromText(S.toText(b)), b)) r = false; }
  ok('text of any length from 1 to 96 bytes reads back', r);
}

// ---- the site's settings objects
{
  const ids = Array.from({ length: 200 }, (_, i) => 'ring-' + i);
  const cases = [
    { way: 0, target_mhz: 440000, tol: 25 }, { way: 0, target_mhz: 20000, tol: 0 }, { way: 0, target_mhz: 20000000, tol: 300 },
    { way: 1, target_mhz: 1745510, tol: 15, range: 140, cuts: Array.from({ length: 200 }, (_, i) => (i * 7) % 6) },
    { way: 2, layers: 3, reg: 15, dec: 7, ovt: 7, sec: 15 }, { way: 2, layers: 1, reg: 0, dec: 0, ovt: 0, sec: 0 }, { way: 2, layers: 2, reg: 5, dec: 3, ovt: 6, sec: 9 },
    { way: 3, sort_by: 2, desc: 1, origin: 2, reg: 4, dec: 3, scale: 3, dup: 2, max_idx: 4, width: 100, gap: 400 },
    { way: 3, sort_by: 0, desc: 0, origin: 0, reg: 0, dec: 0, scale: 0, dup: 0, max_idx: 0, width: 0, gap: 150 },
  ];
  let g = true;
  for (const c of cases) {
    const site = S.siteFromFm1(c, ids);
    const { fm1, notes } = S.fm1FromSite(c.way, site, ids);
    if (!(JSON.stringify(fm1) === JSON.stringify(c) && notes.length === 0)) { g = false; console.log('  site round trip failed for', JSON.stringify(c).slice(0, 80), notes); }
  }
  ok('FM-1 settings -> the site\'s object -> FM-1 settings: the same, with nothing to say', g);
  const s2 = S.siteFromFm1(cases[7], ids).ordering;
  ok('Ordering maps to the site\'s words (pitch/decay/partials, asc/desc, whole-tone, longest-decay, 40 steps)', s2.sortBy === 'partials' && s2.sortDirection === 'desc' && s2.scaleFilter === 'whole-tone' && s2.duplicateStrategy === 'longest-decay' && s2.maxSteps === 40 && s2.registerFilter === 'very-high' && s2.originFilter === 'synthetic');
  const g2 = S.siteFromFm1(cases[6], ids).gathering;
  ok('Gathering masks are the lists\' bits in order (reg 5 = low + high; sec 9 = bass + treble)', JSON.stringify(g2.registers) === '["low","high"]' && JSON.stringify(g2.sections) === '["bass","treble"]' && JSON.stringify(g2.layers) === '["synthetic"]');
  const odd = S.fm1FromSite(1, { correction: { targetHz: 440.0004, toleranceCents: 2, rangeCents: 500, cutIndexByRing: { 'ring-3': 9, 'ring-4': 2 }, excludedRingIds: ['ring-9'] } }, ids);
  ok('what does not fit is changed and said: tolerance 2 -> 5, range 500 -> 400, a cut of 9 -> 5, the exclusions not carried', odd.fm1.tol === 5 && odd.fm1.range === 400 && odd.fm1.cuts[3] === 5 && odd.fm1.cuts[4] === 2 && odd.notes.length === 4, odd.notes.join('; '));
  const gx = S.fm1FromSite(2, { gathering: { layers: ['set'], sources: ['a'], sets: [], places: ['p'], kinds: [], registers: [], decays: [], overtones: [], sections: [] } }, ids);
  ok('Gathering\'s sources and places are said not to be carried', gx.notes.length === 2 && gx.fm1.layers === 1);
  const ox = S.fm1FromSite(3, { ordering: { sortBy: 'pitch', sortDirection: 'asc', originFilter: 'all', registerFilter: 'all', decayFilter: 'all', scaleFilter: 'all', stepWidthCents: 0, gapSizeCents: 150, duplicateStrategy: 'first', maxSteps: 15 } }, ids);
  ok('a step count the FM-1 does not have (15) becomes 0 and is said', ox.fm1.max_idx === 0 && ox.notes.length === 1);
}

console.log(`\nsetcode_check.mjs: ${passes} passed, ${fails} failed`);
process.exit(fails ? 1 : 0);
