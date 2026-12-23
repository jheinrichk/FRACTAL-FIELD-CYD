// hal_sim.h - PC stand-in for hal.h. Not part of the sketch. Used only to test the unchanged sketch
// code on a PC: a frame buffer in place of the panel, files in place of flash and card, scripted touch.
#pragma once
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <cmath>
#include <ctime>
#include <string>
#include <vector>
#include <map>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <atomic>
#include <chrono>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>

#define PROGMEM
static bool simLog = false;
#define LOGF(...) do { if (simLog) fprintf(stderr, __VA_ARGS__); } while (0)

// ---- virtual time -----------------------------------------------------------------------------
static std::atomic<uint64_t> simMs{1000};
static int simFrameMs = 40;
static inline uint32_t millis() { return (uint32_t)simMs.load(); }
static inline uint32_t micros() { return (uint32_t)(simMs.load() * 1000ull); }
static inline void delay(uint32_t ms) { simMs += ms; }

// ---- display ----------------------------------------------------------------------------------
static uint16_t simFb[SCREEN_W * SCREEN_H];
static bool simFlipped = false, simInverted = false;
static int simBacklight = 0;
static long simPushCount = 0, simPushBad = 0, simPixels = 0;
static bool halFlipped = false;
static void halPush(int x, int y, int w, int h, const uint16_t* px) {
  simPushCount++;
  if (x < 0 || y < 0 || w <= 0 || h <= 0 || x + w > SCREEN_W || y + h > SCREEN_H) { simPushBad++; return; }
  for (int j = 0; j < h; j++) memcpy(simFb + (y + j) * SCREEN_W + x, px + j * w, (size_t)w * 2);
  simPixels += (long)w * h;
}
static void halBacklight(int pct) { simBacklight = pct < 0 ? 0 : (pct > 100 ? 100 : pct); }
static void halInvert(bool on) { simInverted = on; }
static void halFlip(bool on) { simFlipped = on; halFlipped = on; }

// ---- touch ------------------------------------------------------------------------------------
// The simulated chip reports raw values through a fixed "true" mapping, so the calibration code is tested too.
static bool simTouchDown = false, simBoot = false, simDropCfg = false;
static size_t simOldCfgLen = 0;        // above 0: the stored settings are cut to this length and marked version 5, as written by r1 to r4
static int simTx = 0, simTy = 0;
static int simTouchSwap = 0;          // 1 = the two ADC channels are exchanged (another panel type)
static bool halTouchRaw(uint16_t& rx, uint16_t& ry, uint16_t& rz) {
  if (!simTouchDown) return false;
  int x = simTx, y = simTy;
  if (simFlipped) { x = SCREEN_W - 1 - x; y = SCREEN_H - 1 - y; }
  int a = 260 + x * 11, b = 3720 - y * 14;
  if (simTouchSwap) { rx = (uint16_t)b; ry = (uint16_t)a; } else { rx = (uint16_t)a; ry = (uint16_t)b; }
  rz = 1200;
  return true;
}
static bool halBootHeld() { return simBoot; }

// ---- system -----------------------------------------------------------------------------------
static uint32_t simRandState = 0x1234567u;
static uint32_t halRand() { simRandState = simRandState * 1664525u + 1013904223u; return simRandState ^ (simRandState >> 15); }
static uint32_t simHeap = 96000;
static uint32_t halFreeHeap() { return simHeap; }
static uint32_t halMaxBlock() { return simHeap / 2; }
static bool simRestart = false;
// what the low-power memory of the board holds through a restart made by the program: the clock (file rtc.bin)
static uint8_t simKeepState = 0, simKeptState = 0;
static uint32_t simKeepEpoch = 0;
static std::string simRtcPath();
static void halRestart() {
  simRestart = true;
  if (!simKeepState) return;
  FILE* f = fopen(simRtcPath().c_str(), "wb");
  if (f) { fwrite(&simKeepState, 1, 1, f); fwrite(&simKeepEpoch, 4, 1, f); fclose(f); }
}
static uint32_t halEntropy() { const char* e = getenv("FF_SIM_ENTROPY"); return e ? (uint32_t)strtoul(e, nullptr, 0) : 0u; }
static bool simSyncRender = true;
static std::mutex simMtx;
static std::condition_variable simCv;
static bool simWake = false;
static std::mutex simLockM;
static inline void halLock() { simLockM.lock(); }
static inline void halUnlock() { simLockM.unlock(); }
static void halWorkerStart(void (*fn)(void*)) { std::thread t(fn, nullptr); t.detach(); }
static void halWorkerWake() { { std::lock_guard<std::mutex> l(simMtx); simWake = true; } simCv.notify_all(); }
// ESP32 speed emulation (development aid): above 0 the geometry task takes this many times longer than it
// does on the host, counted in virtual time. The main loop has to pace the virtual clock for this.
static std::atomic<int> simSlow{0};
static thread_local std::chrono::steady_clock::time_point simBreathLast;
static thread_local double simBreathDue = 0;
static thread_local bool simBreathIdle = true;
static void halWorkerWait(uint32_t ms) {
  simBreathIdle = true;
  std::unique_lock<std::mutex> l(simMtx);
  simCv.wait_for(l, std::chrono::milliseconds(ms > 5 ? 5 : ms), [] { return simWake; });
  simWake = false;
}
static inline void halWorkerBreath() {
  const int k = simSlow.load();
  if (k <= 0) return;
  auto now = std::chrono::steady_clock::now();
  if (simBreathIdle) { simBreathIdle = false; simBreathLast = now; simBreathDue = (double)simMs.load(); return; }
  simBreathDue += std::chrono::duration<double, std::milli>(now - simBreathLast).count() * (double)k;
  while ((double)simMs.load() < simBreathDue) std::this_thread::sleep_for(std::chrono::microseconds(100));
  simBreathLast = std::chrono::steady_clock::now();
}
static inline void halIdle(uint32_t ms) { simMs += ms; std::this_thread::sleep_for(std::chrono::microseconds(300)); }
static bool renderIdleFwd();
static void halFrameEnd() {
  simMs += simFrameMs;
  if (simSlow > 0) std::this_thread::sleep_for(std::chrono::microseconds(simFrameMs * 1000 / simSlow + 20));      // pace the virtual clock for the slowed geometry task
  if (simSyncRender) { for (int i = 0; i < 20000 && !renderIdleFwd(); i++) std::this_thread::sleep_for(std::chrono::microseconds(200)); }
}

// ---- settings ---------------------------------------------------------------------------------
static std::string simDir = "/tmp/ffsim";
static std::string simRtcPath() { return simDir + "/rtc.bin"; }
static std::map<std::string, std::vector<uint8_t>> simPrefs;
static void simPrefsSave() {
  FILE* f = fopen((simDir + "/prefs.bin").c_str(), "wb");
  if (!f) return;
  for (auto& kv : simPrefs) {
    uint32_t kl = (uint32_t)kv.first.size(), vl = (uint32_t)kv.second.size();
    fwrite(&kl, 4, 1, f); fwrite(kv.first.data(), 1, kl, f); fwrite(&vl, 4, 1, f); if (vl) fwrite(kv.second.data(), 1, vl, f);
  }
  fclose(f);
}
static void simPrefsLoad() {
  simPrefs.clear();
  FILE* f = fopen((simDir + "/prefs.bin").c_str(), "rb");
  if (!f) return;
  for (;;) {
    uint32_t kl, vl;
    if (fread(&kl, 4, 1, f) != 1 || kl > 64) break;
    std::string k(kl, 0);
    if (fread(&k[0], 1, kl, f) != kl) break;
    if (fread(&vl, 4, 1, f) != 1 || vl > 65536) break;
    std::vector<uint8_t> v(vl);
    if (vl && fread(v.data(), 1, vl, f) != vl) break;
    simPrefs[k] = v;
  }
  fclose(f);
}
static bool halPrefGet(const char* key, void* buf, size_t len) {
  auto it = simPrefs.find(key);
  if (it == simPrefs.end() || it->second.size() != len) return false;
  memcpy(buf, it->second.data(), len);
  return true;
}
static size_t halPrefGetUpTo(const char* key, void* buf, size_t cap) {
  auto it = simPrefs.find(key);
  if (it == simPrefs.end() || it->second.empty() || it->second.size() > cap) return 0;
  memcpy(buf, it->second.data(), it->second.size());
  return it->second.size();
}
static bool halPrefPut(const char* key, const void* buf, size_t len) {
  simPrefs[key] = std::vector<uint8_t>((const uint8_t*)buf, (const uint8_t*)buf + len);
  simPrefsSave();
  return true;
}
static void halPrefPutU8(const char* key, uint8_t v) { halPrefPut(key, &v, 1); }
static uint8_t halPrefGetU8(const char* key, uint8_t def) { uint8_t v; return halPrefGet(key, &v, 1) ? v : def; }
static bool halBtKept = false;

// ---- storage ----------------------------------------------------------------------------------
static bool halVolOk[2] = { false, false };
static bool simSdPresent = true;
static uint64_t simVolCap[2] = { 917504ull, 15931539456ull };
static int simFailWrites = 0;         // >0: the next writes fail (full or damaged volume)
static std::string simPath(int v, const char* p) { return simDir + (v ? "/sd" : "/int") + p; }
static void simMk(const std::string& p) { mkdir(p.c_str(), 0777); }
static bool stMountSd() {
  halVolOk[1] = simSdPresent;
  if (halVolOk[1]) { simMk(simDir + "/sd"); simMk(simPath(1, FF_DIR)); simMk(simPath(1, FF_IMG_DIR)); }
  return halVolOk[1];
}
static void stBegin() {
  simMk(simDir); simMk(simDir + "/int"); simMk(simPath(0, FF_DIR)); simMk(simPath(0, FF_IMG_DIR));
  halVolOk[0] = true;
  stMountSd();
}
static bool stOk(int v) { return v >= 0 && v < 2 && halVolOk[v]; }
static uint64_t simDirBytes(const std::string& d) {
  uint64_t n = 0;
  DIR* dir = opendir(d.c_str());
  if (!dir) return 0;
  while (dirent* e = readdir(dir)) {
    if (e->d_name[0] == '.') continue;
    std::string p = d + "/" + e->d_name;
    struct stat st;
    if (stat(p.c_str(), &st) == 0) n += S_ISDIR(st.st_mode) ? simDirBytes(p) : (uint64_t)((st.st_size + 4095) / 4096 * 4096);
  }
  closedir(dir);
  return n;
}
static uint64_t stTotal(int v) { return stOk(v) ? simVolCap[v] : 0; }
static uint64_t stUsed(int v) { return stOk(v) ? simDirBytes(simDir + (v ? "/sd" : "/int")) + 8192 : 0; }
static bool stExists(int v, const char* p) { struct stat st; return stOk(v) && stat(simPath(v, p).c_str(), &st) == 0; }
static bool stRemove(int v, const char* p) { return stOk(v) && remove(simPath(v, p).c_str()) == 0; }
static bool stRename(int v, const char* a, const char* b) {
  if (!stOk(v)) return false;
  if (v == 1 && stExists(v, b)) return false;                 // FAT does not replace an existing file
  return rename(simPath(v, a).c_str(), simPath(v, b).c_str()) == 0;
}
static bool stReadHead(int v, const char* p, uint8_t* buf, size_t cap, size_t& len) {
  len = 0;
  if (!stOk(v)) return false;
  FILE* f = fopen(simPath(v, p).c_str(), "rb");
  if (!f) return false;
  len = fread(buf, 1, cap, f);
  fclose(f);
  return len > 0;
}
static bool stRead(int v, const char* p, uint8_t* buf, size_t cap, size_t& len) {
  len = 0;
  if (!stOk(v)) return false;
  FILE* f = fopen(simPath(v, p).c_str(), "rb");
  if (!f) return false;
  fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
  if (n < 0 || (size_t)n > cap) { fclose(f); return false; }
  len = fread(buf, 1, (size_t)n, f);
  fclose(f);
  return len == (size_t)n;
}
static bool stWrite(int v, const char* p, const uint8_t* buf, size_t len) {
  if (!stOk(v)) return false;
  if (simFailWrites > 0) { simFailWrites--; return false; }
  if (stUsed(v) + len > simVolCap[v]) return false;
  FILE* f = fopen(simPath(v, p).c_str(), "wb");
  if (!f) return false;
  size_t n = fwrite(buf, 1, len, f);
  fclose(f);
  return n == len;
}
static FILE* simStream = nullptr;
static bool stStreamOpen(int v, const char* p) {
  if (!stOk(v) || simFailWrites > 0) { if (simFailWrites > 0) simFailWrites--; return false; }
  simStream = fopen(simPath(v, p).c_str(), "wb");
  return simStream != nullptr;
}
static bool stStreamWrite(const uint8_t* buf, size_t len) { return simStream && fwrite(buf, 1, len, simStream) == len; }
static void stStreamClose() { if (simStream) fclose(simStream); simStream = nullptr; }
typedef void (*StListFn)(const char* name, uint32_t size, void* user);
static int stList(int v, const char* dir, StListFn fn, void* user) {
  if (!stOk(v)) return 0;
  std::string d = simPath(v, dir);
  DIR* dp = opendir(d.c_str());
  if (!dp) return 0;
  std::vector<std::pair<std::string, uint32_t>> items;
  while (dirent* e = readdir(dp)) {
    if (e->d_name[0] == '.') continue;
    struct stat st;
    std::string p = d + "/" + e->d_name;
    if (stat(p.c_str(), &st) == 0 && !S_ISDIR(st.st_mode)) items.push_back({ e->d_name, (uint32_t)st.st_size });
  }
  closedir(dp);
  for (auto& it : items) fn(it.first.c_str(), it.second, user);
  return (int)items.size();
}

// ---- clock ------------------------------------------------------------------------------------
static int64_t simEpochOfs = 0;        // epoch seconds at virtual time 0; 0 = clock never set (starts at 1970)
static uint32_t halEpoch() { return (uint32_t)(simEpochOfs + (int64_t)(simMs.load() / 1000)); }
static void halSetEpoch(uint32_t t) { simEpochOfs = (int64_t)t - (int64_t)(simMs.load() / 1000); }
static void halSetTz(const char* tz) { setenv("TZ", tz, 1); tzset(); }
static void halLocal(uint32_t t, struct tm& out) { time_t tt = (time_t)t; localtime_r(&tt, &out); }
static uint32_t halMkTime(struct tm& v) { v.tm_isdst = -1; return (uint32_t)mktime(&v); }
static void halClockNote(uint8_t state) { simKeepState = state; simKeepEpoch = halEpoch(); }
static uint8_t halClockKept() { return simKeptState; }

// ---- radios -----------------------------------------------------------------------------------
static bool halWifiUp = false;
static int simWifiNets = 9, simWifiChan = 6, simWifiRssi = -62;
static bool simWifiFail = false;
static uint64_t simScanT0 = 0;
static bool halWifiOn() { halWifiUp = true; return true; }
static void halWifiOff() { halWifiUp = false; }
static bool rfWifiScanStart() { if (simWifiFail) return false; halWifiUp = true; simScanT0 = simMs; return true; }
static int rfWifiScanPoll(RfWifiSnap& s) {
  if (simWifiFail) return -2;
  if (simMs - simScanT0 < 1450) return -1;
  memset(&s, 0, sizeof(s));
  s.rssiMax = -127;
  for (int i = 0; i < simWifiNets && i < 250; i++) {
    int ch = (i % 3 == 0) ? simWifiChan : 1 + (int)(halRand() % 11), r = simWifiRssi - (int)(halRand() % 18);
    s.chan[ch]++; s.rssiSum += r; if (r > s.rssiMax) s.rssiMax = (int8_t)r; s.count++;
  }
  return 0;
}
static const char* const SIM_SSIDS[] = { "HomeNet", "Workshop 2.4", "CYD-Lab", "Guest" };
static uint64_t simListT0 = 0;
static int simListNets = 4;            // named networks the list scan finds
static int simListSecond = 0;          // 1 = only the slower second look finds them
static bool simListPassive = false;
static int simListStarts = 0;
static bool wifiListStart(bool passive) { if (simWifiFail) return false; simListT0 = simMs; simListPassive = passive; simListStarts++; halWifiUp = true; return true; }
static int  wifiListPoll() { if (simMs - simListT0 < (simListPassive ? 2400u : 1200u)) return -1; return (simListSecond && !simListPassive) ? 0 : simListNets; }
static void wifiListItem(int i, char* ssid, int cap, int& rssi) { snprintf(ssid, (size_t)cap, "%s", SIM_SSIDS[i & 3]); rssi = -48 - i * 9; }
static void wifiListEnd() {}
static uint64_t simNtpT0 = 0, simNtpReq = 0;
static bool simNtpOk = false;
static uint32_t simNtpEpoch = 1798000000u;
static bool simNtpReqd = false;
static void ntpConnect(const char* ssid, const char* pass) { simNtpT0 = simMs; simNtpOk = !strcmp(ssid, "HomeNet") && !strcmp(pass, "secret12"); simNtpReqd = false; halWifiUp = true; }
static bool ntpLinked() { return simNtpOk && simMs - simNtpT0 > 1500; }
static void ntpRequest(const char* tz) { halSetTz(tz); simNtpReq = simMs; simNtpReqd = true; }
static bool ntpDone() {
  if (!simNtpReqd || simMs - simNtpReq < 900) return false;
  halSetEpoch(simNtpEpoch + (uint32_t)((simMs - simNtpReq) / 1000));
  return true;
}
static void ntpDisconnect(bool keepWifi) { if (!keepWifi) halWifiUp = false; }
static int simBleRate = 60, simBleDevs = 14, simBleRssi = -70;
static bool simBleFail = false, bleScanning = false, bleUp = false;
static uint64_t simBleT0 = 0;
static bool rfBleBegin() { if (simBleFail || !halBtKept) return false; bleUp = true; return true; }
static bool rfBleScan(bool on) { if (on && !rfBleBegin()) return false; if (on && !bleScanning) simBleT0 = simMs; bleScanning = on; return true; }
static void rfClassicInquiry() {}
static void rfBleHarvest(RfBleSnap& s) {
  memset(&s, 0, sizeof(s));
  s.rssiMax = -127;
  if (!bleScanning) return;
  uint64_t dt = simMs - simBleT0; simBleT0 = simMs;
  s.adv = (uint32_t)(dt * (uint64_t)simBleRate / 1000);
  s.rssiSum = (int32_t)s.adv * simBleRssi; s.rssiMax = (int8_t)(simBleRssi + 9);
  s.devEst = (uint16_t)(s.adv ? simBleDevs : 0);
  uint32_t gap = simBleRate ? 1000u / (uint32_t)simBleRate : 0;
  s.gapSum = s.adv * gap; s.gapSq = s.adv * gap * gap;
}

static void halBegin() {
  simMk(simDir);
  simPrefsLoad();
  if (simDropCfg) simPrefs.erase("cfg");            // as after an update that changes the settings layout
  if (simOldCfgLen && simPrefs.count("cfg")) { auto& v = simPrefs["cfg"]; v[0] = 5; if (v.size() > simOldCfgLen) v.resize(simOldCfgLen); }
  {                                                 // the clock kept through a restart by the program
    FILE* f = fopen(simRtcPath().c_str(), "rb");
    uint8_t st = 0; uint32_t ep = 0;
    if (f) {
      if (fread(&st, 1, 1, f) == 1 && fread(&ep, 4, 1, f) == 1 && st) { simKeptState = st; simEpochOfs = (int64_t)ep + 2 - (int64_t)(simMs.load() / 1000); }
      fclose(f); remove(simRtcPath().c_str());
    }
  }
  halBtKept = halPrefGetU8("btkeep", 0) != 0;
  memset(simFb, 0, sizeof(simFb));
  halBacklight(80);
}
