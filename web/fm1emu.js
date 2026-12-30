/* SPDX-License-Identifier: GPL-3.0-only */
/* The FM-1 in a web page: the SET-MAKER firmware itself (firmware/src/dinghy.c, compiled to WebAssembly by tools/build_web.py),
 * with its screen, its keys, buttons and knobs, their lights, and its sound. No library, no build step: one ES module.
 *
 *   import { mountFM1 } from "https://.../fm1emu-3.11.0.js";
 *   const fm1 = await mountFM1(document.getElementById("fm1"), { theme: "auto" });
 *
 * Options: theme "auto" | "paper" | "graphite" | "night" (auto follows the page's light or dark), sound true | false (it still
 * waits for the first touch: a page may not play before), persist true | false (the FM-1's settings kept in this browser),
 * keyboard "active" | "always" | "off" (the computer's keys play the FM-1's keys), layout "auto" | "azerty" | "qwerty" (the letters the
 * strip's "Key letters" shows: the keys themselves go by their place on the keyboard, so a French and an English keyboard play the same
 * keys), midi true | false (a MIDI keyboard, asked for when the "MIDI" switch is turned on), controls true | false (the strip under the
 * panel), fit "width" | "screen" (the panel as wide as its place allows up to 1100 px; or as large as the window allows, whole, with
 * "chrome" pixels left for what the page has around it), lang "en" | "fr" (the panel's own words: its strip and its labels; the FM-1's
 * screen is the firmware's, and stays English), wasm (a URL; by default the file beside this module).
 * Returns { el, press, key, knob, tap, rows, chips, midi, screenshot, setTheme, setVolume, setSound, setLang, reset, destroy, ms }.
 *
 * The panel is a drawing of what the FM-1 has (14 buttons, 4 + 3 knobs, 27 keys, a 240 x 240 screen), not a photograph of
 * it: the places of the controls are schematic. What each one does is the firmware's (docs/FM1-BUTTONS.md). */
const WASM_NAME = "__FM1_WASM__";
const VERSION = "__FM1_VERSION__";
const FS = 44100;
const LEAD_MS = 70;                              /* the sound is rendered this far ahead of what is heard */
const STORE_KEY = "fm1emu.v1";

/* the panel by name: buttons are platform.c's BTN_*, knobs its ENC_* (the order of the firmware) */
const BUTTONS = [["OCT-", 0], ["OCT+", 1], ["FX", 2], ["SEL", 3], ["ENV", 4], ["LFO", 5], ["EDIT", 6], ["GLO", 7], ["HOME", 8], ["SAVE", 9],
                 ["ARP", 10], ["SEQ", 11], ["PLAY", 12], ["REC", 13]];
const KNOBS = { SELECT: 0, ALGORITHM: 1, K1: 2, K2: 3, K3: 4, K4: 5, PRESETS: 6 };
const WHITE = [0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26];
const NOTE = ["F", "F#", "G", "G#", "A", "A#", "B", "C", "C#", "D", "D#", "E"];
const keyName = (k, notes = NOTE) => notes[k % 12] + (3 + Math.floor((k + 5) / 12));   /* key 0 = F3, key 7 = C4 */
/* the computer's keys, by their place on the keyboard (KeyboardEvent.code), so a French keyboard (A Z E R T Y U I O P over Q S D F G H J K L M)
 * and an English one (Q W E R T Y U I O P over A S D F G H J K L ;) play the same keys. The home row plays the white keys from F3, the row
 * above it the black keys between them (as on a piano: none between E and F, or B and C). Shift: an octave higher. */
const TYPE_HOME = ["KeyA", "KeyS", "KeyD", "KeyF", "KeyG", "KeyH", "KeyJ", "KeyK", "KeyL", "Semicolon"];
const TYPE_TOP = ["KeyQ", "KeyW", "KeyE", "KeyR", "KeyT", "KeyY", "KeyU", "KeyI", "KeyO", "KeyP"];
const TYPE_CODES = (() => {
  const m = {};
  TYPE_HOME.forEach((c, i) => { m[c] = WHITE[i]; });
  TYPE_TOP.forEach((c, j) => { if (j > 0 && WHITE[j] - WHITE[j - 1] === 2) m[c] = WHITE[j - 1] + 1; });
  return m;
})();
const TYPE_LETTERS = {                           /* what is printed on those places, by layout */
  azerty: { KeyQ: "A", KeyW: "Z", KeyE: "E", KeyR: "R", KeyT: "T", KeyY: "Y", KeyU: "U", KeyI: "I", KeyO: "O", KeyP: "P",
            KeyA: "Q", KeyS: "S", KeyD: "D", KeyF: "F", KeyG: "G", KeyH: "H", KeyJ: "J", KeyK: "K", KeyL: "L", Semicolon: "M" },
  qwerty: { KeyQ: "Q", KeyW: "W", KeyE: "E", KeyR: "R", KeyT: "T", KeyY: "Y", KeyU: "U", KeyI: "I", KeyO: "O", KeyP: "P",
            KeyA: "A", KeyS: "S", KeyD: "D", KeyF: "F", KeyG: "G", KeyH: "H", KeyJ: "J", KeyK: "K", KeyL: "L", Semicolon: ";" },
};
/* the panel's own words (the FM-1's screen is the firmware's: English) */
const WORDS = {
  en: { starting: "Starting the FM-1", failed: "The FM-1 could not be loaded.", screen: "The FM-1's screen", soundOff: "Sound off", soundOn: "Sound on",
        soundTouch: "Sound: touch the panel", volume: "Volume", letters: "Key letters", midi: "MIDI in", look: "Look: auto", paper: "Paper",
        graphite: "Graphite", night: "Night", reset: "Reset", notes: ["F", "F#", "G", "G#", "A", "A#", "B", "C", "C#", "D", "D#", "E"] },
  fr: { starting: "Démarrage du FM-1", failed: "Le FM-1 n'a pas pu être chargé.", screen: "L'écran du FM-1", soundOff: "Son coupé", soundOn: "Son activé",
        soundTouch: "Son : touchez le panneau", volume: "Volume", letters: "Lettres des touches", midi: "Entrée MIDI", look: "Aspect : auto", paper: "Papier",
        graphite: "Graphite", night: "Nuit", reset: "Réinitialiser", notes: ["Fa", "Fa#", "Sol", "Sol#", "La", "La#", "Si", "Do", "Do#", "Ré", "Ré#", "Mi"] },
};

const CSS = `
.fm1{container-type:inline-size;position:relative;width:100%;max-width:1100px;margin:0 auto;font:12px/1.3 "IBM Plex Mono",ui-monospace,SFMono-Regular,monospace;color:var(--ink);
  --paper:#fff;--ink:#151515;--ink2:#52514e;--rule:#d4d2ca;--hair:#e6e6e4;--teal:#4c8b8c;--teal-ink:#3a7071;
  --body:#fff;--body-edge:#d4d2ca;--cap:#fff;--cap-edge:#c9c7bf;--cap-down:#ecebe6;--white:#fff;--white-down:#e6efef;--black:#26272a;--black-down:#3b4a4a;
  --knob:#f4f3ef;--knob-edge:#b9b7ae;--mark:#151515;--bezel:#1c1d1f;--led:#4c8b8c;--led-glow:rgba(76,139,140,.55);--label:#6e6c66;--shadow:none}
.fm1[data-theme=graphite]{--paper:#2a2b2d;--ink:#ecebe6;--ink2:#b6b4ac;--rule:#4a4b4e;--hair:#3a3b3e;--body:#2a2b2d;--body-edge:#18191a;--cap:#3a3b3e;--cap-edge:#18191a;--cap-down:#2d2e30;
  --white:#e9e8e2;--white-down:#cfe0df;--black:#151617;--black-down:#2f4343;--knob:#3b3c3f;--knob-edge:#151617;--mark:#ecebe6;--label:#a3a199;--led:#6fc3c4;--led-glow:rgba(111,195,196,.6);
  --shadow:0 .6cqw 2cqw rgba(0,0,0,.28)}
.fm1[data-theme=night]{--paper:#0c0d0e;--ink:#d9d8d2;--ink2:#9a988f;--rule:#2b2c2f;--hair:#1f2022;--body:#101112;--body-edge:#2b2c2f;--cap:#1b1c1e;--cap-edge:#000;--cap-down:#0f1011;
  --white:#cfcec8;--white-down:#9fc9c9;--black:#050506;--black-down:#1b3434;--knob:#1a1b1d;--knob-edge:#000;--mark:#d9d8d2;--label:#8b897f;--led:#7fe3e4;--led-glow:rgba(127,227,228,.7);--shadow:0 0 3cqw rgba(127,227,228,.08)}
.fm1.fit{max-width:min(100%, calc((100vh - var(--fm1-chrome,64px)) * 96 / 62))}
@supports (height:1dvh){.fm1.fit{max-width:min(100%, calc((100dvh - var(--fm1-chrome,64px)) * 96 / 62))}}
.fm1 *{box-sizing:border-box}
.fm1-in{--u:calc(100cqw / 96);position:relative;width:100%;aspect-ratio:96/62}
.fm1-body{position:absolute;inset:0;background:var(--body);border:1px solid var(--body-edge);border-radius:calc(var(--u)*2.2);box-shadow:var(--shadow)}
.fm1-body:after{content:"";position:absolute;inset:0;border-radius:inherit;pointer-events:none;box-shadow:inset 0 0 calc(var(--u)*(.4 + var(--lv,0)*2.6)) var(--led-glow);opacity:calc(.08 + var(--lv,0));transition:opacity 90ms}
.fm1 .p{position:absolute}
.fm1-brand{left:calc(var(--u)*3);top:calc(var(--u)*1);font-size:calc(var(--u)*1.15);letter-spacing:.14em;color:var(--label)}
.fm1-brand.r{left:auto;right:calc(var(--u)*3)}
.fm1-bezel{left:calc(var(--u)*33);top:calc(var(--u)*3);width:calc(var(--u)*30);height:calc(var(--u)*30);background:var(--bezel);border-radius:calc(var(--u)*1.2);border:1px solid var(--body-edge);overflow:hidden}
.fm1-bezel canvas{position:absolute;left:calc(var(--u)*1);top:calc(var(--u)*1);width:calc(var(--u)*28);height:calc(var(--u)*28);image-rendering:pixelated;background:#000;display:block}
.fm1-glass{position:absolute;left:calc(var(--u)*1);top:calc(var(--u)*1);width:calc(var(--u)*28);height:calc(var(--u)*28);pointer-events:none;
  background:linear-gradient(135deg,rgba(255,255,255,.12),rgba(255,255,255,0) 34%)}
.fm1-label{font-size:calc(var(--u)*.95);letter-spacing:.08em;color:var(--label);text-align:center;white-space:nowrap;transform:translateX(-50%);pointer-events:none}
.fm1-knob{border-radius:50%;background:radial-gradient(circle at 38% 32%,var(--knob),color-mix(in srgb,var(--knob) 80%,#000));border:1px solid var(--knob-edge);cursor:ns-resize;touch-action:none;outline:none;
  transform:translate(-50%,-50%);box-shadow:0 0 0 calc(var(--u)*.35) transparent}
.fm1-knob:focus-visible{outline:2px solid var(--teal);outline-offset:2px}
.fm1-knob i{position:absolute;left:50%;top:9%;width:max(2px,calc(var(--u)*.28));height:34%;margin-left:calc(var(--u)*-.14);background:var(--mark);border-radius:2px;transform-origin:50% 120%;transform:rotate(var(--a,0deg))}
.fm1-knob:before{content:"";position:absolute;inset:-14%;border-radius:50%;border:max(1px,calc(var(--u)*.22)) solid var(--led);opacity:var(--g,0);box-shadow:0 0 calc(var(--u)*1.2) var(--led-glow)}
.fm1-btn{background:var(--cap);border:1px solid var(--cap-edge);border-radius:calc(var(--u)*.9);color:var(--ink);font:inherit;font-size:calc(var(--u)*1.05);letter-spacing:.08em;cursor:pointer;touch-action:none;padding:0;
  box-shadow:0 calc(var(--u)*.25) 0 var(--cap-edge);transition:transform 60ms,box-shadow 60ms,background 60ms;-webkit-tap-highlight-color:transparent;user-select:none}
.fm1-btn.dn{transform:translateY(calc(var(--u)*.2));box-shadow:0 calc(var(--u)*.05) 0 var(--cap-edge);background:var(--cap-down)}
.fm1-btn:focus-visible{outline:2px solid var(--teal);outline-offset:2px}
.fm1-led{width:calc(var(--u)*1);height:calc(var(--u)*1);border-radius:50%;background:var(--hair);transform:translate(-50%,0);transition:background 90ms,box-shadow 90ms}
.fm1-led.on{background:var(--led);box-shadow:0 0 calc(var(--u)*1.4) var(--led-glow)}
.fm1-led.dim{background:color-mix(in srgb,var(--led) 38%,var(--hair))}
.fm1-keys{touch-action:none;user-select:none}
.fm1-k{position:absolute;touch-action:none;cursor:pointer;user-select:none}
.fm1-k.w{background:var(--white);border:1px solid var(--cap-edge);border-radius:0 0 calc(var(--u)*.7) calc(var(--u)*.7);top:0;height:100%;transition:background 80ms}
.fm1-k.b{background:var(--black);border-radius:0 0 calc(var(--u)*.55) calc(var(--u)*.55);top:0;height:60%;z-index:2;border:1px solid #000;transition:background 80ms}
.fm1-k.dn{background:var(--white-down)}.fm1-k.b.dn{background:var(--black-down)}
.fm1-k:after{content:"";position:absolute;left:22%;right:22%;bottom:calc(var(--u)*.8);height:calc(var(--u)*.45);border-radius:calc(var(--u)*.3);background:transparent;transition:background 90ms,box-shadow 90ms}
.fm1-k.dim:after{background:color-mix(in srgb,var(--led) 42%,transparent)}
.fm1-k.on:after{background:var(--led);box-shadow:0 0 calc(var(--u)*1.6) calc(var(--u)*.2) var(--led-glow)}
.fm1-k.w.on{background:color-mix(in srgb,var(--led) 22%,var(--white))}
.fm1-k.b.on{background:color-mix(in srgb,var(--led) 30%,var(--black))}
.fm1-k small{position:absolute;left:0;right:0;bottom:calc(var(--u)*2);text-align:center;font-size:calc(var(--u)*.95);color:var(--label);text-transform:uppercase;opacity:0;pointer-events:none}
.fm1.hints .fm1-k small{opacity:.9}.fm1-k.b small{color:#9a988f;bottom:calc(var(--u)*2)}
.fm1-bar{display:flex;flex-wrap:wrap;gap:.6em 1.2em;align-items:center;justify-content:space-between;margin-top:1.1em;color:var(--ink2);font-size:12px}
.fm1-bar label,.fm1-bar button,.fm1-bar select{font:inherit;color:inherit}
.fm1-bar button,.fm1-bar select{background:transparent;border:1px solid var(--rule);border-radius:6px;padding:.25em .7em;cursor:pointer}
.fm1-bar button[aria-pressed=true]{border-color:var(--teal);color:var(--teal-ink)}
.fm1-bar input[type=range]{width:7em;accent-color:var(--teal)}
.fm1-bar .g{display:flex;gap:.5em;align-items:center;flex-wrap:wrap}
.fm1-msg{position:absolute;left:50%;top:50%;transform:translate(-50%,-50%);color:var(--ink2);text-align:center;max-width:80%}
@media (prefers-reduced-motion:reduce){.fm1 *{transition:none!important}}
`;

const el = (tag, cls, parent, attrs) => {
  const n = document.createElement(tag);
  if (cls) n.className = cls;
  if (attrs) for (const k in attrs) n.setAttribute(k, attrs[k]);
  if (parent) parent.appendChild(n);
  return n;
};
const place = (n, x, y, w, h) => {
  n.style.left = `calc(var(--u)*${x})`; n.style.top = `calc(var(--u)*${y})`;
  if (w != null) { n.style.width = `calc(var(--u)*${w})`; n.style.height = `calc(var(--u)*${h})`; }
  return n;
};

/* the sound: a worklet that plays the queue of chunks it is sent (interleaved float, L R L R) */
const WORKLET = `
class FM1Out extends AudioWorkletProcessor {
  constructor() { super(); this.q = []; this.p = 0; this.n = 0; this.port.onmessage = (e) => { if (e.data === 0) { this.q = []; this.p = 0; this.n = 0; } else { this.q.push(e.data); this.n += e.data.length >> 1; } }; }
  process(_, outs) {
    const L = outs[0][0], R = outs[0][1];
    for (let i = 0; i < L.length; i++) {
      const c = this.q[0];
      if (!c) { L[i] = 0; if (R) R[i] = 0; continue; }
      L[i] = c[this.p]; if (R) R[i] = c[this.p + 1];
      this.p += 2; this.n--;
      if (this.p >= c.length) { this.q.shift(); this.p = 0; }
    }
    return true;
  }
}
registerProcessor("fm1-out", FM1Out);`;

let cssDone = false;

export async function mountFM1(container, options = {}) {
  const opt = { theme: "auto", sound: true, persist: true, keyboard: "active", layout: "auto", midi: false, controls: true, fit: "width", chrome: 64, lang: "en", wasm: null, ...options };
  let lang = WORDS[opt.lang] ? opt.lang : "en";
  const W = () => WORDS[lang];
  if (!cssDone) { const s = el("style", "", document.head, { "data-fm1emu": "" }); s.textContent = CSS; cssDone = true; }
  const root = el("div", "fm1" + (opt.fit === "screen" ? " fit" : ""), container);
  root.lang = lang;
  if (opt.fit === "screen") root.style.setProperty("--fm1-chrome", (+opt.chrome || 0) + "px");
  const inner = el("div", "fm1-in", root);
  const msg = el("div", "fm1-msg", inner); msg.textContent = W().starting;
  const dark = matchMedia("(prefers-color-scheme: dark)");
  const setTheme = (t) => { opt.theme = t; root.dataset.theme = t === "auto" ? (dark.matches ? "night" : "paper") : t; };
  setTheme(opt.theme);
  dark.addEventListener?.("change", () => opt.theme === "auto" && setTheme("auto"));

  /* ---- the machine */
  const url = opt.wasm || new URL(WASM_NAME, import.meta.url).href;
  let mod;
  try {
    const res = await fetch(url);
    if (!res.ok) throw new Error(res.status + " " + url);
    mod = await WebAssembly.compile(await res.arrayBuffer());
  } catch (e) {
    msg.textContent = W().failed; root.dispatchEvent(new CustomEvent("fm1error", { detail: e }));
    throw e;
  }
  let x, mem, readAt = 0;
  const boot = () => {
    const inst = new WebAssembly.Instance(mod, {});
    x = inst.exports; mem = x.memory; readAt = 0;
    if (opt.persist) {
      try {
        const b64 = localStorage.getItem(STORE_KEY), n = x.fm1_persist_n();
        if (b64) { const bin = atob(b64); if (bin.length === n) { const dst = new Uint8Array(mem.buffer, x.fm1_store(), n); for (let i = 0; i < n; i++) dst[i] = bin.charCodeAt(i); } }
      } catch (e) { /* storage blocked: the FM-1 starts fresh */ }
    }
    savedGen = x.fm1_store_gen();
  };
  let savedGen = 0, lastSave = 0;
  boot();
  const keep = () => {
    if (!opt.persist || x.fm1_store_gen() === savedGen) return;
    savedGen = x.fm1_store_gen();
    try {
      const n = x.fm1_persist_n(), a = new Uint8Array(mem.buffer, x.fm1_store(), n); let s = "";
      for (let i = 0; i < n; i += 4096) s += String.fromCharCode.apply(null, a.subarray(i, Math.min(n, i + 4096)));
      localStorage.setItem(STORE_KEY, btoa(s));
    } catch (e) { /* full or blocked */ }
  };

  /* ---- the panel */
  msg.remove();
  el("div", "fm1-body", inner);
  place(el("div", "p fm1-brand", inner), 3, 1).textContent = "SET-MAKER";
  el("div", "p fm1-brand r", inner).textContent = "FM-1";
  const bezel = place(el("div", "p fm1-bezel", inner), 33, 3);
  const cv = el("canvas", "", bezel, { width: 240, height: 240, role: "img", "aria-label": W().screen });
  el("div", "fm1-glass", bezel);
  const g2 = cv.getContext("2d");
  const img = g2.createImageData(240, 240), px32 = new Uint32Array(img.data.buffer);

  const knobs = [], leds = new Array(14), keyEls = [], btnEls = [];
  const addLabel = (x, y, t) => { const l = place(el("div", "p fm1-label", inner), x, y); l.textContent = t; return l; };
  const addKnob = (name, id, cx, cy, d) => {
    const k = place(el("div", "p fm1-knob", inner, { tabindex: "0", role: "slider", "aria-label": name, "aria-valuenow": "0" }), cx, cy, d, d);
    el("i", "", k);
    const st = { id, k, pos: 0, glow: 0, acc: 0, y: 0 };
    const turn = st.turn = (n) => { if (!n) return; x.fm1_knob(id, n); st.pos += n; st.glow = 1; k.style.setProperty("--a", (st.pos * 14) % 360 + "deg"); k.setAttribute("aria-valuenow", String(st.pos)); };
    k.addEventListener("pointerdown", (e) => { k.setPointerCapture(e.pointerId); st.y = e.clientY; st.acc = 0; k.focus({ preventScroll: true }); wake(); e.preventDefault(); });
    k.addEventListener("pointermove", (e) => {
      if (!k.hasPointerCapture(e.pointerId)) return;
      st.acc += st.y - e.clientY; st.y = e.clientY;
      const step = 9, n = Math.trunc(st.acc / step); st.acc -= n * step; turn(n);
    });
    k.addEventListener("wheel", (e) => { if (document.activeElement !== k) return; e.preventDefault(); turn(e.deltaY < 0 ? 1 : -1); }, { passive: false });
    k.addEventListener("keydown", (e) => {
      const d = { ArrowUp: 1, ArrowRight: 1, ArrowDown: -1, ArrowLeft: -1, PageUp: 5, PageDown: -5 }[e.key];
      if (d) { e.preventDefault(); e.stopPropagation(); turn(d); wake(); }
    });
    knobs[id] = st; addLabel(cx, cy + d / 2 + .5, name); return st;
  };
  const addButton = (name, id, bx, by, w, h) => {
    const b = place(el("button", "p fm1-btn", inner, { type: "button", "aria-label": name }), bx, by, w, h);
    b.textContent = name;
    const led = place(el("div", "p fm1-led", inner), bx + w / 2, by - 1.7);
    const up = (e) => { if (b.classList.contains("dn")) { b.classList.remove("dn"); x.fm1_button(id, 0); } };
    b.addEventListener("pointerdown", (e) => { b.setPointerCapture(e.pointerId); wake(); if (!b.classList.contains("dn")) { b.classList.add("dn"); x.fm1_button(id, 1); } e.preventDefault(); });
    b.addEventListener("pointerup", up); b.addEventListener("pointercancel", up); b.addEventListener("lostpointercapture", up);
    b.addEventListener("keydown", (e) => { if ((e.key === " " || e.key === "Enter") && !e.repeat) { e.preventDefault(); b.classList.add("dn"); x.fm1_button(id, 1); wake(); } });
    b.addEventListener("keyup", (e) => { if (e.key === " " || e.key === "Enter") up(); });
    leds[id] = led; btnEls[id] = b;
  };
  addKnob("SELECT", KNOBS.SELECT, 9, 10, 8); addKnob("ALGORITHM", KNOBS.ALGORITHM, 22, 10, 8);
  addKnob("PRESETS", KNOBS.PRESETS, 74, 10, 8);
  ["K1", "K2", "K3", "K4"].forEach((n, i) => addKnob(n, KNOBS[n], 36.5 + i * 8, 38, 6));
  const rows = [["FX", "SEL", "ENV", "LFO", "EDIT", "GLO"], ["HOME", "SAVE", "ARP", "SEQ", "PLAY", "REC"]];
  rows.forEach((names, side) => names.forEach((n, i) => {
    const id = BUTTONS.find((b) => b[0] === n)[1], col = i % 3, row = Math.floor(i / 3);
    addButton(n, id, (side ? 67 : 4) + col * 9, 20.5 + row * 6.5, 7, 4.5);
  }));
  addButton("OCT-", 0, 1.5, 50, 6.5, 4.5); addButton("OCT+", 1, 88, 50, 6.5, 4.5);

  /* a click on the screen. Nothing is drawn for it: the firmware knows where the rows of its page are (fm1_rows_n and the others),
   * and the click is turned into what the knobs would do. A click on a row the cursor is not on moves the cursor there (SELECT turns to
   * it); a click on the row the cursor is on steps its value one up (ALGORITHM), and with Shift, or a right click, one down. On HELP
   * (the page of words) the right half of the screen turns to the next card, the left half to the one before. */
  const rowAt = (py) => { const n = x.fm1_rows_n(); for (let i = 0; i < n; i++) { const y0 = x.fm1_row_y(i); if (py >= y0 && py < y0 + x.fm1_row_h(i)) return i; } return -1; };
  const chipAt = (px, py) => {                  /* GLOBAL's option chips (16 high): the firmware says where each is and what a click on it would take */
    for (let i = 0, n = x.fm1_chips_n(); i < n; i++) { const cx = x.fm1_chip_x(i), cy = x.fm1_chip_y(i); if (px >= cx && px < cx + x.fm1_chip_w(i) && py >= cy && py < cy + 16) return i; }
    return -1;
  };
  const pressN = (id, n) => {                   /* n presses of a button, one after the other */
    if (n <= 0 || !btnEls[id]) return;
    const b = btnEls[id]; b.classList.add("dn"); x.fm1_button(id, 1);
    setTimeout(() => { b.classList.remove("dn"); x.fm1_button(id, 0); setTimeout(() => pressN(id, n - 1), 120); }, 90);
  };
  const tapScreen = (px, py, back) => {
    const ci = chipAt(px, py);
    if (ci >= 0) {                              /* a chip: that option, as the knob or the button would set it (the one that is on stays) */
      if (!x.fm1_chip_on(ci)) { const n = x.fm1_chip_n(ci); if (x.fm1_chip_kind(ci) === 1) pressN(x.fm1_chip_id(ci), n); else knobs[x.fm1_chip_id(ci)].turn(n); }
      return true;
    }
    const kind = x.fm1_tap_kind();
    if (kind === 2) { knobs[KNOBS.SELECT].turn(px < 120 ? -1 : 1); return true; }
    if (kind !== 1) return false;
    const hit = rowAt(py); if (hit < 0) return false;
    let cur = -1; for (let i = 0, n = x.fm1_rows_n(); i < n; i++) if (x.fm1_row_cur(i)) cur = i;
    if (cur === hit) knobs[KNOBS.ALGORITHM].turn(back ? -1 : 1);
    else if (cur < 0) return false;
    else knobs[KNOBS.SELECT].turn(hit - cur);
    return true;
  };
  const screenAt = (e) => { const r = cv.getBoundingClientRect(); return [(e.clientX - r.left) * 240 / r.width, (e.clientY - r.top) * 240 / r.height]; };
  cv.addEventListener("pointerdown", () => wake());
  cv.addEventListener("click", (e) => { const [px, py] = screenAt(e); tapScreen(px, py, e.shiftKey); });
  cv.addEventListener("contextmenu", (e) => { e.preventDefault(); const [px, py] = screenAt(e); tapScreen(px, py, true); });
  cv.addEventListener("pointermove", (e) => { const [px, py] = screenAt(e), k = x.fm1_tap_kind(); cv.style.cursor = k === 2 || (k === 1 && rowAt(py) >= 0) || chipAt(px, py) >= 0 ? "pointer" : "default"; });

  /* MASTER is the volume of this page (the FM-1's is a knob of its own, outside the firmware) */
  const master = place(el("div", "p fm1-knob", inner, { tabindex: "0", role: "slider", "aria-label": "MASTER", "aria-valuemin": "0", "aria-valuemax": "100", "aria-valuenow": "80" }), 87, 10, 8, 8);
  el("i", "", master); addLabel(87, 14.5, "MASTER");
  let vol = 0.8, volAcc = 0, volY = 0;
  const setVolume = (v) => { vol = Math.max(0, Math.min(1, v)); master.style.setProperty("--a", (-135 + vol * 270) + "deg"); master.setAttribute("aria-valuenow", String(Math.round(vol * 100))); if (gain) gain.gain.value = vol; if (volInput) volInput.value = String(Math.round(vol * 100)); };
  master.addEventListener("pointerdown", (e) => { master.setPointerCapture(e.pointerId); volY = e.clientY; master.focus({ preventScroll: true }); wake(); e.preventDefault(); });
  master.addEventListener("pointermove", (e) => { if (master.hasPointerCapture(e.pointerId)) { setVolume(vol + (volY - e.clientY) / 160); volY = e.clientY; } });
  master.addEventListener("keydown", (e) => { const d = { ArrowUp: .05, ArrowRight: .05, ArrowDown: -.05, ArrowLeft: -.05 }[e.key]; if (d) { e.preventDefault(); setVolume(vol + d); } });
  master.addEventListener("wheel", (e) => { if (document.activeElement === master) { e.preventDefault(); setVolume(vol + (e.deltaY < 0 ? .05 : -.05)); } }, { passive: false });

  /* the keys: 16 white, 11 black, F3 to G5 */
  const kb = place(el("div", "p fm1-keys", inner), 9, 45.5, 78, 14.5);
  const wi = {}; WHITE.forEach((k, i) => { wi[k] = i; });
  const WW = 78 / 16;
  const smalls = {};                             /* the letter printed on a key (the strip's "Key letters"), for the keys the computer's keyboard plays */
  for (let k = 0; k < 27; k++) {
    const white = k in wi, d = el("div", "fm1-k " + (white ? "w" : "b"), kb, { "data-k": String(k), role: "button", "aria-label": keyName(k, W().notes) });
    if (white) { d.style.left = `calc(var(--u)*${wi[k] * WW})`; d.style.width = `calc(var(--u)*${WW})`; }
    else { const cx = (wi[k - 1] + 1) * WW; d.style.left = `calc(var(--u)*${cx - 1.5})`; d.style.width = `calc(var(--u)*3)`; }
    keyEls[k] = d;
  }
  for (const code in TYPE_CODES) smalls[TYPE_CODES[code]] = el("small", "", keyEls[TYPE_CODES[code]]);
  let layout = opt.layout === "azerty" || opt.layout === "qwerty" ? opt.layout : /^(fr|be)\b/i.test(navigator.language || "") ? "azerty" : "qwerty";
  const relabel = () => { for (const code in TYPE_CODES) smalls[TYPE_CODES[code]].textContent = TYPE_LETTERS[layout][code]; };
  relabel();
  if (opt.layout === "auto" && navigator.keyboard && navigator.keyboard.getLayoutMap) {   /* (Chrome and Edge say what the keys print) */
    navigator.keyboard.getLayoutMap().then((m) => { const q = m.get("KeyQ"); if (q) { layout = q.toLowerCase() === "a" ? "azerty" : "qwerty"; relabel(); } }).catch(() => {});
  }
  const keyDown = (k, v) => {
    const d = keyEls[k]; if (!d || d.classList.contains("dn") === !!v) return;
    d.classList.toggle("dn", !!v); x.fm1_key(k, v ? 1 : 0);
  };
  const under = new Map();                      /* pointer -> the key it holds (a slide from key to key plays each) */
  const keyAt = (e) => { const t = document.elementFromPoint(e.clientX, e.clientY); const d = t && t.closest && t.closest(".fm1-k"); return d && kb.contains(d) ? +d.dataset.k : -1; };
  kb.addEventListener("pointerdown", (e) => { kb.setPointerCapture(e.pointerId); wake(); const k = keyAt(e); if (k >= 0) { keyDown(k, 1); under.set(e.pointerId, k); } e.preventDefault(); });
  /* a finger or a mouse that wobbles on a key's edge must not strike the next one: sliding from a key onto another counts only once the
   * pointer is well inside the new key (a quarter of its width from its sides; a black key also an fifth of its height from its foot),
   * and, leaving a black key, clear of it */
  const farIn = (k, e) => {
    const r = keyEls[k].getBoundingClientRect(), black = keyEls[k].classList.contains("b"), mx = Math.max(4, r.width * 0.25), my = black ? Math.max(4, r.height * 0.2) : -1e9;
    return e.clientX >= r.left + mx && e.clientX <= r.right - mx && e.clientY >= r.top + my && e.clientY <= r.bottom - my;
  };
  const clearOf = (k, e) => { const r = keyEls[k].getBoundingClientRect(); return e.clientX < r.left - 4 || e.clientX > r.right + 4 || e.clientY < r.top - 4 || e.clientY > r.bottom + 4; };
  kb.addEventListener("pointermove", (e) => {
    if (!under.has(e.pointerId) && !kb.hasPointerCapture(e.pointerId)) return;
    const k = keyAt(e), old = under.get(e.pointerId);
    if (k !== old) {
      if (k >= 0 && old != null && old >= 0 && (!farIn(k, e) || (keyEls[old].classList.contains("b") && !clearOf(old, e)))) return;   /* (still on the old key's edge: it stays the one that sounds) */
      if (old >= 0 && old != null) keyDown(old, 0);
      if (k >= 0) keyDown(k, 1);
      under.set(e.pointerId, k);
    }
  });
  const kbUp = (e) => { const old = under.get(e.pointerId); if (old >= 0 && old != null) keyDown(old, 0); under.delete(e.pointerId); };
  kb.addEventListener("pointerup", kbUp); kb.addEventListener("pointercancel", kbUp);

  /* the computer's keys */
  let active = opt.keyboard === "always";
  const inside = (e) => root.contains(e.target);
  const onDown = (e) => { if (opt.keyboard !== "always") active = inside(e) ; };
  const typedHeld = {};
  const onKey = (e, down) => {
    if (opt.keyboard === "off" || (!active && opt.keyboard !== "always")) return;
    if (e.ctrlKey || e.metaKey || e.altKey) return;
    const t = e.target; if (t && (t.tagName === "INPUT" || t.tagName === "TEXTAREA" || t.tagName === "SELECT" || t.isContentEditable)) return;
    let k = TYPE_CODES[e.code];
    if (k == null) { if (e.key === " " && opt.keyboard === "always" && !(t && t.tagName === "BUTTON")) { e.preventDefault(); x.fm1_button(12, down ? 1 : 0); btnEls[12].classList.toggle("dn", down); } return; }
    e.preventDefault(); if (down && e.repeat) return;
    if (down) { if (e.shiftKey) k += 12; if (k > 26) return; wake(); typedHeld[e.code] = k; keyDown(k, 1); }
    else { const kk = typedHeld[e.code]; delete typedHeld[e.code]; if (kk != null) keyDown(kk, 0); }
  };
  const kd = (e) => onKey(e, true), ku = (e) => onKey(e, false);
  addEventListener("pointerdown", onDown, true); addEventListener("keydown", kd); addEventListener("keyup", ku);

  /* ---- the strip under the panel */
  let volInput = null, soundBtn = null, hintBtn = null, midiBtn = null, themeSel = null, rb = null, volText = null;
  const applyLang = () => {                      /* the panel's words, in the language chosen (the keys' names too) */
    const w = W();
    root.lang = lang;
    cv.setAttribute("aria-label", w.screen);
    keyEls.forEach((d, k) => d.setAttribute("aria-label", keyName(k, w.notes)));
    if (!opt.controls) return;
    if (volText) volText.nodeValue = w.volume + " ";
    volInput.setAttribute("aria-label", w.volume);
    hintBtn.textContent = w.letters;
    if (midiBtn) midiBtn.textContent = w.midi;
    [w.look, w.paper, w.graphite, w.night].forEach((t, i) => { themeSel.options[i].textContent = t; });
    themeSel.setAttribute("aria-label", w.look.split(":")[0].trim());
    rb.textContent = w.reset;
    sync();
  };
  if (opt.controls) {
    const bar = el("div", "fm1-bar", root), g1 = el("div", "g", bar), g2b = el("div", "g", bar);
    soundBtn = el("button", "", g1, { type: "button", "aria-pressed": "false" }); soundBtn.textContent = W().soundOff;
    const vl = el("label", "g", g1); volText = document.createTextNode(W().volume + " "); vl.append(volText); volInput = el("input", "", vl, { type: "range", min: "0", max: "100", value: "80", "aria-label": W().volume });
    hintBtn = el("button", "", g2b, { type: "button", "aria-pressed": "false" }); hintBtn.textContent = W().letters;
    if (navigator.requestMIDIAccess) { midiBtn = el("button", "", g2b, { type: "button", "aria-pressed": "false" }); midiBtn.textContent = W().midi; }
    themeSel = el("select", "", g2b, { "aria-label": W().look.split(":")[0].trim() });
    ["auto", "paper", "graphite", "night"].forEach((v) => { el("option", "", themeSel, { value: v }); });
    themeSel.value = opt.theme;
    rb = el("button", "", g2b, { type: "button" });
    volInput.addEventListener("input", () => setVolume(+volInput.value / 100));
    soundBtn.addEventListener("click", () => setSound(!soundOn));
    hintBtn.addEventListener("click", () => { const on = root.classList.toggle("hints"); hintBtn.setAttribute("aria-pressed", String(on)); });
    themeSel.addEventListener("change", () => setTheme(themeSel.value));
    rb.addEventListener("click", () => reset());
    midiBtn && midiBtn.addEventListener("click", () => setMidi(midiBtn.getAttribute("aria-pressed") !== "true"));
  }

  /* ---- the sound */
  let ctx = null, node = null, gain = null, soundOn = !!opt.sound, audioT0 = 0, fakeT0 = 0, wantAudio = !!opt.sound, wallT0 = performance.now(), wallMs0 = 0, mode = "wall";
  const rebase = () => { wallT0 = performance.now(); wallMs0 = x.fm1_ms_now(); if (ctx && ctx.state === "running") { audioT0 = ctx.currentTime; fakeT0 = wallMs0; } };
  let rsPos = 0, rsLast = [0, 0];
  const ensureAudio = async () => {
    if (ctx || !wantAudio) return;
    try {
      const AC = window.AudioContext || window.webkitAudioContext;
      try { ctx = new AC({ sampleRate: FS, latencyHint: "interactive" }); } catch (e) { ctx = new AC({ latencyHint: "interactive" }); }
      const blob = new Blob([WORKLET], { type: "application/javascript" }), u = URL.createObjectURL(blob);
      await ctx.audioWorklet.addModule(u); URL.revokeObjectURL(u);
      node = new AudioWorkletNode(ctx, "fm1-out", { numberOfInputs: 0, outputChannelCount: [2] });
      gain = ctx.createGain(); gain.gain.value = vol; node.connect(gain).connect(ctx.destination);
      if (ctx.state !== "running") await ctx.resume();
      rebase(); rsPos = 0;
      sync();
    } catch (e) { ctx = null; node = null; wantAudio = false; sync(); }
  };
  const sync = () => {
    const run = !!ctx && ctx.state === "running" && soundOn;
    if (soundBtn) { soundBtn.textContent = run ? W().soundOn : soundOn ? W().soundTouch : W().soundOff; soundBtn.setAttribute("aria-pressed", String(run)); }
  };
  const setSound = (on) => {
    soundOn = !!on; wantAudio = soundOn;
    if (soundOn) { ensureAudio().then(async () => { if (ctx && ctx.state !== "running") await ctx.resume(); rebase(); sync(); }); }
    else { if (ctx) ctx.suspend(); }
    sync();
  };
  const wake = () => { if (soundOn) { if (!ctx) ensureAudio(); else if (ctx.state !== "running") ctx.resume().then(() => { rebase(); sync(); }); } };
  const pump = () => {                          /* the frames the machine made since last time -> the worklet (resampled if the page's rate is not 44100) */
    const w = x.fm1_audio_w(), cap = x.fm1_audio_cap();
    let from = readAt; if (w - from > cap) from = w - cap + 1;
    readAt = w;
    const n = w - from; if (n <= 0) return 0;
    const a = new Int16Array(mem.buffer, x.fm1_audio(), 2 * cap);
    let peak = 0;
    const ratio = FS / (ctx ? ctx.sampleRate : FS);
    let out;
    if (!ctx || Math.abs(ratio - 1) < 1e-6) {
      out = new Float32Array(2 * n);
      for (let i = 0; i < n; i++) { const j = 2 * ((from + i) & (cap - 1)); const l = a[j], r = a[j + 1]; out[2 * i] = l / 32768; out[2 * i + 1] = r / 32768; const m = Math.abs(l); if (m > peak) peak = m; }
    } else {
      const m = Math.floor((n - 1 - rsPos) / ratio) + 1; out = new Float32Array(2 * Math.max(0, m));
      for (let o = 0; o < m; o++) {
        const p = rsPos + o * ratio, i0 = Math.floor(p), f = p - i0;
        const j0 = 2 * ((from + i0) & (cap - 1)), j1 = 2 * ((from + Math.min(i0 + 1, n - 1)) & (cap - 1));
        out[2 * o] = (a[j0] + (a[j1] - a[j0]) * f) / 32768; out[2 * o + 1] = (a[j0 + 1] + (a[j1 + 1] - a[j0 + 1]) * f) / 32768;
        const mm = Math.abs(a[j0]); if (mm > peak) peak = mm;
      }
      rsPos = rsPos + m * ratio - n;
    }
    if (node && ctx.state === "running" && soundOn) node.port.postMessage(out, [out.buffer]);
    return peak / 32768;
  };

  /* ---- the loop: the machine runs one step a millisecond of its own clock, paced by the sound's clock when there is one */
  let raf = 0, lv = 0, dead = false;
  const frame = () => {
    if (dead) return;
    raf = requestAnimationFrame(frame);
    const ms = x.fm1_ms_now();
    const audioOn = !!ctx && ctx.state === "running" && soundOn;
    if (audioOn !== (mode === "audio")) { mode = audioOn ? "audio" : "wall"; rebase(); }
    const target = audioOn ? fakeT0 + (ctx.currentTime - audioT0) * 1000 + LEAD_MS : wallMs0 + (performance.now() - wallT0);
    let n = Math.floor(target - ms);
    if (n > 400) { rebase(); n = audioOn ? LEAD_MS : 0; }
    if (n < 0) n = 0; if (n > 160) n = 160;
    for (let i = 0; i < n; i++) x.fm1_step();
    const peak = pump(); lv = Math.max(peak, lv * 0.9); inner.style.setProperty("--lv", Math.min(1, lv * 1.4).toFixed(3));
    paint();
    if (performance.now() - lastSave > 1000) { lastSave = performance.now(); keep(); }
  };
  let lo0 = -1, hi0 = -1, gl0 = -1, gh0 = -1;
  const paint = () => {
    const f = new Uint16Array(mem.buffer, x.fm1_fb(), 240 * 240);
    for (let i = 0; i < f.length; i++) { const c = f[i]; px32[i] = 0xFF000000 | (((c & 31) * 255 / 31) << 16) | ((((c >> 5) & 63) * 255 / 63) << 8) | ((c >> 11) * 255 / 31); }
    g2.putImageData(img, 0, 0);
    const lo = x.fm1_leds_lo() >>> 0, hi = x.fm1_leds_hi() >>> 0, gl = x.fm1_glow_lo() >>> 0, gh = x.fm1_glow_hi() >>> 0;
    if (lo !== lo0 || hi !== hi0 || gl !== gl0 || gh !== gh0) {
      lo0 = lo; hi0 = hi; gl0 = gl; gh0 = gh;
      const bit = (id, l, h) => id < 32 ? (l >>> id) & 1 : (h >>> (id - 32)) & 1;
      for (let id = 0; id < 14; id++) leds[id].className = "p fm1-led" + (bit(id, lo, hi) ? " on" : bit(id, gl, gh) ? " dim" : "");
      for (let k = 0; k < 27; k++) { const d = keyEls[k], id = 14 + k, on = bit(id, lo, hi), dm = !on && bit(id, gl, gh); d.classList.toggle("on", !!on); d.classList.toggle("dim", !!dm); }
    }
    for (const id in knobs) { const s = knobs[id]; if (s.glow > 0) { s.glow = Math.max(0, s.glow - 0.03); s.k.style.setProperty("--g", s.glow.toFixed(2)); } }
  };
  const setMidi = async (on) => {
    if (!on) { midiIns.forEach((i) => (i.onmidimessage = null)); midiIns = []; midiBtn && midiBtn.setAttribute("aria-pressed", "false"); return; }
    try {
      const acc = await navigator.requestMIDIAccess();
      acc.inputs.forEach((i) => { i.onmidimessage = (e) => { const d = e.data; if (d.length >= 1 && d[0] < 0xF0 || d[0] >= 0xF8) x.fm1_midi(d[0], d[1] || 0, d[2] || 0); }; midiIns.push(i); });
      midiBtn && midiBtn.setAttribute("aria-pressed", "true");
    } catch (e) { midiBtn && midiBtn.setAttribute("aria-pressed", "false"); }
  };
  let midiIns = [];
  const reset = () => {
    try { localStorage.removeItem(STORE_KEY); } catch (e) { /* nothing kept */ }
    for (const k of keyEls) k.classList.remove("dn", "on", "dim");
    for (const b of btnEls) b && b.classList.remove("dn");
    boot(); rebase(); if (node) node.port.postMessage(0);
    lo0 = hi0 = gl0 = gh0 = -1;
  };
  const onVis = () => { if (!document.hidden) { rebase(); if (node) node.port.postMessage(0); } };
  document.addEventListener("visibilitychange", onVis);

  setVolume(vol);
  if (opt.midi) setMidi(true);
  applyLang();
  sync();
  raf = requestAnimationFrame(frame);

  const api = {
    el: root, version: VERSION,
    get ms() { return x.fm1_ms_now(); },
    get audio() { return ctx ? ctx.state : "none"; },
    get level() { return lv; },
    press(name, ms = 90) { const b = BUTTONS.find((q) => q[0] === name); if (!b) return; x.fm1_button(b[1], 1); setTimeout(() => x.fm1_button(b[1], 0), ms); },
    key(k, down) { keyDown(k, down ? 1 : 0); },
    tap(px, py, back = false) { return tapScreen(px, py, !!back); },               /* a click at (px, py) of the 240 x 240 screen */
    rows() { const o = []; for (let i = 0, n = x.fm1_rows_n(); i < n; i++) o.push({ y: x.fm1_row_y(i), h: x.fm1_row_h(i), cur: !!x.fm1_row_cur(i) }); return o; },   /* what a click can reach on this page */
    chips() { const o = []; for (let i = 0, n = x.fm1_chips_n(); i < n; i++) o.push({ x: x.fm1_chip_x(i), y: x.fm1_chip_y(i), w: x.fm1_chip_w(i), h: 16, on: !!x.fm1_chip_on(i) }); return o; },
    setLang(l) { if (WORDS[l]) { lang = l; applyLang(); } },
    get lang() { return lang; },
    knob(name, n) { const s = knobs[KNOBS[name]]; if (s) { x.fm1_knob(s.id, n); s.pos += n; s.glow = 1; s.k.style.setProperty("--a", (s.pos * 14) % 360 + "deg"); } },
    midi(st, d1, d2) { x.fm1_midi(st, d1, d2); },
    screenshot() { return cv.toDataURL("image/png"); },
    setTheme, setVolume, setSound, reset,
    step(n) { for (let i = 0; i < n; i++) x.fm1_step(); paint(); },
    destroy() { dead = true; cancelAnimationFrame(raf); removeEventListener("pointerdown", onDown, true); removeEventListener("keydown", kd); removeEventListener("keyup", ku); document.removeEventListener("visibilitychange", onVis); if (ctx) ctx.close(); setMidi(false); keep(); root.remove(); },
  };
  return api;
}
export default mountFM1;
