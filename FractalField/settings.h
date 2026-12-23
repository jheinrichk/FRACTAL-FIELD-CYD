// settings.h - device settings kept in flash (NVS): display, gestures, radios, clock, game progress.
#pragma once
#include "store.h"
#include "ui.h"

#define CFG_VER 6               // 6 (r5): motion and swapRB added at the end; a version 5 block is taken over
struct Settings {
  uint8_t ver;
  uint8_t backlight;            // 10..100
  uint8_t invert, flip;
  uint8_t rfMode;               // 0 off, 1 Wi-Fi, 2 BLE, 3 both
  uint8_t classic;              // optional Classic Bluetooth inquiry
  uint8_t detail;               // artwork detail: 0 automatic, 1 full, 2 reduced, 3 low
  uint8_t sens;                 // gesture sensitivity 20..200 percent
  uint8_t smooth;               // drag smoothing 0..90
  uint8_t dblTap;               // double tap: 0 zoom in, 1 next palette, 2 next preset
  uint8_t trail;                // a drag leaves a decaying deformation trail
  uint8_t safeLimit, brightCap, showFps, autosave, storeVol;
  uint8_t baseSet; int8_t baseRssi; uint16_t baseWifi10, baseBle10;      // RF baseline: networks and adverts per second, in tenths
  uint8_t tzIdx, nightDim, nightFrom, nightTo, nightLevel, timeoutMin, ntpBoot;
  uint8_t gameRelaxed, gameRf, gameBest, unlocked;
  uint32_t gameHigh;
  ClockCfg clk;
  char ssid[33];
  char pass[65];
  uint8_t motion;               // moving pictures: 0 sharp (the motion waits for the drawing), 1 fast and coarse
  uint8_t swapRB;               // red and blue exchanged (panel with the other colour order)
};
static Settings cfg;

static void cfgDefault() {
  memset(&cfg, 0, sizeof(cfg));
  cfg.ver = CFG_VER;
  cfg.backlight = 85; cfg.sens = 100; cfg.smooth = 30; cfg.safeLimit = 60; cfg.brightCap = 100; cfg.autosave = 1;
  cfg.showFps = FF_SHOW_FPS;
  cfg.baseWifi10 = 80; cfg.baseBle10 = 300; cfg.baseRssi = -68;
  cfg.tzIdx = 0; cfg.nightFrom = 22; cfg.nightTo = 7; cfg.nightLevel = 25;
  clockCfgDefault(cfg.clk);
}
static void cfgApply() {
  halBacklight(cfg.backlight);
  halInvert(cfg.invert != 0);
  if (halFlipped != (cfg.flip != 0)) halFlip(cfg.flip != 0);
  cfgDragSmooth = cfg.smooth;
  cfgSafeLimit = cfg.safeLimit; cfgBrightCap = cfg.brightCap;
  cfgStoreVol = cfg.storeVol;
  engMotionSharp = cfg.motion == 0;
  gfxSwapRB = cfg.swapRB != 0;
}
static void cfgSave() { halPrefPut("cfg", &cfg, sizeof(cfg)); }
static bool cfgTakenOver = false;      // this start took over the settings of an earlier revision: the colour test is shown once
static void cfgLoad() {
  if (!halPrefGet("cfg", &cfg, sizeof(cfg)) || cfg.ver != CFG_VER) {
    // settings stored by r1 to r4 (version 5) are the same block without the fields added since: keep them
    Settings old;
    memset(&old, 0, sizeof(old));
    const size_t n = halPrefGetUpTo("cfg", &old, sizeof(old));
    if (n >= offsetof(Settings, motion) && old.ver == 5) {
      cfg = old; cfg.ver = CFG_VER; cfg.motion = 0; cfg.swapRB = 0;
#ifdef FF_PANEL_INV_NORMAL
      if (FF_PANEL_INV_NORMAL) cfg.invert = 0;     // r4 needed "Invert colours" on to show true colours on such a panel
#endif
      cfgSave();
      cfgTakenOver = true;
    } else cfgDefault();
  }
  if (cfg.motion > 1) cfg.motion = 0;
  if (cfg.swapRB > 1) cfg.swapRB = 0;
  cfg.backlight = (uint8_t)iclamp(cfg.backlight, 10, 100);
  if (cfg.rfMode > 3) cfg.rfMode = 0;
  if (cfg.detail > 3) cfg.detail = 0;
  cfg.sens = (uint8_t)iclamp(cfg.sens, 20, 200);
  if (cfg.smooth > 90) cfg.smooth = 90;
  if (cfg.dblTap > 2) cfg.dblTap = 0;
  if (cfg.safeLimit > 100) cfg.safeLimit = 100;
  cfg.brightCap = (uint8_t)iclamp(cfg.brightCap, 30, 100);
  if (cfg.storeVol > 1) cfg.storeVol = 0;
  if (cfg.nightFrom > 23) cfg.nightFrom = 22;
  if (cfg.nightTo > 23) cfg.nightTo = 7;
  cfg.nightLevel = (uint8_t)iclamp(cfg.nightLevel, 5, 100);
  if (cfg.timeoutMin > 60) cfg.timeoutMin = 0;
  clockCfgSanitize(cfg.clk);
  cfg.ssid[32] = 0; cfg.pass[64] = 0;
}
// Bluetooth memory is kept or released when the board starts, so a change needs a restart
static inline bool rfWantsBle() { return FF_RF && FF_BLE && (cfg.rfMode & 2); }
static void cfgSyncBtKeep() { halPrefPutU8("btkeep", rfWantsBle() ? 1 : 0); }
static inline bool rfRestartNeeded() { return rfWantsBle() != halBtKept; }
