// SPDX-License-Identifier: GPL-3.0-only
// The emulator's panel (web/fm1emu.js), driven by a real mouse and keyboard in a real (headless) Chrome: a tap that wobbles on the edge
// between two keys strikes one key, a slide that goes well into the next key strikes it; the computer's keys play by their place (a French
// keyboard's A Z E R T Y U I O P over Q S D F G H J K L M); a click on a row or an option of the screen; the fit to the window; the French
// words. Needs Chrome or Chromium on the PATH (or CHROME set); skipped without it.
//   python3 tools/build_web.py && node tests/emu_keys_test.mjs
import { spawn, spawnSync } from "node:child_process";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { fileURLToPath } from "node:url";

const here = path.dirname(fileURLToPath(import.meta.url));
const built = process.env.EMU_WEB || path.join(here, "..", "build", "web");
const findChrome = () => {
  if (process.env.CHROME) return process.env.CHROME;
  for (const dir of (process.env.PATH || "").split(path.delimiter).concat(["/opt"])) {
    let names = [];
    try { names = fs.readdirSync(dir); } catch { continue; }
    for (const n of names.filter((q) => /chrom/.test(q))) {     /* (a name with "chrom" in it that says it is Chrome or Chromium when asked) */
      const r = spawnSync(path.join(dir, n), ["--version"], { encoding: "utf8", timeout: 5000 });
      if (r.status === 0 && /Chrom(e|ium)( for Testing)? \d+\.\d+\.\d+/.test(r.stdout || "")) return path.join(dir, n);
    }
  }
  return null;
};
const chrome = findChrome();
if (!chrome) { console.log("emu_keys_test: no Chrome here, skipped"); process.exit(0); }
if (!fs.existsSync(path.join(built, "fm1emu.js"))) { console.log("emu_keys_test: run tools/build_web.py first"); process.exit(1); }
const web = fs.mkdtempSync(path.join(os.tmpdir(), "emusite-"));          /* (the module, its wasm and a page of our own) */
for (const f of ["fm1emu.js", "fm1.wasm"]) fs.copyFileSync(path.join(built, f), path.join(web, f));
fs.writeFileSync(path.join(web, "index.html"), `<!doctype html><meta charset=utf-8><body style="margin:0;padding:24px;background:#fff"><div id=fm1 style="max-width:1000px"></div><div id=fm2></div>
<script>window.__errs = []; const ce = console.error; console.error = (...a) => { window.__errs.push(a.join(" ")); ce(...a); }; addEventListener("error", (e) => window.__errs.push(String(e.message))); addEventListener("unhandledrejection", (e) => window.__errs.push(String(e.reason)));</script>
<script type=module>
import { mountFM1 } from "./fm1emu.js";
window.mountFM1 = mountFM1;
window.fm1 = await mountFM1(document.getElementById("fm1"), { theme: "paper", sound: false, persist: false, keyboard: "always", layout: "azerty" });
window.ready = true;
</script>`);

const kids = [];
const killAll = () => { for (const k of kids) { try { k.kill("SIGTERM"); } catch { /* gone */ } } };
process.on("exit", killAll);
const fail = (m) => { console.log("FAIL:", m); killAll(); process.exit(1); };
const waitLine = (child, re, from = "stdout") => new Promise((res, rej) => {
  let buf = "";
  const t = setTimeout(() => rej(new Error("timeout waiting for " + re)), 20000);
  child[from].on("data", (d) => { buf += d; const m = buf.match(re); if (m) { clearTimeout(t); res(m); } });
});

const srv = spawn("python3", ["-I", "-u", "-m", "http.server", "0", "--bind", "127.0.0.1", "--directory", web], { stdio: ["ignore", "pipe", "pipe"], env: { ...process.env, PYTHONUNBUFFERED: "1" } });
kids.push(srv);
const port = (await waitLine(srv, /port (\d+)/))[1];
const prof = fs.mkdtempSync(path.join(os.tmpdir(), "emukeys-"));
const br = spawn(chrome, ["--headless=new", "--no-sandbox", "--disable-gpu", "--remote-debugging-port=0", "--user-data-dir=" + prof, "--window-size=1300,1500", "about:blank"], { stdio: ["ignore", "pipe", "pipe"] });
kids.push(br);
const wsUrl = (await waitLine(br, /DevTools listening on (ws:\/\/\S+)/, "stderr"))[1];
const bport = new URL(wsUrl).port;
const targets = await (await fetch(`http://127.0.0.1:${bport}/json`)).json();
const page = targets.find((t) => t.type === "page");
const ws = new WebSocket(page.webSocketDebuggerUrl);
await new Promise((r) => { ws.onopen = r; });
let id = 0; const wait = new Map();
ws.onmessage = (m) => { const d = JSON.parse(m.data); if (d.id && wait.has(d.id)) { wait.get(d.id)(d); wait.delete(d.id); } };
const cdp = (method, params = {}) => new Promise((res) => { const i = ++id; wait.set(i, res); ws.send(JSON.stringify({ id: i, method, params })); });
const evalJs = async (expr) => { const r = await cdp("Runtime.evaluate", { expression: expr, returnByValue: true, awaitPromise: true }); if (r.result.exceptionDetails) fail(JSON.stringify(r.result.exceptionDetails)); return r.result.result.value; };

await cdp("Emulation.setDeviceMetricsOverride", { width: 1300, height: 1500, deviceScaleFactor: 1, mobile: false });
await cdp("Page.navigate", { url: `http://127.0.0.1:${port}/index.html` });
for (let i = 0; i < 100 && !(await evalJs("window.ready === true")); i++) await new Promise((r) => setTimeout(r, 100));
if (!(await evalJs("window.ready === true"))) fail("the emulator did not start");
await evalJs(`window.__log = [];
  document.querySelectorAll(".fm1-k").forEach((d) => { let was = false; new MutationObserver(() => { const now = d.classList.contains("dn"); if (now !== was) { was = now; window.__log.push((now ? "+" : "-") + d.dataset.k); } }).observe(d, { attributes: true, attributeFilter: ["class"] }); });
  window.fm1.setSound && window.fm1.setSound(false); true`);
const rects = await evalJs(`[...document.querySelectorAll(".fm1-k")].map((d) => { const r = d.getBoundingClientRect(); return { k: +d.dataset.k, w: d.classList.contains("w"), l: r.left, t: r.top, r: r.right, b: r.bottom }; })`);
const white = rects.filter((q) => q.w).sort((a, b) => a.l - b.l);
const black = rects.filter((q) => !q.w).sort((a, b) => a.l - b.l);
const mouse = (type, x, y, buttons = 0) => cdp("Input.dispatchMouseEvent", { type, x, y, button: "left", buttons, clickCount: type === "mouseMoved" ? 0 : 1 });
const run = async (name, pts) => {
  await evalJs("window.__log.length = 0; true");
  await mouse("mouseMoved", pts[0][0], pts[0][1], 0);
  await mouse("mousePressed", pts[0][0], pts[0][1], 1);
  for (const [x, y] of pts.slice(1)) await mouse("mouseMoved", x, y, 1);
  const last = pts[pts.length - 1];
  await mouse("mouseReleased", last[0], last[1], 0);
  return evalJs("window.__log.join(' ')");
};

let passed = 0, failed = 0;
const ck = (what, ok, extra = "") => { if (ok) passed++; else { failed++; console.log("FAIL:", what, extra); } };
const A = white[3], B = white[4], C = white[5], D = white[6];
const low = A.b - 12;                              /* (the lower part of a white key: no black key above it) */

let log = await run("tap", [[A.r - 8, low], [A.r + 2, low], [A.r - 3, low], [A.r + 3, low], [A.r - 6, low]]);
ck("a tap that wobbles across the edge between two keys strikes one key", log === `+${A.k} -${A.k}`, log);
log = await run("tap2", [[B.l + 8, low], [B.l - 3, low], [B.l + 4, low], [B.l - 2, low]]);
ck("and the same from the other side", log === `+${B.k} -${B.k}`, log);
log = await run("slide", [[A.l + (A.r - A.l) / 2, low], [B.l + (B.r - B.l) / 2, low], [C.l + (C.r - C.l) / 2, low], [D.l + (D.r - D.l) / 2, low]]);
ck("a slide across four keys strikes each, in order", log === `+${A.k} -${A.k} +${B.k} -${B.k} +${C.k} -${C.k} +${D.k} -${D.k}`, log);
log = await run("slide2", [[A.r - 6, low], [A.r + 2, low], [B.l + (B.r - B.l) * 0.4, low]]);
ck("a slide that begins on an edge and goes on into the next key strikes both", log === `+${A.k} -${A.k} +${B.k}` + ` -${B.k}`, log);

const bk = black.find((q) => q.l > A.l && q.r < D.r);
const cx = bk.l + (bk.r - bk.l) * 0.35;            /* (not on the line between two white keys: the white key under it is the left one) */
const wk = white.find((q) => q.l <= cx && q.r >= cx);
log = await run("vertical", [[cx, bk.b + 5], [cx, bk.b - 2], [cx, bk.b + 3], [cx, bk.b - 3]]);
ck("a finger that wobbles across the foot of a black key strikes the white key under it only", log === `+${wk.k} -${wk.k}`, log);
log = await run("vertical2", [[cx, bk.b + 5], [cx, bk.b - 4], [cx, bk.t + (bk.b - bk.t) * 0.5]]);
ck("and one that goes well up into the black key strikes it too", log === `+${wk.k} -${wk.k} +${bk.k} -${bk.k}`, log);
log = await run("blackfoot", [[cx, bk.b - 12], [cx, bk.b + 2], [cx, bk.b - 3], [cx, bk.b + 3]]);
ck("a finger on a black key that wobbles over its foot strikes the black key only", log === `+${bk.k} -${bk.k}`, log);
log = await run("press", [[bk.l + (bk.r - bk.l) / 2, bk.t + 20]]);
ck("a plain press on a black key strikes it", log === `+${bk.k} -${bk.k}`, log);
log = await run("press2", [[A.l + 10, low]]);
ck("a plain press on a white key strikes it", log === `+${A.k} -${A.k}`, log);


/* ---- 3.11: the computer's keys by their place (an AZERTY keyboard), a click on the screen, the fit, the French words */
const keyEv = (type, code, key, mods = 0) => cdp("Input.dispatchKeyEvent", { type, code, key, modifiers: mods, windowsVirtualKeyCode: key.length === 1 ? key.toUpperCase().charCodeAt(0) : 0 });
const typeKeys = async (list, mods = 0) => {
  await evalJs("window.__log.length = 0; true");
  for (const [code, key] of list) { await keyEv("rawKeyDown", code, key, mods); await keyEv("keyUp", code, key, mods); }
  return evalJs("window.__log.join(' ')");
};
/* what a French keyboard prints at each place: the top row A Z E R T Y U I O P, the home row Q S D F G H J K L M */
const FR_TOP = [["KeyQ", "a"], ["KeyW", "z"], ["KeyE", "e"], ["KeyR", "r"], ["KeyT", "t"], ["KeyY", "y"], ["KeyU", "u"], ["KeyI", "i"], ["KeyO", "o"], ["KeyP", "p"]];
const FR_HOME = [["KeyA", "q"], ["KeyS", "s"], ["KeyD", "d"], ["KeyF", "f"], ["KeyG", "g"], ["KeyH", "h"], ["KeyJ", "j"], ["KeyK", "k"], ["KeyL", "l"], ["Semicolon", "m"]];
const seq = (keys) => keys.map((k) => `+${k} -${k}`).join(" ");
log = await typeKeys(FR_HOME);
ck("on a French keyboard Q S D F G H J K L M play the ten white keys from F3", log === seq([0, 2, 4, 6, 7, 9, 11, 12, 14, 16]), log);
log = await typeKeys(FR_TOP);
ck("and A Z E R T Y U I O P the black keys between them (none where a piano has none, and none to the left of the first)", log === seq([1, 3, 5, 8, 10, 13, 15]), log);
log = await typeKeys([["KeyA", "a"], ["KeyS", "s"]]);
ck("an English keyboard's A S play the same keys as a French Q S (the keys go by their place)", log === seq([0, 2]), log);
log = await typeKeys([["KeyA", "q"]], 8);
ck("Shift held: an octave higher (a French Q with Shift plays F4)", log === seq([12]), log);
log = await typeKeys([["KeyL", "l"], ["Semicolon", "m"]], 8);
ck("and what would go past the top key plays nothing", log === seq([26]), log);
log = await typeKeys([["KeyZ", "w"], ["Digit1", "&"], ["Comma", ";"], ["KeyA", "q"]]);
ck("the other places on the keyboard play nothing (the old rows are gone)", log === seq([0]), log);
let letters = await evalJs(`[...document.querySelectorAll("#fm1 .fm1-k")].filter((d) => d.querySelector("small")).map((d) => d.dataset.k + d.querySelector("small").textContent).join(" ")`);
ck("the strip's key letters follow the layout: a French keyboard shows Q for the first key and M for the last", /^0Q /.test(letters) && /16M/.test(letters) && /1Z/.test(letters) && !/ 17/.test(letters), letters);
await evalJs(`(async () => { window.fm2 = await window.mountFM1(document.getElementById("fm2"), { theme: "paper", sound: false, persist: false, keyboard: "off", layout: "qwerty" }); return true; })()`);
letters = await evalJs(`[...document.querySelectorAll("#fm2 .fm1-k")].filter((d) => d.querySelector("small")).map((d) => d.dataset.k + d.querySelector("small").textContent).join(" ")`);
ck("and an English one shows A for the first key and a semicolon for the last", /^0A /.test(letters) && /16;/.test(letters) && /1W/.test(letters), letters);
await evalJs("window.fm2.destroy(); document.getElementById('fm2').innerHTML = ''; true");

/* a click on the screen: nothing is drawn for it, the rows of the page take it */
const canvasRect = async () => evalJs(`(() => { const r = document.querySelector("#fm1 canvas").getBoundingClientRect(); return { l: r.left, t: r.top, w: r.width, h: r.height }; })()`);
const clickScreen = async (px, py, mods = 0, button = "left") => {
  const r = await canvasRect(), x = r.l + px * r.w / 240, y = r.t + py * r.h / 240;
  await cdp("Input.dispatchMouseEvent", { type: "mouseMoved", x, y, button: "none", buttons: 0, modifiers: mods });
  await cdp("Input.dispatchMouseEvent", { type: "mousePressed", x, y, button, buttons: button === "left" ? 1 : 2, clickCount: 1, modifiers: mods });
  await cdp("Input.dispatchMouseEvent", { type: "mouseReleased", x, y, button, buttons: 0, clickCount: 1, modifiers: mods });
  await new Promise((q) => setTimeout(q, 250));
};
const settle = async (ms = 500) => { await new Promise((q) => setTimeout(q, ms)); };
const shot = () => evalJs("window.fm1.screenshot().length + ':' + window.fm1.screenshot().slice(-60)");
await settle(2600);                                        /* (the start-up screen) */
await evalJs(`window.fm1.press("FX", 120); true`); await settle();
let rows = await evalJs("window.fm1.rows()");
ck("on the FX page the module can tell where its eight rows are, the first with the cursor", rows.length === 8 && rows[0].cur && rows.slice(1).every((q) => !q.cur), JSON.stringify(rows));
const mid = (q) => q.y + q.h / 2;
await clickScreen(120, mid(rows[3]));
rows = await evalJs("window.fm1.rows()");
ck("a click on the fourth row puts the cursor on it", rows.findIndex((q) => q.cur) === 3, JSON.stringify(rows));
const before = await shot();
await clickScreen(120, mid(rows[3]));
const after1 = await shot();
ck("a click on the row the cursor is on steps its value (the screen changes), without moving the cursor", after1 !== before && (await evalJs("window.fm1.rows()")).findIndex((q) => q.cur) === 3);
await clickScreen(120, mid(rows[3]), 8);
ck("with Shift it steps the value back (the screen is as it was)", (await shot()) === before);
await clickScreen(120, mid(rows[3]), 0);
await clickScreen(120, mid(rows[3]), 0);
ck("two clicks step it twice (the screen is neither)", (await shot()) !== before && (await shot()) !== after1);
await clickScreen(120, mid(rows[3]), 0, "right");
ck("and a right click steps it back once (the screen is as after the first click)", (await shot()) === after1);
await clickScreen(120, mid(rows[6]));
rows = await evalJs("window.fm1.rows()");
ck("a click on the seventh row moves the cursor by three", rows.findIndex((q) => q.cur) === 6, JSON.stringify(rows));
await clickScreen(120, 8);
ck("a click on the tab bar does nothing", (await evalJs("window.fm1.rows()")).findIndex((q) => q.cur) === 6);
const tapped = await evalJs(`window.fm1.tap(120, ${mid(rows[1])})`);
await settle(300);
ck("the module's tap() does the same for a program", tapped === true && (await evalJs("window.fm1.rows()")).findIndex((q) => q.cur) === 1);
await evalJs(`window.fm1.press("GLO", 120); true`); await settle();
await evalJs(`window.fm1.press("ARP", 120); true`); await settle();
let chips = await evalJs("window.fm1.chips()");
ck("on GLOBAL's personal settings the thirteen option chips can be clicked", chips.length === 13, JSON.stringify(chips));
const longChip = chips[12];                                     /* NOTICE: NORMAL, LONG */
ck("the last, LONG, is not on", longChip.on === false);
await clickScreen(longChip.x + longChip.w / 2, longChip.y + 8);
chips = await evalJs("window.fm1.chips()");
ck("a click on it puts it on and NORMAL off", chips[12].on === true && chips[11].on === false, JSON.stringify(chips.slice(11)));
await clickScreen(chips[11].x + 5, chips[11].y + 5);
ck("a click on NORMAL puts it back", (await evalJs("window.fm1.chips()"))[11].on === true);
await evalJs(`window.fm1.press("LFO", 900); true`); await settle(700);
await settle(600);
const h0 = await shot();
await clickScreen(200, 120);
const h1 = await shot();
await clickScreen(30, 120);
const h2 = await shot();
ck("on HELP the right of the screen turns to the next card and the left to the one before", h1 !== h0 && h2 === h0, `${h0.slice(0, 12)} ${h1.slice(0, 12)} ${h2.slice(0, 12)}`);

/* the fit: as large as the window allows, whole, with the room the page keeps for itself */
await evalJs(`(async () => { window.fm1.destroy(); document.getElementById("fm1").innerHTML = ""; document.getElementById("fm1").style.maxWidth = "none"; document.body.style.padding = "0";
  window.fm1 = await window.mountFM1(document.getElementById("fm1"), { theme: "paper", sound: false, persist: false, fit: "screen", chrome: 80 }); return true; })()`);
await cdp("Emulation.setDeviceMetricsOverride", { width: 1800, height: 700, deviceScaleFactor: 1, mobile: false });
await settle(300);
let box = await evalJs(`(() => { const r = document.querySelector("#fm1 .fm1-in").getBoundingClientRect(); return { w: r.width, h: r.height, t: r.top }; })()`);
ck("fit screen: in a wide, low window the panel is as tall as the window leaves room for, not wider than that allows", Math.abs(box.w - (700 - 80) * 96 / 62) < 2 && box.t + box.h <= 700 - 40, JSON.stringify(box));
await cdp("Emulation.setDeviceMetricsOverride", { width: 700, height: 1500, deviceScaleFactor: 1, mobile: false });
await settle(300);
box = await evalJs(`(() => { const r = document.querySelector("#fm1 .fm1-in").getBoundingClientRect(); return { w: r.width, h: r.height }; })()`);
ck("and in a narrow, tall one it is as wide as the window", Math.abs(box.w - 700) < 2, JSON.stringify(box));
await cdp("Emulation.setDeviceMetricsOverride", { width: 2600, height: 1500, deviceScaleFactor: 1, mobile: false });
await settle(300);
box = await evalJs(`(() => { const r = document.querySelector("#fm1 .fm1-in").getBoundingClientRect(); return { w: r.width }; })()`);
ck("and on a large screen it grows past 1100 px (the default would stop there)", box.w > 1100, JSON.stringify(box));

/* the French words */
const words = () => evalJs(`(() => { const q = (s) => document.querySelector("#fm1 " + s); return { canvas: q("canvas").getAttribute("aria-label"), hints: q(".fm1-bar button[aria-pressed]:nth-of-type(1)") && [...document.querySelectorAll("#fm1 .fm1-bar button")].map((b) => b.textContent).join("|"), key: q('.fm1-k[data-k="7"]').getAttribute("aria-label"), lang: q(".fm1").lang, opts: [...document.querySelectorAll("#fm1 .fm1-bar option")].map((o) => o.textContent).join("|") }; })()`);
let w = await words();
ck("in English the panel's words are English", w.canvas === "The FM-1's screen" && w.key === "C4" && w.lang === "en" && /Key letters/.test(w.hints) && /Look: auto\|Paper\|Graphite\|Night/.test(w.opts), JSON.stringify(w));
await evalJs(`window.fm1.setLang("fr"); true`);
w = await words();
ck("setLang('fr') puts them in French: the screen, the strip, the key names (Do4), the look list", w.canvas === "L'écran du FM-1" && w.key === "Do4" && w.lang === "fr" && /Lettres des touches/.test(w.hints) && /Réinitialiser/.test(w.hints) && /Aspect : auto\|Papier\|Graphite\|Nuit/.test(w.opts), JSON.stringify(w));
await evalJs(`window.fm1.setLang("xx"); true`);
ck("a language it does not have changes nothing", (await words()).lang === "fr");
await evalJs(`window.fm1.setLang("en"); true`);
ck("and back to English", (await words()).canvas === "The FM-1's screen");
const errs = await evalJs("(window.__errs || []).length");
ck("no console error on the way", errs === 0);

ws.close();
killAll();
await new Promise((r) => setTimeout(r, 800));                /* (Chrome is shutting down: its profile folder goes after it) */
for (const d of [prof, web]) { try { fs.rmSync(d, { recursive: true, force: true, maxRetries: 10, retryDelay: 300 }); } catch { /* a temp folder: the system clears it */ } }
console.log(`emu_keys_test: ${passed} passed, ${failed} failed`);
process.exit(failed ? 1 : 0);
