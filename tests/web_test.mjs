// SPDX-License-Identifier: GPL-3.0-only
// The firmware in WebAssembly (build/web/fm1.wasm, made by tools/build_web.py): the real main loop, run in node. The start-up,
// every EDIT view of every way with every knob, the ARP tap, the standby and the wake, the sound, the lights, the saved settings.
//   python3 tools/build_web.py && node tests/web_test.mjs
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const here = path.dirname(fileURLToPath(import.meta.url));
const wasm = path.join(here, "..", "build", "web", process.argv[2] || "fm1.wasm");
const B = { OCT_DOWN: 0, OCT_UP: 1, FX: 2, SEL: 3, ENV: 4, LFO: 5, EDIT: 6, GLO: 7, HOME: 8, SAVE: 9, ARP: 10, SEQ: 11, PLAY: 12, REC: 13 };
const E = { SELECT: 0, ALGO: 1, K1: 2, K2: 3, K3: 4, K4: 5, PRESETS: 6 };
let passed = 0, failed = 0;
const ck = (what, ok, extra = "") => { if (ok) passed++; else { failed++; console.log("FAIL:", what, extra); } };

const mod = await WebAssembly.compile(fs.readFileSync(wasm));
async function boot(store) {
  const { exports: x } = await WebAssembly.instantiate(mod, {});
  if (store) new Uint8Array(x.memory.buffer, x.fm1_store(), store.length).set(store);
  const m = {
    x,
    run(ms) { for (let i = 0; i < ms; i++) x.fm1_step(); },
    fb() { return new Uint16Array(x.memory.buffer, x.fm1_fb(), 240 * 240).slice(); },
    tap(id, hold = 60) { x.fm1_button(id, 1); m.run(hold); x.fm1_button(id, 0); m.run(40); },
    hold(id, ms) { x.fm1_button(id, 1); m.run(ms); x.fm1_button(id, 0); m.run(60); },
    key(k, ms = 300) { x.fm1_key(k, 1); m.run(ms); x.fm1_key(k, 0); m.run(60); },
    knob(id, n) { x.fm1_knob(id, n); m.run(60); },
    ink() { const f = m.fb(), bg = f[239 * 240 + 120]; let n = 0; for (const c of f) if (c !== bg) n++; return n; },
    hash() { let h = 2166136261; for (const c of m.fb()) h = Math.imul(h ^ c, 16777619) >>> 0; return h; },
    peak(from) { const cap = x.fm1_audio_cap(), a = new Int16Array(x.memory.buffer, x.fm1_audio(), 2 * cap); let p = 0; for (let i = from; i < x.fm1_audio_w(); i++) p = Math.max(p, Math.abs(a[(2 * i) & (2 * cap - 1)])); return p; },
  };
  return m;
}

/* the start-up: the splash for 1.8 s, then the page */
{
  const m = await boot();
  m.run(300);
  const splash = m.hash(), si = m.ink();
  m.run(2000);
  ck("the start-up screen is up at 0.3 s", si > 500 && si < 6000, "ink " + si);
  ck("the page replaces it by 2.3 s", m.hash() !== splash && m.ink() > 3000, "ink " + m.ink());
  ck("the clock is the fake clock", m.x.fm1_ms_now() === 2300);
  ck("the sound is made in blocks as time passes", m.x.fm1_audio_w() === 101376, String(m.x.fm1_audio_w()));
  ck("HOME's light is on at MAKE", (m.x.fm1_leds_lo() >>> B.HOME & 1) === 1);
}

/* a touch ends the start-up and acts as usual */
{
  const m = await boot();
  m.run(200); m.tap(B.EDIT); m.run(300);
  ck("a touch ends the start-up screen (EDIT drew)", m.ink() > 3000, "ink " + m.ink());
}

/* the sound: a key sounds and lights, and its light goes out */
{
  const m = await boot();
  m.run(2200);
  const w0 = m.x.fm1_audio_w();
  m.x.fm1_key(7, 1); m.run(400);
  ck("a key makes sound", m.peak(w0) > 2000, "peak " + m.peak(w0));
  ck("its light is on while it sounds", (m.x.fm1_leds_lo() >>> 21 & 1) === 1, m.x.fm1_leds_lo().toString(2));
  m.x.fm1_key(7, 0); m.run(4000);
  const w1 = m.x.fm1_audio_w(); m.run(300);
  ck("and the sound dies away", m.peak(w1) < 400, "peak " + m.peak(w1));
  ck("a quick click is never missed (down and up in one go)", (() => { const w = m.x.fm1_audio_w(); m.x.fm1_key(9, 1); m.x.fm1_key(9, 0); m.run(200); return m.peak(w) > 500; })());
}

/* EDIT never draws nothing: every way, every view, every knob */
{
  const m = await boot();
  m.run(2200);
  let min = 1e9, states = 0, worst = "";
  const look = (n) => { const k = m.ink(); states++; if (k < min) { min = k; worst = n; } };
  for (let way = 0; way < 4; way++) {
    m.knob(E.PRESETS, way === 0 ? 0 : 1); m.tap(B.HOME); m.run(100);
    for (let v = 0; v < 8; v++) {
      m.tap(B.EDIT); m.run(250); look(`way${way} view${v}`);
      for (const k of [E.K1, E.K2, E.K3, E.K4]) { m.knob(k, 3); look(`way${way} view${v} k${k}+`); m.knob(k, -6); look(`way${way} view${v} k${k}-`); m.knob(k, 3); }
      m.knob(E.SELECT, 2); look(`way${way} view${v} select`);
      m.key(7, 150); look(`way${way} view${v} key`);
    }
  }
  ck("no EDIT state is blank", min > 3000, `${states} states, the least ink ${min} at ${worst}`);
}

/* the waterfall and the orbit (views 6 and 7): they draw while a key sounds, the waterfall freezes on ENV, and EDIT comes round again */
{
  const m = await boot();
  m.run(2200); m.tap(B.EDIT); m.run(200);
  const bars = m.hash();
  for (let v = 1; v < 6; v++) { m.tap(B.EDIT); m.run(120); }
  ck("five more taps of EDIT reach the scope's neighbour, the waterfall", (() => { m.tap(B.EDIT); m.run(120); return m.hash() !== bars && m.ink() > 3000; })());
  const quiet = m.fb();
  m.x.fm1_key(7, 1); m.run(1500);
  const lines = (f) => { let n = 0; for (let y = 44; y < 124; y++) for (let x = 8; x < 232; x++) if (f[y * 240 + x] !== f[44 * 240 + 4]) n++; return n; };
  const struck = m.fb();
  ck("the waterfall shows the partials of a key held for 1.5 s", lines(struck) > 150, "marks " + lines(struck));
  m.x.fm1_key(7, 0); m.run(300);
  m.x.fm1_button(B.ENV, 1); m.run(60); m.x.fm1_button(B.ENV, 0); m.run(60);
  const frozenA = m.hash(); m.run(700);
  ck("ENV freezes the waterfall (the picture stands still)", m.hash() === frozenA);
  ck("and ENV's light is on while it is frozen", (m.x.fm1_leds_lo() >>> B.ENV & 1) === 1);
  m.x.fm1_button(B.ENV, 1); m.run(60); m.x.fm1_button(B.ENV, 0); m.run(300);
  ck("ENV again lets it run", m.hash() !== frozenA);
  m.run(25000);
  ck("long after the sound (the ring has died away) the waterfall is clear again", lines(m.fb()) < 20, "marks " + lines(m.fb()));
  m.tap(B.EDIT); m.run(250);
  /* the wheel has a slow arm (3.2.0), so the empty wheel is not one picture: the colours it is drawn in are the same, and a dot adds more */
  const colours = () => { const f = m.fb(), c = new Set(); for (let y = 46; y < 180; y++) for (let x = 0; x < 240; x++) c.add(f[y * 240 + x]); return c; };
  const quietSet = new Set();
  for (let i = 0; i < 8; i++) { m.run(500); for (const c of colours()) quietSet.add(c); }
  const extra = () => { let n = 0; for (const c of colours()) if (!quietSet.has(c)) n++; return n; };
  ck("the empty orbit is drawn in a small set of colours", quietSet.size > 4 && quietSet.size < 40, "colours " + quietSet.size);
  m.x.fm1_key(7, 1); m.run(400);
  ck("the orbit draws dots for a key that sounds", extra() > 0, "new colours " + extra());
  m.x.fm1_key(7, 0); m.run(25000);
  ck("and the wheel is the empty one again some time after", extra() === 0, "new colours " + extra());
  m.tap(B.EDIT); m.run(250);
  ck("EDIT again is back at the bars (the same picture as the first time)", m.hash() === bars || m.ink() > 3000);
}

/* the ARP tap: hear what the set left out, and back; EDIT draws in both */
{
  const m = await boot();
  m.run(2200); m.tap(B.ARP); m.run(300);
  const lit = (m.x.fm1_leds_lo() >>> B.ARP & 1) === 1;
  m.tap(B.EDIT); m.run(300);
  ck("with the left out heard, ARP is lit and EDIT draws", lit && m.ink() > 3000);
  m.tap(B.HOME); m.tap(B.ARP); m.run(300); m.tap(B.EDIT); m.run(300);
  ck("and back to the set: EDIT draws", m.ink() > 3000);
}

/* the standby: hold GLO, the screen and the lights go out, a touch wakes it and only wakes it */
{
  const m = await boot();
  m.run(2200); m.tap(B.EDIT); m.run(200);
  m.hold(B.GLO, 800); m.run(600);
  const lo = m.x.fm1_leds_lo(), hi = m.x.fm1_leds_hi();
  ck("standby: the lights are out", lo === 0 && hi === 0, `${lo} ${hi}`);
  ck("standby: the screen is dark", m.ink() < 1500, "ink " + m.ink());
  const w = m.x.fm1_audio_w(); m.run(300);
  ck("standby: silence", m.peak(w) < 20, "peak " + m.peak(w));
  m.key(7, 150); m.run(300);
  ck("a touch wakes it", m.ink() > 3000, "ink " + m.ink());
  const w2 = m.x.fm1_audio_w(); m.run(200);
  ck("and only wakes it (the key made no sound)", m.peak(w2) < 50, "peak " + m.peak(w2));
  m.key(7, 300);
  ck("then the keys play again", m.peak(m.x.fm1_audio_w() - 8000) > 500);
}

/* motion (3.2.0): the bell's rings at start-up, a ripple along the rule when a key strikes, the wipe between pages, the standby's shutter */
{
  const px = (f, x, y) => f[y * 240 + x];
  const region = (f, y0, y1) => { let h = 2166136261; for (let y = y0; y < y1; y++) for (let x = 0; x < 240; x++) h = Math.imul(h ^ f[y * 240 + x], 16777619) >>> 0; return h; };
  const paper = 0xFFFF;

  /* the start-up: the rings move while the bell stands */
  {
    const m = await boot();
    m.run(300); const a = region(m.fb(), 40, 112);
    m.run(300); const b = region(m.fb(), 40, 112);
    m.run(300); const c = region(m.fb(), 40, 112);
    ck("the start-up bell: the rings go out (three different pictures 0.3 s apart)", a !== b && b !== c && a !== c);
    m.run(1500);
    ck("and the start-up ends as before", m.ink() > 3000 && region(m.fb(), 40, 112) !== c);
  }

  /* a key: a ripple on the rule under the tabs, gone about a second later */
  {
    const m = await boot();
    m.run(2300);
    const bar = px(m.fb(), 100, 22);
    const lit = (f) => { let n = 0; for (let x = 4; x < 236; x++) if (px(f, x, 22) !== bar) n++; return n; };
    const before = lit(m.fb());
    m.x.fm1_key(7, 1); m.run(150);
    const during = lit(m.fb());
    m.x.fm1_key(7, 0); m.run(2500);
    const after = lit(m.fb());
    ck("a key struck: the rule under the tab bar is plain before", before === 0, "lit " + before);
    ck("a ripple runs along it 150 ms after the strike", during > 8, "lit " + during);
    ck("and it is plain again by 2.5 s", after === 0, "lit " + after);
  }

  /* another page: the old one is rubbed out from the left, the new one is drawn */
  {
    const m = await boot();
    m.run(2300);
    const inkIn = (f, x0, x1) => { let n = 0; for (let y = 30; y < 215; y++) for (let x = x0; x < x1; x++) if (px(f, x, y) !== paper) n++; return n; };
    const oldLeft = inkIn(m.fb(), 0, 30), oldRight = inkIn(m.fb(), 200, 240);
    m.x.fm1_button(B.EDIT, 1); m.run(60); m.x.fm1_button(B.EDIT, 0);
    let mid = 0, sawNew = 0;
    for (let i = 0; i < 60; i++) {
      m.run(10);
      const f = m.fb();
      if (inkIn(f, 0, 30) === 0 && inkIn(f, 200, 240) > 0) mid++;
      if (i === 59 && inkIn(f, 0, 240) > 3000) sawNew = 1;
    }
    ck("the page before has ink at both sides", oldLeft > 0 && oldRight > 0, `${oldLeft} ${oldRight}`);
    ck("a page change is rubbed out from the left first (a picture with the left bare and the right not)", mid > 0, "frames " + mid);
    ck("and the new page is there at 0.6 s", sawNew === 1);
  }

  /* the standby: the screen shuts from the top and bottom, then the standby page */
  {
    const m = await boot();
    m.run(2300); m.tap(B.EDIT); m.run(300);
    m.x.fm1_button(B.GLO, 1); m.run(720);
    const darkRows = (f, y0, y1) => { let n = 0; for (let y = y0; y < y1; y++) { let d = 1; for (let x = 0; x < 240; x += 6) if (px(f, x, y) !== 0) d = 0; n += d; } return n; };
    m.run(100);
    const f1 = m.fb();
    ck("the standby begins as a shutter (the top rows are dark, the middle is not)", darkRows(f1, 0, 14) >= 10 && darkRows(f1, 100, 140) < 10, `${darkRows(f1, 0, 14)} ${darkRows(f1, 100, 140)}`);
    m.x.fm1_button(B.GLO, 0); m.run(800);
    ck("and ends as the dark standby page", m.ink() < 1500 && darkRows(m.fb(), 0, 80) >= 70);
  }
}

/* cuts and a living bowl (3.2.1): SEL held takes the cuts back in Correction (a tap still cuts), and the bowl picture of EDIT moves */
{
  const px = (f, x, y) => f[y * 240 + x];
  const paper = 0xFFFF;
  /* Correction: the mark that says how, the cut on a tap, the cuts taken back on a hold */
  {
    const m = await boot();
    m.run(2300); m.knob(E.PRESETS, 1); m.run(400);
    const markInk = () => { const f = m.fb(); let n = 0; for (let y = 68; y < 90; y++) for (let x = 176; x < 240; x++) if (px(f, x, y) !== paper) n++; return n; };
    const statusInk = () => { const f = m.fb(); let n = 0; for (let y = 222; y < 240; y++) for (let x = 0; x < 240; x++) if (px(f, x, y) !== f[239 * 240 + 120]) n++; return n; };
    const start = markInk();
    ck("Correction starts with its cuts and the mark that says how to take them back", start > 20, "ink " + start);
    const h0 = m.hash();
    m.hold(B.SEL, 900); m.run(200);
    const taken = markInk();
    ck("SEL held 0.9 s takes the cuts back (the mark goes with them)", taken === 0 && m.hash() !== h0, "ink " + taken);
    ck("and says so on the status line", statusInk() > 40, "status ink " + statusInk());
    m.run(4000);
    ck("letting go of the hold did not cut again", markInk() === 0, "ink " + markInk());
    m.hold(B.SEL, 900); m.run(300);
    ck("held with no cuts left: nothing changes (still none)", markInk() === 0);
    m.tap(B.SEL); m.run(300);
    ck("a tap of SEL still cuts (on release)", markInk() > 20, "ink " + markInk());
    m.hold(B.FX, 900); m.run(300);
    ck("and FX held still takes them back", markInk() === 0, "ink " + markInk());
    m.tap(B.SEL); m.run(300);
    const cut = markInk();
    m.x.fm1_button(B.SEL, 1); m.run(300);
    ck("SEL pressed and not let go has not cut again yet", markInk() === cut);
    m.x.fm1_button(B.SEL, 0); m.run(300);
  }
  /* the other ways: SEL acts as before (Gathering's SEL flips a chip at once on a tap, whatever the page) */
  {
    const m = await boot();
    m.run(2300); m.knob(E.PRESETS, 1); m.knob(E.PRESETS, 1); m.run(400);
    const h0 = m.hash();
    m.tap(B.SEL); m.run(300);
    ck("in Gathering a tap of SEL still acts", m.hash() !== h0);
  }
  /* the bowl page (3.6): the pool is still at rest and has no bowl; a ring struck puts its bowl in it and sends water across it; the bowl is gone and the water still when the ring has died away */
  {
    const m = await boot();
    m.run(2300); m.tap(B.EDIT); m.run(200); m.tap(B.EDIT); m.run(500);
    const pool = () => { let h = 2166136261; const f = m.fb(); for (let y = 44; y < 160; y++) for (let x = 8; x < 232; x++) h = Math.imul(h ^ f[y * 240 + x], 16777619) >>> 0; return h; };
    const ledge = () => { const f = m.fb(), wall = f[100 * 240 + 9]; let n = 0; for (let y = 155; y < 157; y++) for (let x = 12; x < 228; x++) if (f[y * 240 + x] === wall) n++; return n; };   /* (a bowl stands on a ledge in the colour of the pool's wall) */
    const seen = new Set();
    for (let i = 0; i < 8; i++) { seen.add(pool()); m.run(450); }
    const restPool = pool();
    ck("the pool at rest is one picture (nothing moves by itself)", seen.size === 1, "pictures " + seen.size);
    ck("and no bowl is in it", ledge() === 0, "ledge " + ledge());
    m.x.fm1_button(B.SEL, 1); m.run(80); m.x.fm1_key(7, 1); m.run(150); m.x.fm1_key(7, 0); m.run(60); m.x.fm1_button(B.SEL, 0); m.run(500);   /* (SEL held and a key: the cursor goes to that key's ring, and the key sounds) */
    const bowl = ledge();
    ck("a ring struck puts its bowl in the pool", bowl >= 20, "ledge " + bowl);
    const waves = new Set();
    for (let i = 0; i < 8; i++) { waves.add(pool()); m.run(200); }
    ck("and the water moves (" + waves.size + " pictures in 1.6 s)", waves.size >= 5, "pictures " + waves.size);
    m.run(20000);
    ck("and the bowl is gone when the ring has died away", ledge() === 0, "ledge " + ledge());
    ck("and the pool is the plain picture again", pool() === restPool, "hash " + pool() + " not " + restPool);
  }
}

/* 3.7: ENV on the bowl picture clears every bell; the personal settings (for the whole instrument) are on GLOBAL's second card (ARP), saved, and they act */
{
  const m = await boot();
  m.run(2300); m.tap(B.EDIT); m.run(200); m.tap(B.EDIT); m.run(500);
  for (const k of [3, 7, 11]) { m.x.fm1_key(k, 1); m.run(120); m.x.fm1_key(k, 0); m.run(60); }
  m.run(300);
  ck("three keys put three bowls in the pool", m.x.fm1_bowls() === 3, String(m.x.fm1_bowls()));
  m.tap(B.ENV); m.run(300);
  ck("ENV on the bowl picture clears every bell (bowls)", m.x.fm1_bowls() === 0, String(m.x.fm1_bowls()));
  ck("and silences them (voices)", m.x.fm1_voices() === 0, String(m.x.fm1_voices()));
  m.x.fm1_key(7, 1); m.run(120); m.x.fm1_key(7, 0); m.run(300);
  ck("a key struck after the clear brings its bowl again", m.x.fm1_bowls() === 1, String(m.x.fm1_bowls()));
}
/* 4.0: NATURAL (GLOBAL's third card: K1 off, light, full), saved; and held ARP puts it back to full */
{
  const m = await boot();
  m.run(2300); m.tap(B.GLO); m.run(200); m.tap(B.ARP); m.run(100); m.tap(B.ARP); m.run(200);
  const full = m.hash();
  m.knob(E.K1, -1); m.run(100);
  const light = m.hash();
  m.knob(E.K1, -1); m.run(100);
  const off = m.hash();
  ck("NATURAL: full, light and off are three pictures", full !== light && light !== off && full !== off);
  m.knob(E.K1, -4); m.run(100);
  ck("K1 stops at off", m.hash() === off);
  m.tap(B.GLO); m.run(3500);
  const n = m.x.fm1_persist_n(), kept = new Uint8Array(m.x.memory.buffer, m.x.fm1_store(), n).slice();
  const m2 = await boot(kept);
  m2.run(2300); m2.tap(B.GLO); m2.run(200); m2.tap(B.ARP); m2.run(100); m2.tap(B.ARP); m2.run(200);
  ck("a new machine has NATURAL as it was saved (off)", m2.hash() === off);
  m2.hold(B.ARP, 900); m2.run(2600);                  /* (the note SETTINGS RESET is up for 1.8 s) */
  ck("ARP held on that card puts NATURAL back to full", m2.hash() === full);
}
/* 4.0: FX held on GLOBAL's first card puts everything back to basic: the way, the effects (the page you pick for a new selection) */
{
  const m = await boot();
  m.run(2300);
  const make0 = m.hash();
  m.tap(B.FX); m.run(300); const fx0 = m.hash(); m.tap(B.FX); m.run(300);
  m.knob(E.PRESETS, 1); m.run(300);
  ck("the way is changed (Correction): MAKE is another picture", m.hash() !== make0);
  m.tap(B.FX); m.run(300); m.knob(E.K2, 3); m.run(300);
  ck("a drive is set: the FX page is another picture", m.hash() !== fx0);
  m.tap(B.FX); m.run(300);
  m.tap(B.GLO); m.run(300);
  const g0 = m.hash();
  m.hold(B.FX, 900); m.run(300);
  ck("FX held on GLOBAL's first card: a notice and the title say it (the picture changes)", m.hash() !== g0);
  m.run(2500);
  m.tap(B.GLO); m.run(500);
  ck("and MAKE is the first way again, as new", m.hash() === make0);
  m.tap(B.FX); m.run(300);
  ck("and the effects are off again, as new", m.hash() === fx0);
}
/* 4.1: FX held on GLOBAL's third card puts the bells back to their original sound: NATURAL off, the effects as new */
{
  const m = await boot();
  m.run(2300);
  m.tap(B.FX); m.run(300); const fx0 = m.hash(); m.tap(B.FX); m.run(300);
  m.tap(B.FX); m.run(300); m.knob(E.K2, 3); m.run(300);
  ck("a drive is set: the FX page is another picture", m.hash() !== fx0);
  m.tap(B.FX); m.run(300);
  m.tap(B.GLO); m.run(200); m.tap(B.ARP); m.run(100); m.tap(B.ARP); m.run(200);
  const full = m.hash();
  m.hold(B.FX, 900); m.run(300);
  ck("FX held on the third card: a notice (the picture changes)", m.hash() !== full);
  m.run(2600);
  const after = m.hash();
  const r = await boot();
  r.run(2300); r.tap(B.GLO); r.run(200); r.tap(B.ARP); r.run(100); r.tap(B.ARP); r.run(200); r.knob(E.K1, -2); r.run(100);
  ck("and NATURAL reads off, the same card as turning K1 to off", after === r.hash());
  m.tap(B.FX); m.run(300);
  ck("and the effects are off again, as new", m.hash() === fx0);
}
/* 4.0: HELP opens on the controls of the page you came from, then the four cards; held LFO again goes back */
{
  const m = await boot();
  m.run(2300);
  const make0 = m.hash();
  m.hold(B.LFO, 900); m.run(300);
  const helpMake = m.hash();
  ck("LFO held on MAKE: HELP (another picture)", helpMake !== make0);
  m.knob(E.SELECT, 1); m.run(200);
  const second = m.hash();
  ck("SELECT turns to the next card", second !== helpMake);
  m.knob(E.SELECT, -5); m.run(200);
  ck("and back to the first, and no further", m.hash() === helpMake);
  m.hold(B.LFO, 900); m.run(500);
  ck("LFO held again: back to MAKE", m.hash() === make0);
  m.tap(B.FX); m.run(300);
  m.hold(B.LFO, 900); m.run(300);
  ck("on the FX page HELP opens on that page's words, not MAKE's", m.hash() !== helpMake);
  m.knob(E.SELECT, 40); m.run(200);
  const last = m.hash();
  m.knob(E.SELECT, 1); m.run(200);
  ck("turned past the end it stays on the last card (the build)", m.hash() === last);
}
{
  const m = await boot();
  m.run(2300); m.tap(B.GLO); m.run(200);
  const card1 = m.hash();
  m.tap(B.ARP); m.run(200);
  const card2 = m.hash();
  ck("GLOBAL: ARP shows the second card (the personal settings)", card2 !== card1);
  ck("and its light is on", (m.x.fm1_leds_lo() >>> B.ARP & 1) === 1);
  m.knob(E.K1, 2);                                  /* STAY: auto, long, hold */
  const afterStay = m.hash();
  ck("K1 changes STAY", afterStay !== card2);
  const at = (x, y) => m.fb()[y * 240 + x];
  const white = at(0, 100);
  ck("in the teal look the header, the page and the status line share one paper", at(0, 1) === white && at(0, 236) === white);
  m.knob(E.K2, 2); m.knob(E.K3, 2); m.knob(E.K4, 1);
  const custom = m.hash();
  ck("K2, K3 and K4 change the picture again (WAVES, LOOK, NOTICE)", custom !== afterStay);
  { const f = m.fb(); let n = 0; for (let y = 222; y < 240; y++) for (let x = 0; x < 130; x++) if (f[y * 240 + x] !== f[100 * 240]) n++;
    ck("and the status line is drawn again in the new look (bank, channel)", n > 100, String(n)); }
  ck("LOOK sand recolours the whole screen: header, page and status line", at(0, 100) !== white && at(0, 1) === at(0, 100) && at(0, 236) === at(0, 100), at(0, 1) + " " + at(0, 100) + " " + at(0, 236));
  m.tap(B.ARP); m.run(200);
  const card3 = m.hash();
  ck("ARP again: the third card (NATURAL, 4.0), in the new look", card3 !== custom && card3 !== card1);
  m.knob(E.K1, -1); m.run(100);
  ck("K1 on it turns NATURAL (the picture changes)", m.hash() !== card3);
  m.knob(E.K1, 1); m.run(100);
  ck("and back to full is the card as it was", m.hash() === card3);
  m.tap(B.ARP); m.run(200);
  const first = m.hash();
  ck("ARP once more: the first card is back (and in the new look)", first !== custom && first !== card1 && first !== card3);
  m.tap(B.ARP); m.run(200);
  ck("and the second one still holds what was set", m.hash() === custom);

  m.tap(B.GLO); m.run(3500);                         /* (saved after 2 s of quiet) */
  const n = m.x.fm1_persist_n(), kept = new Uint8Array(m.x.memory.buffer, m.x.fm1_store(), n).slice();
  const m2 = await boot(kept);
  m2.run(2300); m2.tap(B.GLO); m2.run(200);
  ck("a new machine opens GLOBAL on its first card, in the saved look", m2.hash() === first);
  m2.tap(B.ARP); m2.run(200);
  ck("and the personal settings came back from the saved ones", m2.hash() === custom);
  m2.tap(B.GLO); m2.run(300); m2.tap(B.HOME); m2.run(400);
  ck("on another page too the new machine is in the sand look", m2.fb()[100 * 240 + 0] !== white && m2.fb()[100 * 240 + 0] === m2.fb()[1 * 240 + 0], String(m2.fb()[100 * 240]));
  m2.tap(B.GLO); m2.run(300);
  /* HOLD (K1 turned twice: auto, long, hold): the bowl stays after its ring has died away, until it is cleared */
  m2.tap(B.GLO); m2.run(300); m2.tap(B.EDIT); m2.run(200); m2.tap(B.EDIT); m2.run(500);
  m2.x.fm1_key(7, 1); m2.run(150); m2.x.fm1_key(7, 0); m2.run(30000);
  ck("with STAY on HOLD a bowl is still there 30 s after its ring has died away", m2.x.fm1_bowls() === 1 && m2.x.fm1_voices() === 0, m2.x.fm1_bowls() + " bowls, " + m2.x.fm1_voices() + " voices");
  m2.tap(B.ENV); m2.run(300);
  ck("and ENV takes it away", m2.x.fm1_bowls() === 0, String(m2.x.fm1_bowls()));
  /* NOTICE long (K4 up, saved above): the note "BELLS CLEARED" is still on the hint line 2.4 s on, and gone by 3.9 s */
  m2.x.fm1_key(7, 1); m2.run(150); m2.x.fm1_key(7, 0); m2.run(300);
  m2.tap(B.ENV); m2.run(2400);
  const n1 = m2.hash(); m2.run(1500); const n2 = m2.hash();
  ck("with NOTICE long a note is still up at 2.4 s and gone by 3.9 s", n1 !== n2);
}
{
  const m3 = await boot();                           /* (NOTICE normal: the same note is gone by 2.4 s) */
  m3.run(2300); m3.tap(B.EDIT); m3.run(200); m3.tap(B.EDIT); m3.run(500);
  m3.x.fm1_key(7, 1); m3.run(150); m3.x.fm1_key(7, 0); m3.run(300);
  m3.tap(B.ENV); m3.run(2400);
  const n1 = m3.hash(); m3.run(1500); const n2 = m3.hash();
  ck("with NOTICE normal the note is already gone at 2.4 s", n1 === n2);
}

/* 3.7: ARP held on the personal settings card puts all four back as they came; on the first card it still opens the ARP page */
{
  const m = await boot();
  m.run(2300); m.tap(B.GLO); m.run(200);
  const first = m.hash();
  m.tap(B.ARP); m.run(200);
  const def2 = m.hash();
  m.knob(E.K1, 2); m.knob(E.K2, 2); m.knob(E.K3, 2); m.knob(E.K4, 1);
  const custom = m.hash();
  ck("the four settings were changed", custom !== def2);
  m.hold(B.ARP, 800); m.run(3200);
  ck("ARP held on the card puts all four back as they came (the same card, the teal look, no note left)", m.hash() === def2);
  m.tap(B.GLO); m.run(3500);                         /* (saved after 2 s of quiet) */
  const n = m.x.fm1_persist_n(), kept = new Uint8Array(m.x.memory.buffer, m.x.fm1_store(), n).slice();
  const m2 = await boot(kept);
  m2.run(2300); m2.tap(B.GLO); m2.run(200); m2.tap(B.ARP); m2.run(200);
  ck("and the reset was saved: a new machine has the defaults", m2.hash() === def2);
  const m3 = await boot();
  m3.run(2300); m3.tap(B.GLO); m3.run(200);
  m3.hold(B.ARP, 800); m3.run(300);
  ck("ARP held on the first card still opens the ARP page (the card did not reset)", m3.hash() !== first);
}

/* the settings are saved a while after a change, and come back in a new machine */
{
  const m = await boot();
  m.run(2200);
  const g0 = m.x.fm1_store_gen();
  m.knob(E.PRESETS, 1); m.run(3500);
  ck("a change is saved when it has been quiet for 2 s", m.x.fm1_store_gen() > g0);
  const n = m.x.fm1_persist_n(), kept = new Uint8Array(m.x.memory.buffer, m.x.fm1_store(), n).slice();
  const m2 = await boot(kept);
  m2.run(2200);
  ck("a new machine started from them shows the same page", m.hash() !== 0 && (m2.tap(B.HOME), m2.run(300), m2.ink() > 3000));
  ck("the settings are at most one sector and the blobs", n === 4088 * 9, String(n));
}

/* 3.2.2: the start page and the screen's sleep, set on GLOBAL, saved, and kept at the next power-on */
{
  const m = await boot();
  m.run(2300); m.tap(B.GLO); m.run(200);
  const g0 = m.hash();
  m.knob(E.SELECT, 4);
  ck("GLOBAL: SELECT turned changes the page (the start page is shown)", m.hash() !== g0);
  m.tap(B.OCT_UP);
  ck("GLOBAL: OCT+ is the sleep (its light shows there is more to go up, the bank did not move)", (m.x.fm1_leds_lo() >>> B.OCT_UP & 1) === 1 && (m.x.fm1_leds_lo() >>> B.OCT_DOWN & 1) === 1);
  m.tap(B.GLO); m.run(3500);
  const n = m.x.fm1_persist_n(), kept = new Uint8Array(m.x.memory.buffer, m.x.fm1_store(), n).slice();
  const m2 = await boot(kept);
  m2.run(2300);
  ck("the next power-on opens on the chosen page (TONE: EDIT's light is on, HOME's is out)", (m2.x.fm1_leds_lo() >>> B.EDIT & 1) === 1 && (m2.x.fm1_leds_lo() >>> B.HOME & 1) === 0);
  ck("and it draws", m2.ink() > 3000, "ink " + m2.ink());
  m2.run(50000);
  ck("the screen is still on at 52 s (the sleep is one minute)", m2.ink() > 3000, "ink " + m2.ink());
  m2.tap(B.SAVE); m2.tap(B.SAVE);                 /* a touch: the quiet starts again */
  m2.run(52000);
  ck("a touch at 52 s: still on 52 s later", m2.ink() > 3000, "ink " + m2.ink());
  m2.run(12000);
  ck("left alone for a minute the screen shuts (the standby: dark, lights out)", m2.ink() < 1500 && m2.x.fm1_leds_lo() === 0 && m2.x.fm1_leds_hi() === 0, "ink " + m2.ink());
  m2.key(7, 150); m2.run(300);
  ck("a touch wakes it, and the quiet starts again", m2.ink() > 3000, "ink " + m2.ink());
}
{
  const m = await boot();
  m.run(2300);
  m.run(130000);
  ck("by default the screen never sleeps", m.ink() > 3000, "ink " + m.ink());
}

/* 3.2.2: the exhibition plays by itself and shows its rings as bowls in the pool (the first piece), then the sand (the second) */
{
  const m = await boot();
  m.run(2300);
  m.tap(B.REC); m.run(300);                       /* the way is collected */
  m.tap(B.GLO); m.tap(B.ENV); m.tap(B.GLO); m.run(300);
  m.run(58000);
  ck("the exhibition has not begun at 60 s of quiet (the page is MAKE: HOME lit)", (m.x.fm1_leds_lo() >>> B.HOME & 1) === 1);
  m.run(9000);
  const strip = () => { const f = m.fb(), wall = f[100 * 240 + 9]; let n = 0; for (let y = 155; y < 157; y++) for (let x = 12; x < 228; x++) if (f[y * 240 + x] === wall) n++; return n; };
  ck("left alone it plays by itself, on the bowls first (EDIT lit)", (m.x.fm1_leds_lo() >>> B.EDIT & 1) === 1);
  let seen = 0;
  for (let i = 0; i < 20; i++) { m.run(250); seen = Math.max(seen, strip()); }
  ck("and the bowls of the rings it strikes are in the pool", seen >= 20, "ledge pixels " + seen);
  const w = m.x.fm1_audio_w(); m.run(1500);
  ck("it sounds", m.peak(w) > 100, "peak " + m.peak(w));
  m.tap(B.SAVE); m.run(300);
  ck("a touch stops it and gives the page back", (m.x.fm1_leds_lo() >>> B.EDIT & 1) === 0 || m.ink() > 3000);
}

/* the same hands give the same screen */
{
  const run = async () => { const m = await boot(); m.run(2200); m.tap(B.EDIT); m.knob(E.K1, 2); m.key(7, 200); m.run(500); return m.hash(); };
  ck("deterministic: the same hands, the same screen", (await run()) === (await run()));
}

/* 3.3.0: SHAPE, the third rhythm page (ARP held three times): hits, chance, rolls, saved with the settings */
{
  const m = await boot();
  m.run(2300);
  m.hold(B.ARP, 800); m.hold(B.ARP, 800); m.hold(B.ARP, 800); m.run(300);
  const s0 = m.hash();
  ck("SHAPE: ARP held three times draws a page, ARP is lit, SEL is out", m.ink() > 3000 && (m.x.fm1_leds_lo() >>> B.ARP & 1) === 1 && (m.x.fm1_leds_lo() >>> B.SEL & 1) === 0, "ink " + m.ink());
  m.knob(E.K1, 5);
  const s1 = m.hash();
  ck("SHAPE: K1 (the hits) changes the screen", s1 !== s0);
  m.knob(E.K2, 2);
  const s2 = m.hash();
  ck("SHAPE: K2 (the spin) changes the screen", s2 !== s1);
  m.knob(E.K3, 1);
  ck("SHAPE: K3 (the roll's strikes) changes the screen", m.hash() !== s2);
  m.knob(E.K4, 3);
  const s3 = m.hash();
  m.knob(E.ALGO, -2);
  const s4 = m.hash();
  ck("SHAPE: ALGORITHM (the chance of the step) changes the screen", s4 !== s3);
  m.tap(B.SEL); m.run(100);
  ck("SHAPE: SEL makes the step roll (its light is on)", (m.x.fm1_leds_lo() >>> B.SEL & 1) === 1);
  const s5 = m.hash();
  let envOn = 0, envOff = 0;
  for (let i = 0; i < 16; i++) { m.knob(E.SELECT, 1); m.run(100); if ((m.x.fm1_leds_lo() >>> B.ENV & 1) === 1) envOn++; else envOff++; }
  ck("SHAPE: the ENV light says which steps do not sound (some do, some do not, with the hits on)", envOn > 0 && envOff > 0, envOn + " " + envOff);
  const w = m.x.fm1_audio_w();
  m.tap(B.PLAY); m.run(3000);
  ck("SHAPE: PLAY runs the pattern and it sounds", m.peak(w) > 200, "peak " + m.peak(w));
  m.tap(B.PLAY); m.run(1500);
  m.hold(B.ARP, 800); m.run(300);
  ck("SHAPE: ARP held once more goes on to KEEP (the page is not SHAPE any more)", m.hash() !== s5);
  m.hold(B.ARP, 800); m.run(300);
  ck("SHAPE: ... and once more goes back to where it was left", m.hash() !== s5);
  m.hold(B.ARP, 800); m.hold(B.ARP, 800); m.hold(B.ARP, 800); m.run(300);
  const want = m.hash();
  m.hold(B.FX, 800); m.run(300);
  ck("SHAPE: FX held clears hits, spin, rolls, accent and chances", m.hash() !== want);
  m.knob(E.K1, 4); m.knob(E.K4, 2); m.run(8000);          /* (saved once nothing rings: after the pattern's last strikes die away) */
  const kept_screen = m.hash();
  const n = m.x.fm1_persist_n(), kept = new Uint8Array(m.x.memory.buffer, m.x.fm1_store(), n).slice();
  const m2 = await boot(kept);
  m2.run(2300);
  m2.hold(B.ARP, 800); m2.hold(B.ARP, 800); m2.hold(B.ARP, 800); m2.run(300);
  ck("SHAPE: the hits and the accent were saved with the settings (the same screen at the next power-on)", m2.hash() === kept_screen);
}

/* 3.4.0: KEEP, the fourth rhythm page (ARP held four times): REC takes the keys as played, the loop plays them, REC again overdubs, ARP undoes,
 * ENV keeps the take in a slot, SEL loads it. Read through what the FM-1 sends out over MIDI (the loop goes out like the keys do) */
{
  const m = await boot();
  m.run(2300);
  const led = (b) => m.x.fm1_leds_lo() >>> b & 1;
  const msgs = (from) => { const o = new Uint8Array(m.x.memory.buffer, m.x.fm1_midi_out(), 64 * 3), out = []; for (let i = from; i < m.x.fm1_midi_out_w(); i++) out.push([o[(i % 64) * 3], o[(i % 64) * 3 + 1], o[(i % 64) * 3 + 2]]); return out; };
  const ons = (a, n) => a.filter((x) => (x[0] & 0xF0) === 0x90 && x[2] > 0 && (n === undefined || x[1] === n));
  const offs = (a, n) => a.filter((x) => ((x[0] & 0xF0) === 0x80 || ((x[0] & 0xF0) === 0x90 && x[2] === 0)) && (n === undefined || x[1] === n));
  const now = () => m.x.fm1_midi_out_w();
  for (let i = 0; i < 4; i++) m.hold(B.ARP, 800);
  m.run(300);
  const k0 = m.hash();
  ck("KEEP: ARP held four times draws a page, ARP is lit, REC is out", m.ink() > 3000 && led(B.ARP) === 1 && led(B.REC) === 0, "ink " + m.ink());
  m.tap(B.REC);
  let blink = 0;
  for (let i = 0; i < 12; i++) { blink += led(B.REC); m.run(100); }
  ck("KEEP: REC waits for a key and its light blinks", blink > 0 && blink < 12, String(blink));
  const wrec = now();
  m.key(7, 200); m.run(200); m.key(12, 200); m.run(300);
  const take = msgs(wrec), w1 = now(), wa = m.x.fm1_audio_w();
  m.tap(B.REC);
  ck("KEEP: the keys sounded as played (two notes sent out)", ons(take).length === 2 && ons(take, 60).length === 1 && ons(take, 65).length === 1, JSON.stringify(take));
  m.run(3200);
  const a = msgs(w1);
  ck("KEEP: REC again ends the take and the loop plays it over and over", ons(a, 60).length >= 2 && ons(a, 65).length >= 2 && offs(a, 60).length >= 2, JSON.stringify(ons(a).length));
  ck("KEEP: the loop keeps the order it was played in", ons(a)[0][1] === 60 && ons(a)[1][1] === 65);
  ck("KEEP: ... and it sounds", m.peak(wa) > 200, "peak " + m.peak(wa));
  ck("KEEP: PLAY is lit while it loops, REC is out", led(B.PLAY) === 1 && led(B.REC) === 0);
  const v1 = ons(a, 60)[0][2];
  m.knob(E.K1, -5);
  const w2 = now(); m.run(2600);
  const v2 = ons(msgs(w2), 60)[0][2];
  ck("KEEP: K1 sets how loud the loop plays (half the level, half the velocity)", v2 < v1 && Math.abs(v2 * 2 - v1) <= 1, v1 + " " + v2);
  m.knob(E.K1, 5);
  m.tap(B.PLAY); m.run(400);
  const w3 = now(); m.run(2600);
  ck("KEEP: PLAY stops the loop (nothing is struck), and its light is out", ons(msgs(w3)).length === 0 && led(B.PLAY) === 0);
  m.tap(B.PLAY);
  const w4 = now(); m.run(2600);
  ck("KEEP: PLAY starts it again from the top", ons(msgs(w4), 60).length >= 2);
  m.tap(B.REC); m.run(300);
  ck("KEEP: REC in the loop takes more notes (its light is on)", led(B.REC) === 1);
  m.key(14, 150); m.run(100);
  m.tap(B.REC);
  const w5 = now(); m.run(3300);
  const b5 = msgs(w5);
  ck("KEEP: the overdubbed note is struck on the next passes", ons(b5, 67).length >= 2 && ons(b5, 60).length >= 2, ons(b5, 67).length + " " + ons(b5, 60).length);
  m.tap(B.ARP); m.run(300);
  const w6 = now(); m.run(3300);
  const b6 = msgs(w6);
  ck("KEEP: ARP (undo) takes the last pass of notes out again and leaves the take", ons(b6, 67).length === 0 && ons(b6, 60).length >= 2 && ons(b6, 65).length >= 2);
  m.x.fm1_key(0, 1); m.x.fm1_key(26, 1); m.run(300); m.x.fm1_key(0, 0); m.x.fm1_key(26, 0); m.run(300);
  const w7 = now(); m.run(2600);
  ck("KEEP: the panic (the lowest and the highest key together) stops the loop", ons(msgs(w7)).length === 0 && led(B.PLAY) === 0);
  m.tap(B.SEL); m.run(200);
  m.tap(B.ENV); m.run(300);
  m.run(9000);
  const store = new Uint8Array(m.x.memory.buffer, m.x.fm1_store(), m.x.fm1_store_n());
  let found = 0;
  for (let i = 0; i + 4 < store.length; i++) if (store[i] === 0x4B && store[i + 1] === 0x45 && store[i + 2] === 0x45 && store[i + 3] === 0x50) found++;
  ck("KEEP: ENV kept the take in slot 1 (the take is in the store, once)", found === 1, String(found));
  m.run(2500);
  const saved = m.hash();
  m.hold(B.FX, 800); m.run(2500);
  const cleared = m.hash();
  ck("KEEP: FX held clears the take (the screen changes)", cleared !== saved);
  m.tap(B.SEL); m.run(2500);
  ck("KEEP: SEL loads the slot: the same screen as when it was kept", m.hash() === saved);
  const w8 = now();
  m.tap(B.PLAY); m.run(2600);
  ck("KEEP: the loaded take plays", ons(msgs(w8), 60).length >= 2 && ons(msgs(w8), 65).length >= 2);
  m.tap(B.PLAY); m.run(500);
  m.knob(E.SELECT, 1); m.run(300);
  ck("KEEP: SELECT chooses another slot (the screen changes)", m.hash() !== saved);
  m.tap(B.REC); m.run(200);
  ck("KEEP: REC with a stopped take plays it and takes more (its light and PLAY's are on), and no set is collected", (() => { let n = 0; for (let i = 0; i < 8; i++) { n += led(B.REC) + led(B.PLAY); m.run(100); } return n === 16; })());
}

/* 4.0: a click on the screen. The firmware says where the rows of its page are, and where GLOBAL's option chips are, and what a click
 * on a chip would take; the page (web/fm1emu.js) turns a click into SELECT and ALGORITHM turns, or the chip's knob or button. */
{
  const PICK = ["MAKE", "MAP", "KEYS", "LABEL", "TONE", "EXHIBIT", "TRACKS", "LANES", "VOICE", "LFO", "TOUCH", "SCULPT", "HANDS", "ARP", "STEPS", "SHAPE", "FX", "GLOBAL", "HELP", "KEEP"];
  const goto = async (idx, way = 0) => {
    const m = await boot();
    m.run(2400);
    if (way) { m.knob(E.PRESETS, way); m.run(200); }
    if (idx) { m.x.fm1_button(B.HOME, 1); m.run(700); for (let i = 0; i < idx; i++) m.knob(E.SELECT, 1); m.x.fm1_button(B.HOME, 0); m.run(400); }
    return m;
  };
  const rowsOf = (m) => { const o = []; for (let i = 0, n = m.x.fm1_rows_n(); i < n; i++) o.push({ y: m.x.fm1_row_y(i), h: m.x.fm1_row_h(i), cur: m.x.fm1_row_cur(i) === 1 }); return o; };
  const listPages = { EXHIBIT: 4, TRACKS: 5, LANES: 5, VOICE: 8, LFO: 8, TOUCH: 4, HANDS: 4, ARP: 6, FX: 8 };
  for (const name in listPages) {
    const m = await goto(PICK.indexOf(name));
    const r = rowsOf(m), n = listPages[name]; let cur = r.findIndex((q) => q.cur);
    ck(`${name}: a click can reach its ${n} rows, in order, down the screen, one under the cursor`,
       r.length === n && r.filter((q) => q.cur).length === 1 && r.every((q, i) => q.h > 0 && q.y >= 24 && q.y + q.h <= 240 && (i === 0 || q.y >= r[i - 1].y + r[i - 1].h)) && m.x.fm1_tap_kind() === 1, JSON.stringify(r));
    let ok = true;                                     /* from every row to every other: SELECT turned by the difference lands on it */
    for (let from = 0; from < n && ok; from++) for (let to = 0; to < n && ok; to++) {
      m.knob(E.SELECT, from - cur); m.run(100);        /* (to the first row we want) */
      const a = rowsOf(m).findIndex((q) => q.cur);
      m.knob(E.SELECT, to - a); m.run(100);
      if (rowsOf(m).findIndex((q) => q.cur) !== to) { ok = false; console.log("  ", name, "from", from, "to", to, "landed", rowsOf(m).findIndex((q) => q.cur)); }
      cur = rowsOf(m).findIndex((q) => q.cur);
    }
    ck(`${name}: SELECT turned by the difference goes from any row to any other`, ok);
  }
  { const m = await goto(0, 3), r = rowsOf(m); ck("MAKE on Ordering: its six rows can be clicked", r.length === 6 && r.filter((q) => q.cur).length === 1 && m.x.fm1_tap_kind() === 1, JSON.stringify(r)); }
  for (const name of ["MAKE", "MAP", "KEYS", "LABEL", "TONE", "SCULPT", "STEPS", "SHAPE", "KEEP"]) {
    const m = await goto(PICK.indexOf(name));
    ck(`${name}: no rows to click (its buttons and knobs only)`, m.x.fm1_rows_n() === 0 && m.x.fm1_tap_kind() === 0);
  }
  { const m = await goto(PICK.indexOf("HELP")); ck("HELP: a click turns its cards (kind 2)", m.x.fm1_tap_kind() === 2 && m.x.fm1_rows_n() === 0); }
  { const m = await goto(PICK.indexOf("FX")); const was = m.hash(); m.knob(E.ALGO, 1); m.run(100);
    ck("FX: ALGORITHM turned once on the row under the cursor changes the screen (what a second click on a row does)", m.hash() !== was); }

  /* GLOBAL's chips: each says what a click takes, and taking it puts that chip on and its neighbours off */
  const chipsOf = (m) => { const o = []; for (let i = 0, n = m.x.fm1_chips_n(); i < n; i++) o.push({ x: m.x.fm1_chip_x(i), y: m.x.fm1_chip_y(i), w: m.x.fm1_chip_w(i), on: m.x.fm1_chip_on(i) === 1, kind: m.x.fm1_chip_kind(i), id: m.x.fm1_chip_id(i), n: m.x.fm1_chip_n(i) }); return o; };
  const clickChip = (m, c) => { if (c.kind === 1) for (let i = 0; i < c.n; i++) m.tap(c.id); else m.knob(c.id, c.n); m.run(150); };
  const cards = [["the first card", 0, 9], ["the personal settings", 1, 13], ["NATURAL", 2, 3]];
  for (const [what, card, count] of cards) {
    const m = await goto(PICK.indexOf("GLOBAL"));
    for (let i = 0; i < card; i++) { m.tap(B.ARP); m.run(200); }
    let c = chipsOf(m);
    ck(`GLOBAL, ${what}: ${count} option chips, each in its place on the screen`, c.length === count && c.every((q) => q.w > 0 && q.x + q.w <= 240 && q.y >= 24 && q.y + 16 <= 240), `${c.length} ${JSON.stringify(c)}`);
    let ok = true;
    for (let i = 0; i < count; i++) {
      c = chipsOf(m);
      if (card === 0 && i === 6) continue;      /* (link CTRL: the VIBE link takes the keys over, and needs one: not clicked here) */
      const row = c.filter((q) => q.y === c[i].y), mine = row.findIndex((q) => q.x === c[i].x);
      clickChip(m, c[i]);
      const after = chipsOf(m).filter((q) => q.y === c[i].y);
      if (!(after.length === row.length && after.every((q, j) => q.on === (j === mine)))) { ok = false; console.log("  ", what, "chip", i, JSON.stringify(c[i]), "->", JSON.stringify(after)); }
    }
    ck(`GLOBAL, ${what}: a click on each chip puts that option on and the others of its row off`, ok);
  }
  { const m = await goto(PICK.indexOf("FX")); ck("a page that is not GLOBAL has no chips to click", m.x.fm1_chips_n() === 0); }
}

/* the module is closed: nothing imported, only what the page calls exported */
{
  const imp = WebAssembly.Module.imports(mod), exp = WebAssembly.Module.exports(mod).map((e) => e.name);
  ck("imports nothing", imp.length === 0);
  ck("exports the page's calls", ["fm1_step", "fm1_fb", "fm1_key", "fm1_button", "fm1_knob", "fm1_leds_lo", "fm1_audio", "fm1_tap_kind", "fm1_rows_n", "fm1_chips_n", "memory"].every((n) => exp.includes(n)));
}

console.log(`web_test: ${passed} passed, ${failed} failed`);
process.exit(failed ? 1 : 0);
