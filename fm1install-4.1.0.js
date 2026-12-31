// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
//
// Install a Felucca package (.fwsc) on an FM-1 from a web page, over Web MIDI (Chrome or Edge, on a computer).
// Nothing to install first: no Python, no driver, no terminal. One ES module, no dependency.
//
// It is the same update as tools/fm1_install.py (read that file for the protocol): step 1, the running firmware reads parts
// of the package and starts the update loader; step 2, the loader reads the whole package and writes it. In both steps the
// device asks (SysEx read requests on the logical image) and this module answers. Then the FM-1 restarts and the installed
// identity is checked. A package is checked here (header, file list, each file's CRC) before anything is sent.
//
//   import { supported, connect, prepare, PACKAGE } from "./fm1install-4.1.0.js";
//   const access = await connect();                          // the browser asks once for MIDI with SysEx
//   const job = await prepare({ access });                   // the package of this release (or { bytes } / { file } / { url })
//   job.device                                               // { identity: "FM-1_015", port: "FM-1", loader: false }
//   job.product                                              // "FM-1_907": what will be installed
//   await job.install((step, value) => { ... });             // "start" "check" (reads) "loader" "write" (percent) "reboot" "done"
//   job.close();                                             // when the page gives up before install()
//
// Every failure is an InstallError with .code ("unsupported" "denied" "badpkg" "notfound" "model" "foreign" "lost" "stopped"
// "badreq" "noloader" "noreturn" "mismatch" "download") and .exit (the same numbers as fm1_install.py's exit codes).
// While it writes, the tab must stay open and the FM-1 plugged in; a tab in the background is slowed down by the browser.

export const PACKAGE = {
  "name": "dinghy-4.1.0.fwsc",
  "version": "4.1.0",
  "product": "FM-1_949",
  "bytes": 612256,
  "sha256": "4c76a3d8036f8522219c2fc1736a6f24365519a5d00fa380c65c15b853c026ae",
  "url": "https://cdn.jsdelivr.net/gh/nattanpp/set-maker-firmware@emulator/dinghy-4.1.0.fwsc"
};

const HS_QUERY = Uint8Array.of(0xF0, 0x00, 0x32, 0x45, 0x00, 0x00, 0x00, 0x40, 0x7F, 0xF7);
const UPGRADE = Uint8Array.of(0xF0, 0x22, 0x24, 0x35, 0x7F, 0xF7);
const FINISH_CHECK = 0xE0000000, FINISH_WRITE = 0xF0000000;
const MAXDATA = 512;
const BLOCKS = 20, BLK = 0x30, KEEP = 0x2F, MAX_BLOCKS = 64;
const LOADER_MARK = "FELUCCA-LOADER-1";
const PORT_RE = /fm-1|smk|elite|mke-p37|starry|felucca|sloop|clipper|melodee|fomni|x0x|makkuro|maku|rainbow|snoop|vector|vox|ota|composite|sinco|usb-midi/i;
const OWN_LOADER_RE = /^ota-(FM-1|SMK-37 Pro|SMK-37 Elite|MKE-P37)_9\d\d$/i;
const SMK_FAMILY = /^(SMK-37[ +].*|MKE-P37|STARRYKEY-37.*)$/i;

// milliseconds; the tests shorten them
export const DELAY = { open: 300, start: 2000, reply: 10, loader: 3000, reboot: 3000, retry: 1000, poll: 1000, hs: 1000,
                       idle_check: 8000, idle_write: 180000, wait_loader: 30000, wait_reboot: 40000 };

export const EXIT = { usage: 2, badpkg: 2, notfound: 3, model: 6, lost: 4, stopped: 4, badreq: 4, noloader: 5, noreturn: 5,
                      mismatch: 6, foreign: 6, unsupported: 2, denied: 3, download: 2 };

export class InstallError extends Error {
  constructor(code, msg) {
    super(msg);
    this.name = "InstallError";
    this.code = code;
    this.exit = EXIT[code] || 1;
  }
}

const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const now = () => (typeof performance !== "undefined" ? performance.now() : Date.now());

// ------------------------------------------------------------ wire format ---

export function pack7(data) {
  const out = [];
  let acc = 0, nb = 0;
  for (const b of data) {
    acc |= b << nb;
    nb += 8;
    while (nb >= 7) { out.push(acc & 0x7F); acc >>>= 7; nb -= 7; }
  }
  if (nb) out.push(acc & 0x7F);
  return Uint8Array.from(out);
}

export function unpack7(s) {
  const out = [];
  let acc = 0, nb = 0;
  for (const b of s) {
    acc |= (b & 0x7F) << nb;
    nb += 7;
    while (nb >= 8) { out.push(acc & 0xFF); acc >>>= 8; nb -= 8; }
  }
  return Uint8Array.from(out);
}

const le32 = (a, i) => ((a[i] | (a[i + 1] << 8) | (a[i + 2] << 16) | (a[i + 3] << 24)) >>> 0);
const sumFrom = (a, from) => { let s = 0; for (let i = from; i < a.length; i++) s += a[i]; return s; };

export function response(addr, data, fl = 0) {
  const n = data.length;
  const body = [0x00, 0x59, 0x30, (n + 8) & 0xFF, ((n + 8) >> 8) & 0xFF, 0, fl,
                addr & 0xFF, (addr >>> 8) & 0xFF, (addr >>> 16) & 0xFF, (addr >>> 24) & 0xFF, n & 0xFF, (n >> 8) & 0xFF, 0];
  for (let i = 0; i < n; i++) body.push(data[i]);
  body.push(~sumFrom(body, 6) & 0xFF);
  const p = pack7(body), out = new Uint8Array(p.length + 2);
  out[0] = 0xF0; out.set(p, 1); out[out.length - 1] = 0xF7;
  return out;
}

// -> { fl, addr, n } or null
export function parseRequest(pkt) {
  if (pkt.length < 2 || pkt[0] !== 0xF0 || pkt[pkt.length - 1] !== 0xF7) return null;
  const u = unpack7(pkt.subarray(1, pkt.length - 1));
  if (u.length !== 15 || u[0] !== 0x00 || u[1] !== 0x59 || u[2] !== 0x30) return null;
  let s = 0;
  for (let i = 6; i < 14; i++) s += u[i];
  if ((~s & 0xFF) !== u[14]) return null;
  return { fl: u[6], addr: le32(u, 7), n: u[11] | (u[12] << 8) | (u[13] << 16) };
}

export function parseIdentity(pkt) {
  if (pkt.length < 2 || pkt[0] !== 0xF0 || pkt[pkt.length - 1] !== 0xF7) return null;
  const d = unpack7(pkt.subarray(1, pkt.length - 1));
  if (d.length !== 34 || d[0] !== 0x00 || d[1] !== 0x59 || d[2] !== 0x11) return null;
  let e = 6;
  while (e < 33 && d[e] !== 0) e++;
  let text = "";
  for (let i = 6; i < e; i++) text += String.fromCharCode(d[i]);
  const m = /^([^_]+)_(\d+)$/.exec(text);
  return m ? { text, model: m[1], version: Number(m[2]), loader: m[1].toLowerCase().startsWith("ota-") } : null;
}

// --------------------------------------------------------------- package ---

const idChar = (m, i) => { const c = (m - i - 1) & 0xFF; return c >= 0x20 && c < 0x7F; };

// the identity blocks: 20, or more when the identity is longer (see fm1_install.py)
function identityBlocks(raw) {
  const marker = (k) => ((k + 1) * BLK <= raw.length ? raw[k * BLK + KEEP] : null);
  let n = BLOCKS, m;
  while (n < MAX_BLOCKS && (m = marker(n)) !== null && m !== 0x7D && idChar(m, n)) n++;
  return n > BLOCKS && marker(n) === 0x7D ? n : BLOCKS;
}

export function productOf(raw) {
  if (raw.length < BLOCKS * BLK) throw new InstallError("badpkg", "This is not an FM-1 package (the file is too short).");
  const ib = identityBlocks(raw);
  const n = ib === BLOCKS ? BLOCKS : Math.min(ib, deinterleave(raw).blocks);
  let s = "";
  for (let i = 0; i < n; i++) {
    const m = raw[i * BLK + KEEP];
    if (m !== 0x7D) s += String.fromCharCode((m - i - 1) & 0xFF);
  }
  return s;
}

function blockCount(raw) {
  let n = identityBlocks(raw);
  while (n < MAX_BLOCKS && (n + 1) * BLK <= raw.length && raw[n * BLK + KEEP] === 0x7D) n++;
  return n;
}

export function logicalImage(raw, blocks = BLOCKS) {
  const out = new Uint8Array(raw.length - blocks);
  for (let i = 0; i < blocks; i++) out.set(raw.subarray(i * BLK, i * BLK + KEEP), i * KEEP);
  out.set(raw.subarray(blocks * BLK), blocks * KEEP);
  return out;
}

// -> { image, blocks }: the detected block count when the files' CRCs agree, else 20
export function deinterleave(raw) {
  const n = blockCount(raw);
  const image = logicalImage(raw, n);
  if (n !== BLOCKS && packageDamage(image)) {
    const alt = logicalImage(raw, BLOCKS);
    if (!packageDamage(alt)) return { image: alt, blocks: BLOCKS };
  }
  return { image, blocks: n };
}

const modelOf = (text) => text.split("_")[0].replace(/^ota-/i, "");

// the SMK-37 Pro, Elite, MKE-P37 and Starrykey 37 Play are one keyboard under several names; never an FM-1 and an SMK
export function sameKeyboard(a, b) {
  const ma = modelOf(a), mb = modelOf(b);
  return ma === mb || (SMK_FAMILY.test(ma) && SMK_FAMILY.test(mb));
}

// CRC-16/XMODEM, as the package and the device use
export function crc16(data, crc = 0) {
  for (let i = 0; i < data.length; i++) {
    crc ^= data[i] << 8;
    for (let k = 0; k < 8; k++) crc = crc & 0x8000 ? ((crc << 1) ^ 0x1021) & 0xFFFF : (crc << 1) & 0xFFFF;
  }
  return crc;
}

// the JieLi stream cipher (its own inverse)
export function dec(b) {
  const out = Uint8Array.from(b);
  let key = 0xFFFF;
  for (let i = 0; i < out.length; i++) {
    out[i] ^= key & 0xFF;
    key = ((key << 1) ^ (key & 0x8000 ? 0x1021 : 0)) & 0xFFFF;
  }
  return out;
}

const u16 = (a, i) => a[i] | (a[i + 1] << 8);

// what is wrong with the update image (header, file list, each file's CRC), or null
export function packageDamage(image) {
  if (image.length < 0x40) return "too short";
  const hdr = dec(image.subarray(0, 0x40));
  if (crc16(hdr.subarray(2, 0x40)) !== u16(hdr, 0)) return "header CRC";
  const count = u16(hdr, 8);
  if (count < 1 || count > 8 || image.length < 0x40 + 0x50 * count) return "file list";
  const lst = image.subarray(0x40, 0x40 + 0x50 * count);
  if (crc16(lst) !== u16(hdr, 2)) return "file list CRC";
  for (let i = 0; i < count; i++) {
    const e = dec(lst.subarray(i * 0x50, (i + 1) * 0x50));
    const dcrc = u16(e, 4), off = le32(e, 8), size = le32(e, 12);
    let nameEnd = 0x40;
    while (nameEnd < 0x50 && e[nameEnd] !== 0) nameEnd++;
    let name = "";
    for (let k = 0x40; k < nameEnd; k++) name += String.fromCharCode(e[k]);
    if (off + size > image.length) return `${name}: cut short`;
    const typ = u16(e, 0);
    // flash.bin (0) and ota.bin (100) carry the CRC of their bytes as served; the other entries are checked for their bounds only
    if ((typ === 0 || typ === 100) && crc16(image.subarray(off, off + size)) !== dcrc) return `${name}: CRC`;
  }
  return null;
}

function hasMark(raw) {
  const m = Uint8Array.from(LOADER_MARK, (c) => c.charCodeAt(0));
  outer: for (let i = raw.indexOf(m[0]); i >= 0 && i + m.length <= raw.length; i = raw.indexOf(m[0], i + 1)) {
    for (let k = 1; k < m.length; k++) if (raw[i + k] !== m[k]) continue outer;
    return true;
  }
  return false;
}

// -> { product, image }; throws InstallError("badpkg")
export function loadPackage(raw, { force = false } = {}) {
  raw = raw instanceof Uint8Array ? raw : new Uint8Array(raw);
  const product = productOf(raw);
  if (!/^[^_]+_\d+$/.test(product)) throw new InstallError("badpkg", `This is not an FM-1 package (identity "${product}").`);
  if (!hasMark(raw) && !force) throw new InstallError("badpkg", "This package has no Felucca update loader. Only Felucca's own packages are installed.");
  const { image } = deinterleave(raw);
  const bad = packageDamage(image);
  if (bad) throw new InstallError("badpkg", `The package is damaged (${bad}); nothing was written. Download it again.`);
  return { product, image };
}

export async function sha256(bytes) {
  const d = new Uint8Array(await crypto.subtle.digest("SHA-256", bytes));
  return Array.from(d, (b) => b.toString(16).padStart(2, "0")).join("");
}

// the package of this release (or another url), checked against its size and SHA-256 when they are given
export async function fetchPackage(url = PACKAGE && PACKAGE.url, expect = PACKAGE || {}) {
  if (!url) throw new InstallError("usage", "No package address.");
  let r;
  try { r = await fetch(url, { cache: "no-store" }); } catch (e) { throw new InstallError("download", "The package could not be downloaded. Check the connection and try again."); }
  if (!r.ok) throw new InstallError("download", `The package could not be downloaded (${r.status}).`);
  const bytes = new Uint8Array(await r.arrayBuffer());
  if ((expect.bytes && bytes.length !== expect.bytes) || (expect.sha256 && (await sha256(bytes)) !== expect.sha256)) {
    throw new InstallError("badpkg", "The downloaded package does not match its checksum; nothing was written. Download it again.");
  }
  return bytes;
}

// ------------------------------------------------------------------ MIDI ---

export const supported = () => typeof navigator !== "undefined" && typeof navigator.requestMIDIAccess === "function";

// the browser asks once for MIDI with SysEx. -> MIDIAccess
export async function connect() {
  if (!supported()) throw new InstallError("unsupported", "This browser cannot talk to the FM-1. Open this page in Chrome or Edge on a computer.");
  try {
    return await navigator.requestMIDIAccess({ sysex: true });
  } catch (e) {
    throw new InstallError("denied", "MIDI access was not allowed. Allow it for this page (the lock icon in the address bar), then try again.");
  }
}

const list = (m) => Array.from(m.values());

// one MIDI in/out pair with a SysEx queue
class Link {
  constructor(access, inp, out) {
    this.access = access; this.inp = inp; this.out = out; this.name = inp.name;
    this.q = []; this.waiter = null; this.buf = null; this.closed = false;
    inp.onmidimessage = (e) => this.rx(e.data);
  }

  async open() {
    await this.inp.open();
    await this.out.open();
    await sleep(DELAY.open);        // a message sent just after opening may be dropped
  }

  // a SysEx message can come in pieces: put them together; ignore real-time bytes and everything that is not SysEx
  rx(d) {
    for (let i = 0; i < d.length; i++) {
      const b = d[i];
      if (b === 0xF0) this.buf = [0xF0];
      else if (this.buf) {
        if (b >= 0xF8) continue;
        if ((b & 0x80) && b !== 0xF7) { this.buf = null; continue; }
        this.buf.push(b);
        if (b === 0xF7) { const p = Uint8Array.from(this.buf); this.buf = null; this.emit(p); }
      }
    }
  }

  emit(p) {
    if (this.closed) return;
    if (this.waiter) this.waiter(p);
    else this.q.push(p);
  }

  get lost() {
    return this.inp.state === "disconnected" || this.out.state === "disconnected" || this.access.inputs.get(this.inp.id) !== this.inp;
  }

  send(pkt) {
    try { this.out.send(pkt); return true; } catch (e) { return false; }
  }

  read(ms) {
    if (this.q.length) return Promise.resolve(this.q.shift());
    return new Promise((res) => {
      const t = setTimeout(() => { this.waiter = null; res(null); }, Math.max(ms, 0));
      this.waiter = (p) => { clearTimeout(t); this.waiter = null; res(p); };
    });
  }

  drain() { this.q.length = 0; }

  close() {
    this.closed = true;
    this.inp.onmidimessage = null;
    for (const p of [this.inp, this.out]) {
      try { const r = p.close(); if (r && r.catch) r.catch(() => {}); } catch (e) { /* gone already */ }
    }
  }
}

const baseName = (n) => n.replace(/\s+\d+$/, "");

function pairOutput(inp, outs) {
  const same = outs.filter((o) => o.name === inp.name);
  if (same.length === 1) return same[0];
  const alike = outs.filter((o) => baseName(o.name) === baseName(inp.name));      // Windows numbers each port
  if (alike.length === 1) return alike[0];
  return outs.length === 1 ? outs[0] : null;
}

async function handshake(link, tries = 3) {
  link.drain();
  for (let t = 0; t < tries; t++) {
    if (!link.send(HS_QUERY)) return null;
    const end = now() + DELAY.hs;
    let left;
    while ((left = end - now()) > 0) {
      const p = await link.read(left);
      if (p === null) break;
      const id = parseIdentity(p);
      if (id) return id;
    }
  }
  return null;
}

// --------------------------------------------------------------- updater ---

class Updater {
  constructor(access, port) { this.access = access; this.port = port; }

  candidates(onlyPort) {
    const ins = list(this.access.inputs);
    if (this.port) {
      const p = this.port.toLowerCase();
      const mine = ins.filter((i) => i.name.toLowerCase().includes(p));
      return onlyPort ? mine : mine.concat(ins.filter((i) => !mine.includes(i) && PORT_RE.test(i.name)));
    }
    return ins.filter((i) => PORT_RE.test(i.name));
  }

  // the first matching port that answers the handshake (and want(identity)) -> { link, id, name } or null
  async find(want = null, onlyPort = true) {
    const outs = list(this.access.outputs);
    for (const inp of this.candidates(onlyPort)) {
      if (inp.state === "disconnected") continue;
      const out = pairOutput(inp, outs);
      if (!out) continue;
      const link = new Link(this.access, inp, out);
      let id = null;
      try {
        await link.open();
        id = await handshake(link, 2);
      } catch (e) { /* another app has the port, or it went away */ }
      if (id && (!want || want(id))) return { link, id, name: inp.name };
      link.close();
    }
    return null;
  }

  async waitFor(want, ms) {
    const end = now() + ms;
    while (now() < end) {
      const dev = await this.find(want, false);
      if (dev) return dev;
      await sleep(DELAY.retry);
    }
    return null;
  }

  // answer read requests until the device asks for `finish` -> { served, finished, lost }
  async serve(link, image, finish, idle, progress) {
    let served = 0, last = now();
    for (;;) {
      const pkt = await link.read(DELAY.poll);
      if (pkt === null) {
        if (link.lost) return { served, finished: false, lost: true };
        if (now() - last > idle) return { served, finished: false, lost: false };
        continue;
      }
      const r = parseRequest(pkt);
      if (!r) continue;
      last = now();
      if (r.addr === FINISH_CHECK || r.addr === FINISH_WRITE) {
        link.send(response(r.addr, Uint8Array.from("success\0", (c) => c.charCodeAt(0))));
        if (r.addr === finish) return { served, finished: true, lost: false };
        continue;
      }
      if (r.n > MAXDATA || r.addr + r.n > image.length) throw new InstallError("badreq", `The FM-1 asked for data outside the package (${r.addr.toString(16)}); nothing more was sent.`);
      await sleep(DELAY.reply);
      if (!link.send(response(r.addr, image.subarray(r.addr, r.addr + r.n), r.fl))) return { served, finished: false, lost: true };
      served++;
      progress(served, r.addr + r.n);
    }
  }

  // step 1: the running firmware checks the package and starts the loader
  async check(dev, image, step) {
    step("start", dev.id.text);
    dev.link.send(UPGRADE);
    await sleep(DELAY.start);
    const { served, finished, lost } = await this.serve(dev.link, image, FINISH_CHECK, DELAY.idle_check, (k) => step("check", k));
    dev.link.close();
    if (!finished) {
      throw new InstallError(lost ? "lost" : "stopped", `The FM-1 ${lost ? "was disconnected" : "stopped answering"} after ${served} requests; nothing was written.`);
    }
    step("loader", null);
    await sleep(DELAY.loader);
    const ota = await this.waitFor((i) => i.loader, DELAY.wait_loader);
    if (!ota) throw new InstallError("noloader", "The update loader did not appear. Unplug the USB cable, plug it in again and install again: the FM-1 stays in update mode until it is done.");
    return ota;
  }

  // step 2: the loader reads and writes the whole package, then restarts
  async write(ota, image, step) {
    step("write", 0);
    ota.link.send(UPGRADE);
    await sleep(DELAY.start);
    const { served, finished, lost } = await this.serve(ota.link, image, FINISH_WRITE, DELAY.idle_write,
      (k, end) => step("write", Math.min(99, Math.floor((end * 100) / image.length))));
    ota.link.close();
    if (!finished) {
      throw new InstallError(lost ? "lost" : "stopped", `The loader ${lost ? "was disconnected" : "stopped answering"} after ${served} requests. Unplug the USB cable, plug it in again and install again to finish.`);
    }
    step("write", 100);
  }

  async verify(product, step) {
    step("reboot", null);
    await sleep(DELAY.reboot);
    const back = await this.waitFor((i) => !i.loader, DELAY.wait_reboot);
    if (!back) throw new InstallError("noreturn", "The FM-1 did not come back. Switch it off and on again.");
    back.link.close();
    if (back.id.text !== product) throw new InstallError("mismatch", `Written, but the FM-1 reports ${back.id.text} (expected ${product}).`);
    step("done", back.id.text);
    return back.id.text;
  }

  // running firmware -> loader -> new firmware; dev from find(). A device already in update mode only needs the write.
  accept(dev, product) {
    if (!sameKeyboard(dev.id.text, product)) {
      dev.link.close();
      throw new InstallError("model", `The device is ${dev.id.text}, the package is for ${product}.`);
    }
    if (dev.id.loader && !OWN_LOADER_RE.test(dev.id.text)) {
      dev.link.close();      // another firmware's loader: its image layout may differ
      throw new InstallError("foreign", `The FM-1 is in the update mode of another firmware (${dev.id.text}). Finish that update with its own updater, then install again.`);
    }
  }

  async install(dev, image, product, step) {
    this.accept(dev, product);
    const ota = dev.id.loader ? dev : await this.check(dev, image, step);
    await this.write(ota, image, step);
    return this.verify(product, step);
  }
}

function notFound(access, port) {
  const names = list(access.inputs).map((i) => i.name);
  const where = port ? `No MIDI port matching "${port}" answered` : "No FM-1 found";
  const e = new InstallError("notfound", `${where}. Connect it with a USB data cable, switch it on, and close any other app or tab that uses it.`);
  e.inputs = names;
  return e;
}

// what is connected, without writing anything -> { identity, port, loader }
export async function detect({ access, port } = {}) {
  access = access || (await connect());
  const dev = await new Updater(access, port).find();
  if (!dev) throw notFound(access, port);
  dev.link.close();
  return { identity: dev.id.text, port: dev.name, loader: dev.id.loader };
}

// Check the package and find the FM-1; nothing is written until job.install(). One of bytes, file, url, or this release's own PACKAGE.
// -> { product, device, install(onStep), close() }
export async function prepare({ access, bytes, file, url, expect, port, force = false } = {}) {
  let raw = bytes;
  if (!raw && file) raw = new Uint8Array(await file.arrayBuffer());
  if (!raw) raw = await fetchPackage(url || (PACKAGE && PACKAGE.url), url ? expect || {} : PACKAGE || {});
  if (!(raw instanceof Uint8Array)) raw = new Uint8Array(raw);
  const { product, image } = loadPackage(raw, { force });
  access = access || (await connect());
  const up = new Updater(access, port);
  const dev = await up.find();
  if (!dev) throw notFound(access, port);
  up.accept(dev, product);                       // (a wrong model or another firmware's update mode is said now, before the button)
  let used = false;
  return {
    product,
    bytes: raw.length,
    device: { identity: dev.id.text, port: dev.name, loader: dev.id.loader },
    async install(onStep = () => {}) {
      if (used) throw new InstallError("usage", "This install was already started.");
      used = true;
      let lock = null;
      try { lock = navigator.wakeLock ? await navigator.wakeLock.request("screen") : null; } catch (e) { lock = null; }
      try {
        return await up.install(dev, image, product, onStep);
      } finally {
        if (lock) try { await lock.release(); } catch (e) { /* released already */ }
      }
    },
    close() { if (!used) { used = true; dev.link.close(); } },
  };
}

// everything in one call, for a page that asks nothing: connect, check, find, install
export async function install(opts = {}) {
  const job = await prepare(opts);
  return job.install(opts.onStep);
}
