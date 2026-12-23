// rf.h - RF Studio engine: turns nearby 2.4 GHz activity into gentle changes of the artwork.
//
// This is an environmental input, not an analyser or a tracker. Wi-Fi is scanned passively (no network
// is joined) and Bluetooth LE advertisements are only counted. No name, address or payload is kept:
// each scan window ends as a handful of numbers (counts, a channel histogram, signal strength), which
// are smoothed and mapped to the composition. The ESP32 has one 2.4 GHz radio, so Wi-Fi sweeps and
// Bluetooth windows take turns. It cannot see 5 GHz, 6 GHz or every Bluetooth transmission.
#pragma once
#include "settings.h"

#define RF_NEED_WIFI 58000u      // free bytes wanted before Wi-Fi is started
#define RF_NEED_BLE  30000u      // free bytes wanted before the Bluetooth controller is started
struct RfState {
  uint8_t  phase;               // 0 idle, 1 Wi-Fi sweep running
  uint32_t tPhase, tLastSweep, tLastBle, tWifiData, tBleData, tFam, tAdvance;
  bool     wifiOk, bleOk, haveWifi, haveBle;
  // smoothed measurements
  float nets, domChan, chanSpread, wifiRssi, bleRate, bleDevs, bleRssi, bleJitter, classicSeen;
  uint8_t hist[15];
  float sig[RFS_COUNT];         // normalised 0..1
  float lastRate, lastRssi;
  float influence;              // 0..1, fades out when the measurements grow old
  float holdFold, holdFam;      // values at the last discrete change (hysteresis)
  int   foldsOut, famOut;
  RfMod target;                 // where the modulation is heading
  char  status[40];
};
static RfState rf;
static bool clockNtpBusy();       // clock.h: time sync has priority over scanning
static uint8_t rfRadioHeld = 0;   // the Wi-Fi setup page has the radio to itself
static void rfHoldRadio(bool on) { rfRadioHeld = on ? 1 : 0; }

static void rfBegin() {
  memset(&rf, 0, sizeof(rf));
  rf.foldsOut = -1; rf.famOut = -1; rf.holdFold = -9; rf.holdFam = -9;
  for (int i = 0; i < RFS_COUNT; i++) rf.sig[i] = 0.5f;
  rfModNeutral();
  rf.target = rfMod;
  rf.lastRssi = -200;
}

#if FF_RF
static inline float rfEma(float old, float val, float alpha, bool first) { return first ? val : old + (val - old) * alpha; }

static void rfTakeWifi(const RfWifiSnap& s, float alpha) {
  bool first = !rf.haveWifi;
  rf.nets = rfEma(rf.nets, (float)s.count, alpha, first);
  int best = 0, bestN = 0, used = 0;
  for (int c = 1; c <= 14; c++) { rf.hist[c] = s.chan[c]; if (s.chan[c]) used++; if (s.chan[c] > bestN) { bestN = s.chan[c]; best = c; } }
  if (best) rf.domChan = (float)best;
  rf.chanSpread = rfEma(rf.chanSpread, (float)used, alpha, first);
  if (s.count) rf.wifiRssi = rfEma(rf.wifiRssi, (float)s.rssiSum / (float)s.count, alpha, first || rf.wifiRssi == 0);
  rf.haveWifi = true; rf.tWifiData = millis();
}
static void rfTakeBle(const RfBleSnap& s, float seconds, float alpha) {
  if (seconds < 0.2f) return;
  bool first = !rf.haveBle;
  float rate = (float)s.adv / seconds;
  rf.bleRate = rfEma(rf.bleRate, rate, alpha, first);
  rf.bleDevs = rfEma(rf.bleDevs, (float)s.devEst, alpha, first);
  if (s.adv) {
    rf.bleRssi = rfEma(rf.bleRssi, (float)s.rssiSum / (float)s.adv, alpha, first || rf.bleRssi == 0);
    float mean = (float)s.gapSum / (float)s.adv, var = (float)s.gapSq / (float)s.adv - mean * mean;
    rf.bleJitter = rfEma(rf.bleJitter, mean > 0.5f ? fSqrt(var > 0 ? var : 0) / mean : 0.0f, alpha, first);
  }
  rf.classicSeen = rfEma(rf.classicSeen, (float)s.classic, alpha, first);
  rf.haveBle = true; rf.tBleData = millis();
  // a sudden change of the advertising rate starts an accent wave
  if (rf.lastRate > 1.0f && fabsq(rate - rf.lastRate) > 0.45f * rf.lastRate && S.rf.on && !anim.frozen && rf.influence > 0.3f) {
    wave.x = (int16_t)(40 + halRand() % 240); wave.y = (int16_t)(40 + halRand() % 160); wave.t0 = millis(); wave.on = 1;
  }
  rf.lastRate = rate;
}

// measurements to 0..1 signals around the calibrated baseline (0.5 = baseline)
static void rfNormalise() {
  const float sens = (float)S.rf.sens * 0.02f;
  float bw = (float)(cfg.baseWifi10 ? cfg.baseWifi10 : 10) * 0.1f, bb = (float)(cfg.baseBle10 ? cfg.baseBle10 : 10) * 0.1f;
  float w = rf.haveWifi ? rf.nets / (2.0f * bw) : 0.5f;
  float b = rf.haveBle ? rf.bleRate / (2.0f * bb) : 0.5f;
  float rssi = 0; int n = 0;
  if (rf.haveWifi && rf.wifiRssi < 0) { rssi += rf.wifiRssi; n++; }
  if (rf.haveBle && rf.bleRssi < 0) { rssi += rf.bleRssi; n++; }
  float r = n ? ((rssi / (float)n) - (float)cfg.baseRssi) / 50.0f + 0.5f : 0.5f;
  float bal = 0.5f;
  if (rf.haveWifi && rf.haveBle) { float sw = rf.nets / bw, sb = rf.bleRate / bb; bal = (sw + sb) > 0.01f ? sb / (sw + sb) : 0.5f; }
  else if (rf.haveBle) bal = 0.85f; else if (rf.haveWifi) bal = 0.15f;
  float raw[RFS_COUNT];
  raw[RFS_CHANNEL] = rf.haveWifi && rf.domChan >= 1 ? (rf.domChan - 1.0f) / 12.0f : 0.5f;
  raw[RFS_WIFI] = 0.5f + (w - 0.5f) * sens;
  raw[RFS_BLE] = 0.5f + (b - 0.5f) * sens;
  raw[RFS_RSSI] = 0.5f + (r - 0.5f) * sens;
  raw[RFS_BALANCE] = 0.5f + (bal - 0.5f) * sens;
  for (int i = 0; i < RFS_COUNT; i++) rf.sig[i] = fclampf(raw[i], 0.0f, 1.0f);
  // a large jump in signal strength gives a short, bounded morph
  float nowR = n ? rssi / (float)n : -200;
  if (rf.lastRssi > -150 && nowR > -150 && fabsq(nowR - rf.lastRssi) > 9.0f && S.rf.on && !anim.frozen && rf.influence > 0.3f) anim.kickWarp = 28.0f;
  rf.lastRssi = nowR;
}

static const uint8_t RF_FAMS[] = { FAM_JULIA, FAM_MANDEL, FAM_PHOENIX, FAM_TRICORN, FAM_SHIP, FAM_TRAP };

// signals to modulation targets
static void rfMap() {
  RfMod& t = rf.target;
  RfMod keep = t;
  t.speedMul = 1; t.morphMul = 1; t.bright = 1; t.pulse = 1; t.depthMul = 1; t.rot = 0;
  t.folds = -1; t.density = -1; t.ripple = -1; t.mixAmt = -1; t.bandMul = -1; t.family = -1;
  const float lo = (float)S.rf.outMin * 0.01f, hi = (float)S.rf.outMax * 0.01f;
  const float hyst = (float)S.rf.hyst * 0.01f;
  uint32_t now = millis();
  for (int i = 0; i < RFS_COUNT; i++) {
    float o = lo + rf.sig[i] * (hi - lo);
    switch (S.rf.target[i]) {
      case RFT_FOLDS:
        if (fabsq(o - rf.holdFold) > hyst * 0.5f + 0.04f) { rf.holdFold = o; rf.foldsOut = o < 0.08f ? 0 : 3 + (int)(o * 9.0f); }
        t.folds = rf.foldsOut;
        break;
      case RFT_ROTATION: t.rot = (o - 0.5f) * FF_PI; break;
      case RFT_FAMILY:
        if (fabsq(o - rf.holdFam) > hyst + 0.06f && (rf.famOut < 0 || (uint32_t)(now - rf.tFam) > (uint32_t)S.rf.cooldown * 1000u)) {
          rf.holdFam = o; rf.famOut = RF_FAMS[iclamp((int)(o * 5.99f), 0, 5)]; rf.tFam = now;
        }
        t.family = rf.famOut;
        break;
      case RFT_DENSITY:  t.density = 4 + (int)(o * 32.0f); break;
      case RFT_RICHNESS: t.bandMul = 1 + (int)(o * 3.99f); break;
      case RFT_MORPH:    t.morphMul = 0.2f + o * 3.0f; break;
      case RFT_SPEED:    t.speedMul = 0.25f + o * 2.5f; break;
      case RFT_PULSE:    t.pulse = 0.3f + o * 3.0f; break;
      case RFT_BRIGHT:   t.bright = 0.45f + o * 0.55f; break;
      case RFT_DEPTH:    t.depthMul = 1.3f - o * 0.6f; break;
      case RFT_RIPPLE:   t.ripple = (int)(o * 60.0f); break;
      case RFT_MIX:      t.mixAmt = (int)(o * 255.0f); break;
      case RFT_ADVANCE:
        // one class of signal stays dominant: step to the next family, not more often than the cooldown
        if ((o > 0.72f || o < 0.28f) && (uint32_t)(now - rf.tAdvance) > (uint32_t)S.rf.cooldown * 1000u) {
          rf.tAdvance = now;
          int cur = 0;
          for (int k = 0; k < 6; k++) if (RF_FAMS[k] == (rf.famOut >= 0 ? rf.famOut : S.L[0].family)) cur = k;
          rf.famOut = RF_FAMS[(cur + 1) % 6];
        }
        t.family = rf.famOut;
        break;
      default: break;
    }
  }
  (void)keep;
}

// every frame: move the live modulation toward its target with bounded steps
static void rfSlew(float dt) {
  if (anim.frozen) return;                       // Freeze holds the picture; sampling goes on
  uint32_t now = millis();
  bool wantW = (cfg.rfMode & 1) != 0, wantB = rfWantsBle() && halBtKept;
  uint32_t limit = (uint32_t)S.rf.interval * 3000u + 6000u;
  bool fresh = (wantW && rf.haveWifi && (uint32_t)(now - rf.tWifiData) < limit) || (wantB && rf.haveBle && (uint32_t)(now - rf.tBleData) < limit);
  float goal = (S.rf.on && cfg.rfMode && fresh) ? (float)S.rf.influence * 0.01f : 0.0f;
  float step = dt * 0.3f;                        // about three seconds to fade in or out
  if (rf.influence < goal) rf.influence = rf.influence + step > goal ? goal : rf.influence + step;
  else if (rf.influence > goal) rf.influence = rf.influence - step < goal ? goal : rf.influence - step;
  const float k = rf.influence;
  if (k <= 0.001f) { rfModNeutral(); return; }
  const RfMod& t = rf.target;
  float a = fclampf(dt * 0.9f, 0.0f, 1.0f);
  rfMod.active = 1;
  rfMod.speedMul += ((1.0f + (t.speedMul - 1.0f) * k) - rfMod.speedMul) * a;
  rfMod.morphMul += ((1.0f + (t.morphMul - 1.0f) * k) - rfMod.morphMul) * a;
  rfMod.bright   += ((1.0f + (t.bright - 1.0f) * k) - rfMod.bright) * a;
  rfMod.pulse    += ((1.0f + (t.pulse - 1.0f) * k) - rfMod.pulse) * a;
  rfMod.depthMul += ((1.0f + (t.depthMul - 1.0f) * k) - rfMod.depthMul) * a * 0.5f;
  rfMod.rot      += (t.rot * k - rfMod.rot) * a * 0.5f;
  // whole-number targets: blend with the manual value, one step at a time
  if (t.density >= 0) { int want = (int)((float)S.L[0].density + ((float)t.density - (float)S.L[0].density) * k); if (rfMod.density < 0) rfMod.density = S.L[0].density; if (rfMod.density < want) rfMod.density++; else if (rfMod.density > want) rfMod.density--; } else rfMod.density = -1;
  if (t.ripple >= 0) { int want = (int)((float)S.L[0].ripple + ((float)t.ripple - (float)S.L[0].ripple) * k); if (rfMod.ripple < 0) rfMod.ripple = S.L[0].ripple; if (rfMod.ripple < want) rfMod.ripple++; else if (rfMod.ripple > want) rfMod.ripple--; } else rfMod.ripple = -1;
  if (t.mixAmt >= 0) { int want = (int)((float)S.mixAmt + ((float)t.mixAmt - (float)S.mixAmt) * k); if (rfMod.mixAmt < 0) rfMod.mixAmt = S.mixAmt; int d = want - rfMod.mixAmt; rfMod.mixAmt += d > 3 ? 3 : (d < -3 ? -3 : d); } else rfMod.mixAmt = -1;
  rfMod.bandMul = (t.bandMul > 0 && k >= 0.5f) ? t.bandMul : -1;
  rfMod.folds = (t.folds >= 0 && k >= 0.5f) ? t.folds : -1;
  rfMod.family = (t.family >= 0 && k >= 0.5f) ? t.family : -1;
}

// call every loop. Never blocks: sweeps and windows are started here and collected when they are done.
static void rfService() {
  uint32_t now = millis();
  bool wantW = (cfg.rfMode & 1) != 0, wantB = rfWantsBle() && halBtKept;
  if (rfRadioHeld || clockNtpBusy()) {
    // Wi-Fi setup and the time sync need the one radio for themselves: the Bluetooth window is closed and no sweep
    // starts. A sweep that is still running is left to end unread.
    if (bleScanning) { RfBleSnap drop; rfBleHarvest(drop); rfBleScan(false); }
    rf.phase = 0; rf.tLastSweep = now ? now : 1; rf.tLastBle = now;
    if (wantW || wantB) snprintf(rf.status, sizeof(rf.status), "Paused: Wi-Fi in use");
    return;
  }
  if (!wantW && !wantB) {
    if (bleScanning) rfBleScan(false);
    rf.phase = 0; rf.haveWifi = rf.haveBle = false;
    snprintf(rf.status, sizeof(rf.status), cfg.rfMode ? (rfRestartNeeded() ? "Restart to switch Bluetooth on" : "Waiting") : "Radios are off");
    return;
  }
  float alpha = 1.0f - (float)S.rf.smooth * 0.0088f;
  uint32_t interval = (uint32_t)iclamp(S.rf.interval, 3, 8) * 1000u;
  if (rf.phase == 1) {                               // Wi-Fi sweep under way
    RfWifiSnap ws;
    int r = rfWifiScanPoll(ws);
    if (r == 0) { rfTakeWifi(ws, alpha); rf.wifiOk = true; rf.phase = 0; rfNormalise(); rfMap(); }
    else if (r == -2 || (uint32_t)(now - rf.tPhase) > 9000u) { rf.wifiOk = false; rf.phase = 0; }
    if (rf.phase == 0) { rf.tLastSweep = now; rf.tLastBle = now; if (wantB) { RfBleSnap drop; rf.bleOk = (bleUp || halFreeHeap() >= RF_NEED_BLE) && rfBleScan(true); rfBleHarvest(drop); } }
    return;
  }
  if (wantW && ((uint32_t)(now - rf.tLastSweep) >= interval || !rf.tLastSweep)) {
    if (wantB && bleScanning) {                      // close the Bluetooth window before the sweep
      RfBleSnap bs; rfBleHarvest(bs);
      rfTakeBle(bs, (float)(now - rf.tLastBle) * 0.001f, alpha);
      rfBleScan(false);
    }
    // each radio needs working memory; without it the artwork keeps running and the page says why
    rf.wifiOk = (halWifiUp || halFreeHeap() >= RF_NEED_WIFI) && rfWifiScanStart();
    rf.tLastSweep = now;
    if (rf.wifiOk) { rf.phase = 1; rf.tPhase = now; }
    snprintf(rf.status, sizeof(rf.status), rf.wifiOk ? "Wi-Fi sweep" : (halFreeHeap() < RF_NEED_WIFI && !halWifiUp ? "Wi-Fi: memory short" : "Wi-Fi did not start"));
    return;
  }
  if (wantB) {
    if (!bleScanning) {
      if ((uint32_t)(now - rf.tLastBle) < 2500u && !rf.bleOk && rf.tLastBle) { /* wait before trying again */ }
      else { rf.bleOk = (bleUp || halFreeHeap() >= RF_NEED_BLE) && rfBleScan(true); rf.tLastBle = now; RfBleSnap drop; rfBleHarvest(drop); }
    }
    else if ((uint32_t)(now - rf.tLastBle) >= 1500u) {
      RfBleSnap bs; rfBleHarvest(bs);
      rfTakeBle(bs, (float)(now - rf.tLastBle) * 0.001f, alpha);
      rf.tLastBle = now;
      if (cfg.classic && FF_CLASSIC_BT && (now / 1000u) % 20u == 0) rfClassicInquiry();
      rfNormalise(); rfMap();
    }
    snprintf(rf.status, sizeof(rf.status), rf.bleOk ? "Listening for adverts" : (halFreeHeap() < RF_NEED_BLE && !bleUp ? "Bluetooth: memory short" : "Bluetooth did not start"));
  } else snprintf(rf.status, sizeof(rf.status), "Between sweeps");
  if (!wantB && rfWantsBle()) snprintf(rf.status, sizeof(rf.status), "Restart to switch Bluetooth on");
}
// take the present surroundings as the neutral point
static void rfCalibrate() {
  if (rf.haveWifi) cfg.baseWifi10 = (uint16_t)iclamp((int)(rf.nets * 10.0f + 0.5f), 5, 3000);
  if (rf.haveBle) cfg.baseBle10 = (uint16_t)iclamp((int)(rf.bleRate * 10.0f + 0.5f), 5, 20000);
  float r = 0; int n = 0;
  if (rf.haveWifi && rf.wifiRssi < 0) { r += rf.wifiRssi; n++; }
  if (rf.haveBle && rf.bleRssi < 0) { r += rf.bleRssi; n++; }
  if (n) cfg.baseRssi = (int8_t)iclamp((int)(r / (float)n), -110, -20);
  cfg.baseSet = 1;
  cfgSave();
  rfNormalise(); rfMap();
}
#else
static void rfService() { snprintf(rf.status, sizeof(rf.status), "Built without radio code"); }
static void rfSlew(float) {}
static void rfCalibrate() {}
#endif
