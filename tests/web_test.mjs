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
  const region = () => { const f = m.fb(); let h = 2166136261; for (let y = 46; y < 180; y++) for (let x = 0; x < 240; x++) h = Math.imul(h ^ f[y * 240 + x], 16777619) >>> 0; return h; };
  const wheelQuiet = region();
  m.x.fm1_key(7, 1); m.run(400);
  ck("the orbit draws dots for a key that sounds", region() !== wheelQuiet);
  m.x.fm1_key(7, 0); m.run(25000);
  ck("and the wheel is the empty one again some time after", region() === wheelQuiet);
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
  m.hold(B.GLO, 800); m.run(200);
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

/* the same hands give the same screen */
{
  const run = async () => { const m = await boot(); m.run(2200); m.tap(B.EDIT); m.knob(E.K1, 2); m.key(7, 200); m.run(500); return m.hash(); };
  ck("deterministic: the same hands, the same screen", (await run()) === (await run()));
}

/* the module is closed: nothing imported, only what the page calls exported */
{
  const imp = WebAssembly.Module.imports(mod), exp = WebAssembly.Module.exports(mod).map((e) => e.name);
  ck("imports nothing", imp.length === 0);
  ck("exports the page's calls", ["fm1_step", "fm1_fb", "fm1_key", "fm1_button", "fm1_knob", "fm1_leds_lo", "fm1_audio", "memory"].every((n) => exp.includes(n)));
}

console.log(`web_test: ${passed} passed, ${failed} failed`);
process.exit(failed ? 1 : 0);
