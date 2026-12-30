// SPDX-License-Identifier: GPL-3.0-only
// The emulator's on-screen keys (web/fm1emu.js), driven by a real mouse in a real (headless) Chrome: a tap that wobbles on the edge
// between two keys strikes one key, a slide that goes well into the next key strikes it. Needs Chrome or Chromium on the PATH (or CHROME set); skipped without it.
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
fs.writeFileSync(path.join(web, "index.html"), `<!doctype html><meta charset=utf-8><body style="margin:0;padding:24px;background:#fff"><div id=fm1 style="max-width:1000px"></div>
<script type=module>
import { mountFM1 } from "./fm1emu.js";
window.fm1 = await mountFM1(document.getElementById("fm1"), { theme: "paper", sound: false, persist: false });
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

ws.close();
killAll();
await new Promise((r) => setTimeout(r, 800));                /* (Chrome is shutting down: its profile folder goes after it) */
for (const d of [prof, web]) { try { fs.rmSync(d, { recursive: true, force: true, maxRetries: 10, retryDelay: 300 }); } catch { /* a temp folder: the system clears it */ } }
console.log(`emu_keys_test: ${passed} passed, ${failed} failed`);
process.exit(failed ? 1 : 0);
