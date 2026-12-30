// SPDX-License-Identifier: GPL-3.0-only
// A simulated FM-1 on a fake Web MIDI, and a package maker, for tests/web_install_test.mjs and tests/web_install_page_test.mjs.
import * as W from "../web/fm1install.js";

const eq = (a, b) => a.length === b.length && a.every((x, i) => x === b[i]);
const te = (s) => Uint8Array.from(s, (c) => c.charCodeAt(0));
const cat = (...a) => { const o = new Uint8Array(a.reduce((n, x) => n + x.length, 0)); let i = 0; for (const x of a) { o.set(x, i); i += x.length; } return o; };

// ---------------------------------------------------------- simulated FM-1 ---

const HS_QUERY = Uint8Array.of(0xF0, 0x00, 0x32, 0x45, 0x00, 0x00, 0x00, 0x40, 0x7F, 0xF7);
const UPGRADE = Uint8Array.of(0xF0, 0x22, 0x24, 0x35, 0x7F, 0xF7);

export class Port {
  constructor(dev, kind, name, id) {
    this.dev = dev; this.type = kind; this.name = name; this.id = id; this.state = "connected"; this.connection = "closed"; this.onmidimessage = null;
  }
  async open() { this.connection = "open"; return this; }
  async close() { this.connection = "closed"; return this; }
  send(d) {
    if (this.state !== "connected") throw new Error("port gone");
    this.dev.sent.push(Uint8Array.from(d));
    const gen = this.dev.gen;
    queueMicrotask(() => { if (gen === this.dev.gen && this.dev.connected) this.dev.rx(Uint8Array.from(d)); });
  }
}

export class FakeFM1 {
  constructor(image, { identity = "FM-1_015", name = "FM-1", unplugAfter = 0, afterWrite = "FM-1_900", stallAfter = 0, badAddr = null,
                       loader = ["ota-FM-1_900", "Felucca Update"], chunk = 0, noLoader = false } = {}) {
    Object.assign(this, { image, unplugAfter, afterWrite, loader, stallAfter, badAddr, chunk, noLoader });
    this.served = this.bad = this.upgrades = 0;
    this.sent = []; this.gen = 0; this.next_id = 1;
    this.access = { inputs: new Map(), outputs: new Map() };
    this.boot(identity, name);
  }
  boot(identity, name) {
    for (const m of [this.access.inputs, this.access.outputs]) for (const p of m.values()) p.state = "disconnected";
    this.access.inputs.clear(); this.access.outputs.clear();
    this.gen++;
    Object.assign(this, { identity, name, connected: !(this.noLoader && identity.startsWith("ota-")), waiting: null, queue: [] });
    if (this.connected) this.plug();
  }
  plug() {
    this.inp = new Port(this, "input", this.name, "in" + this.next_id++);
    this.out = new Port(this, "output", this.name, "out" + this.next_id++);
    this.access.inputs.set(this.inp.id, this.inp);
    this.access.outputs.set(this.out.id, this.out);
  }
  unplug() {
    this.connected = false;
    for (const m of [this.access.inputs, this.access.outputs]) { for (const p of m.values()) p.state = "disconnected"; m.clear(); }
  }
  tx(pkt) {
    const gen = this.gen, p = this.inp;
    const pieces = this.chunk ? Array.from({ length: Math.ceil(pkt.length / this.chunk) }, (_, i) => pkt.subarray(i * this.chunk, (i + 1) * this.chunk)) : [pkt];
    pieces.forEach((d, i) => setTimeout(() => { if (gen === this.gen && p.onmidimessage) p.onmidimessage({ data: Uint8Array.from(d) }); }, i));
  }
  rx(d) {
    if (eq(d, HS_QUERY)) {
      const t = te(this.identity);
      this.tx(cat(Uint8Array.of(0xF0), W.pack7(cat(Uint8Array.of(0, 0x59, 0x11, 0, 0, 0), t, new Uint8Array(28 - t.length))), Uint8Array.of(0xF7)));
    } else if (eq(d, UPGRADE)) {
      this.upgrades++;
      const first = this.badAddr !== null ? this.badAddr : 0;
      this.queue = this.identity.startsWith("ota-")
        ? [...Array.from({ length: 6 }, (_, k) => [first + k * 512, 512]), [0xF0000000, 8]]
        : [[0, 64], [0x40, 160], [0x1000, 512], [0xE0000000, 8]];
      this.next();
    } else if (this.waiting) {
      const u = W.unpack7(d.subarray(1, d.length - 1));
      const [addr, n] = this.waiting;
      const fin = addr >= 0xE0000000;
      const want = fin ? te("success\0") : this.image.subarray(addr, addr + n);
      if (!eq(u.subarray(14, 14 + want.length), want) || u.length !== 15 + want.length) this.bad++;
      this.waiting = null;
      this.served++;
      if (this.unplugAfter && this.served >= this.unplugAfter) { this.unplug(); return; }
      if (this.stallAfter && this.served >= this.stallAfter) return;
      if (addr === 0xE0000000) setTimeout(() => this.boot(...this.loader.slice(0, 2)), 50);
      else if (addr === 0xF0000000) setTimeout(() => this.boot(this.afterWrite, "Felucca"), 50);
      else this.next();
    }
  }
  next() {
    if (!this.queue.length) return;
    const [addr, n] = this.waiting = this.queue.shift();
    const u = [0, 0x59, 0x30, 0, 0, 0, 0, addr & 0xFF, (addr >>> 8) & 0xFF, (addr >>> 16) & 0xFF, (addr >>> 24) & 0xFF, n & 0xFF, n >> 8, 0];
    let s = 0; for (let i = 6; i < 14; i++) s += u[i];
    u.push(~s & 0xFF);
    this.tx(cat(Uint8Array.of(0xF0), W.pack7(u), Uint8Array.of(0xF7)));
  }
}

// ----------------------------------------------------------------- helpers ---

// a package with a valid header and file list (one file: 0x400 to the end), as tests/install_test.py makes it
export function makePackage(product = "FM-1_900", { marker = true, size = 0x2000, damage = false, blocks = 20, seed = 7 } = {}) {
  const img = Uint8Array.from({ length: size }, (_, i) => (i * seed) & 0xFF);
  if (marker) img.set(te("FELUCCA-LOADER-1"), 0x1800); else img.fill(0, 0x1800, 0x1810);
  const data = img.slice(0x400);
  const e = new Uint8Array(0x50);
  const crc = W.crc16(data);
  e[4] = crc & 0xFF; e[5] = crc >> 8;
  e[8] = 0x00; e[9] = 0x04;
  e[12] = data.length & 0xFF; e[13] = (data.length >> 8) & 0xFF; e[14] = (data.length >> 16) & 0xFF;
  e.set(te("flash.bin"), 0x40);
  const lst = W.dec(e);
  const hdr = new Uint8Array(0x40);
  hdr[4] = size & 0xFF; hdr[5] = (size >> 8) & 0xFF; hdr[6] = (size >> 16) & 0xFF;
  hdr[8] = 1;
  const c2 = W.crc16(lst); hdr[2] = c2 & 0xFF; hdr[3] = c2 >> 8;
  const c1 = W.crc16(hdr.subarray(2)); hdr[0] = c1 & 0xFF; hdr[1] = c1 >> 8;
  img.set(W.dec(hdr), 0);
  img.set(lst, 0x40);
  if (damage) img[0x1000] ^= 1;
  const out = [];
  for (let i = 0; i < blocks; i++) {
    const m = i < product.length ? (product.charCodeAt(i) + i + 1) & 0xFF : 0x7D;
    out.push(img.subarray(i * 0x2F, (i + 1) * 0x2F), Uint8Array.of(m));
  }
  out.push(img.subarray(blocks * 0x2F));
  return cat(...out);
}

