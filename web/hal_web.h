// hal_web.h - browser stand-in for hal.h. Not part of the sketch.
// It lets the unchanged sketch files run as WebAssembly in a web page: a frame buffer in place of
// the panel, pointer input in place of the touch chip, the page's memory in place of flash and
// card, simulated radios. The page (app.js) supplies the js_* functions.
#pragma once
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
#include <time.h>
#include <string>
#include <vector>
#include <map>
#include "tz_posix.h"

#define PROGMEM
#define WEB_IMPORT(name) __attribute__((import_module("env"), import_name(#name)))
extern "C" {
WEB_IMPORT(js_now)       double js_now();                                   // ms since the page loaded
WEB_IMPORT(js_epoch)     double js_epoch();                                 // real time, seconds since 1970 ("network time")
WEB_IMPORT(js_seed)      int    js_seed();
WEB_IMPORT(js_log)       void   js_log(const char* text, int len);
WEB_IMPORT(js_store_put) void   js_store_put(int kind, const char* key, const uint8_t* data, int len);   // kind 0 settings, 1 flash, 2 card
WEB_IMPORT(js_store_del) void   js_store_del(int kind, const char* key);
WEB_IMPORT(js_park)      void   js_park(int ms);                            // geometry task rests: ms > 0 until woken, 0 = short break
WEB_IMPORT(js_wake)      void   js_wake();
}
#define LOGF(...) do { char b_[200]; int n_ = snprintf(b_, sizeof(b_), __VA_ARGS__); js_log(b_, n_ < 199 ? n_ : 199); } while (0)

// ---- time -------------------------------------------------------------------------------------
static inline uint32_t millis() { return (uint32_t)js_now() + 1000u; }
static inline uint32_t micros() { return (uint32_t)(js_now() * 1000.0); }

// ---- display ----------------------------------------------------------------------------------
static uint16_t webFb[SCREEN_W * SCREEN_H];
static bool webFlipped = false, webInverted = false;
static int webBacklight = 0;
static long webPushBad = 0;
static bool halFlipped = false;
static void halPush(int x, int y, int w, int h, const uint16_t* px) {
  if (x < 0 || y < 0 || w <= 0 || h <= 0 || x + w > SCREEN_W || y + h > SCREEN_H) { webPushBad++; return; }
  for (int j = 0; j < h; j++) memcpy(webFb + (y + j) * SCREEN_W + x, px + j * w, (size_t)w * 2);
}
static void halBacklight(int pct) { webBacklight = pct < 0 ? 0 : (pct > 100 ? 100 : pct); }
static void halInvert(bool on) { webInverted = on; }
static void halFlip(bool on) { webFlipped = on; halFlipped = on; }     // the page keeps the picture upright, as if the board were turned

// ---- touch ------------------------------------------------------------------------------------
// Raw values go through a fixed mapping, as a real touch chip gives them, so the sketch's own
// calibration and touch filtering are in use.
static bool webTouchDown = false, webBoot = false;
static int webTx = 0, webTy = 0;
static inline int webRawA(int x) { return 260 + x * 11; }
static inline int webRawB(int y) { return 3720 - y * 14; }
static bool halTouchRaw(uint16_t& rx, uint16_t& ry, uint16_t& rz) {
  if (!webTouchDown) return false;
  int x = webTx, y = webTy;
  if (webFlipped) { x = SCREEN_W - 1 - x; y = SCREEN_H - 1 - y; }
  rx = (uint16_t)webRawA(x); ry = (uint16_t)webRawB(y); rz = 1200;
  return true;
}
static bool halBootHeld() { return webBoot; }

// ---- system -----------------------------------------------------------------------------------
static uint32_t webRandState = 0x1234567u;
static uint32_t halRand() { webRandState = webRandState * 1664525u + 1013904223u; return webRandState ^ (webRandState >> 15); }
static uint32_t webHeap = 96000;                     // free memory is a fixed, made-up figure here
static uint32_t halFreeHeap() { return webHeap; }
static bool webRestart = false;
static void halRestart() { webRestart = true; }
static inline void halLock() {}
static inline void halUnlock() {}

// The geometry task. A browser page has one thread. Where the browser can pause a WebAssembly call
// (webAsync = 1), the task function runs as such a call with a stack of its own and rests in js_park, so
// the picture builds up in steps as on the board. Otherwise each job is run in one piece between frames.
static int webAsync = 0;
static bool webInTask = false;                       // true while the task's code runs (it always rests before the main program goes on)
static double webSliceMs = 8.0, webLastYield = 0.0;
static void (*webWorkerFn)(void*) = nullptr;
static void webPumpSync();                           // main.cpp
static void halWorkerStart(void (*fn)(void*)) { webWorkerFn = fn; }
static void halWorkerWake() { if (webAsync) js_wake(); }
static inline void webRest(int ms) { webInTask = false; js_park(ms); webInTask = true; webLastYield = js_now(); }
static void halWorkerWait(uint32_t ms) { if (webAsync && webInTask) webRest((int)(ms ? ms : 1)); }
static inline void halWorkerBreath() {
  if (!webAsync || !webInTask) return;
  if (js_now() - webLastYield >= webSliceMs) webRest(0);
}
static inline void halIdle(uint32_t) { if (!webAsync) webPumpSync(); }
static void halFrameEnd() { if (!webAsync) webPumpSync(); }

// ---- settings ---------------------------------------------------------------------------------
static std::map<std::string, std::vector<uint8_t>> webPrefs;
static bool halPrefGet(const char* key, void* buf, size_t len) {
  auto it = webPrefs.find(key);
  if (it == webPrefs.end() || it->second.size() != len) return false;
  memcpy(buf, it->second.data(), len);
  return true;
}
static size_t halPrefGetUpTo(const char* key, void* buf, size_t cap) {
  auto it = webPrefs.find(key);
  if (it == webPrefs.end() || it->second.empty() || it->second.size() > cap) return 0;
  memcpy(buf, it->second.data(), it->second.size());
  return it->second.size();
}
static bool halPrefPut(const char* key, const void* buf, size_t len) {
  webPrefs[key] = std::vector<uint8_t>((const uint8_t*)buf, (const uint8_t*)buf + len);
  js_store_put(0, key, (const uint8_t*)buf, (int)len);
  return true;
}
static void halPrefPutU8(const char* key, uint8_t v) { halPrefPut(key, &v, 1); }
static uint8_t halPrefGetU8(const char* key, uint8_t def) { uint8_t v; return halPrefGet(key, &v, 1) ? v : def; }
static bool halBtKept = false;

// ---- storage: volume 0 internal flash, volume 1 microSD card -----------------------------------
static std::map<std::string, std::vector<uint8_t>> webVol[2];
static bool halVolOk[2] = { false, false };
static bool webSdPresent = true;
static const uint64_t webVolCap[2] = { 917504ull, 15931539456ull };
static bool stMountSd() { halVolOk[1] = webSdPresent; return halVolOk[1]; }
static void stBegin() { halVolOk[0] = true; stMountSd(); }
static bool stOk(int v) { return v >= 0 && v < 2 && halVolOk[v]; }
static uint64_t stTotal(int v) { return stOk(v) ? webVolCap[v] : 0; }
static uint64_t stUsed(int v) {
  if (!stOk(v)) return 0;
  uint64_t n = 8192;
  for (auto& kv : webVol[v]) n += (uint64_t)((kv.second.size() + 4095) / 4096 * 4096);
  return n;
}
static bool stExists(int v, const char* p) { return stOk(v) && webVol[v].count(p) != 0; }
static bool stRemove(int v, const char* p) {
  if (!stOk(v) || !webVol[v].erase(p)) return false;
  js_store_del(1 + v, p);
  return true;
}
static bool webPut(int v, const char* p, const uint8_t* buf, size_t len) {
  webVol[v][p] = std::vector<uint8_t>(buf, buf + len);
  js_store_put(1 + v, p, buf, (int)len);
  return true;
}
static bool stRename(int v, const char* a, const char* b) {
  if (!stOk(v)) return false;
  auto it = webVol[v].find(a);
  if (it == webVol[v].end()) return false;
  if (v == 1 && webVol[v].count(b)) return false;             // FAT does not replace an existing file
  std::vector<uint8_t> d = it->second;
  webVol[v].erase(it);
  js_store_del(1 + v, a);
  return webPut(v, b, d.data(), d.size());
}
static bool stReadHead(int v, const char* p, uint8_t* buf, size_t cap, size_t& len) {
  len = 0;
  if (!stOk(v)) return false;
  auto it = webVol[v].find(p);
  if (it == webVol[v].end()) return false;
  len = it->second.size() < cap ? it->second.size() : cap;
  memcpy(buf, it->second.data(), len);
  return len > 0;
}
static bool stRead(int v, const char* p, uint8_t* buf, size_t cap, size_t& len) {
  len = 0;
  if (!stOk(v)) return false;
  auto it = webVol[v].find(p);
  if (it == webVol[v].end() || it->second.size() > cap) return false;
  len = it->second.size();
  memcpy(buf, it->second.data(), len);
  return true;
}
static bool stWrite(int v, const char* p, const uint8_t* buf, size_t len) {
  if (!stOk(v)) return false;
  if (stUsed(v) + len > webVolCap[v]) return false;
  return webPut(v, p, buf, len);
}
static std::vector<uint8_t> webStream;
static std::string webStreamPath;
static int webStreamVol = -1;
static bool stStreamOpen(int v, const char* p) {
  if (!stOk(v)) return false;
  webStream.clear(); webStreamPath = p; webStreamVol = v;
  return true;
}
static bool stStreamWrite(const uint8_t* buf, size_t len) {
  if (webStreamVol < 0) return false;
  if (stUsed(webStreamVol) + webStream.size() + len > webVolCap[webStreamVol]) return false;
  webStream.insert(webStream.end(), buf, buf + len);
  return true;
}
static void stStreamClose() {
  if (webStreamVol >= 0) webPut(webStreamVol, webStreamPath.c_str(), webStream.data(), webStream.size());
  webStream.clear(); webStreamVol = -1;
}
typedef void (*StListFn)(const char* name, uint32_t size, void* user);
static int stList(int v, const char* dir, StListFn fn, void* user) {
  if (!stOk(v)) return 0;
  std::string pre = std::string(dir) + "/";
  std::vector<std::pair<std::string, uint32_t>> items;         // copied first: fn may change the volume
  for (auto& kv : webVol[v]) {
    if (kv.first.compare(0, pre.size(), pre) != 0) continue;
    std::string name = kv.first.substr(pre.size());
    if (name.empty() || name.find('/') != std::string::npos) continue;
    items.push_back({ name, (uint32_t)kv.second.size() });
  }
  for (auto& it : items) fn(it.first.c_str(), it.second, user);
  return (int)items.size();
}

// ---- clock ------------------------------------------------------------------------------------
// As on the board: no battery clock. The time starts unset at every power-up.
static double webEpochOfs = 0;         // epoch seconds at js_now() = 0; 0 = never set
static uint32_t halEpoch() { return (uint32_t)(webEpochOfs + js_now() / 1000.0); }
static void halSetEpoch(uint32_t t) { webEpochOfs = (double)t - js_now() / 1000.0; }
static void halSetTz(const char* tz) { tzParse(tz, webTz); }
static void halLocal(uint32_t t, struct tm& out) { tzLocal(webTz, t, out); }
static uint32_t halMkTime(struct tm& v) { return tzMkTime(webTz, v); }
static void halClockNote(uint8_t) {}
static uint8_t halClockKept() { return 0; }             // the page starts the program anew: as after the reset key
static uint32_t halEntropy() { return (uint32_t)((uint64_t)(js_epoch() * 1000.0)) * 2654435761u; }

// ---- radios (made up; the page sets how busy the surroundings are) ------------------------------
static bool halWifiUp = false;
static int webWifiNets = 9, webWifiChan = 6, webWifiRssi = -62;
static double webScanT0 = 0;
static bool halWifiOn() { halWifiUp = true; return true; }
static void halWifiOff() { halWifiUp = false; }
static bool rfWifiScanStart() { halWifiUp = true; webScanT0 = js_now(); return true; }
static int rfWifiScanPoll(RfWifiSnap& s) {
  if (js_now() - webScanT0 < 1450) return -1;
  memset(&s, 0, sizeof(s));
  s.rssiMax = -127;
  for (int i = 0; i < webWifiNets && i < 250; i++) {
    int ch = (i % 3 == 0) ? webWifiChan : 1 + (int)(halRand() % 11), r = webWifiRssi - (int)(halRand() % 18);
    s.chan[ch]++; s.rssiSum += r; if (r > s.rssiMax) s.rssiMax = (int8_t)r; s.count++;
  }
  return 0;
}
static const char* const WEB_SSIDS[] = { "Demo Network", "Workshop 2.4", "Guest", "Phone hotspot" };
static double webListT0 = 0;
static bool wifiListStart(bool) { webListT0 = js_now(); halWifiUp = true; return true; }
static int  wifiListPoll() { return js_now() - webListT0 < 1200 ? -1 : 4; }
static void wifiListItem(int i, char* ssid, int cap, int& rssi) { snprintf(ssid, (size_t)cap, "%s", WEB_SSIDS[i & 3]); rssi = -48 - i * 9; }
static void wifiListEnd() {}
static double webNtpT0 = 0, webNtpReq = 0;
static bool webNtpOk = false, webNtpReqd = false;
// any password of 8 or more characters is accepted; a shorter one shows the sketch's failure message
static void ntpConnect(const char*, const char* pass) { webNtpT0 = js_now(); webNtpOk = strlen(pass) >= 8; webNtpReqd = false; halWifiUp = true; }
static bool ntpLinked() { return webNtpOk && js_now() - webNtpT0 > 1500; }
static void ntpRequest(const char* tz) { halSetTz(tz); webNtpReq = js_now(); webNtpReqd = true; }
static bool ntpDone() {
  if (!webNtpReqd || js_now() - webNtpReq < 900) return false;
  halSetEpoch((uint32_t)js_epoch());                // the "time server" is the clock of the device showing the page
  return true;
}
static void ntpDisconnect(bool keepWifi) { if (!keepWifi) halWifiUp = false; }
static int webBleRate = 60, webBleDevs = 14, webBleRssi = -70;
static bool bleScanning = false, bleUp = false;
static double webBleT0 = 0;
static bool rfBleBegin() { if (!halBtKept) return false; bleUp = true; return true; }
static bool rfBleScan(bool on) { if (on && !rfBleBegin()) return false; if (on && !bleScanning) webBleT0 = js_now(); bleScanning = on; return true; }
static void rfClassicInquiry() {}
static void rfBleHarvest(RfBleSnap& s) {
  memset(&s, 0, sizeof(s));
  s.rssiMax = -127;
  if (!bleScanning) return;
  double now = js_now(), dt = now - webBleT0; webBleT0 = now;
  s.adv = (uint32_t)(dt * (double)webBleRate / 1000.0);
  s.rssiSum = (int32_t)s.adv * webBleRssi; s.rssiMax = (int8_t)(webBleRssi + 9);
  s.devEst = (uint16_t)(s.adv ? webBleDevs : 0);
  uint32_t gap = webBleRate ? 1000u / (uint32_t)webBleRate : 0;
  s.gapSum = s.adv * gap; s.gapSq = s.adv * gap * gap;
}

static void halBegin() {
  webRandState = (uint32_t)js_seed() | 1u;
  halBtKept = halPrefGetU8("btkeep", 0) != 0;
  memset(webFb, 0, sizeof(webFb));
  halBacklight(80);
}
