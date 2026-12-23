// props.h - every adjustable value of a composition and of the device as a numbered property, so the
// console, More, RF Studio and Settings pages can all be built from simple tables (ui.h, Sheet).
#pragma once
#include "canvas.h"

enum {
  // pattern slot (uses propSlot)
  P_PRESET = 1, P_FAMILY, P_SUB, P_ITERS, P_POWER, P_ZOOM, P_ROT, P_CA, P_CB, P_P1, P_P2, P_DENS, P_CMODE, P_NEWSEED, P_RESETVIEW, P_COPYSLOT,
  // mixer
  P_MIX, P_MIXAMT, P_PROFILE, P_HYBVAR, P_PHASE, P_OVERLAY, P_SWAP, P_SURPRISE, P_SEEDINFO,
  // colour (uses propSlot)
  P_SLOT, P_PAL, P_STOPS, P_INTERIOR, P_SAT, P_CON, P_BRI, P_BAND, P_QUANT, P_OFS, P_SPEED, P_DIR,
  // motion
  P_FLOW, P_STEPPED, P_SMOD, P_OPPOSE, P_SPEEDA, P_SPEEDB, P_MORPH, P_SPIN, P_BREATHE, P_TILEANIM, P_AUTOVARY,
  P_LOCK_FAM, P_LOCK_COEFF, P_LOCK_CAM, P_LOCK_PAL, P_LOCK_SPEED, P_LOCK_SYM, P_GESTURE,
  // shape (uses propSlot)
  P_MIRROR, P_FOLDS, P_TILE, P_TWIST, P_WARP, P_RIPPLE, P_FOLD, P_POLAR, P_FIELD, P_FIELDAMT,
  // More
  P_DIRA, P_DIRB, P_FREEZE, P_DBLTAP,
  // RF Studio
  P_RFON, R_MODE, R_CLASSIC, P_RFSENS, P_RFINFL, P_RFT0, P_RFT1, P_RFT2, P_RFT3, P_RFT4, P_RFMIN, P_RFMAX, P_RFINT, P_RFSMOOTH, P_RFHYST, P_RFCOOL, R_CALIB, R_RESTART,
  // Settings
  C_BACKLIGHT, C_INVERT, C_SWAPRB, C_COLTEST, C_FLIP, C_DETAIL, C_MOTION, C_SENS, C_SMOOTH, C_TRAIL, C_SAFE, C_BCAP, C_FPS, C_AUTOSAVE, C_STOREVOL,
  C_CALIB, C_RESCAN, C_DEFAULTS, C_RESTART, C_INFO_INT, C_INFO_SD, C_INFO_HEAP, C_INFO_FIELD, C_INFO_VER,
  P_LAST
};
static uint8_t propSlot = 0;            // slot edited by the slot-dependent properties
static uint16_t propHistId = 0; static uint32_t propHistT = 0;
static bool cfgDirty = false;
static void appOpenStops(); static void appOpenCalib(); static void appOpenColourTest(); static void appRestart();

static inline int zoomFromScale(float sc) { return iclamp((int)(-logf(sc / 4.0f) / 0.06f + 0.5f), 0, 200); }
static inline float scaleFromZoom(int z) { return 4.0f * expf(-0.06f * (float)z); }
static const char* const MIRROR_NAMES[4] = { "Off", "Left-right", "Top-bottom", "Both" };
static const char* const DETAIL_NAMES[4] = { "Automatic", "Full 320x240", "Reduced 240x180", "Low 160x120" };
static const char* const DBL_NAMES[3] = { "Zoom in", "Next palette", "Next preset" };
static const char* const RFMODE_NAMES[4] = { "Off", "Wi-Fi", "BLE", "Both" };
static const char* const HYB_NAMES[3] = { "Weighted", "Radial", "Masked" };

static int propGet(uint16_t id) {
  const Layer& L = S.L[propSlot]; const Pal& P = S.pal[propSlot];
  switch (id) {
    case P_PRESET: return L.preset < PRESET_COUNT ? L.preset : PRESET_COUNT;
    case P_FAMILY: return L.family;
    case P_SUB: return L.sub;
    case P_ITERS: return L.iters;
    case P_POWER: return L.power;
    case P_ZOOM: return zoomFromScale(L.scale);
    case P_ROT: { int d = (int)(L.rot * 57.29578f) % 360; if (d < 0) d += 360; return d; }
    case P_CA: return (int)(L.ca * 1000.0f + (L.ca >= 0 ? 0.5f : -0.5f));
    case P_CB: return (int)(L.cb * 1000.0f + (L.cb >= 0 ? 0.5f : -0.5f));
    case P_P1: return (int)(L.p1 * 100.0f + 0.5f);
    case P_P2: return (int)(L.p2 * 100.0f + 0.5f);
    case P_DENS: return L.density;
    case P_CMODE: return L.colorMode;
    case P_MIX: return S.mix;
    case P_MIXAMT: return S.mixAmt;
    case P_PROFILE: return S.profile;
    case P_HYBVAR: return S.hybridVar % 3;
    case P_PHASE: return S.phaseOn;
    case P_OVERLAY: return S.overlay;
    case P_SLOT: return propSlot;
    case P_PAL: return P.id < PAL_COUNT ? P.id : PAL_COUNT;
    case P_INTERIOR: return P.interior;
    case P_SAT: return P.sat;
    case P_CON: return P.con;
    case P_BRI: return P.bri;
    case P_BAND: return P.band;
    case P_QUANT: return P.quant;
    case P_OFS: return P.ofs;
    case P_SPEED: return S.speed[propSlot];
    case P_DIR: return S.dir[propSlot] < 0 ? 1 : 0;
    case P_FLOW: return S.flowStyle;
    case P_STEPPED: return S.stepped;
    case P_SMOD: return S.speedMod;
    case P_OPPOSE: return S.opposing;
    case P_SPEEDA: return S.speed[0];
    case P_SPEEDB: return S.speed[1];
    case P_MORPH: return S.morph;
    case P_SPIN: return S.spin;
    case P_BREATHE: return S.breathe;
    case P_TILEANIM: return S.tileAnim;
    case P_AUTOVARY: return S.autoVary;
    case P_LOCK_FAM: return (S.locks & LOCK_FAMILY) ? 1 : 0;
    case P_LOCK_COEFF: return (S.locks & LOCK_COEFF) ? 1 : 0;
    case P_LOCK_CAM: return (S.locks & LOCK_CAMERA) ? 1 : 0;
    case P_LOCK_PAL: return (S.locks & LOCK_PALETTE) ? 1 : 0;
    case P_LOCK_SPEED: return (S.locks & LOCK_SPEED) ? 1 : 0;
    case P_LOCK_SYM: return (S.locks & LOCK_SYMMETRY) ? 1 : 0;
    case P_GESTURE: return S.gesture;
    case P_MIRROR: return L.mirror;
    case P_FOLDS: return L.folds;
    case P_TILE: return L.tile;
    case P_TWIST: return L.twist;
    case P_WARP: return L.warp;
    case P_RIPPLE: return L.ripple;
    case P_FOLD: return L.fold;
    case P_POLAR: return L.polar;
    case P_FIELD: return L.field;
    case P_FIELDAMT: return L.fieldAmt;
    case P_DIRA: return S.dir[0] < 0 ? 1 : 0;
    case P_DIRB: return S.dir[1] < 0 ? 1 : 0;
    case P_FREEZE: return anim.frozen;
    case P_DBLTAP: return cfg.dblTap;
    case P_RFON: return S.rf.on;
    case R_MODE: return cfg.rfMode;
    case R_CLASSIC: return cfg.classic;
    case P_RFSENS: return S.rf.sens;
    case P_RFINFL: return S.rf.influence;
    case P_RFT0: case P_RFT1: case P_RFT2: case P_RFT3: case P_RFT4: return S.rf.target[id - P_RFT0];
    case P_RFMIN: return S.rf.outMin;
    case P_RFMAX: return S.rf.outMax;
    case P_RFINT: return S.rf.interval;
    case P_RFSMOOTH: return S.rf.smooth;
    case P_RFHYST: return S.rf.hyst;
    case P_RFCOOL: return S.rf.cooldown;
    case C_BACKLIGHT: return cfg.backlight;
    case C_INVERT: return cfg.invert;
    case C_SWAPRB: return cfg.swapRB;
    case C_FLIP: return cfg.flip;
    case C_DETAIL: return cfg.detail;
    case C_MOTION: return cfg.motion;
    case C_SENS: return cfg.sens;
    case C_SMOOTH: return cfg.smooth;
    case C_TRAIL: return cfg.trail;
    case C_SAFE: return cfg.safeLimit;
    case C_BCAP: return cfg.brightCap;
    case C_FPS: return cfg.showFps;
    case C_AUTOSAVE: return cfg.autosave;
    case C_STOREVOL: return cfg.storeVol;
    default: return 0;
  }
}

// kind of change a property makes: 1 geometry (redraw), 2 palette, 3 motion only, 4 device setting
static int propKind(uint16_t id) {
  if (id >= C_BACKLIGHT || id == R_MODE || id == R_CLASSIC || id == P_DBLTAP) return 4;
  if (id >= P_SLOT && id <= P_OFS) return 2;
  if ((id >= P_PRESET && id <= P_PHASE) || (id >= P_MIRROR && id <= P_FIELDAMT)) return 1;
  return 3;
}
static void propSet(uint16_t id, int v) {
  Layer& L = S.L[propSlot]; Pal& P = S.pal[propSlot];
  int kind = propKind(id);
  uint32_t now = millis();
  if (kind != 4 && id != P_SLOT && id != P_FREEZE && (id != propHistId || (uint32_t)(now - propHistT) > 2500u)) { histPush(); }
  propHistId = id; propHistT = now;
  switch (id) {
    case P_PRESET: if (v < PRESET_COUNT) { sceneApplyPreset(S, propSlot, v); enginePalChanged(); } else L.preset = 255; break;
    case P_FAMILY: if (!(v == FAM_DRAWING && !S.hasSource)) { L.family = (uint8_t)v; L.sub = 0; L.preset = 255; } break;
    case P_SUB: { int n = famSubCount(L.family); if (L.family <= FAM_TRICORN) n = 5; L.sub = (uint8_t)((v % n + n) % n); L.preset = 255; break; }
    case P_ITERS: L.iters = (uint8_t)v; break;
    case P_POWER: L.power = (uint8_t)v; break;
    case P_ZOOM: L.scale = scaleFromZoom(v); break;
    case P_ROT: L.rot = (float)v * 0.0174533f; break;
    case P_CA: L.ca = (float)v * 0.001f; L.preset = 255; break;
    case P_CB: L.cb = (float)v * 0.001f; L.preset = 255; break;
    case P_P1: L.p1 = (float)v * 0.01f; break;
    case P_P2: L.p2 = (float)v * 0.01f; break;
    case P_DENS: L.density = (uint8_t)v; break;
    case P_CMODE: L.colorMode = (uint8_t)v; break;
    case P_MIX: S.mix = (uint8_t)v; engineFreshNext(); break;
    case P_MIXAMT: S.mixAmt = (uint8_t)v; break;
    case P_PROFILE: S.profile = (uint8_t)v; break;
    case P_HYBVAR: S.hybridVar = (uint8_t)v; break;
    case P_PHASE: S.phaseOn = (uint8_t)(v ? 1 : 0); break;
    case P_OVERLAY: S.overlay = (uint8_t)v; break;
    case P_SLOT: propSlot = (uint8_t)(v & 1); return;
    case P_PAL: if (v < PAL_COUNT) { palHistPush(P); uint8_t b = P.band, in = P.interior; palFromDef(P, v); P.band = b; P.interior = in; } break;
    case P_INTERIOR: P.interior = (uint8_t)(v ? 1 : 0); break;
    case P_SAT: P.sat = (uint8_t)v; break;
    case P_CON: P.con = (uint8_t)v; break;
    case P_BRI: P.bri = (uint8_t)v; break;
    case P_BAND: P.band = (uint8_t)v; break;
    case P_QUANT: P.quant = (uint8_t)(v == 1 ? 2 : v); break;
    case P_OFS: P.ofs = (uint8_t)v; break;
    case P_SPEED: S.speed[propSlot] = (uint8_t)v; break;
    case P_DIR: S.dir[propSlot] = (int8_t)(v ? -1 : 1); break;
    case P_FLOW: S.flowStyle = (uint8_t)v; break;
    case P_STEPPED: S.stepped = (uint8_t)(v ? 1 : 0); break;
    case P_SMOD: S.speedMod = (uint8_t)v; break;
    case P_OPPOSE: S.opposing = (uint8_t)(v ? 1 : 0); break;
    case P_SPEEDA: S.speed[0] = (uint8_t)v; break;
    case P_SPEEDB: S.speed[1] = (uint8_t)v; break;
    case P_MORPH: S.morph = (uint8_t)v; break;
    case P_SPIN: S.spin = (int8_t)v; break;
    case P_BREATHE: S.breathe = (uint8_t)v; break;
    case P_TILEANIM: S.tileAnim = (uint8_t)(v ? 1 : 0); break;
    case P_AUTOVARY: S.autoVary = (uint8_t)v; break;
    case P_LOCK_FAM: S.locks = (uint8_t)(v ? (S.locks | LOCK_FAMILY) : (S.locks & ~LOCK_FAMILY)); break;
    case P_LOCK_COEFF: S.locks = (uint8_t)(v ? (S.locks | LOCK_COEFF) : (S.locks & ~LOCK_COEFF)); break;
    case P_LOCK_CAM: S.locks = (uint8_t)(v ? (S.locks | LOCK_CAMERA) : (S.locks & ~LOCK_CAMERA)); break;
    case P_LOCK_PAL: S.locks = (uint8_t)(v ? (S.locks | LOCK_PALETTE) : (S.locks & ~LOCK_PALETTE)); break;
    case P_LOCK_SPEED: S.locks = (uint8_t)(v ? (S.locks | LOCK_SPEED) : (S.locks & ~LOCK_SPEED)); break;
    case P_LOCK_SYM: S.locks = (uint8_t)(v ? (S.locks | LOCK_SYMMETRY) : (S.locks & ~LOCK_SYMMETRY)); break;
    case P_GESTURE: S.gesture = (uint8_t)v; break;
    case P_MIRROR: L.mirror = (uint8_t)v; break;
    case P_FOLDS: L.folds = (uint8_t)(v == 1 ? (L.folds > 1 ? 0 : 2) : v); break;
    case P_TILE: L.tile = (uint8_t)(v == 1 ? (L.tile > 1 ? 0 : 2) : v); break;
    case P_TWIST: L.twist = (int8_t)v; break;
    case P_WARP: L.warp = (uint8_t)v; break;
    case P_RIPPLE: L.ripple = (uint8_t)v; break;
    case P_FOLD: L.fold = (uint8_t)v; break;
    case P_POLAR: L.polar = (uint8_t)v; break;
    case P_FIELD: L.field = (uint8_t)v; if (!S.phaseOn) S.phaseOn = 1; break;
    case P_FIELDAMT: L.fieldAmt = (uint8_t)v; break;
    case P_DIRA: S.dir[0] = (int8_t)(v ? -1 : 1); break;
    case P_DIRB: S.dir[1] = (int8_t)(v ? -1 : 1); break;
    case P_FREEZE: anim.frozen = (uint8_t)(v ? 1 : 0); return;
    case P_DBLTAP: cfg.dblTap = (uint8_t)v; break;
    case P_RFON: S.rf.on = (uint8_t)(v ? 1 : 0); break;
    case R_MODE:
      if (v && !cfg.rfMode && !S.rf.on) S.rf.on = 1;                                // radios switched on: this composition answers to them
      cfg.rfMode = (uint8_t)v; cfgSave(); cfgSyncBtKeep(); break;                   // stored at once: it decides the memory layout at the next start
    case R_CLASSIC: cfg.classic = (uint8_t)(v ? 1 : 0); break;
    case P_RFSENS: S.rf.sens = (uint8_t)v; break;
    case P_RFINFL: S.rf.influence = (uint8_t)v; break;
    case P_RFT0: case P_RFT1: case P_RFT2: case P_RFT3: case P_RFT4: S.rf.target[id - P_RFT0] = (uint8_t)v; break;
    case P_RFMIN: S.rf.outMin = (uint8_t)v; if (S.rf.outMax < v) S.rf.outMax = (uint8_t)v; break;
    case P_RFMAX: S.rf.outMax = (uint8_t)v; if (S.rf.outMin > v) S.rf.outMin = (uint8_t)v; break;
    case P_RFINT: S.rf.interval = (uint8_t)v; break;
    case P_RFSMOOTH: S.rf.smooth = (uint8_t)v; break;
    case P_RFHYST: S.rf.hyst = (uint8_t)v; break;
    case P_RFCOOL: S.rf.cooldown = (uint8_t)v; break;
    case C_BACKLIGHT: cfg.backlight = (uint8_t)v; break;
    case C_INVERT: cfg.invert = (uint8_t)(v ? 1 : 0); break;
    case C_SWAPRB: cfg.swapRB = (uint8_t)(v ? 1 : 0); break;
    case C_FLIP: cfg.flip = (uint8_t)(v ? 1 : 0); break;
    case C_DETAIL: cfg.detail = (uint8_t)v; break;
    case C_MOTION: cfg.motion = (uint8_t)(v ? 1 : 0); engMotionSharp = cfg.motion == 0; break;
    case C_SENS: cfg.sens = (uint8_t)v; break;
    case C_SMOOTH: cfg.smooth = (uint8_t)v; break;
    case C_TRAIL: cfg.trail = (uint8_t)(v ? 1 : 0); break;
    case C_SAFE: cfg.safeLimit = (uint8_t)v; break;
    case C_BCAP: cfg.brightCap = (uint8_t)v; break;
    case C_FPS: cfg.showFps = (uint8_t)(v ? 1 : 0); break;
    case C_AUTOSAVE: cfg.autosave = (uint8_t)(v ? 1 : 0); break;
    case C_STOREVOL: cfg.storeVol = (uint8_t)v; break;
    default: break;
  }
  if (kind == 4) { cfgApply(); cfgDirty = true; uiInvalidateAll(); return; }
  if (kind == 2) enginePalChanged();
  if (kind == 1) engineKick(KICK_FULL);
  sceneDirty = true;
}

static void propText(uint16_t id, int v, char* out, int cap) {
  const Layer& L = S.L[propSlot];
  out[0] = 0;
  switch (id) {
    case P_PRESET: snprintf(out, cap, "%s", v < PRESET_COUNT ? PRESET_NAMES[v] : "Custom"); break;
    case P_FAMILY: snprintf(out, cap, "%s", FAM_NAMES[iclamp(v, 0, FAM_COUNT - 1)]); break;
    case P_SUB:
      if (L.family <= FAM_TRICORN) snprintf(out, cap, "Trap: %s", SUB_TRAP[iclamp(v, 0, 4)]);
      else snprintf(out, cap, "%s", famSubName(L.family, (uint8_t)v));
      break;
    case P_ROT: snprintf(out, cap, "%d deg", v); break;
    case P_CA: case P_CB: snprintf(out, cap, "%s%d.%03d", v < 0 ? "-" : "", abs(v) / 1000, abs(v) % 1000); break;
    case P_P1: case P_P2: snprintf(out, cap, "0.%02d", iclamp(v, 0, 99)); if (v >= 100) snprintf(out, cap, "1.00"); break;
    case P_CMODE: snprintf(out, cap, "%s", CM_NAMES[iclamp(v, 0, CM_COUNT - 1)]); break;
    case P_MIX: snprintf(out, cap, "%s", MIX_NAMES[iclamp(v, 0, MIX_COUNT - 1)]); break;
    case P_PROFILE: snprintf(out, cap, "%s", PROF_NAMES[iclamp(v, 0, 2)]); break;
    case P_HYBVAR: snprintf(out, cap, "%s", HYB_NAMES[iclamp(v, 0, 2)]); break;
    case P_OVERLAY: snprintf(out, cap, "%s", OVL_NAMES[iclamp(v, 0, 2)]); break;
    case P_SLOT: snprintf(out, cap, "%s", v ? "Slot B" : "Slot A"); break;
    case P_PAL: snprintf(out, cap, "%s", v < PAL_COUNT ? PALETTES[v].name : "Custom"); break;
    case P_INTERIOR: snprintf(out, cap, "%s", v ? "Luminous" : "Black"); break;
    case P_QUANT: if (v < 2) snprintf(out, cap, "Off"); else snprintf(out, cap, "%d steps", v); break;
    case P_DIR: case P_DIRA: case P_DIRB: snprintf(out, cap, "%s", v ? "Reverse" : "Forward"); break;
    case P_FLOW: snprintf(out, cap, "%s", FLOW_NAMES[iclamp(v, 0, FLOW_COUNT - 1)]); break;
    case P_SMOD: snprintf(out, cap, "%s", SMOD_NAMES[iclamp(v, 0, 2)]); break;
    case P_AUTOVARY: if (!v) snprintf(out, cap, "Off"); else snprintf(out, cap, "%d min", v); break;
    case P_GESTURE: snprintf(out, cap, "%s", GES_NAMES[iclamp(v, 0, 2)]); break;
    case P_MIRROR: snprintf(out, cap, "%s", MIRROR_NAMES[iclamp(v, 0, 3)]); break;
    case P_FOLDS: case P_TILE: if (v < 2) snprintf(out, cap, "Off"); break;
    case P_POLAR: snprintf(out, cap, "%s", POL_NAMES[iclamp(v, 0, 2)]); break;
    case P_FIELD: snprintf(out, cap, "%s", FLD_NAMES[iclamp(v, 0, FLD_COUNT - 1)]); break;
    case P_FREEZE: snprintf(out, cap, "%s", v ? "Frozen" : "Animated"); break;
    case P_DBLTAP: snprintf(out, cap, "%s", DBL_NAMES[iclamp(v, 0, 2)]); break;
    case R_MODE: snprintf(out, cap, "%s", RFMODE_NAMES[iclamp(v, 0, 3)]); break;
    case P_RFT0: case P_RFT1: case P_RFT2: case P_RFT3: case P_RFT4:
      // with live data: the present level of this measurement, 0 to 100
      if (v != RFT_NONE && rf.influence > 0.001f) snprintf(out, cap, "%s %d", RFT_NAMES[iclamp(v, 0, RFT_COUNT - 1)], (int)(rf.sig[id - P_RFT0] * 100.0f + 0.5f));
      else snprintf(out, cap, "%s", RFT_NAMES[iclamp(v, 0, RFT_COUNT - 1)]);
      break;
    case P_RFINT: case P_RFCOOL: snprintf(out, cap, "%d s", v); break;
    case P_RFINFL: if (v == 0) snprintf(out, cap, "Manual"); else snprintf(out, cap, "RF %d%%", v); break;
    case C_DETAIL: snprintf(out, cap, "%s", DETAIL_NAMES[iclamp(v, 0, 3)]); break;
    case C_MOTION: snprintf(out, cap, "%s", v ? "Fast, coarse" : "Sharp"); break;
    case C_STOREVOL: snprintf(out, cap, "%s", v ? "Internal" : "Card if present"); break;
    case C_BACKLIGHT: case C_SENS: case C_SAFE: case C_BCAP: snprintf(out, cap, "%d%%", v); break;
    case P_SEEDINFO: snprintf(out, cap, "%08lX", (unsigned long)surpriseSeed); break;
    case C_INFO_INT: case C_INFO_SD: {
      int vol = id == C_INFO_SD ? 1 : 0;
      if (!stOk(vol)) snprintf(out, cap, "%s", vol ? "No card" : "Not available");
      else {
        uint64_t fr = stTotal(vol) - stUsed(vol);
        if (fr >= (1ull << 30)) snprintf(out, cap, "%u.%u GB free", (unsigned)(fr >> 30), (unsigned)(((fr >> 20) & 1023) * 10 / 1024));
        else if (fr >= (1ull << 20)) snprintf(out, cap, "%u MB free", (unsigned)(fr >> 20));
        else snprintf(out, cap, "%u KB free", (unsigned)(fr >> 10));
      }
      break;
    }
    case C_INFO_HEAP: snprintf(out, cap, "%u KB", (unsigned)(halFreeHeap() >> 10)); break;
    case C_INFO_FIELD: snprintf(out, cap, "%d x %d", FW, FH); break;
    case C_INFO_VER: snprintf(out, cap, "%s %s", FF_VERSION, FF_REV); break;
    default: break;
  }
}

static void propAction(uint16_t id) {
  Layer& L = S.L[propSlot];
  switch (id) {
    case P_NEWSEED: histPush(); L.seed = hash32(L.seed + halRand()); L.preset = 255; engineKick(KICK_FULL); break;
    case P_RESETVIEW: resetView(); break;
    case P_COPYSLOT: histPush(); S.L[propSlot ^ 1] = L; S.pal[propSlot ^ 1] = S.pal[propSlot]; enginePalChanged(); engineKick(KICK_FULL); toast(propSlot ? "Copied to slot A" : "Copied to slot B"); break;
    case P_SWAP: {
      histPush();
      Layer t = S.L[0]; S.L[0] = S.L[1]; S.L[1] = t;
      Pal p = S.pal[0]; S.pal[0] = S.pal[1]; S.pal[1] = p;
      uint8_t sp = S.speed[0]; S.speed[0] = S.speed[1]; S.speed[1] = sp;
      int8_t d = S.dir[0]; S.dir[0] = S.dir[1]; S.dir[1] = d;
      enginePalChanged(); engineFreshNext(); engineKick(KICK_FULL);
      break;
    }
    case P_SURPRISE: doSurprise(); break;
    case P_STOPS: appOpenStops(); break;
    case R_CALIB: rfCalibrate(); toast("Baseline set to the present level"); break;
    case R_RESTART: case C_RESTART: appRestart(); break;
    case C_CALIB: appOpenCalib(); break;
    case C_COLTEST: appOpenColourTest(); break;
    case C_RESCAN: toast(stMountSd() ? "Card found" : "No card found"); break;
    case C_DEFAULTS: { Settings keep = cfg; cfgDefault(); memcpy(cfg.ssid, keep.ssid, sizeof(cfg.ssid)); memcpy(cfg.pass, keep.pass, sizeof(cfg.pass)); cfg.gameHigh = keep.gameHigh; cfg.gameBest = keep.gameBest; cfg.unlocked = keep.unlocked; cfgApply(); cfgSave(); cfgSyncBtKeep(); toast("Settings restored"); break; }
    default: break;
  }
  uiInvalidateAll();
}

// long lists open a picker
static uint16_t pickId; static int pickLo;
static void propPickText(int i, char* out, int cap) { propText(pickId, i + pickLo, out, cap); if (!out[0]) snprintf(out, (size_t)cap, "%d", i + pickLo); }
static void propPickDone(int i) { propSet(pickId, i + pickLo); }
static void propPick(uint16_t id) {
  int n = 0; const char* title = "Choose";
  pickLo = 0;
  switch (id) {
    case P_PRESET: n = PRESET_COUNT; title = "PRESET"; break;
    case P_FAMILY: n = S.hasSource ? FAM_COUNT : FAM_COUNT - 1; title = "FAMILY"; break;
    case P_MIX: n = MIX_COUNT; title = "MIXER"; break;
    case P_PAL: n = PAL_COUNT; title = "PALETTE"; break;
    case P_FIELD: n = FLD_COUNT; title = "PHASE FIELD"; break;
    case P_RFT0: case P_RFT1: case P_RFT2: case P_RFT3: case P_RFT4: n = RFT_COUNT; title = RFS_NAMES[id - P_RFT0]; break;
    default: return;
  }
  pickId = id;
  pickOpen(title, n, propGet(id), propPickText, propPickDone);
}
