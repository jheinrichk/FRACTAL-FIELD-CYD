// canvas.h - the full-screen artwork: stylus gestures, the Quick Controls dock, transient feedback and
// the optional overlay. Nothing is permanently on screen except the artwork.
//
// Gesture priority: controls first (dock keys, banner), then the edge zones, then the bare artwork.
// The interpretation of a stroke is locked when the drag begins. A tap acts on release; a double tap
// and a long hold suppress the single tap. A stationary hold of five seconds opens the menu.
#pragma once
#include "rf.h"

// ---------------------------------------------------------------- undo / redo, palette history
#define HIST_N 6
static Scene histUndo[HIST_N], histRedo[HIST_N];
static int histUndoN = 0, histRedoN = 0;
static void histPush() {
  if (histUndoN == HIST_N) { memmove(&histUndo[0], &histUndo[1], sizeof(Scene) * (HIST_N - 1)); histUndoN--; }
  histUndo[histUndoN++] = S;
  histRedoN = 0;
  sceneDirty = true;
}
static bool histStep(bool redo) {
  Scene* from = redo ? histRedo : histUndo; int& fn = redo ? histRedoN : histUndoN;
  Scene* to = redo ? histUndo : histRedo;   int& tn = redo ? histUndoN : histRedoN;
  if (fn == 0) return false;
  if (tn == HIST_N) { memmove(&to[0], &to[1], sizeof(Scene) * (HIST_N - 1)); tn--; }
  to[tn++] = S;
  S = from[--fn];
  enginePalChanged(); engineKick(KICK_FULL);
  sceneDirty = true;
  return true;
}
#define PALHIST_N 6
static Pal palHist[PALHIST_N];
static int palHistN = 0;
static void palHistPush(const Pal& p) {
  for (int i = 0; i < palHistN; i++) if (!memcmp(&palHist[i], &p, sizeof(Pal))) return;
  if (palHistN == PALHIST_N) { memmove(&palHist[0], &palHist[1], sizeof(Pal) * (PALHIST_N - 1)); palHistN--; }
  palHist[palHistN++] = p;
}
// step slot's palette through the built-in list
static void paletteStep(int slot, int dir) {
  palHistPush(S.pal[slot]);
  int id = S.pal[slot].id < PAL_COUNT ? S.pal[slot].id : (dir > 0 ? PAL_COUNT - 1 : 0);
  id = (id + dir + PAL_COUNT) % PAL_COUNT;
  uint8_t band = S.pal[slot].band, in = S.pal[slot].interior, ofs = S.pal[slot].ofs;
  palFromDef(S.pal[slot], id);
  S.pal[slot].band = band; S.pal[slot].interior = in; S.pal[slot].ofs = ofs;
  enginePalChanged();
  sceneDirty = true;
}
static void presetStep(int dir) {
  histPush();
  int id = S.L[0].preset < PRESET_COUNT ? S.L[0].preset : 0;
  id = (id + dir + PRESET_COUNT) % PRESET_COUNT;
  sceneApplyPreset(S, 0, id);
  enginePalChanged(); engineKick(KICK_FULL);
}

// ---------------------------------------------------------------- saving the composition on screen
static void defaultName(char* out, size_t cap, const char* stem) { snprintf(out, cap, "%s %02u", stem, (unsigned)((stSeq + 1) % 100u)); }
static bool compSaveNew(const char* name, uint8_t type, const ClockCfg* cc) {
  int vol = stSaveVol();
  uint16_t id = stNewId(vol);
  if (!id) { snprintf(stError, sizeof(stError), "No free file number"); return false; }
  if (!saveComposition(type, name, id, vol, cc, 0)) return false;
  if (type == FT_COMP) { curFileId = id; curFileVol = (uint8_t)vol; snprintf(curFileName, sizeof(curFileName), "%s", name); sceneDirty = false; }
  return true;
}
static uint32_t surpriseSeed = 0x00F1E1D0u;      // appBegin() mixes in a value that differs at every power-up
static uint8_t surpriseSinceRing = 9;            // Surprises since the last ring-shaped one
static void doSurprise() {
  histPush();
  // a picture of concentric rings comes at most once in four Surprises
  for (int tries = 0; tries < 8; tries++) {
    surpriseSeed = hash32(surpriseSeed + 0x9E3779B9u);
    sceneSurprise(S, surpriseSeed);
    if (!sceneRingLike(S) || surpriseSinceRing >= 3) break;
  }
  if (sceneRingLike(S)) surpriseSinceRing = 0; else if (surpriseSinceRing < 200) surpriseSinceRing++;
  enginePalChanged(); engineKick(KICK_FULL);
}
static void resetView() {
  histPush();
  for (int k = 0; k < 2; k++) {
    Layer d; PresetExtra e;
    if (S.L[k].preset < PRESET_COUNT) presetGet(S.L[k].preset, d, e); else { layerDefault(d); d.cx = 0; d.cy = 0; }
    S.L[k].cx = d.cx; S.L[k].cy = d.cy; S.L[k].scale = d.scale; S.L[k].rot = d.rot;
  }
  S.focX = S.focY = 0;
  engineKick(KICK_FULL);
}

// ---------------------------------------------------------------- canvas state
enum { CV_ART, CV_PREVIEW, CV_CLOCK };
enum { G_NONE, G_CANVAS, G_PAN, G_SCULPT, G_ROTATE, G_PAINT, G_ZOOM, G_RATE, G_BOTTOM, G_DOCK, G_BANNER, G_DEAD };
#define DOCK_H 84
#define DOCK_TOP (SCREEN_H - DOCK_H)
enum { DK_PALM, DK_PALP, DK_FREEZE, DK_REVERSE, DK_RATEM, DK_RATEP, DK_GLIDE, DK_SURGE, DK_HYBRID, DK_PHASE, DK_SAVE, DK_MORE };
static const char* const DOCK_LABELS[12] = { "Pal -", "Pal +", "Freeze", "Reverse", "Rate -", "Rate +", "Glide", "Surge", "Hybrid", "Phase", "Save", "More" };

struct Cv {
  uint8_t mode;
  uint8_t g;
  bool    dock;  float dockY; uint32_t dockT; int8_t dockPress; uint32_t dockRep; uint8_t dockReps;
  Layer   start[2]; uint8_t startSpeed[2]; float startPhase[2]; float startAng; bool changed;
  uint8_t tapPending; int16_t tapX, tapY; uint32_t tapT;
  char    read[24]; uint32_t readUntil;
  int16_t trX[20], trY[20]; uint32_t trT[20]; uint8_t trN;
  float   pX[32], pY[32], pLX[32], pLY[32];
  uint32_t fpsT; uint16_t fpsN, fps;
  int8_t  bannerPress;
  char    banner[28];
  bool    holdFired;
};
static Cv cv;
static void (*cvHoldAction)() = nullptr;        // what the five-second hold opens
static void (*cvTapAction)(int x, int y) = nullptr;   // optional extra action for a single tap (clock)
static void (*cvBannerAction)(int which) = nullptr;   // preview banner: 0 Back, 1 Open
static void appOpenMenu(); static void appOpenMore(); static void appOpenSave();

static void cvReadout(const char* s) { snprintf(cv.read, sizeof(cv.read), "%s", s); cv.readUntil = millis() + 1300; }
static void cvReset(uint8_t mode) {
  memset(&cv, 0, sizeof(cv));
  cv.mode = mode; cv.dockY = (float)DOCK_H; cv.dockPress = -1; cv.bannerPress = -1;
  for (int i = 0; i < 32; i++) { cv.pX[i] = cv.pLX[i] = (float)(halRand() % SCREEN_W); cv.pY[i] = cv.pLY[i] = (float)(halRand() % SCREEN_H); }
  cv.fpsT = millis();
}
static inline void cvDockShow(bool on) { cv.dock = on; cv.dockT = millis(); cv.dockPress = -1; }
static inline int dockKeyAt(int x, int y) {
  if (y < DOCK_TOP + 6 || x < 4 || x >= 4 + 6 * 52) return -1;
  int row = (y - (DOCK_TOP + 6)) / 38, col = (x - 4) / 52;
  if (row > 1 || (x - 4) % 52 >= 50 || (y - (DOCK_TOP + 6)) % 38 >= 34) return -1;
  return row * 6 + col;
}
static void rateStep(int d) {
  for (int k = 0; k < 2; k++) S.speed[k] = (uint8_t)iclamp((int)S.speed[k] + d, 0, 100);
  char b[24]; snprintf(b, sizeof(b), "Rate %d", S.speed[0]); cvReadout(b);
  sceneDirty = true;
}
static void dockCommand(int id) {
  cv.dockT = millis();
  switch (id) {
    case DK_PALM: paletteStep(0, -1); cvReadout(PALETTES[S.pal[0].id < PAL_COUNT ? S.pal[0].id : 0].name); break;
    case DK_PALP: paletteStep(0, 1); cvReadout(PALETTES[S.pal[0].id < PAL_COUNT ? S.pal[0].id : 0].name); break;
    case DK_FREEZE: anim.frozen = anim.frozen ? 0 : 1; cvReadout(anim.frozen ? "Frozen" : "Animate"); break;
    case DK_REVERSE: S.dir[0] = (int8_t)-S.dir[0]; S.dir[1] = (int8_t)-S.dir[1]; cvReadout(S.dir[0] > 0 ? "Forward" : "Reverse"); sceneDirty = true; break;
    case DK_RATEM: rateStep(-4); break;
    case DK_RATEP: rateStep(4); break;
    case DK_GLIDE: histPush(); S.profile = PROF_GLIDE; engineKick(KICK_FULL); cvReadout("Glide"); break;
    case DK_SURGE: histPush(); S.profile = PROF_SURGE; engineKick(KICK_FULL); cvReadout("Surge"); break;
    case DK_HYBRID:
      histPush();
      if (S.profile == PROF_HYBRID) S.hybridVar = (uint8_t)((S.hybridVar + 1) % 3);
      S.profile = PROF_HYBRID; engineKick(KICK_FULL);
      cvReadout(S.hybridVar == 0 ? "Hybrid: weighted" : (S.hybridVar == 1 ? "Hybrid: radial" : "Hybrid: masked"));
      break;
    case DK_PHASE: histPush(); S.phaseOn = S.phaseOn ? 0 : 1; engineKick(KICK_FULL); cvReadout(S.phaseOn ? "Phase field on" : "Phase field off"); break;
    case DK_SAVE: appOpenSave(); break;
    case DK_MORE: appOpenMore(); break;
    default: break;
  }
}

// view position (u, v) of a screen point, and the camera of a slot
static inline void scrToView(int x, int y, float& u, float& v) { u = ((float)x - 160.0f) / 120.0f; v = ((float)y - 120.0f) / 120.0f; }
static inline void camDelta(const Layer& L, float du, float dv, float& dx, float& dy) {
  float cs = cosf(L.rot) * L.scale, sn = sinf(L.rot) * L.scale;
  dx = cs * du - sn * dv; dy = sn * du + cs * dv;
}
static void cvZoomAt(int x, int y, float factor) {
  float u, v; scrToView(x, y, u, v);
  for (int k = 0; k < 2; k++) {
    Layer& L = S.L[k];
    float dx, dy; camDelta(L, u, v, dx, dy);
    L.cx += dx * (1.0f - factor); L.cy += dy * (1.0f - factor);
    L.scale = fclampf(L.scale * factor, 2e-5f, 8.0f);
  }
}

static void cvTouch(const TEvent& e) {
  const uint32_t now = millis();
  const float sens = (float)cfg.sens * 0.01f;
  if (e.type == TE_DOWN) {
    cv.holdFired = false; cv.changed = false;
    cv.start[0] = S.L[0]; cv.start[1] = S.L[1];
    cv.startSpeed[0] = S.speed[0]; cv.startSpeed[1] = S.speed[1];
    cv.startPhase[0] = anim.phase[0]; cv.startPhase[1] = anim.phase[1];
    cv.startAng = atan2f((float)e.y - 120.0f, (float)e.x - 160.0f);
    if (cv.mode == CV_PREVIEW && e.y < 30) { cv.g = G_BANNER; cv.bannerPress = (int8_t)(e.x >= 250 ? 0 : (e.x >= 180 ? 1 : -1)); return; }
    if (cv.dock && e.y >= DOCK_TOP) { cv.g = G_DOCK; cv.dockPress = (int8_t)dockKeyAt(e.x, e.y); cv.dockT = now; cv.dockRep = now; cv.dockReps = 0; return; }
    if (e.y >= SCREEN_H - EDGE_BOTTOM_PX) cv.g = G_BOTTOM;
    else if (e.x < EDGE_LEFT_PX) cv.g = G_ZOOM;
    else if (e.x >= SCREEN_W - EDGE_RIGHT_PX) cv.g = G_RATE;
    else cv.g = G_CANVAS;
    return;
  }
  if (e.type == TE_MOVE) {
    int dx = e.x - touch.sx, dy = e.y - touch.sy;
    switch (cv.g) {
      case G_DOCK:
        cv.dockT = now;
        if (dy > 22) { cvDockShow(false); cv.g = G_DEAD; }                 // outward swipe retracts the dock
        else if (dockKeyAt(e.x, e.y) != cv.dockPress) cv.dockPress = -1;
        return;
      case G_BANNER: return;
      case G_BOTTOM:
        if (dy < -12) { cvDockShow(true); cv.g = G_DEAD; }                 // inward swipe from the bottom edge
        return;
      case G_ZOOM:
        if (!touch.dragging || (S.locks & LOCK_CAMERA)) return;
        for (int k = 0; k < 2; k++) S.L[k].scale = fclampf(cv.start[k].scale * expf((float)dy * 0.012f * sens), 2e-5f, 8.0f);
        { char b[24]; float z = 1.3f / S.L[0].scale; if (z >= 100.0f) snprintf(b, sizeof(b), "Zoom x%d", (int)z); else snprintf(b, sizeof(b), "Zoom x%d.%d", (int)z, (int)(z * 10.0f) % 10); cvReadout(b); }
        cv.changed = true; engineKick(KICK_DRAG);
        return;
      case G_RATE:
        if (!touch.dragging || (S.locks & LOCK_SPEED)) return;
        for (int k = 0; k < 2; k++) S.speed[k] = (uint8_t)iclamp((int)cv.startSpeed[k] - (int)((float)dy * 0.5f * sens), 0, 100);
        { char b[24]; snprintf(b, sizeof(b), "Rate %d", S.speed[0]); cvReadout(b); }
        cv.changed = true;
        return;
      case G_CANVAS:
        if (!touch.dragging) return;
        // the stroke becomes a drag: lock its meaning now
        if (S.gesture == GES_SCULPT) {
          int rx = touch.sx - 160, ry = touch.sy - 120;
          cv.g = (rx * rx + ry * ry > 95 * 95) ? G_ROTATE : G_SCULPT;
        } else cv.g = (S.gesture == GES_PAINT) ? G_PAINT : G_PAN;
        if (cv.mode == CV_CLOCK && cfg.clk.lockBg && cv.g != G_PAINT) cv.g = G_DEAD;
        return;
      case G_PAN:
        if (S.locks & LOCK_CAMERA) return;
        for (int k = 0; k < 2; k++) {
          float ddx, ddy; camDelta(cv.start[k], (float)dx / 120.0f, (float)dy / 120.0f, ddx, ddy);
          S.L[k].cx = cv.start[k].cx - ddx; S.L[k].cy = cv.start[k].cy - ddy;
        }
        cv.changed = true; engineKick(KICK_DRAG);
        break;
      case G_SCULPT:
        if (S.locks & LOCK_COEFF) return;
        for (int k = 0; k < 2; k++) {
          float f = 0.0016f * sens * (S.L[k].scale < 1.0f ? S.L[k].scale : 1.0f);
          S.L[k].ca = cv.start[k].ca + (float)dx * f; S.L[k].cb = cv.start[k].cb + (float)dy * f;
        }
        scrToView(e.x, e.y, S.focX, S.focY);
        cv.changed = true; engineKick(KICK_DRAG);
        break;
      case G_ROTATE: {
        if (S.locks & LOCK_CAMERA) return;
        float a = atan2f((float)e.y - 120.0f, (float)e.x - 160.0f) - cv.startAng;
        for (int k = 0; k < 2; k++) S.L[k].rot = cv.start[k].rot - a;
        cv.changed = true; engineKick(KICK_DRAG);
        break;
      }
      case G_PAINT:
        anim.phase[0] = cv.startPhase[0] + (float)dx * 1.2f * sens; anim.phase[1] = cv.startPhase[1] + (float)dx * 1.2f * sens;
        if (abs(dy) > 10 && !(S.locks & LOCK_PALETTE)) {
          for (int k = 0; k < 2; k++) S.L[k].fieldAmt = (uint8_t)iclamp((int)cv.start[k].fieldAmt - dy / 2, 0, 100);
          if (!S.phaseOn) S.phaseOn = 1;
          cv.changed = true; engineKick(KICK_DRAG);
        }
        break;
      default: return;
    }
    if (cfg.trail && (cv.g == G_PAN || cv.g == G_SCULPT || cv.g == G_PAINT)) {
      if (cv.trN == 20) { memmove(cv.trX, cv.trX + 1, 19 * sizeof(int16_t)); memmove(cv.trY, cv.trY + 1, 19 * sizeof(int16_t)); memmove(cv.trT, cv.trT + 1, 19 * sizeof(uint32_t)); cv.trN = 19; }
      cv.trX[cv.trN] = e.x; cv.trY[cv.trN] = e.y; cv.trT[cv.trN] = now; cv.trN++;
    }
    return;
  }
  // TE_UP
  uint8_t g = cv.g;
  cv.g = G_NONE;
  if (g == G_BANNER) {
    int hit = e.y < 30 ? (e.x >= 250 ? 0 : (e.x >= 180 ? 1 : -1)) : -1;
    int was = cv.bannerPress; cv.bannerPress = -1;
    if (hit >= 0 && hit == was && cvBannerAction) cvBannerAction(hit);
    return;
  }
  if (g == G_DOCK) {
    int k = cv.dockPress; cv.dockPress = -1;
    if (k >= 0 && k == dockKeyAt(e.x, e.y) && !cv.dockReps) dockCommand(k);
    return;
  }
  if (cv.holdFired || g == G_DEAD || g == G_NONE) return;
  if (cv.changed) {                                    // a drag changed the composition: one undo step
    Scene nowS = S;
    S.L[0] = cv.start[0]; S.L[1] = cv.start[1];
    histPush();
    S = nowS;
    if (cfg.trail && (g == G_PAN || g == G_SCULPT)) { scrToView(e.x, e.y, S.focX, S.focY); anim.kickWarp = 30.0f; }
    engineKick(KICK_FULL);
    return;
  }
  if ((g == G_CANVAS || g == G_ZOOM || g == G_RATE) && touchIsTap()) {
    if (cv.tapPending && (uint32_t)(now - cv.tapT) < DOUBLE_TAP_MS + 200u && abs(e.x - cv.tapX) < 26 && abs(e.y - cv.tapY) < 26) {
      cv.tapPending = 0;                               // double tap
      if (cfg.dblTap == 1) { paletteStep(0, 1); cvReadout(PALETTES[S.pal[0].id < PAL_COUNT ? S.pal[0].id : 0].name); }
      else if (cfg.dblTap == 2) { presetStep(1); cvReadout(PRESET_NAMES[S.L[0].preset < PRESET_COUNT ? S.L[0].preset : 0]); }
      else if (!(S.locks & LOCK_CAMERA) && !(cv.mode == CV_CLOCK && cfg.clk.lockBg)) { histPush(); cvZoomAt(e.x, e.y, 0.5f); engineKick(KICK_FULL); cvReadout("Zoom in"); }
    } else { cv.tapPending = 1; cv.tapX = e.x; cv.tapY = e.y; cv.tapT = now; }
  }
}

static void cvTick(uint32_t dtMs) {
  const uint32_t now = millis();
  float dt = (float)dtMs * 0.001f;
  // dock slide and automatic retreat
  float goal = cv.dock ? 0.0f : (float)DOCK_H;
  if (cv.dockY != goal) { float st = dt * 520.0f; cv.dockY = cv.dockY < goal ? fminf(goal, cv.dockY + st) : fmaxf(goal, cv.dockY - st); }
  if (cv.dock && cv.g != G_DOCK && (uint32_t)(now - cv.dockT) > DOCK_HIDE_MS) cvDockShow(false);
  // press and hold on Rate - / Rate + repeats
  if (cv.g == G_DOCK && (cv.dockPress == DK_RATEM || cv.dockPress == DK_RATEP) && (uint32_t)(now - cv.dockRep) > (cv.dockReps ? 110u : 450u)) {
    cv.dockRep = now; if (cv.dockReps < 250) cv.dockReps++;
    rateStep(cv.dockPress == DK_RATEM ? -2 : 2);
    cv.dockT = now;
  }
  // single tap, once the double tap window has closed
  if (cv.tapPending && !touch.down && (uint32_t)(now - cv.tapT) >= DOUBLE_TAP_MS) {
    cv.tapPending = 0;
    scrToView(cv.tapX, cv.tapY, S.focX, S.focY);
    wave.x = cv.tapX; wave.y = cv.tapY; wave.t0 = now; wave.on = 1;
    if (S.L[0].warp || (S.mix != MIX_SINGLE && S.L[1].warp)) engineKick(KICK_FULL);
    if (cvTapAction) cvTapAction(cv.tapX, cv.tapY);
  }
  // five seconds of stationary contact on the bare artwork open the menu
  if (touch.down && !cv.holdFired && !touch.dragging && touch.maxDist <= HOLD_TOL_PX &&
      (cv.g == G_CANVAS || cv.g == G_ZOOM || cv.g == G_RATE || cv.g == G_BOTTOM) && (uint32_t)(now - touch.t0) >= HOLD_MENU_MS) {
    cv.holdFired = true; cv.tapPending = 0; cv.g = G_DEAD;
    if (cvHoldAction) cvHoldAction();
    return;
  }
  // overlay particles drift along the colour contours
  if (S.overlay == OVL_PARTICLES && !anim.frozen) {
    for (int i = 0; i < 32; i++) {
      int x = (int)cv.pX[i], y = (int)cv.pY[i];
      int gx = (int)fieldAt(x + 3, y) - (int)fieldAt(x - 3, y), gy = (int)fieldAt(x, y + 3) - (int)fieldAt(x, y - 3);
      if (gx > 127) gx -= 255; if (gx < -127) gx += 255;
      if (gy > 127) gy -= 255; if (gy < -127) gy += 255;
      float vx = (float)-gy, vy = (float)gx, l = fSqrt(vx * vx + vy * vy);
      cv.pLX[i] = cv.pX[i]; cv.pLY[i] = cv.pY[i];
      if (l > 0.5f) { cv.pX[i] += vx / l * 46.0f * dt * (float)S.dir[0]; cv.pY[i] += vy / l * 46.0f * dt * (float)S.dir[0]; }
      else { cv.pX[i] += ((float)(halRand() % 200) - 100.0f) * 0.3f * dt; cv.pY[i] += 30.0f * dt; }
      if (cv.pX[i] < 0 || cv.pX[i] >= SCREEN_W || cv.pY[i] < 0 || cv.pY[i] >= SCREEN_H || (halRand() % 400) == 0) {
        cv.pX[i] = cv.pLX[i] = (float)(halRand() % SCREEN_W); cv.pY[i] = cv.pLY[i] = (float)(halRand() % SCREEN_H);
      }
    }
  }
  // picture rate
  cv.fpsN++;
  if ((uint32_t)(now - cv.fpsT) >= 1000u) { cv.fps = (uint16_t)((uint32_t)cv.fpsN * 1000u / (uint32_t)(now - cv.fpsT)); cv.fpsN = 0; cv.fpsT = now; }
}

// the optional third layer: the orbit of the focal point, drawn as a fading trace
static void cvOrbitTrace(Gfx& g) {
  LCtx c;
  lctxInit(c, effScene.L[0], PROF_SURGE, 0, false, 0, 0);
  c.tri = 0; c.rp = 0;
  float t = anim.t * 0.35f;
  float u = S.focX + 0.22f * fSin(t), v = S.focY + 0.22f * fCos(t * 0.8f);
  float x = c.L.cx + c.mxx * u + c.mxy * v, y = c.L.cy + c.myx * u + c.myy * v;
  const Layer& L = c.L;
  bool mand = (L.family == FAM_MANDEL || L.family == FAM_SHIP || L.family == FAM_TRICORN || L.family == FAM_NOVA);
  float zx = mand ? 0.0f : x, zy = mand ? 0.0f : y, kx = mand ? x : L.ca, ky = mand ? y : L.cb;
  float lx = 0, ly = 0;
  for (int i = 0; i < 26; i++) {
    float su, sv;
    patternToView(c, zx, zy, su, sv);
    float px = su * 120.0f + 160.0f, py = sv * 120.0f + 120.0f;
    if (!(fabsq(px) < 2000.0f) || !(fabsq(py) < 2000.0f)) break;
    uint16_t col = blend565(C_WHITE, C_MINT, (uint32_t)imin(32, i * 2));
    if (i) g.capsule(lx, ly, px, py, 0.7f, col);
    g.disc(px, py, i == 0 ? 3.0f : 1.8f, C_WHITE);
    lx = px; ly = py;
    float t2 = zx * zx - zy * zy + kx; zy = 2.0f * zx * zy + ky; zx = t2;
    if (L.family == FAM_SHIP) zy = fabsq(zy - ky) + ky;
    if (zx * zx + zy * zy > 60.0f) break;
  }
}

static void cvDrawOverlays(Gfx& g) {
  const uint32_t now = millis();
  if (S.overlay == OVL_ORBIT) cvOrbitTrace(g);
  else if (S.overlay == OVL_PARTICLES) for (int i = 0; i < 32; i++) { g.capsule(cv.pLX[i], cv.pLY[i], cv.pX[i], cv.pY[i], 0.8f, C_WHITE); g.disc(cv.pX[i], cv.pY[i], 1.6f, C_WHITE); }
  // decaying trail of the last drag
  int first = 0;
  while (first < cv.trN && (uint32_t)(now - cv.trT[first]) > 1200u) first++;
  if (first) { cv.trN = (uint8_t)(cv.trN - first); memmove(cv.trX, cv.trX + first, cv.trN * sizeof(int16_t)); memmove(cv.trY, cv.trY + first, cv.trN * sizeof(int16_t)); memmove(cv.trT, cv.trT + first, cv.trN * sizeof(uint32_t)); }
  for (int i = 1; i < cv.trN; i++) {
    float life = 1.0f - (float)(now - cv.trT[i]) / 1200.0f;
    if (life > 0.05f) g.capsule((float)cv.trX[i - 1], (float)cv.trY[i - 1], (float)cv.trX[i], (float)cv.trY[i], 0.4f + 2.2f * life, C_MINT);
  }
}

static void cvDrawChrome(Gfx& g) {
  const uint32_t now = millis();
  // hold ring: appears near the stylus and fills until the menu opens
  if (touch.down && !cv.holdFired && !touch.dragging && (cv.g == G_CANVAS || cv.g == G_ZOOM || cv.g == G_RATE || cv.g == G_BOTTOM)) {
    uint32_t held = now - touch.t0;
    if (held >= HOLD_SHOW_MS) {
      float p = (float)(held - HOLD_SHOW_MS) / (float)(HOLD_MENU_MS - HOLD_SHOW_MS);
      float mx = (float)iclamp(touch.x, 22, SCREEN_W - 22), my = (float)(touch.y > 52 ? touch.y - 32 : touch.y + 34);
      g.discA(mx, my, 15.0f, C_BLACK, 18);
      g.ring(mx, my, 11.0f, 3.0f, C_FAINT);
      g.ring(mx, my, 11.0f, 3.0f, C_MINT, p > 1.0f ? 1.0f : p);
    }
  }
  if (cv.read[0] && (int32_t)(cv.readUntil - now) > 0) {
    int w = textW(FONT_M, cv.read) + 18;
    int x = (SCREEN_W - w) / 2, y = 8;
    g.dimRect(x, y, w, 20, 2);
    g.roundFrame(x, y, w, 20, 5, C_ACC_HI);
    g.text(FONT_M, SCREEN_W / 2, y + 3, cv.read, C_TEXT, AL_CENTER);
  }
  if (cfg.showFps && cv.mode != CV_CLOCK) {
    char b[20]; snprintf(b, sizeof(b), "%u fps  1/%u", (unsigned)cv.fps, (unsigned)rjDoneStep);
    g.textOutline(FONT_S, 4, 2, b, C_TEXT, C_BLACK);
  }
  if (cv.mode == CV_PREVIEW) {
    g.dimRect(0, 0, SCREEN_W, 28, 2);
    g.text(FONT_M, 6, 7, cv.banner, C_TEXT);
    uiKey(g, 182, 3, 64, 22, "Open", BF_ACCENT | BF_SMALL, cv.bannerPress == 1);
    uiKey(g, 252, 3, 64, 22, "Back", BF_SMALL, cv.bannerPress == 0);
  }
  // Quick Controls dock
  if (cv.dockY < (float)DOCK_H - 0.5f) {
    int oy = (int)cv.dockY, top = DOCK_TOP + oy;
    g.dimRect(0, top, SCREEN_W, SCREEN_H - top, 2);
    g.hline(0, top, SCREEN_W, C_EDGE);
    g.roundRect(140, top - 5, 40, 3, 1, C_MINT);
    for (int k = 0; k < 12; k++) {
      int x = 4 + (k % 6) * 52, y = top + 6 + (k / 6) * 38;
      uint8_t f = BF_SMALL;
      const char* label = DOCK_LABELS[k];
      if (k == DK_FREEZE && anim.frozen) { label = "Animate"; f |= BF_ON; }
      if (k == DK_REVERSE && S.dir[0] < 0) f |= BF_ON;
      if ((k == DK_GLIDE && S.profile == PROF_GLIDE) || (k == DK_SURGE && S.profile == PROF_SURGE) || (k == DK_HYBRID && S.profile == PROF_HYBRID)) f |= BF_ON;
      if (k == DK_PHASE && S.phaseOn) f |= BF_ON;
      uiKey(g, x, y, 50, 34, label, f, cv.dockPress == k && cv.g == G_DOCK);
    }
  }
}
static void cvDraw(Gfx& g) {
  fieldBlit(g);
  cvDrawOverlays(g);
  cvDrawChrome(g);
}

// ---------------------------------------------------------------- the plain artwork page
static void artEnter() {
  cvReset(CV_ART);
  cvHoldAction = appOpenMenu; cvTapAction = nullptr; cvBannerAction = nullptr;
}
static void artLeave() { wave.on = 0; }
static void artTick(uint32_t dt) { cvTick(dt); }
static const Page PAGE_ART = { artEnter, artTick, cvDraw, cvTouch, artLeave, 1 };
