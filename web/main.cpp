// Browser build of FRACTAL//FIELD. Compiles the unchanged sketch headers to WebAssembly.
// The page (app.js) calls the ff_* functions below. Not part of the sketch.
#include "config.h"
#include "hal.h"
#include "gfx.h"
#include "render.h"
#include "app.h"
#define WEB_EXPORT(name) __attribute__((export_name(#name)))

// Without a pausable geometry task: run the waiting job in one piece. Same steps as renderWorker().
static uint32_t webGen = 0;
static void webPumpSync() {
  static RenderJob job;
  if (rjReqGen == webGen) return;
  job = rjPending; webGen = rjReqGen;
  if (job.startStep) renderRun(job, webGen);
  if (rjReqGen == webGen) rjDoneGen = webGen;
}

alignas(16) static uint8_t webWorkerStack[262144];      // the geometry task's own stack

static const char* webPageName() {
  struct { const Page* p; const char* n; } t[] = { { &PAGE_SPLASH, "splash" }, { &PAGE_MENU, "menu" }, { &PAGE_CONSOLE, "console" }, { &PAGE_ART, "art" }, { &PAGE_STOPS, "stops" },
    { &PAGE_MORE, "more" }, { &PAGE_SAVE, "save" }, { &PAGE_GALLERY, "gallery" }, { &PAGE_PREVIEW, "preview" }, { &PAGE_RF, "rf" }, { &PAGE_SETTINGS, "settings" }, { &PAGE_HELP, "help" },
    { &PAGE_CALIB, "calib" }, { &PAGE_COLTEST, "coltest" }, { &PAGE_CLOCK, "clock" }, { &PAGE_CLOCKSET, "clockset" }, { &PAGE_TIMESET, "timeset" }, { &PAGE_WIFI, "wifi" }, { &PAGE_PAD, "pad" }, { &PAGE_FRACT, "fract" },
    { &PAGE_GAME, "game" }, { &PAGE_GAMEMENU, "gamemenu" }, { &PAGE_PICK, "pick" }, { &PAGE_KB, "kb" }, { &PAGE_CONFIRM, "confirm" } };
  for (auto& e : t) if (e.p == pageCur) return e.n;
  return "?";
}

extern "C" {
WEB_EXPORT(ff_alloc) void* ff_alloc(int n) { return malloc((size_t)(n > 0 ? n : 1)); }
WEB_EXPORT(ff_free)  void  ff_free(void* p) { free(p); }

// The page hands over what it kept from earlier runs, before ff_begin. kind 0 settings, 1 flash, 2 card.
WEB_EXPORT(ff_store_load) void ff_store_load(int kind, const char* key, const uint8_t* data, int len) {
  std::vector<uint8_t> v(data, data + (len > 0 ? len : 0));
  if (kind == 0) webPrefs[key] = v; else if (kind == 1 || kind == 2) webVol[kind - 1][key] = v;
}

// what: 0 card inserted, 1 Wi-Fi networks nearby, 2 Bluetooth adverts per second, 3 work time of the geometry task between rests in 0.1 ms,
//       4 BOOT key held
WEB_EXPORT(ff_set) void ff_set(int what, int v) {
  switch (what) {
    case 0: webSdPresent = v != 0; if (!webSdPresent) halVolOk[1] = false; break;      // a pulled card is gone at once
    case 1: webWifiNets = v < 0 ? 0 : (v > 250 ? 250 : v); break;
    case 2: webBleRate = v < 0 ? 0 : v; webBleDevs = v <= 0 ? 0 : 2 + v / 5; break;
    case 3: webSliceMs = (double)v * 0.1; break;
    case 4: webBoot = v != 0; break;
    default: break;
  }
}

WEB_EXPORT(ff_begin) void ff_begin(int async) {
  webAsync = async;
  // The stylus is exact here, so the touch setup is stored ready-made on a new "board".
  // It is worked out by the sketch's own calSolve from three points of the simulated panel.
  Cal c;
  if (!(halPrefGet("cal", &c, sizeof(c)) && c.valid)) {
    const float s[3][2] = { { 40, 40 }, { 280, 120 }, { 160, 200 } };
    float r[3][2];
    for (int i = 0; i < 3; i++) { r[i][0] = (float)webRawA((int)s[i][0]); r[i][1] = (float)webRawB((int)s[i][1]); }
    memset(&c, 0, sizeof(c));
    if (calSolve(r, s, c)) { c.valid = 1; halPrefPut("cal", &c, sizeof(c)); }
  }
  appBegin();
}
WEB_EXPORT(ff_frame) int ff_frame() { appLoop(); return webRestart ? 1 : 0; }
WEB_EXPORT(ff_touch) void ff_touch(int down, int x, int y) {
  webTouchDown = down != 0;
  webTx = x < 0 ? 0 : (x >= SCREEN_W ? SCREEN_W - 1 : x);
  webTy = y < 0 ? 0 : (y >= SCREEN_H ? SCREEN_H - 1 : y);
}
WEB_EXPORT(ff_fb) const uint16_t* ff_fb() { return webFb; }
// what: 0 backlight percent, 1 colours inverted, 2 display asleep, 3 geometry task at rest, 4 pushes outside the screen
WEB_EXPORT(ff_get) int ff_get(int what) {
  switch (what) {
    case 0: return webBacklight;
    case 1: return webInverted ? 1 : 0;
    case 2: return appAsleep ? 1 : 0;
    case 3: return renderIdle() ? 1 : 0;
    case 4: return (int)webPushBad;
    default: return 0;
  }
}
WEB_EXPORT(ff_worker_main)  void ff_worker_main() { webInTask = true; if (webWorkerFn) webWorkerFn(nullptr); webInTask = false; }
WEB_EXPORT(ff_worker_stack) uint32_t ff_worker_stack() { return (uint32_t)(uintptr_t)(webWorkerStack + sizeof(webWorkerStack)); }

// a short status text for the test scripts
WEB_EXPORT(ff_state) const char* ff_state() {
  static char b[1000];
  uint32_t fh = fnv1a(fld, (size_t)FW * FH);
  int zero = 0; for (int i = 0; i < FW * FH; i++) zero += fld[i] == 0;
  int shots = 0; for (int i = 0; gtm && i < GT_MAX_SHOT; i++) shots += gm.s[i].live && !gm.s[i].foe;
  snprintf(b, sizeof(b), "{\"page\":\"%s\",\"fw\":%d,\"fh\":%d,\"idle\":%d,\"step\":%d,\"fieldHash\":%u,\"interior\":%d,\"toast\":\"%s\",\"gal\":%d,\"curFile\":%d,\"curName\":\"%s\","
           "\"presetA\":%d,\"palA\":%d,\"frozen\":%d,\"dock\":%d,\"clk\":%d,\"epoch\":%u,\"rfMode\":%d,\"btKept\":%d,\"nets\":%.1f,\"bleRate\":%.1f,\"sd\":%d,\"bl\":%d,\"pushBad\":%ld,"
           "\"gState\":%d,\"gStage\":%d,\"gScore\":%u,\"gShield\":%d,\"gRot\":%.4f,\"gShots\":%d,\"gOn\":%d,\"gFps\":%d,\"padStrokes\":%d,\"kb\":\"%s\",\"scale\":%.6g,\"tz\":%d,\"heap\":%u,\"flip\":%d,\"profile\":%d,\"req\":%u,\"done\":%u}",
           webPageName(), FW, FH, renderIdle() ? 1 : 0, (int)rjDoneStep, fh, zero * 100 / (FW * FH), toastMsg, galCount, curFileId, curFileName,
           S.L[0].preset, S.pal[0].id, anim.frozen, cv.dock ? 1 : 0, clkState, halEpoch(), cfg.rfMode, halBtKept ? 1 : 0, rf.nets, rf.bleRate, halVolOk[1] ? 1 : 0, webBacklight, webPushBad,
           gm.state, gm.stage, (unsigned)gm.score, gm.shield, gm.rot, shots, gtOn ? 1 : 0, gm.fps, drawPad.nStrokes, kbText, S.L[0].scale, cfg.tzIdx, webHeap, webFlipped ? 1 : 0, S.profile, (unsigned)rjReqGen, (unsigned)rjDoneGen);
  return b;
}
}

// read and set the stack position (the geometry task has a stack of its own)
__asm__(
  ".globaltype __stack_pointer, i32\n"
  ".globl ff_sp_get\n.type ff_sp_get,@function\nff_sp_get:\n.functype ff_sp_get () -> (i32)\nglobal.get __stack_pointer\nend_function\n"
  ".globl ff_sp_set\n.type ff_sp_set,@function\nff_sp_set:\n.functype ff_sp_set (i32) -> ()\nlocal.get 0\nglobal.set __stack_pointer\nend_function\n");
