// app.js - runs the FRACTAL//FIELD program (WebAssembly, in ffweb.wasm.js) in this page.
// The program is the sketch compiled with a browser hardware layer (web/hal_web.h in the sources).
// This file is that layer's other half: screen, stylus, storage, the board keys and the bench controls.
(function () {
"use strict";

const W = 320, H = 240;
const $ = (id) => document.getElementById(id);
const canvas = $("screen");
const ctx = canvas.getContext("2d");
const img = ctx.createImageData(W, H);
const out32 = new Uint32Array(img.data.buffer);
const lut = new Uint32Array(65536);          // RGB565 to screen colour, for the current backlight and inversion
let lutKey = "";
const enc = new TextEncoder(), dec = new TextDecoder();

// Can this browser pause a WebAssembly call? Then the geometry task runs in steps, as on the board.
const canPause = !window.__ffNoPause && typeof WebAssembly === "object" &&
  typeof WebAssembly.Suspending === "function" && typeof WebAssembly.promising === "function";

let wasmModule = null;
let cur = null;                              // the board that is switched on
let slow = false;
let downloads = null;

// ---------------------------------------------------------------- what the board keeps
// kind 0 = settings memory, 1 = internal flash, 2 = microSD card. Kept in this browser where allowed.
const store = [new Map(), new Map(), new Map()];
const LS = "fractalfield.v1/";
const KEEP_MAX = 60000;                      // larger files (exported pictures) stay in the page only
function b64(bytes) {
  let s = "";
  for (let i = 0; i < bytes.length; i += 0x8000) s += String.fromCharCode.apply(null, bytes.subarray(i, i + 0x8000));
  return btoa(s);
}
function unb64(text) {
  const b = atob(text), a = new Uint8Array(b.length);
  for (let i = 0; i < b.length; i++) a[i] = b.charCodeAt(i);
  return a;
}
function keepPut(kind, key, bytes) {
  if (bytes.length > KEEP_MAX) return;
  try { localStorage.setItem(LS + kind + ":" + key, b64(bytes)); } catch (e) { /* not allowed or full: the page still works */ }
}
function keepDel(kind, key) { try { localStorage.removeItem(LS + kind + ":" + key); } catch (e) {} }
function keepLoad(hotData) {
  let found = 0;
  try {
    for (let i = 0; i < localStorage.length; i++) {
      const k = localStorage.key(i);
      if (!k || !k.startsWith(LS)) continue;
      const kind = Number(k.charAt(LS.length));
      if (kind >= 0 && kind < 3) { store[kind].set(k.slice(LS.length + 2), unb64(localStorage.getItem(k))); found++; }
    }
  } catch (e) {}
  if (!found && hotData && Array.isArray(hotData.store)) {
    for (const item of hotData.store) {
      try { if (item[0] >= 0 && item[0] < 3) store[item[0]].set(String(item[1]), unb64(item[2])); } catch (e) {}
    }
  }
}
function keepErase() {
  for (const m of store) m.clear();
  try {
    const gone = [];
    for (let i = 0; i < localStorage.length; i++) { const k = localStorage.key(i); if (k && k.startsWith(LS)) gone.push(k); }
    gone.forEach((k) => localStorage.removeItem(k));
  } catch (e) {}
}

// ---------------------------------------------------------------- program memory helpers
function bytesAt(m, p, n) { return new Uint8Array(m.ex.memory.buffer, p, n); }
function textAt(m, p) {
  const u = new Uint8Array(m.ex.memory.buffer);
  let e = p;
  while (u[e]) e++;
  return dec.decode(u.subarray(p, e));
}
function putText(m, s) {                     // returns a pointer the caller frees
  const b = enc.encode(s), p = m.ex.ff_alloc(b.length + 1);
  const u = new Uint8Array(m.ex.memory.buffer);
  u.set(b, p); u[p + b.length] = 0;
  return p;
}

// ---------------------------------------------------------------- geometry task rests
const chan = new MessageChannel();
let chanDone = null;
chan.port1.onmessage = () => { const f = chanDone; chanDone = null; if (f) f(); };
function shortBreak() {
  if (slow) return new Promise((res) => setTimeout(res, 24));
  return new Promise((res) => { chanDone = res; chan.port2.postMessage(0); });
}
function untilWoken(m, ms) {
  return new Promise((res) => {
    let done = false;
    const fin = () => { if (!done) { done = true; if (m.wake === fin) m.wake = null; res(); } };
    m.wake = fin;
    setTimeout(fin, ms);
  });
}

function makeImports(m) {
  // The task has a stack of its own. Its position is exchanged with the main program's each time it rests.
  async function park(ms) {
    const ex = m.ex;
    m.taskSP = ex.ff_sp_get(); ex.ff_sp_set(m.mainSP); m.inTask = false;
    if (ms > 0) await untilWoken(m, ms); else await shortBreak();
    if (m.dead) await new Promise(() => {});           // this board was switched off: its task never goes on
    m.mainSP = ex.ff_sp_get(); ex.ff_sp_set(m.taskSP); m.inTask = true;
  }
  const env = {
    js_now: () => performance.now() - m.t0,
    js_epoch: () => Date.now() / 1000,
    js_seed: () => (Math.random() * 0x7fffffff) | 0,
    js_log: (p, n) => { if (m.ex) console.log("[board] " + dec.decode(bytesAt(m, p, n)).trimEnd()); },
    js_store_put: (kind, kp, dp, len) => {
      const key = textAt(m, kp), data = bytesAt(m, dp, len).slice();
      store[kind].set(key, data);
      keepPut(kind, key, data);
      if (kind > 0 && key.startsWith("/ff/img/")) showPictures();
    },
    js_store_del: (kind, kp) => {
      const key = textAt(m, kp);
      store[kind].delete(key);
      keepDel(kind, key);
      if (kind > 0 && key.startsWith("/ff/img/")) showPictures();
    },
    js_wake: () => { if (m.wake) m.wake(); },
    js_park: m.pause ? new WebAssembly.Suspending(park) : () => {},
  };
  const wasi = {                                         // the C library's console output, nothing else
    fd_close: () => 0,
    fd_seek: () => 70,
    fd_write: (fd, iov, n, done) => {
      const v = new DataView(m.ex.memory.buffer);
      let total = 0, text = "";
      for (let i = 0; i < n; i++) {
        const p = v.getUint32(iov + i * 8, true), len = v.getUint32(iov + i * 8 + 4, true);
        text += dec.decode(bytesAt(m, p, len)); total += len;
      }
      if (text.trim()) console.log("[board] " + text.trimEnd());
      v.setUint32(done, total, true);
      return 0;
    },
  };
  return { env: env, wasi_snapshot_preview1: wasi };
}

// ---------------------------------------------------------------- power
async function power() {
  if (cur) cur.dead = true;
  const m = { dead: false, pause: canPause, t0: performance.now(), ex: null, wake: null, inTask: false, mainSP: 0, taskSP: 0, last: -1e9 };
  cur = m;
  ctx.fillStyle = "#000"; ctx.fillRect(0, 0, W, H);
  phase = { down: false, x: 0, y: 0, frames: 99 }; queue.length = 0;
  try {
    const inst = await WebAssembly.instantiate(wasmModule, makeImports(m));
    if (m.dead) return;
    const ex = m.ex = inst.exports;
    if (ex._initialize) ex._initialize();
    for (let kind = 0; kind < 3; kind++) {
      for (const [key, data] of store[kind]) {
        const kp = putText(m, key), dp = ex.ff_alloc(data.length);
        new Uint8Array(ex.memory.buffer).set(data, dp);
        ex.ff_store_load(kind, kp, dp, data.length);
        ex.ff_free(kp); ex.ff_free(dp);
      }
    }
    applyBench(m);
    ex.ff_begin(m.pause ? 1 : 0);
    if (m.pause) {
      const task = WebAssembly.promising(ex.ff_worker_main);
      m.mainSP = ex.ff_sp_get(); ex.ff_sp_set(ex.ff_worker_stack()); m.inTask = true;
      task().then(() => {}, (e) => fail(m, e));          // comes back at the task's first rest
      if (m.inTask) { ex.ff_sp_set(m.mainSP); m.inTask = false; }
    }
    setStatus("run", m.pause ? "Running" : "Running, one-step drawing");
    requestAnimationFrame((t) => frame(m, t));
  } catch (e) { fail(m, e); }
}
function fail(m, e) {
  if (m !== cur || m.dead) return;
  m.dead = true;
  console.error(e);
  setStatus("stop", "Stopped");
  $("hint").textContent = "The program stopped: " + (e && e.message ? e.message : String(e)) + ". Press RST to restart.";
}
function setStatus(state, text) { const s = $("status"); s.dataset.state = state; s.textContent = text; }

// ---------------------------------------------------------------- one frame
function frame(m, ts) {
  if (m.dead || m !== cur) return;
  try {
    if (!slow || ts - m.last >= 48) {                    // Slow: 20 pictures per second
      m.last = ts;
      stylusStep();
      m.ex.ff_touch(phase.down ? 1 : 0, phase.x, phase.y);
      const restart = m.ex.ff_frame();
      show(m);
      if (restart) { power(); return; }                  // the sketch asked for a restart
    }
  } catch (e) { fail(m, e); return; }
  requestAnimationFrame((t) => frame(m, t));
}
function show(m) {
  const ex = m.ex, bl = ex.ff_get(0), inv = ex.ff_get(1), key = bl + ":" + inv;
  if (key !== lutKey) {
    lutKey = key;
    const k = bl <= 0 ? 0 : Math.min(1, 0.3 + 0.7 * bl / 80);       // 80 % and above shows at full strength
    for (let c = 0; c < 65536; c++) {
      const v = inv ? c ^ 0xffff : c;
      const r = Math.round(((v >> 11) & 31) * 255 / 31 * k), g = Math.round(((v >> 5) & 63) * 255 / 63 * k), b = Math.round((v & 31) * 255 / 31 * k);
      lut[c] = 0xff000000 | (b << 16) | (g << 8) | r;
    }
  }
  const fb = new Uint16Array(ex.memory.buffer, ex.ff_fb(), W * H);
  for (let i = 0; i < W * H; i++) out32[i] = lut[fb[i]];
  ctx.putImageData(img, 0, 0);
}

// ---------------------------------------------------------------- stylus
// Presses are handed on one after the other and each lasts a few frames, so a quick click is still
// a tap for the sketch's touch filter and two quick clicks are still two taps.
let phase = { down: false, x: 0, y: 0, frames: 99 };
const queue = [];
function stylusStep() {
  phase.frames++;
  if (queue.length && phase.frames >= (phase.down ? 4 : 2)) { phase = queue.shift(); phase.frames = 0; }
}
function at(e) {
  const r = canvas.getBoundingClientRect();
  return { x: Math.max(0, Math.min(W - 1, Math.floor((e.clientX - r.left) * W / r.width))),
           y: Math.max(0, Math.min(H - 1, Math.floor((e.clientY - r.top) * H / r.height))) };
}
function lastDown() {
  const last = queue.length ? queue[queue.length - 1] : phase;
  return last.down ? last : null;
}
canvas.addEventListener("pointerdown", (e) => {
  if (e.button > 0) return;
  e.preventDefault();
  try { canvas.setPointerCapture(e.pointerId); } catch (err) {}
  const p = at(e);
  if (!lastDown()) queue.push({ down: true, x: p.x, y: p.y, frames: 0 });
});
canvas.addEventListener("pointermove", (e) => {
  const d = lastDown();
  if (!d) return;
  const p = at(e); d.x = p.x; d.y = p.y;
});
function lift() {
  const d = lastDown();
  if (d) queue.push({ down: false, x: d.x, y: d.y, frames: 0 });
}
canvas.addEventListener("pointerup", lift);
canvas.addEventListener("pointercancel", lift);
canvas.addEventListener("contextmenu", (e) => e.preventDefault());

// ---------------------------------------------------------------- board keys and bench controls
// BOOT is a key that stays down until it is pressed again, so it can be used together with RST or the stylus.
function bootHeld() { return $("boot").getAttribute("aria-pressed") === "true"; }
const HINT = "RST restarts the board. Press BOOT while the title is on screen to open the touch setup.";
$("boot").addEventListener("click", () => {
  $("boot").setAttribute("aria-pressed", bootHeld() ? "false" : "true");
  if (cur && cur.ex && !cur.dead) cur.ex.ff_set(4, bootHeld() ? 1 : 0);
  if ($("status").dataset.state !== "stop") $("hint").textContent = bootHeld() ? "BOOT is held down. Press BOOT again to let go." : HINT;
});
$("rst").addEventListener("click", () => {
  if (bootHeld()) {                                      // as on the board: reset with BOOT held starts the loader, not the sketch
    if (cur) cur.dead = true;
    cur = null;
    ctx.fillStyle = "#000"; ctx.fillRect(0, 0, W, H);
    setStatus("stop", "Download mode");
    $("hint").textContent = "BOOT was held during the reset, so the board waits for an upload and the sketch does not run. Let go of BOOT, then press RST.";
    return;
  }
  $("hint").textContent = HINT;
  power();
});

function applyBench(m) {
  if (!m || !m.ex) return;
  m.ex.ff_set(0, $("sd").checked ? 1 : 0);
  m.ex.ff_set(1, Number($("nets").value));
  m.ex.ff_set(2, Number($("ble").value));
  m.ex.ff_set(3, slow ? 6 : 80);                         // work time between rests: 0.6 ms or 8 ms
  m.ex.ff_set(4, bootHeld() ? 1 : 0);
}
function benchChanged() {
  $("netsOut").textContent = $("nets").value;
  $("bleOut").textContent = $("ble").value;
  slow = $("timing").value === "slow" && canPause;
  applyBench(cur && !cur.dead ? cur : null);
  try { localStorage.setItem(LS + "bench", JSON.stringify(benchState())); } catch (e) {}
}
function benchState() { return { timing: $("timing").value, nets: Number($("nets").value), ble: Number($("ble").value), sd: $("sd").checked }; }
function benchRestore(b) {
  if (!b || typeof b !== "object") return;
  if (b.timing === "fast" || b.timing === "slow") $("timing").value = b.timing;
  if (Number.isFinite(b.nets)) $("nets").value = String(Math.max(0, Math.min(40, b.nets)));
  if (Number.isFinite(b.ble)) $("ble").value = String(Math.max(0, Math.min(300, b.ble)));
  if (typeof b.sd === "boolean") $("sd").checked = b.sd;
}
["timing", "nets", "ble"].forEach((id) => $(id).addEventListener("input", benchChanged));
$("sd").addEventListener("change", () => {
  benchChanged();
  $("storeNote").textContent = $("sd").checked ? "Card in. On the board: Settings, Look for a card (or RST)." : "Card pulled.";
});

let eraseTimer = 0;
$("erase").addEventListener("click", () => {
  const b = $("erase");
  if (b.dataset.armed !== "1") {
    b.dataset.armed = "1"; b.textContent = "Press again to erase";
    eraseTimer = setTimeout(() => { b.dataset.armed = ""; b.textContent = "Erase board and card"; }, 4000);
    return;
  }
  clearTimeout(eraseTimer);
  b.dataset.armed = ""; b.textContent = "Erase board and card";
  keepErase(); showPictures();
  $("storeNote").textContent = "Erased. The board starts as new.";
  power();
});

// ---------------------------------------------------------------- exported pictures
const picUrls = new Map();
function showPictures() {
  const box = $("pics");
  const names = [];
  for (let kind = 1; kind < 3; kind++) for (const key of store[kind].keys()) if (key.startsWith("/ff/img/")) names.push([kind, key]);
  for (const [id, url] of picUrls) { if (!names.some((n) => n[0] + n[1] === id)) { URL.revokeObjectURL(url); picUrls.delete(id); } }
  box.textContent = "";
  for (const [kind, key] of names) {
    const id = kind + key, data = store[kind].get(key), name = key.slice(8);
    if (!picUrls.has(id)) picUrls.set(id, URL.createObjectURL(new Blob([data], { type: "image/png" })));
    const fig = document.createElement("figure");
    fig.style.cssText = "margin:0;display:flex;flex-direction:column;gap:4px;font-size:12px;max-width:128px";
    const im = document.createElement("img");
    im.src = picUrls.get(id); im.alt = name; im.width = 128; im.height = 96;
    im.style.cssText = "max-width:100%;height:auto;border:1px solid var(--line);border-radius:4px";
    const cap = document.createElement("figcaption");
    cap.textContent = name + (kind === 2 ? " (card)" : " (flash)");
    cap.style.cssText = "overflow-wrap:anywhere;color:var(--muted)";
    fig.append(im, cap);
    if (downloads) {
      const save = document.createElement("button");
      save.type = "button"; save.className = "btn"; save.textContent = "Save";
      save.addEventListener("click", () => {
        downloads.save({ filename: name, data: data.slice() }).then(() => { cap.textContent = name + " saved"; },
          (err) => { cap.textContent = name + (err && err.code === "declined" ? " not saved" : " could not be saved here"); });
      });
      fig.append(save);
    }
    box.append(fig);
  }
  $("picsNote").textContent = names.length ? "Kept until this page is closed." : "None yet. On artwork: Quick Controls, Save, Save Image (PNG).";
}

// ---------------------------------------------------------------- screen size
// The largest of these scales at which the whole screen fits beside the controls and under the header.
const SCALES = [3, 2.5, 2, 1.75, 1.5, 1.25, 1];
function fit() {
  const two = window.innerWidth > 860;
  const availW = (two ? window.innerWidth - 40 - 24 - 300 : window.innerWidth - 32) - 44;
  const head = document.querySelector(".top");
  const availH = window.innerHeight - (head ? head.offsetHeight : 56) - 48;
  let s;
  if (availW < W) s = Math.max(0.5, availW / W);
  else s = SCALES.find((v) => v * W <= availW && (v * H <= availH || v === 1)) || 1;
  canvas.style.width = Math.round(W * s) + "px";
  canvas.style.height = Math.round(H * s) + "px";
  canvas.classList.toggle("sharp", Number.isInteger(s));
}
window.addEventListener("resize", fit);

// ---------------------------------------------------------------- start
function start(hotData) {
  fit();
  keepLoad(hotData);
  let bench = hotData && hotData.bench;
  try { bench = bench || JSON.parse(localStorage.getItem(LS + "bench") || "null"); } catch (e) {}
  benchRestore(bench);
  if (!canPause) {
    $("timing").value = "fast"; $("timing").disabled = true;
    $("timingNote").textContent = "This browser cannot pause the geometry task, so each picture is computed in one step and Slow is not offered. Chrome and Edge show the stepwise build-up.";
  }
  benchChanged();
  showPictures();
  if (typeof WebAssembly !== "object" || !window.FFWEB_WASM) { setStatus("stop", "Stopped"); $("hint").textContent = "This view does not allow WebAssembly, which the simulator needs."; return; }
  WebAssembly.compile(unb64(window.FFWEB_WASM)).then((mod) => { wasmModule = mod; return power(); })
    .catch((e) => { console.error(e); setStatus("stop", "Stopped"); $("hint").textContent = "The program could not be loaded: " + (e && e.message ? e.message : e); });
  if (window.claude && typeof window.claude.use === "function") {
    window.claude.use("downloads").then((d) => { downloads = d; if (d) showPictures(); }, () => {});
  }
}
// Kept across a republish of this page: the bench settings and the board's small files.
function snapshot() {
  const list = [];
  let total = 0;
  for (let kind = 0; kind < 3; kind++) for (const [key, data] of store[kind]) {
    if (data.length > 16000 || total + data.length > 300000) continue;
    total += data.length; list.push([kind, key, b64(data)]);
  }
  return { bench: benchState(), store: list };
}
window.__ff = {                                           // for test scripts
  state: () => (cur && cur.ex && !cur.dead ? JSON.parse(textAt(cur, cur.ex.ff_state())) : null),
  mode: () => (canPause ? "steps" : "one"),
  alive: () => !!(cur && cur.ex && !cur.dead),
};
const hot = window.claude && window.claude.hot;
if (hot && hot.snapshot) hot.snapshot(snapshot);
if (hot && hot.ready) hot.ready(start); else start((hot && hot.data) || {});
})();
