// SPDX-License-Identifier: GPL-3.0-only
// Makes the expected half of tests/data/setlogic_expected.txt, with Set-maker's own code.
//
// How it was run (build of the site dated 2026-12-08): the site's bundle was read in a browser tab and its set-making and
// label functions were pulled out of the bundle as they are (He, Ke, Ge, rt, ct, Dt, Ot, Fe, Et, mt ...), together with
// the 200 rings of /data/rings.json (window.__R) and the 9 entries of sources.json (window.__S). The functions were
// gathered in window.__H. This script then draws the same 368 cases the C test draws (xorshift32, seed 20261227, in the
// same order), makes each set, writes its canonical text and hashes it (FNV-1a, 32 bit). The output is the list of
// hashes, 8 hex digits each, in case order.
//
// Canonical text of a case:  way | set ring numbers in order | sorted left-out ring numbers | extra | label lines
//   extra: the spread in cents (Control, Gathering); spread, cuts, lost, in tune, all-in-tune (Correction);
//          spread, gaps (Ordering).  label lines: title, summary, headline, the seven fields (Quotes, Fixed, Risked, Given,
//          Chosen, Pays, Remainder), footer (with the middle dot written as "|").
//
// To make it again, load the site, extract the functions into window.__H the way the notes in SETMAKER.md describe, and
// run this as a function body; it returns the hash string. It cannot run outside that setup, which is why the expected
// list is kept as data.
(() => {
  const H = window.__H, R = window.__R, S = window.__S;
  let st = 20261227 | 0;
  const nx = () => { st ^= st << 13; st ^= st >>> 17; st ^= st << 5; return st >>> 0; };
  const rnd = n => nx() % n;
  const idOf = new Map(R.map((r, i) => [r.id, i]));
  const base = id => idOf.get(id.replace(/__cut-\d+$/, ''));
  const fnv = s => { let h = 0x811c9dc5; for (let i = 0; i < s.length; i++) { h ^= s.charCodeAt(i) & 255; h = Math.imul(h, 16777619); } return (h >>> 0).toString(16).padStart(8, '0'); };
  const cases = [];
  const ctxBase = { chosenLine: '', enabledSources: {}, isPlaceholder: false,
    controlSettings: { targetHz: 440, toleranceCents: 25 },
    correctionSettings: { targetHz: 440, toleranceCents: 15, rangeCents: 160, cutIndexByRing: {}, excludedRingIds: [] },
    correctionResult: null,
    gatheringSettings: { layers: [], sources: [], sets: [], places: [], kinds: [], registers: [], decays: [], overtones: [], sections: [] },
    orderingSettings: { sortBy: 'pitch', sortDirection: 'asc', originFilter: 'all', registerFilter: 'all', decayFilter: 'all', scaleFilter: 'all', stepWidthCents: 0, gapSizeCents: 150, duplicateStrategy: 'first', maxSteps: 0 },
    orderingResult: null };
  const finish = (way, res, extra, ctx) => {
    const lab = H.Et(res.set, R, way, Object.assign({}, ctxBase, ctx), null, S);
    const set = res.set.map(r => base(r.id)), tray = res.tray.map(r => base(r.id)).sort((a, b) => a - b);
    const f = lab.fields.map(x => x.setSentence);
    cases.push([way, set.join(','), tray.join(','), extra,
      [lab.title, lab.summarySentence, lab.headline, f[0], f[1], f[2], f[3], f[4], f[5], f[6], lab.footerCounts.replaceAll('·', '|')].join('\n')].join('|'));
  };
  const ctl = (tg, tol) => { const cs = { targetHz: tg, toleranceCents: tol }; const r = H.He(R, cs); finish('control', r, String(H.Fe(r.set)), { controlSettings: cs }); };
  const cor = (tg, tol, rg, cuts) => { const cs = { targetHz: tg, toleranceCents: tol, rangeCents: rg, cutIndexByRing: cuts, excludedRingIds: [] }; const r = H.Ke(R, cs);
    finish('correction', r, [H.Fe(r.set), r.totalCuts, r.lostCount, r.inBandCount, r.allInBand ? 1 : 0].join(','), { correctionSettings: cs, correctionResult: r }); };
  const gat = gs => { const r = H.rt(R, gs); finish('gathering', r, String(H.Fe(r.set)), { gatheringSettings: gs }); };
  const ord = os => { const r = H.ct(R, os); finish('ordering', r, H.Fe(r.set) + ',' + r.gaps.length, { orderingSettings: os, orderingResult: r }); };
  const dt = H.Dt(R), ot = H.Ot(R);
  ctl(dt.targetHz, 25);
  cor(ot.targetHz, ot.toleranceCents, ot.rangeCents, ot.cutIndexByRing);
  gat(Object.assign({}, ctxBase.gatheringSettings, { layers: ['set'] }));
  ord(ctxBase.orderingSettings);
  const TC = [1, 3, 10, 15, 25, 40, 75, 100, 150, 300], TK = [5, 8, 12, 15, 25, 50, 100, 200], RG = [40, 80, 140, 200, 300, 400], WD = [0, 0, 5, 10, 25, 50, 100];
  for (let c = 0; c < 80; c++) { const kind = rnd(3), ri = rnd(200), hzc = 18000 + rnd(332001), ti = rnd(10); ctl(kind == 0 ? R[ri].pitchHz : kind == 1 ? hzc / 100 : dt.targetHz, TC[ti]); }
  for (let c = 0; c < 100; c++) {
    const kind = rnd(3), ri = rnd(200), hzc = 18000 + rnd(332001), ti = rnd(8), rr = rnd(6), dens = rnd(4);
    const v = []; for (let i = 0; i < 200; i++) { const x = rnd(4), y = rnd(6); v.push(x < dens ? y : 0); }
    const n = 1 + rnd(6), tg = kind == 0 ? R[ri].pitchHz : kind == 1 ? hzc / 100 : ot.targetHz;
    let cuts = {};
    if (c < 60) for (let i = 0; i < 200; i++) cuts[R[i].id] = v[i];
    else for (let k = 0; k < n; k++) { const r = H.Ke(R, { targetHz: tg, toleranceCents: TK[ti], rangeCents: RG[rr], cutIndexByRing: cuts, excludedRingIds: [] }); cuts = H.Ge(r, cuts); }
    cor(tg, TK[ti], RG[rr], cuts);
  }
  { let cuts = Object.assign({}, ot.cutIndexByRing);
    for (let c = 0; c < 4; c++) { const r = H.Ke(R, { targetHz: ot.targetHz, toleranceCents: ot.toleranceCents, rangeCents: ot.rangeCents, cutIndexByRing: cuts, excludedRingIds: [] }); cuts = H.Ge(r, cuts); cor(ot.targetHz, ot.toleranceCents, ot.rangeCents, cuts); } }
  const RGI = ['low', 'mid', 'high', 'very-high'], DCI = ['short', 'medium', 'long'], OVI = ['simple', 'layered', 'rich'], SCI = ['bass', 'tenor', 'alto', 'treble'], LYI = ['set', 'synthetic'];
  const pick = (ids, m) => ids.filter((_, k) => m >> k & 1);
  for (let c = 0; c < 80; c++) {
    const K = [2, 4, 3, 3, 4], m = [];
    for (let j = 0; j < 5; j++) { const z = rnd(2), v = rnd(1 << K[j]); m.push(z ? v : 0); }
    gat({ layers: pick(LYI, m[0]), sources: [], sets: [], places: [], kinds: [], registers: pick(RGI, m[1]), decays: pick(DCI, m[2]), overtones: pick(OVI, m[3]), sections: pick(SCI, m[4]) });
  }
  const SB = ['pitch', 'decay', 'partials'], OG = ['all', 'measured', 'synthetic'], RR = ['all', 'low', 'mid', 'high', 'very-high'], DD = ['all', 'short', 'medium', 'long'], SS = ['all', 'major', 'pentatonic', 'whole-tone'], DU = ['first', 'measured-first', 'longest-decay'], MX = [0, 8, 12, 20, 40];
  for (let c = 0; c < 100; c++) {
    const sb = rnd(3), dr = rnd(2), og = rnd(3), rg = rnd(5), dc = rnd(4), sc = rnd(4), dp = rnd(3), mx = rnd(5), wi = rnd(7), gp = rnd(351);
    ord({ sortBy: SB[sb], sortDirection: dr ? 'desc' : 'asc', originFilter: OG[og], registerFilter: RR[rg], decayFilter: DD[dc], scaleFilter: SS[sc], stepWidthCents: WD[wi], gapSizeCents: 50 + gp, duplicateStrategy: DU[dp], maxSteps: MX[mx] });
  }
  return cases.map(fnv).join('');
})()
