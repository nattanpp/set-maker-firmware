// SPDX-License-Identifier: GPL-3.0-only
// The JavaScript half of tests/viz_parity.py: draws the cases of tests/viz_cases.txt with tools/ringviz.js and writes every pixel
// in the same file format as tests/viz_test.c (two u32: width, height; then width x height RGB565, little endian).
//   node tests/viz_js.mjs build/viz_js.bin
import fs from 'node:fs';
import * as V from '../tools/ringviz.js';

const rings = JSON.parse(fs.readFileSync(new URL('../firmware/gen/rings_data.json', import.meta.url)));
const P = V.poolOf(rings);
const chunks = [];
let spec = null, n = 0;
function put(w, h, px) {
  const b = Buffer.alloc(8 + w * h * 2);
  b.writeUInt32LE(w, 0); b.writeUInt32LE(h, 4);
  for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) b.writeUInt16LE(px(x, y), 8 + (y * w + x) * 2);
  chunks.push(b); n++;
}
for (const line of fs.readFileSync(new URL('./viz_cases.txt', import.meta.url), 'utf8').split('\n')) {
  const t = line.trim().split(/\s+/);
  if (!t[0] || t[0][0] === '#') continue;
  const a = t.slice(1).map(Number);
  if (t[0] === 'bowl') { const g = V.bowlMake(rings[a[0]], P, a[1], a[2]); put(a[1], a[2], (x, y) => V.bowlPx(g, x, y)); }
  else if (t[0] === 'vib') { const g = V.vibMake(rings[a[0]], a[1], a[2]); put(a[2], a[2], (x, y) => V.vibPx(g, x, y)); }
  else if (t[0] === 'fade') { const g = V.fadeMake(rings[a[0]], a[1], a[2], a[3], a[4]); put(g.w, a[4], (x, y) => V.fadePx(g, x, y)); }
  else if (t[0] === 'spec') { spec = V.specNew(a[0], a[1]); V.specBegin(spec); }
  else if (t[0] === 'part') V.specAdd(spec, a[0], a[1]);
  else if (t[0] === 'frame') { V.specEnd(spec); put(spec.w, spec.h, (x, y) => V.specPx(spec, x, y)); V.specBegin(spec); }
}
fs.writeFileSync(process.argv[2], Buffer.concat(chunks));
console.log(n + ' pictures');
