// SPDX-License-Identifier: GPL-3.0-only
// web/fm1install.js against a simulated FM-1 on a fake Web MIDI (no browser, no hardware): the same cases as tests/install_test.py,
// and the package reading compared with tools/fm1_install.py. Run from the repo root:  node tests/web_install_test.mjs
// REAL_PACKAGE=path/to/dinghy-X.fwsc also reads a built package with both and compares them.
import * as W from "../web/fm1install.js";
import { execFileSync } from "node:child_process";
import { createHash } from "node:crypto";
import { existsSync, readFileSync, writeFileSync, mkdtempSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { join, dirname } from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = join(dirname(fileURLToPath(import.meta.url)), "..");
Object.assign(W.DELAY, { open: 0, start: 10, reply: 0, loader: 10, reboot: 10, retry: 20, poll: 50, hs: 100,
                         idle_check: 400, idle_write: 400, wait_loader: 2000, wait_reboot: 2000 });
let failed = 0;
const ok = (cond, what) => { console.log(`${what.padEnd(70)} ${cond ? "ok" : "FAIL"}`); if (!cond) failed++; };
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const eq = (a, b) => a.length === b.length && a.every((x, i) => x === b[i]);
const te = (s) => Uint8Array.from(s, (c) => c.charCodeAt(0));
const cat = (...a) => { const o = new Uint8Array(a.reduce((n, x) => n + x.length, 0)); let i = 0; for (const x of a) { o.set(x, i); i += x.length; } return o; };

import { FakeFM1, makePackage } from "./fake_fm1.mjs";

const CODES = async (p) => { try { await p; return "none"; } catch (e) { return e instanceof W.InstallError ? e.code : "other:" + e.message; } };
async function run(dev, raw, extra = {}) {
  const steps = [];
  const job = await W.prepare({ access: dev.access, bytes: raw, ...extra });
  const id = await job.install((s, v) => steps.push([s, v]));
  return { id, steps, job };
}

// ------------------------------------------------------------------- tests ---

function wire() {
  const data = Uint8Array.from({ length: 768 }, (_, i) => i & 0xFF);
  ok(eq(W.unpack7(W.pack7(data)).subarray(0, 768), data), "pack7 / unpack7 round trip");
  const pkt = W.response(0x12345, Uint8Array.of(1, 2, 3), 5);
  const u = W.unpack7(pkt.subarray(1, pkt.length - 1));
  let s = 0; for (let i = 6; i < 17; i++) s += u[i];
  ok(u[0] === 0 && u[1] === 0x59 && u[2] === 0x30 && (u[7] | (u[8] << 8) | (u[9] << 16)) === 0x12345 && eq(u.subarray(14, 17), [1, 2, 3]) && u[17] === (~s & 0xFF),
     "response: header, address, data, checksum");
  const high = W.response(0xF0000000, te("success\0"));
  const hu = W.unpack7(high.subarray(1, high.length - 1));
  ok(hu[10] === 0xF0 && hu[9] === 0 && hu[7] === 0, "response: an address over 2^31 is written as an unsigned number");
  const raw = makePackage("FM-1_906");
  ok(W.productOf(raw) === "FM-1_906" && W.logicalImage(raw).length === raw.length - 20, "productOf / logicalImage (synthetic)");
  const req = (() => { const b = [0, 0x59, 0x30, 0, 0, 0, 3, 0x34, 0x12, 0, 0, 0x00, 0x02, 0]; let t = 0; for (let i = 6; i < 14; i++) t += b[i]; b.push(~t & 0xFF); return cat(Uint8Array.of(0xF0), W.pack7(b), Uint8Array.of(0xF7)); })();
  const r = W.parseRequest(req);
  ok(r && r.fl === 3 && r.addr === 0x1234 && r.n === 512, "parseRequest: flags, address, length");
  const bad = Uint8Array.from(req); bad[11] ^= 0x01;
  ok(W.parseRequest(bad) === null, "parseRequest: a bad checksum is refused");
  const id = W.parseIdentity(cat(Uint8Array.of(0xF0), W.pack7(cat(Uint8Array.of(0, 0x59, 0x11, 0, 0, 0), te("STARRYKEY-37 PLAY_016"), new Uint8Array(7))), Uint8Array.of(0xF7)));
  ok(id && id.text === "STARRYKEY-37 PLAY_016" && id.model === "STARRYKEY-37 PLAY" && id.version === 16, "identity: 21 characters, the text ends at the NUL");
}

async function installs() {
  const raw = makePackage(), image = W.logicalImage(raw);
  let dev = new FakeFM1(image);
  let r = await run(dev, raw);
  ok(r.id === "FM-1_900" && dev.bad === 0 && dev.upgrades === 2 && dev.served === 11 && r.steps.some(([s, v]) => s === "write" && v === 100) && r.steps.at(-1)[0] === "done",
     `install: running -> loader -> Felucca (${dev.served} reads, steps ${[...new Set(r.steps.map((s) => s[0]))].join(" ")})`);
  const writes = r.steps.filter(([s]) => s === "write").map(([, v]) => v);
  ok(writes[0] === 0 && writes.every((v, i) => i === 0 || v >= writes[i - 1]) && writes.at(-1) === 100, "progress: the write goes up from 0 to 100, never back");
  dev = new FakeFM1(image, { identity: "FM-1_901", name: "Clipper" });
  r = await run(dev, raw);
  ok(r.id === "FM-1_900" && dev.bad === 0, "install: an FM-1 under another firmware (port 'Clipper') -> found, installed");
  dev = new FakeFM1(image, { identity: "ota-FM-1_900", name: "Felucca Update" });
  r = await run(dev, raw);
  ok(r.id === "FM-1_900" && dev.upgrades === 1 && dev.bad === 0, "install: device already in update mode -> finishes the write");
  dev = new FakeFM1(image, { chunk: 5 });
  r = await run(dev, raw);
  ok(r.id === "FM-1_900" && dev.bad === 0, "install: SysEx arriving in pieces of 5 bytes -> put together");
  dev = new FakeFM1(image);
  const job = await W.prepare({ access: dev.access, bytes: raw });
  ok(job.device.identity === "FM-1_015" && job.product === "FM-1_900" && job.device.loader === false, "prepare: the device and the product, before anything is written");
  job.close();
  await sleep(30);
  ok(dev.upgrades === 0, "cancel after prepare: nothing sent but the handshake");
  dev = new FakeFM1(image, { identity: "FM-1_905", name: "Felucca" });
  const d = await W.detect({ access: dev.access });
  ok(d.identity === "FM-1_905" && d.loader === false && dev.upgrades === 0, "detect: identity of the connected FM-1, nothing written");
  dev = new FakeFM1(image, { identity: "ota-FM-1_900", name: "Felucca Update" });
  ok((await W.detect({ access: dev.access })).loader === true, "detect: device in update mode");
  dev = new FakeFM1(image);
  const i2 = await W.install({ access: dev.access, bytes: raw, onStep() {} });
  ok(i2 === "FM-1_900", "install(): one call does it all");
}

async function errors() {
  const raw = makePackage(), image = W.logicalImage(raw);
  let dev = new FakeFM1(image, { name: "IAC Driver Bus 1" });
  let e;
  try { await W.prepare({ access: dev.access, bytes: raw }); } catch (x) { e = x; }
  ok(e && e.code === "notfound" && e.exit === 3 && e.inputs.includes("IAC Driver Bus 1"), "no FM-1 port -> notfound (exit 3), lists the MIDI inputs");
  dev = new FakeFM1(image);
  ok((await CODES(W.prepare({ access: dev.access, bytes: raw, port: "nothing" }))) === "notfound" && dev.upgrades === 0, "a port filter that matches nothing -> notfound");
  dev = new FakeFM1(image, { name: "My Interface" });
  ok((await W.detect({ access: dev.access, port: "my int" })).identity === "FM-1_015", "a port filter picks a port the default match skips");

  let t0 = Date.now();
  dev = new FakeFM1(image, { unplugAfter: 2 });
  let c = await CODES(run(dev, raw));
  ok(c === "lost" && Date.now() - t0 < 3000, "unplugged in step 1 -> lost, nothing written");
  t0 = Date.now();
  dev = new FakeFM1(image, { identity: "ota-FM-1_900", name: "Felucca Update", unplugAfter: 3 });
  c = await CODES(run(dev, raw));
  ok(c === "lost" && Date.now() - t0 < 3000, "unplugged during the write -> lost at once");
  dev = new FakeFM1(image, { identity: "ota-FM-1_900", name: "Felucca Update", stallAfter: 3 });
  c = await CODES(run(dev, raw));
  ok(c === "stopped", "loader stops answering -> stopped after the idle time");
  dev = new FakeFM1(image, { identity: "ota-FM-1_900", name: "Felucca Update", badAddr: image.length });
  c = await CODES(run(dev, raw));
  ok(c === "badreq", "a read past the package -> badreq");
  dev = new FakeFM1(image, { afterWrite: "FM-1_015" });
  let m;
  try { await run(dev, raw); } catch (x) { m = x; }
  ok(m && m.code === "mismatch" && m.exit === 6 && /FM-1_015/.test(m.message), "another identity after the restart -> mismatch (exit 6)");
  dev = new FakeFM1(image, { identity: "XY-9_001", name: "usb-midi" });
  ok((await CODES(run(dev, raw))) === "model" && dev.upgrades === 0, "another model -> model, nothing sent");
  dev = new FakeFM1(image, { identity: "ota-FM-1_015", name: "FM-1 Update" });
  ok((await CODES(run(dev, raw))) === "foreign" && dev.upgrades === 0, "another firmware's update loader -> foreign, nothing sent");
  dev = new FakeFM1(image, { noLoader: true });
  ok((await CODES(run(dev, raw))) === "noloader", "no loader after step 1 -> noloader");

  const plain = makePackage("FM-1_900", { marker: false });
  dev = new FakeFM1(image);
  ok((await CODES(W.prepare({ access: dev.access, bytes: plain }))) === "badpkg" && dev.sent.length === 0, "package without the loader marker -> badpkg, no MIDI");
  dev = new FakeFM1(W.logicalImage(plain));
  { const r = await run(dev, plain, { force: true }); ok(r.id === "FM-1_900" && dev.bad === 0, "... installs with force"); }
  dev = new FakeFM1(image);
  ok((await CODES(W.prepare({ access: dev.access, bytes: makePackage("FM-1_900", { damage: true }) }))) === "badpkg" && dev.sent.length === 0, "damaged package (a file's CRC) -> badpkg, no MIDI");
  ok((await CODES(W.prepare({ access: dev.access, bytes: new Uint8Array(100) }))) === "badpkg", "not a package -> badpkg");
  dev = new FakeFM1(image);
  const job = await W.prepare({ access: dev.access, bytes: raw });
  await job.install(() => {});
  ok((await CODES(job.install(() => {}))) === "usage", "an install runs once");
}

async function smk() {
  ok(W.sameKeyboard("SMK-37 Elite_016", "SMK-37 Pro_900") && W.sameKeyboard("ota-MKE-P37_900", "SMK-37 Elite_900") && W.sameKeyboard("FM-1_015", "FM-1_900")
     && !W.sameKeyboard("FM-1_015", "SMK-37 Pro_900") && !W.sameKeyboard("XY-9_001", "SMK-37 Pro_900"), "models: the SMK family is one keyboard, the FM-1 another");
  const raw36 = makePackage("SMK-37 Pro_900", { blocks: 36, size: 0x3000 });
  const d36 = W.deinterleave(raw36);
  ok(d36.blocks === 36 && !W.packageDamage(d36.image) && W.productOf(raw36) === "SMK-37 Pro_900", "36 blocks (synthetic): detected, logical image valid");
  ok(W.packageDamage(W.logicalImage(raw36)) !== null, "... a fixed 20-block deinterleave of it fails the CRCs");
  let seed;
  for (seed = 1; seed < 256; seed++) if (makePackage("FM-1_900", { seed })[20 * 0x30 + 0x2F] === 0x7D) break;
  const rawS = makePackage("FM-1_900", { seed });
  ok(W.deinterleave(rawS).blocks === 20 && !W.packageDamage(W.deinterleave(rawS).image), `20 blocks with a 0x7D data byte at the 21st marker (seed ${seed}): falls back to 20`);
  const fm1 = makePackage("FM-1_900");
  const smkImage = W.logicalImage(makePackage("SMK-37 Pro_900"));
  let dev = new FakeFM1(smkImage, { identity: "SMK-37 Pro_016", name: "SMK-37 Pro Midi", afterWrite: "SMK-37 Pro_900", loader: ["ota-SMK-37 Pro_900", "Felucca Update"] });
  let r = await run(dev, makePackage("SMK-37 Pro_900"));
  ok(r.id === "SMK-37 Pro_900" && dev.bad === 0 && dev.upgrades === 2, "install on an SMK-37 Pro: running -> loader -> SMK-37 Pro_900");
  dev = new FakeFM1(smkImage, { identity: "SMK-37 Pro_016", name: "SMK-37 Pro Midi" });
  ok((await CODES(run(dev, fm1))) === "model" && dev.upgrades === 0, "FM-1 package on an SMK-37 Pro -> model, nothing sent");
  dev = new FakeFM1(smkImage, { identity: "FM-1_015", name: "FM-1" });
  ok((await CODES(run(dev, makePackage("SMK-37 Pro_900")))) === "model" && dev.upgrades === 0, "SMK package on an FM-1 -> model, nothing sent");
}

async function download() {
  const raw = makePackage();
  const sum = createHash("sha256").update(raw).digest("hex");
  ok((await W.sha256(raw)) === sum, "sha256 equals node's");
  const real = globalThis.fetch;
  try {
    globalThis.fetch = async (u) => (u.endsWith("/ok") ? { ok: true, status: 200, arrayBuffer: async () => raw.buffer.slice(raw.byteOffset, raw.byteOffset + raw.length) }
                                   : u.endsWith("/bad") ? { ok: true, status: 200, arrayBuffer: async () => new Uint8Array([...raw.slice(0, 100), 1]).buffer }
                                   : u.endsWith("/gone") ? { ok: false, status: 404 } : (() => { throw new Error("offline"); })());
    ok(eq(await W.fetchPackage("https://x/ok", { bytes: raw.length, sha256: sum }), raw), "fetchPackage: size and SHA-256 agree -> the bytes");
    ok((await CODES(W.fetchPackage("https://x/ok", { bytes: raw.length, sha256: "0".repeat(64) }))) === "badpkg", "fetchPackage: another SHA-256 -> badpkg");
    ok((await CODES(W.fetchPackage("https://x/bad", { bytes: raw.length }))) === "badpkg", "fetchPackage: another size -> badpkg");
    ok((await CODES(W.fetchPackage("https://x/gone"))) === "download", "fetchPackage: 404 -> download");
    ok((await CODES(W.fetchPackage("https://x/off"))) === "download", "fetchPackage: offline -> download");
    const dev = new FakeFM1(W.logicalImage(raw));
    const job = await W.prepare({ access: dev.access, url: "https://x/ok", expect: { sha256: sum } });
    ok(job.product === "FM-1_900" && (await job.install(() => {})) === "FM-1_900", "prepare({ url }): downloads, checks, installs");
    const file = { arrayBuffer: async () => raw.buffer.slice(raw.byteOffset, raw.byteOffset + raw.length) };
    const dev2 = new FakeFM1(W.logicalImage(raw));
    const j2 = await W.prepare({ access: dev2.access, file });
    ok(j2.product === "FM-1_900", "prepare({ file }): a file the visitor chose");
    j2.close();
  } finally { globalThis.fetch = real; }
}

async function browser() {
  const old = Object.getOwnPropertyDescriptor(globalThis, "navigator");
  try {
    Object.defineProperty(globalThis, "navigator", { value: {}, configurable: true });
    ok(W.supported() === false && (await CODES(W.connect())) === "unsupported", "no Web MIDI -> supported() false, connect() says unsupported");
    Object.defineProperty(globalThis, "navigator", { value: { requestMIDIAccess: async () => { throw new Error("denied"); } }, configurable: true });
    ok(W.supported() === true && (await CODES(W.connect())) === "denied", "permission refused -> denied");
    let asked = null;
    Object.defineProperty(globalThis, "navigator", { value: { requestMIDIAccess: async (o) => { asked = o; return { inputs: new Map(), outputs: new Map() }; } }, configurable: true });
    await W.connect();
    ok(asked && asked.sysex === true, "connect asks for MIDI with SysEx");
  } finally {
    if (old) Object.defineProperty(globalThis, "navigator", old); else delete globalThis.navigator;
  }
}

// the same package read by tools/fm1_install.py and by this module: product, logical image and damage
function against_python(files) {
  const py = "import sys, json, hashlib\nsys.path.insert(0, %r)\nimport fm1_install as I\nout = []\nfor f in sys.argv[1:]:\n raw = open(f, 'rb').read()\n"
           + " try:\n  img, n = I.deinterleave(raw)\n  out.append([I.product_of(raw), hashlib.sha256(img).hexdigest(), n, I.package_damage(img)])\n except Exception as e:\n  out.append(['error', str(e)])\nprint(json.dumps(out))";
  let out;
  try { out = JSON.parse(execFileSync("python3", ["-c", py.replace("%r", JSON.stringify(join(ROOT, "tools"))), ...files], { encoding: "utf8" })); }
  catch (e) { console.log("python parity: skipped (python3 not available)"); return; }
  files.forEach((f, i) => {
    const raw = new Uint8Array(readFileSync(f));
    let mine;
    try { const d = W.deinterleave(raw); mine = [W.productOf(raw), createHash("sha256").update(d.image).digest("hex"), d.blocks, W.packageDamage(d.image)]; } catch (e) { mine = ["error"]; }
    ok(mine[0] === out[i][0] && (mine[0] === "error" || (mine[1] === out[i][1] && mine[2] === out[i][2] && mine[3] === out[i][3])),
       `parity with fm1_install.py: ${f.split("/").pop()} (${mine[0]}, ${mine[2] || "?"} blocks, ${mine[3] || "intact"})`);
  });
}

// the page of one release (web/fm1install.html through tools/make_web_installer.py), its script run against a stub page and the simulated FM-1
async function page() {
  const dir = mkdtempSync(join(tmpdir(), "fm1-webpage-"));
  try {
    const raw = makePackage("FM-1_949"), name = "dinghy-9.9.9.fwsc";
    writeFileSync(join(dir, name), raw);
    execFileSync("python3", [join(ROOT, "tools", "make_web_installer.py"), "--package", join(dir, name), "--version", "9.9.9", "--out", join(dir, "out"),
                             "--base", "https://example.invalid/base", "--source", "https://example.invalid/src"], { encoding: "utf8" });
    const html = readFileSync(join(dir, "out", "fm1-install-9.9.9.html"), "utf8");
    const mod = readFileSync(join(dir, "out", "fm1install-9.9.9.js"), "utf8");
    ok(!/\{\{[A-Z0-9]+\}\}/.test(html), "the page has no placeholder left");
    ok(/FM-1_949/.test(html) && html.includes(createHash("sha256").update(raw).digest("hex")), "it names the product and the package's SHA-256");
    ok(/export const PACKAGE = \{/.test(mod) && mod.includes("https://example.invalid/base/" + name), "the module file carries the package's name, hash and address");
    const scripts = [...html.matchAll(/<script([^>]*)>([\s\S]*?)<\/script>/g)];
    const code = scripts.find((s) => /type="module"/.test(s[1]))[2];
    ok(scripts.some((s) => /id="pkgdata"/.test(s[1])), "the package is in the page");
    const ids = [...html.matchAll(/\bid="([a-z]+)"/g)].map((m) => m[1]);
    const mk = (id) => ({ id, hidden: false, textContent: id === "pkgdata" ? scripts.find((s) => /id="pkgdata"/.test(s[1]))[2] : "", value: 0, disabled: false, onclick: null, onchange: null, files: [] });
    const els = Object.fromEntries(ids.map((i) => [i, mk(i)]));
    const listeners = {};
    const old = { document: Object.getOwnPropertyDescriptor(globalThis, "document"), window: Object.getOwnPropertyDescriptor(globalThis, "window"), navigator: Object.getOwnPropertyDescriptor(globalThis, "navigator") };
    const shown = () => ["nosupport", "find", "ready", "run", "done", "error"].filter((s) => !els[s].hidden);
    const load = async (access, tag) => {
      Object.defineProperty(globalThis, "document", { value: { getElementById: (i) => els[i] }, configurable: true });
      Object.defineProperty(globalThis, "window", { value: { addEventListener: (k, f) => { listeners[k] = f; } }, configurable: true });
      Object.defineProperty(globalThis, "navigator", { value: access ? { requestMIDIAccess: async () => access } : {}, configurable: true });
      const f = join(dir, `page-${tag}.mjs`);
      writeFileSync(f, code);
      await import(f + "?" + tag);
    };
    try {
      await load(null, "nomidi");
      ok(shown().join() === "nosupport", "a browser without Web MIDI sees only the way to a supported browser");
      const dev = new FakeFM1(W.logicalImage(raw), { identity: "FM-1_015", afterWrite: "FM-1_949" });
      for (const el of Object.values(els)) el.hidden = false;
      await load(dev.access, "ok");
      ok(shown().join() === "find", "with Web MIDI the page opens on Find my FM-1");
      const marks = () => ["stepfind", "stepready", "steprun", "stepdone"].map((i) => els[i].className || "-").join(",");
      ok(els.steps.hidden === false && marks() === "now,-,-,-" && els.stepfind.ariaCurrent === "step", "the four steps open on 1 Connect, marked as the current step");
      await els.findbtn.onclick();
      ok(els.findbtn.textContent === "Find my FM-1" && els.findbtn.disabled === false, "the Find button is itself again after the search");
      ok(marks() === "done,now,-,-", "Found: step 1 is ticked and step 2 is the current one");
      ok(shown().join() === "ready" && /FM-1_015/.test(els.device.textContent) && els.product.textContent === "FM-1_949", "Find: the FM-1 and the product are shown, and the install button is offered");
      const seen = [], lists = [];
      const watch = setInterval(() => { seen.push(els.stage.textContent + "|" + els.bar.value); lists.push(["lcheck", "lloader", "lwrite", "lreboot"].map((i) => els[i].className || "-").join(",")); }, 5);
      await els.installbtn.onclick();
      clearInterval(watch);
      ok(shown().join() === "done" && /FM-1_949/.test(els.doneline.textContent) && els.bar.value === 100, "Install: it ends on Done and says which firmware runs");
      ok(seen.some((s) => /Checking the package/.test(s)) && seen.some((s) => /Writing \d+%/.test(s)), "the stages and the percent were shown on the way");
      ok(marks() === "done,done,done,done" && els.stepdone.ariaCurrent === null, "Done: all four steps are ticked");
      ok(lists.some((s) => /^done,done,now,-$/.test(s)) && els.lcheck.className === "done" && els.lreboot.className === "done", "the list under the bar followed the stages and ended all done");
      ok(dev.bad === 0 && dev.upgrades >= 1, "the simulated FM-1 got every byte right");
      ok(typeof listeners.beforeunload === "function", "a tab that is closed during the write is warned");
      const ev = { prevented: false, preventDefault() { this.prevented = true; } };
      listeners.beforeunload(ev);
      ok(!ev.prevented, "and not once it is done");
      // an error screen: the cable pulled in the middle of the check
      const dev2 = new FakeFM1(W.logicalImage(raw), { identity: "FM-1_015", afterWrite: "FM-1_949", unplugAfter: 2 });
      for (const el of Object.values(els)) el.hidden = false;
      await load(dev2.access, "lost");
      await els.findbtn.onclick();
      await els.installbtn.onclick();
      ok(shown().join() === "error" && els.errtext.textContent.length > 5 && els.errhelp.textContent.length > 5, "a cable pulled in the middle: the error screen says what happened and what to do");
      ok(marks() === "done,done,bad,-" && els.steprun.ariaCurrent === null, "and the step where it failed is marked, the ones before it ticked");
      els.retrybtn.onclick();
      ok(shown().join() === "find", "Try again goes back to Find");
      // a wrong model
      const dev3 = new FakeFM1(W.logicalImage(raw), { identity: "SMK-37 Pro_016", name: "SMK-37 Pro Midi" });
      for (const el of Object.values(els)) el.hidden = false;
      await load(dev3.access, "model");
      await els.findbtn.onclick();
      ok(shown().join() === "error" && /Nothing was written/.test(els.errhelp.textContent) && dev3.upgrades === 0, "another model: refused, nothing written");
      ok(!/[\u2013\u2014]/.test(html), "no long dash is in the page");
      ok(/docs\/USER-GUIDE\.md/.test(html) && /id="wayback"/.test(html), "the page links the user guide and always shows the way back");
    } finally {
      for (const k of ["document", "window", "navigator"]) { if (old[k]) Object.defineProperty(globalThis, k, old[k]); else delete globalThis[k]; }
    }
  } finally { rmSync(dir, { recursive: true, force: true }); }
}

wire();
await installs();
await errors();
await smk();
await download();
await browser();
await page();
const dir = mkdtempSync(join(tmpdir(), "fm1-webinstall-"));
const files = [];
for (const [name, raw] of [["fm1.fwsc", makePackage()], ["smk36.fwsc", makePackage("SMK-37 Pro_900", { blocks: 36, size: 0x3000 })],
                           ["damaged.fwsc", makePackage("FM-1_900", { damage: true })], ["starry.fwsc", makePackage("STARRYKEY-37 PLAY_016", { blocks: 36, size: 0x3000 })]]) {
  writeFileSync(join(dir, name), raw);
  files.push(join(dir, name));
}
if (process.env.REAL_PACKAGE && existsSync(process.env.REAL_PACKAGE)) files.push(process.env.REAL_PACKAGE);
against_python(files);
if (process.env.REAL_PACKAGE && existsSync(process.env.REAL_PACKAGE)) {
  const raw = new Uint8Array(readFileSync(process.env.REAL_PACKAGE));
  const { product, image } = W.loadPackage(raw);
  const dev = new FakeFM1(image, { identity: "FM-1_015", afterWrite: product });
  const r = await run(dev, raw);
  ok(product.startsWith("FM-1_") && dev.bad === 0 && r.id === product, `the real package ${process.env.REAL_PACKAGE.split("/").pop()}: installs on the simulated FM-1 (${dev.served} reads, no wrong byte)`);
}
rmSync(dir, { recursive: true, force: true });
console.log(failed ? `WEB INSTALL TESTS FAILED (${failed})` : "web install tests passed");
process.exit(failed ? 1 : 0);
