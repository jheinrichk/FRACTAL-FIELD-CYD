// app.h - the pages that tie everything together: title, main menu, generator console, colour stops,
// More, Save, Gallery, RF Studio, Settings, About / Help, touch setup, and the main loop.
#pragma once
#include "game.h"

static void slotName(int k, char* out, size_t cap) {
  const Layer& L = S.L[k];
  if (L.preset < PRESET_COUNT) snprintf(out, cap, "%s", PRESET_NAMES[L.preset]);
  else if (famSubCount(L.family) > 1) snprintf(out, cap, "%s: %s", FAM_NAMES[L.family], famSubName(L.family, L.sub));
  else snprintf(out, cap, "%s", FAM_NAMES[L.family]);
}
static void appRestart() { cfgSave(); cfgSyncBtKeep(); sessionSave(); halRestart(); }

// ================================================================ title
static uint32_t splashT0;
static void splashEnter() { splashT0 = millis(); }
static void appOpenMenu();
// BOOT pressed while the title is shown opens the touch setup, once. (BOOT held during power-up or
// reset cannot be used for this: the ESP32 then starts its upload mode and the sketch does not run.)
static bool splashBootArmed = true;
static void appBootKeySetup();
static void splashTick(uint32_t) {
  if (splashBootArmed && halBootHeld()) { appBootKeySetup(); return; }
  if ((uint32_t)(millis() - splashT0) > 2600u) appOpenMenu();
}
static void splashDraw(Gfx& g) {
  fieldBlit(g);
  float t = (float)(millis() - splashT0) * 0.001f;
  int slide = t < 0.5f ? (int)((0.5f - t) * 120.0f) : 0;
  g.dimRect(0, 78 + slide, SCREEN_W, 86, 2);
  g.hline(0, 78 + slide, SCREEN_W, C_ACC_HI); g.hline(0, 163 + slide, SCREEN_W, C_ACC_HI);
  g.textOutline(FONT_L, 160, 88 + slide, FF_NAME, C_MINT, C_BLACK, AL_CENTER);
  g.text(FONT_M, 160, 118 + slide, "An instrument for living fractals", C_TEXT, AL_CENTER);
  g.text(FONT_S, 160, 142 + slide, "v" FF_VERSION "   " FF_AUTHOR, C_DIM, AL_CENTER);
}
static void splashTouch(const TEvent& e) { if (e.type == TE_UP) appOpenMenu(); }
static const Page PAGE_SPLASH = { splashEnter, splashTick, splashDraw, splashTouch, nullptr, 1 };

// ================================================================ main menu
static void appOpenConsole(int tab); static void appOpenGallery(); static void appOpenRf(); static void appOpenSettings(); static void appOpenHelp();
enum { MM_CREATE = 1, MM_RESUME, MM_RF, MM_GALLERY, MM_CLOCK, MM_PAD, MM_GAME, MM_SETTINGS, MM_HELP, MM_A, MM_B, MM_MIX, MM_PREVIEW };
static const Btn mmBtns[] = {
  { 10, 128, 71, 25, "Create", MM_CREATE, BF_ACCENT }, { 85, 128, 71, 25, "Resume", MM_RESUME, BF_ACCENT }, { 164, 128, 146, 25, "RF Studio", MM_RF, 0 },
  { 10, 156, 146, 25, "Gallery", MM_GALLERY, 0 }, { 164, 156, 146, 25, "Clock", MM_CLOCK, 0 },
  { 10, 184, 146, 25, "Scratchpad", MM_PAD, 0 }, { 164, 184, 146, 25, "Fractal game", MM_GAME, 0 },
  { 10, 212, 146, 25, "Settings", MM_SETTINGS, 0 }, { 164, 212, 146, 25, "About / Help", MM_HELP, 0 },
  { 142, 30, 168, 28, nullptr, MM_A, 0 }, { 142, 62, 168, 28, nullptr, MM_B, 0 }, { 142, 94, 168, 28, nullptr, MM_MIX, 0 },
  { 10, 30, 124, 93, nullptr, MM_PREVIEW, BF_HIDE },
};
#define MM_N ((int)(sizeof(mmBtns) / sizeof(Btn)))
static uint32_t mmPrevT = 0;
static void mmDraw(Gfx& g) {
  g.fill(C_BG);
  g.text(FONT_T, 10, 5, FF_NAME, C_MINT);
  g.text(FONT_S, 310, 10, FF_VERSION, C_DIM, AL_RIGHT);
  g.rect(9, 29, 126, 95, C_EDGE);
  fieldBlitRect(g, 10, 30, 124, 93);
  uiBtns(g, mmBtns, MM_N);
  char nm[28];
  static const char* const tag[3] = { "A", "B", "Mixer" };
  for (int k = 0; k < 3; k++) {
    int y = 30 + k * 32;
    if (y + 28 < g.cy || y >= g.cy + g.ch) continue;
    if (k < 2) slotName(k, nm, sizeof(nm)); else snprintf(nm, sizeof(nm), "%s", MIX_NAMES[S.mix]);
    int x = g.text(FONT_M, 150, y + 7, tag[k], C_MINT);
    g.text(FONT_M, x + 8, y + 7, nm, (k == 1 && S.mix == MIX_SINGLE) ? C_FAINT : C_TEXT);
  }
  toastDraw(g);
}
static void mmTick(uint32_t) { if ((uint32_t)(millis() - mmPrevT) >= 66u) { mmPrevT = millis(); uiInvalidate(10, 30, 124, 93); } }
static void mmTouch(const TEvent& e) {
  int id = uiBtnTouch(mmBtns, MM_N, e);
  if (id < 0 && e.type == TE_UP && touchIsTap() && e.x >= 10 && e.x < 134 && e.y >= 30 && e.y < 123) id = MM_RESUME;
  switch (id) {
    case MM_CREATE: appOpenConsole(0); break;
    case MM_RESUME: pageGo(&PAGE_ART); break;
    case MM_RF: appOpenRf(); break;
    case MM_GALLERY: appOpenGallery(); break;
    case MM_CLOCK: pageGo(&PAGE_CLOCK); break;
    case MM_PAD: pageGo(&PAGE_PAD); break;
    case MM_GAME: pageGo(&PAGE_GAME); break;
    case MM_SETTINGS: appOpenSettings(); break;
    case MM_HELP: appOpenHelp(); break;
    case MM_A: appOpenConsole(0); break;
    case MM_B: appOpenConsole(1); break;
    case MM_MIX: appOpenConsole(2); break;
    default: break;
  }
}
static const Page PAGE_MENU = { nullptr, mmTick, mmDraw, mmTouch, nullptr, 0 };
static void appOpenMenu() {
  if (gm.active && pageCur == &PAGE_GAME) { appOpenGameMenu(); return; }
  if (cfg.autosave) sessionSave();
  pageGo(&PAGE_MENU);
}

// ================================================================ generator console
static const Prop CON_LAYER[] = {
  { "Preset", P_PRESET, PT_ENUM, 0, PRESET_COUNT, 1 }, { "Family", P_FAMILY, PT_ENUM, 0, FAM_COUNT - 1, 1 }, { "Variant", P_SUB, PT_ENUM, 0, 4, 1 },
  { "Iterations", P_ITERS, PT_INT, 8, ITER_MAX, 4 }, { "Exponent", P_POWER, PT_INT, 2, 6, 1 }, { "Zoom", P_ZOOM, PT_INT, 0, 200, 1 },
  { "Rotation", P_ROT, PT_INT, 0, 355, 5 }, { "Coeff. real", P_CA, PT_INT, -2000, 2000, 5 }, { "Coeff. imag", P_CB, PT_INT, -2000, 2000, 5 },
  { "Parameter 1", P_P1, PT_INT, 0, 100, 1 }, { "Parameter 2", P_P2, PT_INT, 0, 100, 1 }, { "Density", P_DENS, PT_INT, 1, 60, 1 },
  { "Colour from", P_CMODE, PT_ENUM, 0, CM_COUNT - 1, 1 }, { "New seed", P_NEWSEED, PT_ACTION, 0, 0, 0 }, { "Reset view", P_RESETVIEW, PT_ACTION, 0, 0, 0 },
  { "Copy to other slot", P_COPYSLOT, PT_ACTION, 0, 0, 0 },
};
static const Prop CON_MIX[] = {
  { "Mixer", P_MIX, PT_ENUM, 0, MIX_COUNT - 1, 1 }, { "Amount", P_MIXAMT, PT_INT, 0, 255, 5 }, { "Profile", P_PROFILE, PT_ENUM, 0, 2, 1 },
  { "Hybrid", P_HYBVAR, PT_ENUM, 0, 2, 1 }, { "Phase field", P_PHASE, PT_TOGGLE, 0, 1, 1 }, { "Overlay", P_OVERLAY, PT_ENUM, 0, 2, 1 },
  { "Swap A and B", P_SWAP, PT_ACTION, 0, 0, 0 }, { "Surprise", P_SURPRISE, PT_ACTION, 0, 0, 0 }, { "Surprise seed", P_SEEDINFO, PT_INFO, 0, 0, 0 },
};
static const Prop CON_COLOR[] = {
  { "Edit", P_SLOT, PT_ENUM, 0, 1, 1 }, { "Palette", P_PAL, PT_ENUM, 0, PAL_COUNT - 1, 1 }, { "Edit colour stops", P_STOPS, PT_ACTION, 0, 0, 0 },
  { "Interior", P_INTERIOR, PT_ENUM, 0, 1, 1 }, { "Saturation", P_SAT, PT_INT, 0, 200, 5 }, { "Contrast", P_CON, PT_INT, 0, 200, 5 },
  { "Brightness", P_BRI, PT_INT, 0, 200, 5 }, { "Band width", P_BAND, PT_INT, 1, 8, 1 }, { "Quantise", P_QUANT, PT_INT, 0, 32, 1 },
  { "Offset", P_OFS, PT_INT, 0, 255, 4 }, { "Speed", P_SPEED, PT_INT, 0, 100, 1 }, { "Direction", P_DIR, PT_ENUM, 0, 1, 1 },
};
static const Prop CON_MOTION[] = {
  { "Flow", P_FLOW, PT_ENUM, 0, FLOW_COUNT - 1, 1 }, { "Stepped", P_STEPPED, PT_TOGGLE, 0, 1, 1 }, { "Rhythm", P_SMOD, PT_ENUM, 0, 2, 1 },
  { "Opposing", P_OPPOSE, PT_TOGGLE, 0, 1, 1 }, { "Speed A", P_SPEEDA, PT_INT, 0, 100, 1 }, { "Speed B", P_SPEEDB, PT_INT, 0, 100, 1 },
  { "Geometry", 0, PT_HEAD, 0, 0, 0 },
  { "Drift", P_MORPH, PT_INT, 0, 100, 1 }, { "Rotation", P_SPIN, PT_INT, -50, 50, 1 }, { "Slow zoom", P_BREATHE, PT_INT, 0, 100, 1 },
  { "Tile motion", P_TILEANIM, PT_TOGGLE, 0, 1, 1 }, { "Auto vary", P_AUTOVARY, PT_INT, 0, 30, 1 },
  { "Locks", 0, PT_HEAD, 0, 0, 0 },
  { "Lock family", P_LOCK_FAM, PT_TOGGLE, 0, 1, 1 }, { "Lock coeffs", P_LOCK_COEFF, PT_TOGGLE, 0, 1, 1 }, { "Lock view", P_LOCK_CAM, PT_TOGGLE, 0, 1, 1 },
  { "Lock palette", P_LOCK_PAL, PT_TOGGLE, 0, 1, 1 }, { "Lock speed", P_LOCK_SPEED, PT_TOGGLE, 0, 1, 1 }, { "Lock symm.", P_LOCK_SYM, PT_TOGGLE, 0, 1, 1 },
  { "Stylus", 0, PT_HEAD, 0, 0, 0 },
  { "Gesture", P_GESTURE, PT_ENUM, 0, 2, 1 },
};
static const Prop CON_SHAPE[] = {
  { "Edit", P_SLOT, PT_ENUM, 0, 1, 1 }, { "Mirror", P_MIRROR, PT_ENUM, 0, 3, 1 }, { "Kaleidoscope", P_FOLDS, PT_INT, 0, 12, 1 },
  { "Tiling", P_TILE, PT_INT, 0, 6, 1 }, { "Twist", P_TWIST, PT_INT, -100, 100, 2 }, { "Warp", P_WARP, PT_INT, 0, 100, 2 },
  { "Ripple", P_RIPPLE, PT_INT, 0, 100, 2 }, { "Folding", P_FOLD, PT_INT, 0, 3, 1 }, { "Projection", P_POLAR, PT_ENUM, 0, 2, 1 },
  { "Phase field", P_FIELD, PT_ENUM, 0, FLD_COUNT - 1, 1 }, { "Field amount", P_FIELDAMT, PT_INT, 0, 100, 5 },
};
static uint8_t conTab = 0;
static Sheet conSheet;
static const char* const CON_TABS[7] = { "A", "B", "Mix", "Colour", "Motion", "Shape", "RF" };
static const int16_t CON_TABX[8] = { 2, 34, 66, 108, 162, 218, 270, 318 };
enum { CB_RENDER = 20, CB_SURPRISE, CB_SAVE, CB_MENU };
static const Btn conBtns[] = {
  { 2, 118, 100, 36, "Render", CB_RENDER, BF_ACCENT }, { 2, 160, 100, 23, "Surprise", CB_SURPRISE, BF_SMALL },
  { 2, 187, 100, 23, "Save", CB_SAVE, BF_SMALL }, { 2, 214, 100, 23, "Main menu", CB_MENU, BF_SMALL },
};
static uint32_t conPrevT = 0;
static void conSetTab(int t) {
  conTab = (uint8_t)t;
  const Prop* p = CON_LAYER; int n = (int)(sizeof(CON_LAYER) / sizeof(Prop));
  if (t <= 1) propSlot = (uint8_t)t;
  else if (t == 2) { p = CON_MIX; n = (int)(sizeof(CON_MIX) / sizeof(Prop)); }
  else if (t == 3) { p = CON_COLOR; n = (int)(sizeof(CON_COLOR) / sizeof(Prop)); }
  else if (t == 4) { p = CON_MOTION; n = (int)(sizeof(CON_MOTION) / sizeof(Prop)); }
  else if (t == 5) { p = CON_SHAPE; n = (int)(sizeof(CON_SHAPE) / sizeof(Prop)); }
  int keep = conSheet.props == p ? conSheet.scroll : 0;
  sheetInit(conSheet, p, n, 106, 26, 212, 212);
  conSheet.get = propGet; conSheet.set = propSet; conSheet.text = propText; conSheet.action = propAction; conSheet.pick = propPick;
  conSheet.scroll = (int16_t)iclamp(keep, 0, sheetMaxScroll(conSheet));
  uiInvalidateAll();
}
static void conEnter() { conSetTab(conTab > 5 ? 0 : conTab); }
static void conDraw(Gfx& g) {
  g.fill(C_BG);
  sheetDraw(g, conSheet);
  g.fillRect(0, 0, SCREEN_W, 25, C_PANEL);
  g.hline(0, 25, SCREEN_W, C_EDGE);
  for (int i = 0; i < 7; i++) uiKey(g, CON_TABX[i], 2, CON_TABX[i + 1] - CON_TABX[i] - 2, 21, CON_TABS[i], BF_SMALL | (i == conTab ? BF_ON : 0), uiPressed == 40 + i);
  g.rect(1, 27, 102, 77, C_EDGE);
  fieldBlitRect(g, 2, 28, 100, 75);
  char st[24];
  if (engFullBusy) snprintf(st, sizeof(st), "drawing 1/%d", (int)rjDoneStep); else snprintf(st, sizeof(st), "live preview");
  g.text(FONT_S, 4, 105, st, C_FAINT);
  uiBtns(g, conBtns, 4);
  toastDraw(g);
}
static void conTick(uint32_t) {
  if (sheetTick(conSheet)) uiInvalidateAll();
  if ((uint32_t)(millis() - conPrevT) >= 70u) { conPrevT = millis(); uiInvalidate(2, 28, 100, 89); }
}
static void conTouch(const TEvent& e) {
  if (e.y < 25 || (uiPressed >= 40 && uiPressed < 47)) {          // tab row
    int hit = -1;
    if (e.y < 25) for (int i = 0; i < 7; i++) if (e.x >= CON_TABX[i] && e.x < CON_TABX[i + 1]) hit = i;
    if (e.type == TE_DOWN) { uiPressed = (int8_t)(hit >= 0 ? 40 + hit : -1); uiInvalidate(0, 0, SCREEN_W, 25); }
    else if (e.type == TE_MOVE) { if (uiPressed != (hit >= 0 ? 40 + hit : -1)) { uiPressed = -1; uiInvalidate(0, 0, SCREEN_W, 25); } }
    else {
      int was = uiPressed; uiPressed = -1; uiInvalidate(0, 0, SCREEN_W, 25);
      if (was >= 40 && was == 40 + hit) { if (hit == 6) appOpenRf(); else conSetTab(hit); }
    }
    return;
  }
  if (e.x < 104) {
    int id = uiBtnTouch(conBtns, 4, e);
    if (id == CB_RENDER) { if (cfg.autosave) sessionSave(); pageGo(&PAGE_ART); }      // Render: all interface elements go away
    else if (id == CB_SURPRISE) { doSurprise(); uiInvalidateAll(); }
    else if (id == CB_SAVE) appOpenSave();
    else if (id == CB_MENU) appOpenMenu();
    else if (e.type == TE_UP && touchIsTap() && e.y >= 28 && e.y < 103) pageGo(&PAGE_ART);
    return;
  }
  if (sheetTouch(conSheet, e)) uiInvalidateAll();
}
static const Page PAGE_CONSOLE = { conEnter, conTick, conDraw, conTouch, nullptr, 0 };
static void appOpenConsole(int tab) { conTab = (uint8_t)tab; pageGo(&PAGE_CONSOLE); }

// ================================================================ colour stops (palette editor)
static int8_t peSel = 0; static bool peDrag = false;
enum { PE_R = 420, PE_G, PE_B, PE_POS };
static const Prop PE_PROPS[] = { { "Red", PE_R, PT_INT, 0, 255, 5 }, { "Green", PE_G, PT_INT, 0, 255, 5 }, { "Blue", PE_B, PT_INT, 0, 255, 5 }, { "Position", PE_POS, PT_INT, 0, 255, 1 } };
static Sheet peSheet;
static const Btn peBtns[] = { { 258, 2, 58, 20, "Back", 1, BF_SMALL }, { 8, 208, 96, 26, "Add stop", 2, 0 }, { 112, 208, 96, 26, "Remove stop", 3, 0 }, { 216, 208, 96, 26, "Spread evenly", 4, BF_SMALL } };
static int peGet(uint16_t id) { const Pal& p = S.pal[propSlot]; int i = iclamp(peSel, 0, p.n - 1); return id == PE_POS ? p.pos[i] : p.rgb[i][id - PE_R]; }
static void peSet(uint16_t id, int v) {
  Pal& p = S.pal[propSlot]; int i = iclamp(peSel, 0, p.n - 1);
  if (propHistId != id || (uint32_t)(millis() - propHistT) > 2500u) histPush();
  propHistId = id; propHistT = millis();
  if (id == PE_POS) { int lo = i > 0 ? p.pos[i - 1] + 1 : 0, hi = i < p.n - 1 ? p.pos[i + 1] - 1 : 255; p.pos[i] = (uint8_t)iclamp(v, lo, hi); }
  else p.rgb[i][id - PE_R] = (uint8_t)v;
  p.id = 255;
  enginePalChanged(); sceneDirty = true; uiInvalidateAll();
}
static void peEnter() {
  sheetInit(peSheet, PE_PROPS, 4, 4, 90, 312, 112);
  peSheet.get = peGet; peSheet.set = peSet;
  if (peSel >= S.pal[propSlot].n) peSel = 0;
}
static void peDraw(Gfx& g) {
  g.fill(C_BG);
  uiTitle(g, propSlot ? "COLOUR STOPS  slot B" : "COLOUR STOPS  slot A");
  uiBtns(g, peBtns, 4);
  const Pal& p = S.pal[propSlot];
  uint8_t (*gr)[3] = gradScratch;
  palBuild(p, gr);
  for (int y = imax(30, g.cy); y < imin(58, g.cy + g.ch); y++) { uint16_t* r = g.row(y); for (int x = 8; x < 312; x++) { const uint8_t* c = gr[(x - 8) * 256 / 304]; r[x] = RGB565(c[0], c[1], c[2]); } }
  g.rect(7, 29, 306, 30, C_EDGE);
  for (int i = 0; i < p.n; i++) {
    float x = 8.0f + (float)p.pos[i] * 304.0f / 256.0f;
    g.capsule(x, 58.0f, x, 66.0f, 0.8f, C_TEXT);
    g.disc(x, 73.0f, i == peSel ? 8.0f : 6.0f, i == peSel ? C_WHITE : C_EDGE);
    g.disc(x, 73.0f, i == peSel ? 6.0f : 4.5f, RGB565(p.rgb[i][0], p.rgb[i][1], p.rgb[i][2]));
  }
  sheetDraw(g, peSheet);
  toastDraw(g);
}
static void peTouch(const TEvent& e) {
  Pal& p = S.pal[propSlot];
  int id = uiBtnTouch(peBtns, 4, e);
  if (id == 1) { pagePop(); return; }
  if (id == 2) {
    if (p.n >= PAL_STOPS) { toast("Twelve stops is the limit"); return; }
    histPush();
    int i = iclamp(peSel, 0, p.n - 1), nx = (i + 1) % p.n;
    int a = p.pos[i], b = nx > i ? p.pos[nx] : p.pos[nx] + 256;
    if (b - a < 2) { toast("No room next to this stop"); return; }
    int np = (a + b) / 2;
    if (np > 255) { toast("No room after the last stop"); return; }
    for (int k = p.n; k > i + 1; k--) { p.pos[k] = p.pos[k - 1]; memcpy(p.rgb[k], p.rgb[k - 1], 3); }
    p.pos[i + 1] = (uint8_t)np;
    for (int c = 0; c < 3; c++) p.rgb[i + 1][c] = (uint8_t)(((int)p.rgb[i][c] + (int)p.rgb[nx == 0 ? 0 : (nx + (nx > i ? 1 : 0))][c]) / 2);
    p.n++; peSel = (int8_t)(i + 1); p.id = 255;
    enginePalChanged(); sceneDirty = true; uiInvalidateAll();
    return;
  }
  if (id == 3) {
    if (p.n <= 2) { toast("Two stops is the minimum"); return; }
    histPush();
    int i = iclamp(peSel, 0, p.n - 1);
    for (int k = i; k < p.n - 1; k++) { p.pos[k] = p.pos[k + 1]; memcpy(p.rgb[k], p.rgb[k + 1], 3); }
    p.n--; if (peSel >= p.n) peSel = (int8_t)(p.n - 1); p.id = 255;
    enginePalChanged(); sceneDirty = true; uiInvalidateAll();
    return;
  }
  if (id == 4) { histPush(); for (int k = 0; k < p.n; k++) p.pos[k] = (uint8_t)(k * 256 / p.n); p.id = 255; enginePalChanged(); sceneDirty = true; uiInvalidateAll(); return; }
  if (e.type == TE_DOWN && e.y >= 28 && e.y < 86) {                 // pick the nearest stop; a drag moves it
    int best = 0, bd = 9999;
    for (int i = 0; i < p.n; i++) { int x = 8 + p.pos[i] * 304 / 256; int d = abs(x - e.x); if (d < bd) { bd = d; best = i; } }
    peSel = (int8_t)best; peDrag = bd < 16; uiInvalidateAll();
    return;
  }
  if (peDrag && e.type == TE_MOVE) { peSet(PE_POS, iclamp((e.x - 8) * 256 / 304, 0, 255)); return; }
  if (e.type == TE_UP) peDrag = false;
  if (sheetTouch(peSheet, e)) uiInvalidateAll();
}
static void peTick(uint32_t) { if (sheetTick(peSheet)) uiInvalidateAll(); }
static const Page PAGE_STOPS = { peEnter, peTick, peDraw, peTouch, nullptr, 0 };
static void appOpenStops() { peSel = 0; pagePush(&PAGE_STOPS); }

// ================================================================ More (from Quick Controls)
static const Prop MORE_PROPS[] = {
  { "Gesture profile", P_GESTURE, PT_ENUM, 0, 2, 1 }, { "Overlay", P_OVERLAY, PT_ENUM, 0, 2, 1 }, { "Layer A flow", P_DIRA, PT_ENUM, 0, 1, 1 },
  { "Layer B flow", P_DIRB, PT_ENUM, 0, 1, 1 }, { "Motion", P_FREEZE, PT_ENUM, 0, 1, 1 }, { "Double tap", P_DBLTAP, PT_ENUM, 0, 2, 1 },
  { "RF response", P_RFON, PT_TOGGLE, 0, 1, 1 }, { "Edit colour stops", P_STOPS, PT_ACTION, 0, 0, 0 },
};
static Sheet moreSheet;
enum { MB_BACK = 1, MB_MENU, MB_CONSOLE, MB_GALLERY, MB_UNDO, MB_REDO, MB_SURPRISE, MB_RESET, MB_SLEEP };
static const Btn moreBtns[] = {
  { 258, 2, 58, 20, "Back", MB_BACK, BF_SMALL | BF_ACCENT },
  { 4, 28, 76, 26, "Main Menu", MB_MENU, BF_SMALL }, { 82, 28, 76, 26, "Console", MB_CONSOLE, BF_SMALL }, { 160, 28, 76, 26, "Gallery", MB_GALLERY, BF_SMALL }, { 238, 28, 78, 26, "Sleep", MB_SLEEP, BF_SMALL },
  { 4, 57, 76, 26, "Undo", MB_UNDO, BF_SMALL }, { 82, 57, 76, 26, "Redo", MB_REDO, BF_SMALL }, { 160, 57, 76, 26, "Surprise", MB_SURPRISE, BF_SMALL }, { 238, 57, 78, 26, "Reset view", MB_RESET, BF_SMALL },
};
static int moreScrub = -1; static uint8_t moreOfs0;
static bool appAsleep = false;
static void moreLeaveYes() { appOpenMenu(); }
static void moreEnter() {
  propSlot = 0;
  sheetInit(moreSheet, MORE_PROPS, (int)(sizeof(MORE_PROPS) / sizeof(Prop)), 4, 146, 312, 92);
  moreSheet.get = propGet; moreSheet.set = propSet; moreSheet.text = propText; moreSheet.action = propAction;
}
static void moreDraw(Gfx& g) {
  g.fill(C_BG);
  uiTitle(g, "MORE");
  uiBtns(g, moreBtns, 9);
  // palette spectrum: drag to scrub the phase, swipe to step through the palettes
  for (int y = imax(90, g.cy); y < imin(112, g.cy + g.ch); y++) { uint16_t* r = g.row(y); for (int x = 6; x < 314; x++) r[x] = lutA[1 + ((x - 6) * 254 / 308)]; }
  g.rect(5, 89, 310, 24, C_EDGE);
  g.text(FONT_S, 6, 116, PALETTES[S.pal[0].id < PAL_COUNT ? S.pal[0].id : 0].name, C_DIM);
  g.text(FONT_S, 314, 116, "drag: phase   swipe: next", C_FAINT, AL_RIGHT);
  // palette history
  for (int i = 0; i < palHistN; i++) {
    int x = 6 + i * 52;
    uint8_t (*gr)[3] = gradScratch;
    if (g.cy + g.ch > 128 && g.cy < 142) {
      palBuild(palHist[i], gr);
      for (int y = imax(129, g.cy); y < imin(142, g.cy + g.ch); y++) { uint16_t* r = g.row(y); for (int xx = 0; xx < 48; xx++) { const uint8_t* c = gr[xx * 255 / 47]; r[x + xx] = RGB565(c[0], c[1], c[2]); } }
      g.rect(x - 1, 128, 50, 15, C_EDGE);
    }
  }
  sheetDraw(g, moreSheet);
  toastDraw(g);
}
static void moreTouch(const TEvent& e) {
  int id = uiBtnTouch(moreBtns, 9, e);
  switch (id) {
    case MB_BACK: pagePop(); return;
    case MB_MENU: if (sceneDirty && !cfg.autosave) confirmOpen("Leave the artwork?", "Changes are not saved.", "Leave", moreLeaveYes); else appOpenMenu(); return;
    case MB_CONSOLE: appOpenConsole(conTab); return;
    case MB_GALLERY: appOpenGallery(); return;
    case MB_UNDO: toast(histStep(false) ? "Undone" : "Nothing to undo"); uiInvalidateAll(); return;
    case MB_REDO: toast(histStep(true) ? "Redone" : "Nothing to redo"); uiInvalidateAll(); return;
    case MB_SURPRISE: doSurprise(); uiInvalidateAll(); return;
    case MB_RESET: resetView(); toast("View reset"); return;
    case MB_SLEEP: appAsleep = true; pagePop(); return;
    default: break;
  }
  if (e.type == TE_DOWN && e.y >= 88 && e.y < 114) { moreScrub = e.x; moreOfs0 = S.pal[0].ofs; return; }
  if (moreScrub >= 0) {
    if (e.type == TE_MOVE) { S.pal[0].ofs = (uint8_t)(moreOfs0 + (e.x - moreScrub) * 255 / 308); enginePalChanged(); sceneDirty = true; uiInvalidate(0, 88, SCREEN_W, 30); }
    else if (e.type == TE_UP) {
      int dx = e.x - moreScrub; moreScrub = -1;
      if (abs(dx) > 60 && (uint32_t)(millis() - touch.t0) < 350u) { S.pal[0].ofs = moreOfs0; paletteStep(0, dx < 0 ? 1 : -1); uiInvalidateAll(); }
    }
    return;
  }
  if (e.type == TE_UP && e.y >= 126 && e.y < 144 && touchIsTap()) {
    int i = (e.x - 6) / 52;
    if (i >= 0 && i < palHistN) { Pal p = palHist[i]; palHistPush(S.pal[0]); histPush(); S.pal[0] = p; enginePalChanged(); uiInvalidateAll(); }
    return;
  }
  if (sheetTouch(moreSheet, e)) uiInvalidateAll();
}
static uint32_t moreT = 0;
static void moreTick(uint32_t) { if (sheetTick(moreSheet)) uiInvalidateAll(); if ((uint32_t)(millis() - moreT) > 80u) { moreT = millis(); uiInvalidate(6, 90, 308, 22); } }
static const Page PAGE_MORE = { moreEnter, moreTick, moreDraw, moreTouch, nullptr, 0 };
static void appOpenMore() { pagePush(&PAGE_MORE); }

// ================================================================ Save
enum { SV_COMP = 1, SV_IMAGE, SV_QUICK, SV_CANCEL };
static const Btn svBtns[] = { { 60, 62, 200, 32, "Save Composition", SV_COMP, BF_ACCENT }, { 60, 98, 200, 32, "Save Image (PNG)", SV_IMAGE, 0 },
                              { 60, 134, 200, 32, "Quick save", SV_QUICK, 0 }, { 60, 176, 200, 28, "Cancel", SV_CANCEL, BF_SMALL } };
static void svCompNamed(bool ok, const char* name) {
  if (!ok || !name[0]) return;
  bool done = compSaveNew(name, FT_COMP, nullptr);
  pagePop();
  toast(done ? "Composition saved" : stError);
}
static void svImageNamed(bool ok, const char* name) {
  if (!ok) return;
  char base[24]; int n = 0;
  for (const char* p = name; *p && n < 20; p++) { char c = *p; if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_') base[n++] = c; else if (c == ' ') base[n++] = '_'; }
  base[n] = 0;
  if (!n) snprintf(base, sizeof(base), "image");
  int vol = stSaveVol();
  char path[48];
  snprintf(path, sizeof(path), FF_IMG_DIR "/%s.png", base);
  for (int k = 2; k < 100 && stExists(vol, path); k++) snprintf(path, sizeof(path), FF_IMG_DIR "/%s_%d.png", base, k);
  bool done = exportPng(vol, path);
  pagePop();
  if (done) { char m[44]; snprintf(m, sizeof(m), "%s %.30s", vol ? "Card:" : "Internal:", path + 4); toast(m); } else toast(stError);
}
static void svQuickYes() {
  bool done = saveComposition(FT_COMP, curFileName, curFileId, curFileVol, nullptr, 0);
  if (done) sceneDirty = false;
  pagePop();
  toast(done ? "Saved" : stError);
}
static void svDraw(Gfx& g) {
  g.fill(C_BG);
  uiPanel(g, 30, 14, 260, 204);
  g.text(FONT_M, 160, 24, "SAVE", C_MINT, AL_CENTER);
  char b[44]; char sp[28];
  int vol = stSaveVol();
  propText(vol ? C_INFO_SD : C_INFO_INT, 0, sp, sizeof(sp));
  snprintf(b, sizeof(b), "%s  %s", vol ? "Card" : "Internal", sp);
  g.text(FONT_S, 160, 42, b, C_DIM, AL_CENTER);
  for (int i = 0; i < 4; i++) {
    uint8_t f = svBtns[i].flags;
    if (svBtns[i].id == SV_QUICK && !curFileId) f |= BF_OFF;
    uiKey(g, svBtns[i].x, svBtns[i].y, svBtns[i].w, svBtns[i].h, svBtns[i].label, f, uiPressed == svBtns[i].id);
  }
  toastDraw(g);
}
static void svTouch(const TEvent& e) {
  int id = uiBtnTouch(svBtns, 4, e);
  char nm[24];
  if (id == SV_CANCEL) pagePop();
  else if (id == SV_COMP) { if (curFileName[0]) snprintf(nm, sizeof(nm), "%s", curFileName); else defaultName(nm, sizeof(nm), "Field"); kbOpen("Name of the composition", nm, 22, svCompNamed); }
  else if (id == SV_IMAGE) { if (curFileName[0]) snprintf(nm, sizeof(nm), "%s", curFileName); else defaultName(nm, sizeof(nm), "Field"); kbOpen("Name of the picture file", nm, 20, svImageNamed); }
  else if (id == SV_QUICK && curFileId) { char l1[44]; snprintf(l1, sizeof(l1), "Replace \"%.22s\"?", curFileName); confirmOpen(l1, "The saved composition is overwritten.", "Replace", svQuickYes); }
}
static const Page PAGE_SAVE = { nullptr, nullptr, svDraw, svTouch, nullptr, 0 };
static void appOpenSave() { pagePush(&PAGE_SAVE); }

// ================================================================ Gallery
static uint8_t glFilter = 0, glSort = 0;
static int glSel = -1, glScroll = 0, glS0, glSy, glPress = -1; static bool glDragging;
static uint8_t glView[GALLERY_MAX]; static int glN = 0;
static bool glThumbOk = false;        // thumbBuf (store.h) holds the selected item's picture
static Scene glBackup; static bool glPreviewing = false; static float glBakPhase[2]; static uint16_t glBakId; static uint8_t glBakVol; static char glBakName[24];
static uint16_t glPvId; static uint8_t glPvVol; static char glPvName[24];
static const char* const GL_FILTERS[4] = { "All", "Fractals", "Drawings", "Clocks" };
static const char* const GL_SORTS[3] = { "Recent", "Name", "Type" };
enum { GB_BACK = 1, GB_SORT, GB_OPEN, GB_COPY, GB_RENAME, GB_DELETE, GB_FAV, GB_PATTERN, GB_F0 = 30 };
static const Btn glBtns[] = {
  { 258, 2, 58, 20, "Back", GB_BACK, BF_SMALL }, { 206, 27, 110, 20, nullptr, GB_SORT, BF_SMALL },
  { 194, 172, 60, 21, "Open", GB_OPEN, BF_SMALL | BF_ACCENT }, { 257, 172, 60, 21, "Save Copy", GB_COPY, BF_SMALL },
  { 194, 195, 60, 21, "Rename", GB_RENAME, BF_SMALL }, { 257, 195, 60, 21, "Delete", GB_DELETE, BF_SMALL | BF_WARN },
  { 194, 218, 60, 21, "Favourite", GB_FAV, BF_SMALL }, { 257, 218, 60, 21, "Pattern", GB_PATTERN, BF_SMALL },
};
static const int16_t GL_FX[5] = { 2, 36, 90, 148, 200 };
#define GL_ROW 23
#define GL_TOP 50
static void glRefilter() {
  glN = 0;
  for (int i = 0; i < galCount; i++) {
    uint8_t t = gal[i].type;
    if (glFilter == 0 || (glFilter == 1 && t == FT_COMP) || (glFilter == 2 && t == FT_DRAWING) || (glFilter == 3 && t == FT_CLOCK)) glView[glN++] = (uint8_t)i;
  }
  if (glSel >= glN) glSel = glN - 1;
  glScroll = iclamp(glScroll, 0, imax(0, glN * GL_ROW - (SCREEN_H - GL_TOP)));
}
static GalItem* glItem() { return (glSel >= 0 && glSel < glN && gal) ? &gal[glView[glSel]] : nullptr; }
static void glLoadThumb() {
  glThumbOk = false;
  GalItem* it = glItem();
  if (!it) return;
  FileHdr h; Loaded ld; char path[32];
  stPath(path, sizeof(path), it->id);
  if (stLoad(it->vol, path, h, nullptr, nullptr, nullptr, thumbBuf, ld) == 0) glThumbOk = ld.thumb;
}
static void glReload(uint16_t keepId) {
  if (!galBuild(glSort)) { toast("Not enough memory for the list"); glN = 0; return; }
  glRefilter();
  if (keepId) for (int i = 0; i < glN; i++) if (gal[glView[i]].id == keepId) glSel = i;
  if (glSel < 0 && glN) glSel = 0;
  glLoadThumb();
  uiInvalidateAll();
}
static void glEnter() { glPress = -1; GalItem* it = glItem(); glReload(it ? it->id : 0); }
static void glLeave() { galFree(); }
static void glDraw(Gfx& g) {
  g.fill(C_BG);
  char b[44];
  // list
  for (int i = 0; i < glN; i++) {
    int y = GL_TOP + i * GL_ROW - glScroll;
    if (y + GL_ROW <= imax(g.cy, GL_TOP) || y >= g.cy + g.ch) continue;
    const GalItem& it = gal[glView[i]];
    uiKey(g, 2, y + 1, 186, GL_ROW - 2, "", i == glSel ? BF_ON : 0, glPress == i);
    snprintf(b, sizeof(b), "%.21s", it.name);
    g.text(FONT_S, 8, y + 6, b, C_TEXT);
    snprintf(b, sizeof(b), "%s%s%c", (it.flags & 1) ? "* " : "", it.vol ? "SD " : "", it.type == FT_COMP ? 'F' : (it.type == FT_DRAWING ? 'D' : 'C'));
    g.text(FONT_S, 184, y + 6, b, i == glSel ? C_TEXT : C_FAINT, AL_RIGHT);
  }
  if (!glN && g.cy + g.ch > 100) g.text(FONT_S, 95, 110, "Nothing saved here yet", C_FAINT, AL_CENTER);
  g.fillRect(0, 0, SCREEN_W, GL_TOP, C_BG);
  g.fillRect(190, GL_TOP, 130, SCREEN_H - GL_TOP, C_BG);
  int vol = stSaveVol(); char sp[28];
  propText(vol ? C_INFO_SD : C_INFO_INT, 0, sp, sizeof(sp));
  snprintf(b, sizeof(b), "%s %s", vol ? "Card" : "Internal", sp);
  uiTitle(g, "GALLERY", b);
  for (int i = 0; i < 4; i++) uiKey(g, GL_FX[i], 27, GL_FX[i + 1] - GL_FX[i] - 2, 20, GL_FILTERS[i], BF_SMALL | (i == glFilter ? BF_ON : 0), uiPressed == GB_F0 + i);
  const GalItem* it = glItem();
  for (int i = 0; i < 8; i++) {
    const Btn& bt = glBtns[i];
    uint8_t f = bt.flags; const char* lab = bt.label;
    if (bt.id == GB_SORT) { snprintf(b, sizeof(b), "Sort: %s", GL_SORTS[glSort]); lab = b; }
    else if (bt.id != GB_BACK) {
      if (!it) f |= BF_OFF;
      else if (bt.id == GB_FAV && (it->flags & 1)) f |= BF_ON;
      else if (bt.id == GB_PATTERN && it->type != FT_CLOCK) f |= BF_OFF;
    }
    uiKey(g, bt.x, bt.y, bt.w, bt.h, lab, f, uiPressed == bt.id);
  }
  // selected item: thumbnail (tap for a live preview), type and date
  g.rect(195, 51, 122, 92, C_EDGE);
  if (it && glThumbOk) g.image(196, 52, THUMB_W, THUMB_H, thumbBuf, 3);
  else if (g.cy < 143 && g.cy + g.ch > 52) { g.fillRect(196, 52, 120, 90, C_PANEL); g.text(FONT_S, 256, 90, it ? "no preview" : "", C_FAINT, AL_CENTER); }
  if (it) {
    snprintf(b, sizeof(b), "%s%s", FT_NAMES[it->type], it->vol ? ", card" : "");
    g.text(FONT_S, 196, 146, b, C_DIM);
    if (it->mtime > 1600000000u) { struct tm t; halLocal(it->mtime, t); snprintf(b, sizeof(b), "%s %d, %d %02d:%02d", MON_NAMES[t.tm_mon % 12], t.tm_mday, t.tm_year + 1900, t.tm_hour, t.tm_min); }
    else snprintf(b, sizeof(b), "date not recorded");
    g.text(FONT_S, 196, 158, b, C_FAINT);
  }
  toastDraw(g);
}
// load the selected item for use. how: 0 open in its own mode, 1 live preview, 2 pattern into the generator
static bool glOpenItem(int how) {
  GalItem* it = glItem();
  if (!it) return false;
  static Scene sc; FileHdr h; Loaded ld; char path[32];
  stPath(path, sizeof(path), it->id);
  if (it->type == FT_DRAWING) {
    if (!drawPadBegin()) { toast("Not enough memory"); return false; }
    if (stLoad(it->vol, path, h, nullptr, &drawPad, nullptr, nullptr, ld) != 0 || !ld.strokes) { toast(stError[0] ? stError : "No drawing in this file"); return false; }
    drawPadId = it->id; drawPadVol = it->vol; snprintf(drawPadName, sizeof(drawPadName), "%s", it->name);
    pageGo(&PAGE_PAD);
    return true;
  }
  if (how == 1) {
    glBackup = S; glBakPhase[0] = anim.phase[0]; glBakPhase[1] = anim.phase[1]; glBakId = curFileId; glBakVol = curFileVol; memcpy(glBakName, curFileName, 24);
    engineHalt(); srcBackupTake();
  } else engineHalt();
  ClockCfg cc = cfg.clk;
  drawClear(drawSrc);
  if (stLoad(it->vol, path, h, &sc, &drawSrc, &cc, nullptr, ld) != 0 || !ld.scene) {
    toast(stError[0] ? stError : "No composition in this file");
    if (how == 1) { srcBackupRestore(); engineKick(KICK_FULL); }
    else { if (S.hasSource) { S.hasSource = 0; } dfBuild(drawSrc); engineKick(KICK_FULL); }
    return false;
  }
  if (!ld.strokes) { drawClear(drawSrc); sc.hasSource = 0; }
  srcRefId = h.srcId;
  if (how != 1) { histPush(); srcBackupDrop(); }
  applyLoadedScene(sc, ld, true);
  if (how == 1) return true;
  S.rf.on = 0;                                        // a saved scene opens in manual mode; RF Studio can take over again
  if (it->type == FT_CLOCK && how == 0) {
    if (ld.clock) { cfg.clk = cc; cfgSave(); }
    pageGo(&PAGE_CLOCK);
    return true;
  }
  if (it->type == FT_COMP) { curFileId = it->id; curFileVol = it->vol; snprintf(curFileName, sizeof(curFileName), "%s", it->name); sceneDirty = false; }
  else { curFileId = 0; curFileName[0] = 0; sceneDirty = true; }
  pageGo(&PAGE_ART);
  return true;
}
static void glPreviewBanner(int which) {
  if (which == 1) {                                   // Open: keep what is on screen; the earlier scene goes to Undo
    Scene shown = S;
    S = glBackup; histPush(); S = shown;
    glPreviewing = false; srcBackupDrop();
    S.rf.on = 0;
    curFileId = glPvId; curFileVol = glPvVol; memcpy(curFileName, glPvName, 24); sceneDirty = false;
    cv.mode = CV_ART; cvHoldAction = appOpenMenu; cvBannerAction = nullptr;
    toast("Opened");
    return;
  }
  engineHalt();
  S = glBackup; anim.phase[0] = glBakPhase[0]; anim.phase[1] = glBakPhase[1];
  srcBackupRestore();
  curFileId = glBakId; curFileVol = glBakVol; memcpy(curFileName, glBakName, 24);
  enginePalChanged(); engineFreshNext(); engineKick(KICK_FULL);
  glPreviewing = false;
  appOpenGallery();
}
static void glPreviewEnter() {
  cvReset(CV_PREVIEW);
  cvHoldAction = nullptr; cvTapAction = nullptr; cvBannerAction = glPreviewBanner;
  snprintf(cv.banner, sizeof(cv.banner), "%.24s", glPvName);
}
static const Page PAGE_PREVIEW = { glPreviewEnter, artTick, cvDraw, cvTouch, artLeave, 1 };
static char glNameBuf[24]; static uint16_t glActId; static uint8_t glActVol;
static void glRenamed(bool ok, const char* name) {
  if (!ok || !name[0]) return;
  bool done = stRewriteHeader(glActVol, glActId, name, -1);
  if (done && curFileId == glActId && curFileVol == glActVol) snprintf(curFileName, sizeof(curFileName), "%s", name);
  if (done && drawPadId == glActId && drawPadVol == glActVol) snprintf(drawPadName, sizeof(drawPadName), "%s", name);
  glReload(glActId);                                  // the list was built before the change
  toast(done ? "Renamed" : stError);
}
static void glCopied(bool ok, const char* name) {
  if (!ok || !name[0]) return;
  bool done = stDuplicate(glActVol, glActId, name);
  glReload(glActId);
  toast(done ? "Copy saved" : stError);
}
static void glDeleteYes() {
  char path[32]; stPath(path, sizeof(path), glActId);
  bool done = stRemove(glActVol, path);
  if (done && curFileId == glActId && curFileVol == glActVol) { curFileId = 0; sceneDirty = true; }
  if (done && drawPadId == glActId && drawPadVol == glActVol) drawPadId = 0;
  glSel = -1;
  glReload(0);
  toast(done ? "Deleted" : "Could not delete the file");
}
static void glTouch(const TEvent& e) {
  int id = uiBtnTouch(glBtns, 8, e);
  GalItem* it = glItem();
  if (id < 0 && e.y >= 27 && e.y < 47 && e.x < 202) {              // filter keys
    int f = -1;
    for (int i = 0; i < 4; i++) if (e.x >= GL_FX[i] && e.x < GL_FX[i + 1]) f = i;
    if (e.type == TE_DOWN) { uiPressed = (int8_t)(GB_F0 + f); uiInvalidate(0, 26, 204, 22); }
    else if (e.type == TE_UP && f >= 0 && f < 4) { glFilter = (uint8_t)f; glSel = -1; glScroll = 0; glRefilter(); if (glN) glSel = 0; glLoadThumb(); uiPressed = -1; uiInvalidateAll(); }
    return;
  }
  if (it) { glActId = it->id; glActVol = it->vol; }
  switch (id) {
    case GB_BACK: appOpenMenu(); return;
    case GB_SORT: glSort = (uint8_t)((glSort + 1) % 3); glReload(it ? it->id : 0); return;
    case GB_OPEN: if (it) glOpenItem(0); return;
    case GB_PATTERN: if (it && it->type == FT_CLOCK) glOpenItem(2); return;
    case GB_COPY: if (it) { snprintf(glNameBuf, sizeof(glNameBuf), "%.17s copy", it->name); kbOpen("Name of the copy", glNameBuf, 22, glCopied); } return;
    case GB_RENAME: if (it) { snprintf(glNameBuf, sizeof(glNameBuf), "%s", it->name); kbOpen("New name", glNameBuf, 22, glRenamed); } return;
    case GB_DELETE: if (it) { char l1[44]; snprintf(l1, sizeof(l1), "Delete \"%.22s\"?", it->name); confirmOpen(l1, FT_NAMES[it->type], "Delete", glDeleteYes); } return;
    case GB_FAV: if (it) { stRewriteHeader(it->vol, it->id, nullptr, (it->flags & 1) ? 0 : 1); glReload(it->id); } return;
    default: break;
  }
  if (e.type == TE_UP && touchIsTap() && e.x >= 195 && e.y >= 51 && e.y < 143 && it && glThumbOk) {     // thumbnail: live preview
    if (it->type == FT_DRAWING) glOpenItem(0);
    else { glPvId = it->id; glPvVol = it->vol; snprintf(glPvName, sizeof(glPvName), "%s", it->name); if (glOpenItem(1)) { glPreviewing = true; pageGo(&PAGE_PREVIEW); } }
    return;
  }
  if (e.x < 190 && (e.y >= GL_TOP || glPress >= 0 || glDragging)) {      // the list
    int maxS = imax(0, glN * GL_ROW - (SCREEN_H - GL_TOP));
    if (e.type == TE_DOWN) { glDragging = false; glSy = e.y; glS0 = glScroll; glPress = (e.y - GL_TOP + glScroll) / GL_ROW; if (glPress >= glN) glPress = -1; uiInvalidateAll(); }
    else if (e.type == TE_MOVE) {
      if (!glDragging && abs(e.y - glSy) > 8) { glDragging = true; glPress = -1; }
      if (glDragging) { int ns = iclamp(glS0 - (e.y - glSy), 0, maxS); if (ns != glScroll) { glScroll = ns; uiInvalidateAll(); } }
    } else {
      int p = glPress; glPress = -1;
      if (!glDragging && p >= 0) { glSel = p; glLoadThumb(); }
      glDragging = false;
      uiInvalidateAll();
    }
  }
}
static const Page PAGE_GALLERY = { glEnter, nullptr, glDraw, glTouch, glLeave, 0 };
static void appOpenGallery() { pageGo(&PAGE_GALLERY); }

// ================================================================ RF Studio
static const Prop RF_PROPS[] = {
  { "Radios", R_MODE, PT_ENUM, 0, 3, 1 },
#if FF_CLASSIC_BT
  { "Classic inquiry", R_CLASSIC, PT_TOGGLE, 0, 1, 1 },
#endif
  { "RF response", P_RFON, PT_TOGGLE, 0, 1, 1 }, { "Influence", P_RFINFL, PT_INT, 0, 100, 5 }, { "Sensitivity", P_RFSENS, PT_INT, 0, 100, 5 },
  { "Mapping", 0, PT_HEAD, 0, 0, 0 },
  { "Wi-Fi channel", P_RFT0, PT_ENUM, 0, RFT_COUNT - 1, 1 }, { "Wi-Fi beacons", P_RFT1, PT_ENUM, 0, RFT_COUNT - 1, 1 }, { "BLE adverts", P_RFT2, PT_ENUM, 0, RFT_COUNT - 1, 1 },
  { "Signal level", P_RFT3, PT_ENUM, 0, RFT_COUNT - 1, 1 }, { "Wi-Fi/BLE balance", P_RFT4, PT_ENUM, 0, RFT_COUNT - 1, 1 },
  { "Response", 0, PT_HEAD, 0, 0, 0 },
  { "Output minimum", P_RFMIN, PT_INT, 0, 100, 5 }, { "Output maximum", P_RFMAX, PT_INT, 0, 100, 5 }, { "Sweep interval", P_RFINT, PT_INT, 3, 8, 1 },
  { "Smoothing", P_RFSMOOTH, PT_INT, 0, 100, 5 }, { "Hysteresis", P_RFHYST, PT_INT, 0, 50, 2 }, { "Family cooldown", P_RFCOOL, PT_INT, 2, 120, 2 },
  { "Calibrate baseline", R_CALIB, PT_ACTION, 0, 0, 0 }, { "Restart to apply radios", R_RESTART, PT_ACTION, 0, 0, 0 },
};
static Sheet rfSheet;
static const Btn rfBtns[] = { { 258, 2, 58, 20, "Back", 1, BF_SMALL } };
static uint32_t rfPageT = 0;
static void rfEnter() {
  propSlot = 0;
  int keep = rfSheet.props == RF_PROPS ? rfSheet.scroll : 0;
  sheetInit(rfSheet, RF_PROPS, (int)(sizeof(RF_PROPS) / sizeof(Prop)), 4, 96, 312, 142);
  rfSheet.get = propGet; rfSheet.set = propSet; rfSheet.text = propText; rfSheet.action = propAction; rfSheet.pick = propPick;
  rfSheet.scroll = (int16_t)iclamp(keep, 0, sheetMaxScroll(rfSheet));
}
static void rfLeave() { if (cfgDirty) { cfgSave(); cfgSyncBtKeep(); cfgDirty = false; } }
static void rfDraw(Gfx& g) {
  g.fill(C_BG);
  sheetDraw(g, rfSheet);
  uiTitle(g, "RF STUDIO", rf.status);
  uiBtns(g, rfBtns, 1);
  if (g.cy < 96) {
    uiPanel(g, 4, 28, 312, 64);
    char b[72];
    uint32_t now = millis();
    bool wOn = (cfg.rfMode & 1) != 0, bOn = rfWantsBle() && halBtKept;
    if (wOn && rf.haveWifi) snprintf(b, sizeof(b), "Wi-Fi  %d nets  ch %d  %d dBm", (int)(rf.nets + 0.5f), (int)rf.domChan, (int)rf.wifiRssi);
    else snprintf(b, sizeof(b), wOn ? "Wi-Fi  waiting for the first sweep" : "Wi-Fi  off");
    g.text(FONT_S, 10, 32, b, wOn ? C_TEXT : C_FAINT);
    if (bOn && rf.haveBle) snprintf(b, sizeof(b), "BLE  %d adv/s  about %d devices  %d dBm", (int)(rf.bleRate + 0.5f), (int)(rf.bleDevs + 0.5f), (int)rf.bleRssi);
    else snprintf(b, sizeof(b), bOn ? "BLE  listening" : (rfWantsBle() ? "BLE  restart needed" : "BLE  off"));
    g.text(FONT_S, 10, 46, b, bOn ? C_TEXT : (rfWantsBle() ? C_WARN : C_FAINT));
    uint32_t ageW = rf.haveWifi ? (now - rf.tWifiData) / 1000u : 0, ageB = rf.haveBle ? (now - rf.tBleData) / 1000u : 0;
    // why the picture is not being changed, if it is not
    const char* why = nullptr;
    if (!wOn && !bOn) why = rfWantsBle() ? "No effect yet: restart to switch Bluetooth on" : "No effect: the radios are off";
    else if (!S.rf.on) why = "No effect: RF response is Off";
    else if (!S.rf.influence) why = "No effect: Influence is set to Manual";
    else if (anim.frozen) why = "No effect: the picture is frozen";
    else if (rf.influence <= 0.001f) why = "No effect yet: waiting for a measurement";
    if (why) g.text(FONT_S, 10, 60, why, C_WARN);
    else {
      snprintf(b, sizeof(b), "age  Wi-Fi %lu s  BLE %lu s   influence %d%%", (unsigned long)ageW, (unsigned long)ageB, (int)(rf.influence * 100.0f + 0.5f));
      g.text(FONT_S, 10, 60, b, C_DIM);
    }
    snprintf(b, sizeof(b), "field %dx%d   free memory %u KB", FW, FH, (unsigned)(halFreeHeap() >> 10));
    g.text(FONT_S, 10, 74, b, C_FAINT);
    // channel histogram, 1..13
    for (int c = 1; c <= 13; c++) {
      int h = imin(40, rf.hist[c] * 6), x = 236 + (c - 1) * 6;
      g.fillRect(x, 84 - 40, 4, 40, C_KEY_LO);
      if (h) g.fillRect(x, 84 - h, 4, h, c == (int)rf.domChan ? C_MINT : C_ACCENT);
    }
  }
  toastDraw(g);
}
static void rfTouch(const TEvent& e) {
  if (uiBtnTouch(rfBtns, 1, e) == 1) { pagePop(); return; }
  if (sheetTouch(rfSheet, e)) uiInvalidateAll();
}
static void rfTick(uint32_t) {
  if (sheetTick(rfSheet)) uiInvalidateAll();
  if ((uint32_t)(millis() - rfPageT) > 500u) { rfPageT = millis(); if (rf.influence > 0.001f && rfSheet.mode == SM_NONE) uiInvalidateAll(); else uiInvalidate(0, 0, SCREEN_W, 96); }
}
static const Page PAGE_RF = { rfEnter, rfTick, rfDraw, rfTouch, rfLeave, 0 };
static void appOpenRf() { pagePush(&PAGE_RF); }

// ================================================================ Settings
static const Prop SET_PROPS[] = {
  { "Display", 0, PT_HEAD, 0, 0, 0 },
  { "Backlight", C_BACKLIGHT, PT_INT, 10, 100, 5 }, { "Colour brightness", C_BCAP, PT_INT, 30, 100, 5 }, { "Safe flash limit", C_SAFE, PT_INT, 0, 100, 10 },
  { "Colour test", C_COLTEST, PT_ACTION, 0, 0, 0 }, { "Invert colours", C_INVERT, PT_TOGGLE, 0, 1, 1 }, { "Swap red and blue", C_SWAPRB, PT_TOGGLE, 0, 1, 1 },
  { "Turn 180 degrees", C_FLIP, PT_TOGGLE, 0, 1, 1 }, { "Artwork detail", C_DETAIL, PT_ENUM, 0, 3, 1 },
  { "Moving pictures", C_MOTION, PT_ENUM, 0, 1, 1 },
  { "Show picture rate", C_FPS, PT_TOGGLE, 0, 1, 1 },
  { "Stylus", 0, PT_HEAD, 0, 0, 0 },
  { "Sensitivity", C_SENS, PT_INT, 20, 200, 10 }, { "Drag smoothing", C_SMOOTH, PT_INT, 0, 90, 10 }, { "Double tap", P_DBLTAP, PT_ENUM, 0, 2, 1 },
  { "Drag leaves a trail", C_TRAIL, PT_TOGGLE, 0, 1, 1 }, { "Touch setup", C_CALIB, PT_ACTION, 0, 0, 0 },
  { "Storage", 0, PT_HEAD, 0, 0, 0 },
  { "Save to", C_STOREVOL, PT_ENUM, 0, 1, 1 }, { "Autosave session", C_AUTOSAVE, PT_TOGGLE, 0, 1, 1 }, { "Internal", C_INFO_INT, PT_INFO, 0, 0, 0 },
  { "Card", C_INFO_SD, PT_INFO, 0, 0, 0 }, { "Look for a card", C_RESCAN, PT_ACTION, 0, 0, 0 },
  { "Device", 0, PT_HEAD, 0, 0, 0 },
  { "Artwork field", C_INFO_FIELD, PT_INFO, 0, 0, 0 }, { "Free memory", C_INFO_HEAP, PT_INFO, 0, 0, 0 }, { "Version", C_INFO_VER, PT_INFO, 0, 0, 0 },
  { "Restore default settings", C_DEFAULTS, PT_ACTION, 0, 0, 0 }, { "Restart", C_RESTART, PT_ACTION, 0, 0, 0 },
};
static Sheet setSheet;
static const Btn setBtns[] = { { 258, 2, 58, 20, "Back", 1, BF_SMALL } };
static void setEnter() {
  int keep = setSheet.props == SET_PROPS ? setSheet.scroll : 0;
  sheetInit(setSheet, SET_PROPS, (int)(sizeof(SET_PROPS) / sizeof(Prop)), 4, 28, 312, 210);
  setSheet.get = propGet; setSheet.set = propSet; setSheet.text = propText; setSheet.action = propAction;
  setSheet.scroll = (int16_t)iclamp(keep, 0, sheetMaxScroll(setSheet));
}
static void setLeave() { if (cfgDirty) { cfgSave(); cfgDirty = false; } }
static void setDraw(Gfx& g) { g.fill(C_BG); sheetDraw(g, setSheet); uiTitle(g, "SETTINGS", "detail, radios: after a restart"); uiBtns(g, setBtns, 1); toastDraw(g); }
static void setTouch(const TEvent& e) { if (uiBtnTouch(setBtns, 1, e) == 1) { appOpenMenu(); return; } if (sheetTouch(setSheet, e)) uiInvalidateAll(); }
static void setTick(uint32_t) { if (sheetTick(setSheet)) uiInvalidateAll(); }
static const Page PAGE_SETTINGS = { setEnter, setTick, setDraw, setTouch, setLeave, 0 };
static void appOpenSettings() { pageGo(&PAGE_SETTINGS); }

// ================================================================ About / Help
static const char* const HELP_TEXT[] = {
  "#" FF_NAME " v" FF_VERSION,
  "Developed by " FF_AUTHOR,
  "Interactive fractal instrument for the ESP32",
  "Cheap Yellow Display",
  "",
  "Help: tap or drag to interact; swipe inward from the",
  "bottom edge for Quick Controls (palette, animation,",
  "reverse, rate, redraw, Phase and save). Hold the",
  "stylus stationary for five seconds to return to the",
  "menu.",
  "",
  "#Stylus on the artwork",
  "Tap: sets the focal point and starts a colour wave.",
  "Double tap: zooms in at that point. Settings can make",
  "it step to the next palette or preset instead.",
  "Drag: Explore moves the view. Sculpt changes the",
  "coefficients, and a drag near the rim turns the view.",
  "Paint Flow scrubs the colour phase left and right and",
  "the phase field up and down.",
  "Left edge, up or down: zoom.",
  "Right edge, up or down: colour rate, with a readout.",
  "Bottom edge, swipe up: Quick Controls. They go away",
  "after three seconds or with a swipe down.",
  "Hold still for 5 seconds on the bare artwork: menu.",
  "A ring near the stylus shows the hold filling up.",
  "",
  "#Quick Controls",
  "Pal - / Pal +: previous or next palette. The picture",
  "is not calculated again.",
  "Freeze / Animate: stops and starts colour and geometry",
  "at the exact phase. Radio sampling goes on.",
  "Reverse: turns the colour flow round.",
  "Rate - / Rate +: colour speed. Hold a key to repeat.",
  "Glide: smooth contours and gentle folds.",
  "Surge: sharp bands and angular forms.",
  "Hybrid: both together. Each tap gives a new blend.",
  "Phase: adds a field that makes waves cross the picture.",
  "Save: composition (stays editable and animated) or a",
  "PNG picture of this moment without any controls.",
  "More: menu, undo and redo, Surprise, gesture profile,",
  "palette history, overlay, sleep.",
  "",
  "#Generator console",
  "A and B are two pattern slots. Each has its family,",
  "coefficients, view, symmetry and palette. Mix says how",
  "they meet. Colour edits the palette and its stops.",
  "Motion sets colour flow, geometry drift and the locks.",
  "Shape holds mirror, kaleidoscope, tiling, twist, warp,",
  "ripple, folding and projection. Render shows the",
  "artwork alone. In every list: drag a bar or use - and +.",
  "",
  "#RF Studio and privacy",
  "RF Studio lets nearby 2.4 GHz activity move the art.",
  "Wi-Fi is scanned passively: no network is joined.",
  "Bluetooth LE adverts are only counted. No names,",
  "addresses or contents are stored: only counts, a",
  "channel histogram and signal strength, smoothed.",
  "It is not an analyser or a tracker. It cannot see",
  "5 GHz or 6 GHz, and signal strength is not distance.",
  "Bluetooth needs memory. When it is on, the artwork is",
  "calculated at 240 x 180 and shown full screen.",
  "Two switches: Radios starts the measuring, RF response",
  "lets this composition follow it. The page says why",
  "when the picture is not being changed. The number",
  "beside each mapping is its present level, 0 to 100.",
  "",
  "#Clock",
  "There is no battery clock. After power-up the time",
  "is not set until you sync or enter it. Hold 5 seconds",
  "on the clock for its settings: Wi-Fi setup, Sync now,",
  "time zone or Set time by hand. Wi-Fi is used only to",
  "fetch the time. Tap the clock to step through seconds,",
  "date and weekday.",
  "The time is lost when the power goes or the reset key",
  "is pressed. Restart in the menus keeps it. With Wi-Fi",
  "set up, Sync at start sets the clock at every power-up.",
  "The board hears 2.4 GHz networks only.",
  "",
  "#Display",
  "Settings, Colour test shows red, green, blue, white",
  "and black with their names. If they are wrong, change",
  "Invert colours or Swap red and blue there. No new",
  "upload is needed.",
  "Moving pictures, Sharp: a moving picture keeps its",
  "full detail and the motion goes as fast as the board",
  "can draw it. Fast, coarse: full speed in blocks.",
  "",
  "#Storage",
  "Compositions, drawings and clock themes are saved to",
  "the microSD card when one is present, otherwise to",
  "internal flash. A composition keeps its motion; a PNG",
  "is a still picture. The Gallery can preview, open,",
  "copy, rename and delete, and mark favourites. The",
  "session in use is kept for Resume.",
  "",
  "#Scratchpad",
  "Scratchpad: draw, then Fractalize. The drawing itself",
  "is never changed.",
  "",
  "#Recursive Drift",
  "A flight down a tube whose wall is the fractal. The",
  "ship stays at the bottom. Drag left or right: the",
  "tube turns under the ship. Only the movement counts,",
  "so the stylus may be lifted and put down anywhere.",
  "While the stylus is down the ship fires up its lane.",
  "Shoot what comes down the wall. White thorns cannot",
  "be shot: turn away. Fly through the gap of a gate.",
  "Fly over lights, shield cells (green), weapon pods",
  "(gold) and nitro (blue). The prism turns the colours",
  "over: triple points, and nothing can hurt the ship.",
  "NOVA at the bottom left fills with kills, lights and",
  "gates. Tap it when it is full. The key at the top",
  "right pauses. After the flight time the warden of",
  "the stage arrives; its core takes triple while it",
  "shines. The look changes with the beat and the wall",
  "moves on to a new pattern at every gate. Flashes",
  "follow Safe flash limit in Settings.",
  "",
  "#Start-up",
  "To repeat the touch setup at start-up, press BOOT",
  "while the title is on screen. The colour test follows",
  "the touch setup.",
};
#define HELP_N ((int)(sizeof(HELP_TEXT) / sizeof(HELP_TEXT[0])))
#define HELP_ROW 13
static int helpScroll = 0, helpS0, helpSy;
static const Btn helpBtns[] = { { 258, 2, 58, 20, "Back", 1, BF_SMALL } };
static void helpDraw(Gfx& g) {
  g.fill(C_BG);
  for (int i = 0; i < HELP_N; i++) {
    int y = 30 + i * HELP_ROW - helpScroll;
    if (y + HELP_ROW <= imax(g.cy, 26) || y >= g.cy + g.ch) continue;
    const char* s = HELP_TEXT[i];
    if (s[0] == '#') g.text(FONT_M, 8, y - 2, s + 1, C_MINT); else g.text(FONT_S, 8, y, s, C_TEXT);
  }
  int total = HELP_N * HELP_ROW + 12, view = SCREEN_H - 28;
  int bh = imax(16, view * view / total), by = 28 + (int)((long)(view - bh) * helpScroll / imax(1, total - view));
  g.fillRect(SCREEN_W - 5, 28, 3, view, C_PANEL); g.fillRect(SCREEN_W - 5, by, 3, bh, C_ACC_HI);
  uiTitle(g, "ABOUT / HELP");
  uiBtns(g, helpBtns, 1);
}
static void helpTouch(const TEvent& e) {
  if (uiBtnTouch(helpBtns, 1, e) == 1) { appOpenMenu(); return; }
  int maxS = imax(0, HELP_N * HELP_ROW + 12 - (SCREEN_H - 28));
  if (e.type == TE_DOWN) { helpSy = e.y; helpS0 = helpScroll; }
  else if (e.type == TE_MOVE) { int ns = iclamp(helpS0 - (e.y - helpSy), 0, maxS); if (ns != helpScroll) { helpScroll = ns; uiInvalidateAll(); } }
}
static const Page PAGE_HELP = { nullptr, nullptr, helpDraw, helpTouch, nullptr, 0 };
static void appOpenHelp() { helpScroll = 0; pageGo(&PAGE_HELP); }

// ================================================================ colour test
// Shows named colours so a wrong colour setting of the panel can be seen and put right on the device:
// "Invert colours" and "Swap red and blue" act at once and are stored. Shown once after the first touch setup,
// and from Settings.
static bool colFirstBoot = false;
static int8_t colPress = -1;
static const Btn colBtns[] = { { 258, 2, 58, 20, "Done", 1, BF_SMALL | BF_ACCENT } };
static void colEnter() { colPress = -1; }
static void colSwatch(Gfx& g, int x, int y, int w, int h, uint16_t c, const char* name) {
  g.fillRect(x - 1, y - 1, w + 2, h + 2, RGB565(0x60, 0x60, 0x60));
  g.fillRect(x, y, w, h, c);
  g.text(FONT_S, x + w / 2, y + h + 3, name, C_TEXT, AL_CENTER);
}
static void colDraw(Gfx& g) {
  g.fill(C_BG);
  uiTitle(g, "COLOUR TEST");
  uiBtns(g, colBtns, 1);
  colSwatch(g, 8, 30, 96, 44, 0xF800, "RED");
  colSwatch(g, 112, 30, 96, 44, 0x07E0, "GREEN");
  colSwatch(g, 216, 30, 96, 44, 0x001F, "BLUE");
  colSwatch(g, 8, 94, 96, 28, 0xFFFF, "WHITE");
  colSwatch(g, 112, 94, 96, 28, 0x0000, "BLACK");
  for (int i = 0; i < 8; i++) { const int v = i * 255 / 7; g.fillRect(216 + i * 12, 94, 12, 28, RGB565(v, v, v)); }
  g.text(FONT_S, 264, 125, "DARK TO LIGHT", C_TEXT, AL_CENTER);
  g.text(FONT_S, 160, 142, "Every field must show the colour named under it.", C_TEXT, AL_CENTER);
  char b[40];
  snprintf(b, sizeof(b), "Invert colours: %s", cfg.invert ? "On" : "Off");
  uiKey(g, 8, 158, 150, 28, b, BF_SMALL | (cfg.invert ? BF_ON : 0), colPress == 0);
  snprintf(b, sizeof(b), "Swap red and blue: %s", cfg.swapRB ? "On" : "Off");
  uiKey(g, 162, 158, 150, 28, b, BF_SMALL | (cfg.swapRB ? BF_ON : 0), colPress == 1);
  g.text(FONT_S, 160, 194, "White shows as black: change Invert colours.", C_DIM, AL_CENTER);
  g.text(FONT_S, 160, 208, "Red and blue exchanged: change Swap red and blue.", C_DIM, AL_CENTER);
  g.text(FONT_S, 160, 224, "The choice is stored. No new upload is needed.", C_FAINT, AL_CENTER);
}
static void colTouch(const TEvent& e) {
  if (uiBtnTouch(colBtns, 1, e) == 1) {
    if (colFirstBoot) { colFirstBoot = false; pageGo(&PAGE_SPLASH); } else appOpenSettings();
    return;
  }
  int k = (e.y >= 158 && e.y < 186) ? (e.x < 160 ? 0 : 1) : -1;
  if (e.type == TE_DOWN) { colPress = (int8_t)k; uiInvalidateAll(); }
  else if (e.type == TE_MOVE) { if (k != colPress && colPress >= 0) { colPress = -1; uiInvalidateAll(); } }
  else {
    const int was = colPress; colPress = -1;
    if (was >= 0 && was == k) {
      if (k == 0) cfg.invert = cfg.invert ? 0 : 1; else cfg.swapRB = cfg.swapRB ? 0 : 1;
      cfgApply(); cfgSave();
    }
    uiInvalidateAll();
  }
}
static const Page PAGE_COLTEST = { colEnter, nullptr, colDraw, colTouch, nullptr, 0 };
static void appOpenColourTest() { colFirstBoot = false; pageGo(&PAGE_COLTEST); }

// ================================================================ touch setup
static uint8_t calStep; static float calRaw[3][2]; static uint32_t calSumX, calSumY; static uint16_t calCnt; static uint8_t calMiss; static uint32_t calT0;
static bool calFirstBoot = false; static char calMsg[40]; static Cal calPrev;
static const int16_t CAL_PT[4][2] = { { 30, 30 }, { 290, 120 }, { 160, 210 }, { 70, 190 } };
static void calDone(bool ok) {
  touchRawMode = false;
  if (ok) halPrefPut("cal", &cal, sizeof(cal)); else cal = calPrev;
  touchFlush(); touch.down = false; tPend = false;
  if (calFirstBoot) { calFirstBoot = false; colFirstBoot = true; pageGo(&PAGE_COLTEST); } else { appOpenSettings(); toast(ok ? "Touch setup saved" : "Touch setup unchanged"); }
}
static void calEnter() { touchRawMode = true; calPrev = cal; calStep = 0; calCnt = 0; calSumX = calSumY = 0; calMiss = 0; calT0 = millis(); calMsg[0] = 0; }
static void calDraw(Gfx& g) {
  g.fill(C_BLACK);
  g.text(FONT_M, 160, 84, "TOUCH SETUP", C_MINT, AL_CENTER);
  char b[44];
  if (calStep < 3) snprintf(b, sizeof(b), "Tap the cross with the stylus (%d of 3)", calStep + 1); else snprintf(b, sizeof(b), "Tap the cross once more to check");
  g.text(FONT_S, 160, 106, b, C_TEXT, AL_CENTER);
  if (calMsg[0]) g.text(FONT_S, 160, 124, calMsg, C_WARN, AL_CENTER);
  int x = CAL_PT[calStep & 3][0], y = CAL_PT[calStep & 3][1];
  g.fillRect(x - 12, y, 25, 1, C_WHITE); g.fillRect(x, y - 12, 1, 25, C_WHITE);
  g.ring((float)x, (float)y, 7.0f, 1.4f, C_MINT);
}
// one finished tap: the raw readings while the stylus was down, averaged (the first two are dropped)
static bool calTap(float& mx, float& my) {
  uint16_t rx, ry, rz;
  if (halTouchRaw(rx, ry, rz)) {
    calMiss = 0; calT0 = millis();
    if (calCnt < 60) { if (calCnt >= 2) { calSumX += rx; calSumY += ry; } calCnt++; }
    return false;
  }
  if (calCnt == 0 || ++calMiss < 3) return false;
  int n = (int)calCnt - 2;
  uint32_t sx = calSumX, sy = calSumY;
  calCnt = 0; calMiss = 0; calSumX = calSumY = 0;
  if (n < 3) return false;                             // too short to trust
  mx = (float)sx / (float)n; my = (float)sy / (float)n;
  return true;
}
static void calTick(uint32_t) {
  float mx, my;
  if (!calTap(mx, my)) {
    // nobody touches the screen on a first start: after two minutes carry on with typical values
    if (calFirstBoot && calStep == 0 && calCnt == 0 && (uint32_t)(millis() - calT0) > 120000u) calDone(false);
    return;
  }
  uiInvalidateAll();
  if (calStep < 3) {
    calRaw[calStep][0] = mx; calRaw[calStep][1] = my;
    if (++calStep < 3) return;
    float sp[3][2];
    for (int i = 0; i < 3; i++) { sp[i][0] = (float)(halFlipped ? SCREEN_W - 1 - CAL_PT[i][0] : CAL_PT[i][0]); sp[i][1] = (float)(halFlipped ? SCREEN_H - 1 - CAL_PT[i][1] : CAL_PT[i][1]); }
    Cal c; memset(&c, 0, sizeof(c));
    if (!calSolve(calRaw, sp, c)) { snprintf(calMsg, sizeof(calMsg), "That did not work. Please try again."); calStep = 0; return; }
    cal = c;
    return;
  }
  int x, y;
  calMap((uint16_t)mx, (uint16_t)my, x, y);
  if (abs(x - CAL_PT[3][0]) <= 22 && abs(y - CAL_PT[3][1]) <= 22) { calDone(true); return; }
  snprintf(calMsg, sizeof(calMsg), "The check was off. Please repeat.");
  cal = calPrev; calStep = 0;
}
static void calTouch(const TEvent&) {}
static const Page PAGE_CALIB = { calEnter, calTick, calDraw, calTouch, nullptr, 0 };
static void appOpenCalib() { calFirstBoot = false; pageGo(&PAGE_CALIB); }
static void appBootKeySetup() { splashBootArmed = false; calFirstBoot = true; pageGo(&PAGE_CALIB); }

// ================================================================ start-up and main loop
static const char* bootLine = "";
static void bootDraw(Gfx& g) {
  g.fill(C_BG);
  g.text(FONT_T, 160, 96, FF_NAME, C_MINT, AL_CENTER);
  g.text(FONT_S, 160, 126, bootLine, C_DIM, AL_CENTER);
}
static void bootMsg(const char* s) { bootLine = s; gfxPresentAll(bootDraw); }
static void pageDrawFn(Gfx& g) { pageCur->draw(g); toastDraw(g); }
static uint32_t appLast = 0, appAutoT = 0, appVaryT = 0, appIdleT = 0, appSessHash = 0;
static int appBl = -1;

static void appBegin() {
  halBegin();
  fmathBegin();
  surpriseSeed ^= halEntropy();          // Surprise starts a different run after every power-up
  calDefault();
  cfgLoad();
  cfgApply();
  // The Bluetooth memory choice is stored apart from the settings because it is read before they are.
  // If the two disagree (settings reset by a new firmware version), correct the stored choice for the next start.
  if (rfRestartNeeded() && !rfWantsBle()) cfgSyncBtKeep();
  bootMsg("starting");
  // the artwork field first, while the memory is still in one piece
  int tier = cfg.detail == 0 ? (halBtKept ? 1 : 0) : cfg.detail - 1;
  if (!fieldBegin(tier)) { bootMsg("Not enough memory for the artwork. Halted."); for (;;) halIdle(1000); }
  bootMsg("preparing storage");
  stBegin();
  stRecover();
  stCountersLoad();
  rfBegin();
  clockBegin();
  sceneDefault(S);
  engineBegin();
  gfxStripHook = touchSample;
  if (!sessionLoad()) { sceneDefault(S); enginePalChanged(); engineKick(KICK_FULL); }
  pageHome = &PAGE_MENU;
  bool haveCal = halPrefGet("cal", &cal, sizeof(cal)) && cal.valid;
  if (!haveCal) calDefault();
  appLast = millis(); appAutoT = appLast; appVaryT = appLast; appIdleT = appLast;
  if (!haveCal || halBootHeld()) appBootKeySetup();
  else if (cfgTakenOver) { colFirstBoot = true; pageGo(&PAGE_COLTEST); }      // first start after an update from r4: check the colours once
  else pageGo(&PAGE_SPLASH);
  LOGF("FRACTAL//FIELD %s field %dx%d heap %u\n", FF_VERSION, FW, FH, (unsigned)halFreeHeap());
}

static void appBacklight() {
  int want = cfg.backlight;
  if (cfg.nightDim && clockTimeValid()) {
    struct tm t; halLocal(halEpoch(), t);
    bool night = cfg.nightFrom <= cfg.nightTo ? (t.tm_hour >= cfg.nightFrom && t.tm_hour < cfg.nightTo) : (t.tm_hour >= cfg.nightFrom || t.tm_hour < cfg.nightTo);
    if (night) want = imax(3, want * cfg.nightLevel / 100);
  }
  if (cfg.timeoutMin && (uint32_t)(millis() - appIdleT) > (uint32_t)cfg.timeoutMin * 60000u) appAsleep = true;
  if (appAsleep) want = 0;
  if (want != appBl) { appBl = want; halBacklight(want); }
}

static void appLoop() {
  uint32_t now = millis();
  uint32_t dt = now - appLast;
  appLast = now;
  touchSample();
  TEvent e;
  while (touchNext(e)) {
    appIdleT = now;
    if (appAsleep) { if (e.type == TE_UP) appAsleep = false; continue; }      // the first touch only wakes the display
    if (pageCur && pageCur->touch) pageCur->touch(e);
  }
  rfService();
  rfSlew((float)dt * 0.001f);
  clockService();
  clockKeepTick();
  // seeded automatic variation
  if (S.autoVary && !anim.frozen && pageCur && pageCur->anim && pageCur != &PAGE_GAME && (uint32_t)(now - appVaryT) > (uint32_t)S.autoVary * 60000u) {
    appVaryT = now;
    uint8_t keep = S.autoVary; RfCfg rk = S.rf;
    doSurprise();
    S.autoVary = keep; S.rf = rk;
  }
  if (!S.autoVary) appVaryT = now;
  // autosave of the running session: seldom, and only when something changed
  if (cfg.autosave && (uint32_t)(now - appAutoT) > AUTOSAVE_MS && !gm.active && !fzActive && !glPreviewing) {
    appAutoT = now;
    uint32_t h = fnv1a(&S, sizeof(S));
    if (h != appSessHash) { appSessHash = h; sessionSave(); }
  }
  engineTick(dt);
  if (pageCur && pageCur->tick) pageCur->tick(dt);
  toastTick();
  appBacklight();
  if (pageCur && pageCur->anim) { gfxPresentAll(pageDrawFn); uiDirty = false; }
  else if (uiDirty && pageCur) {
    int x = uiDx0, y = uiDy0, w = uiDx1 - uiDx0, h = uiDy1 - uiDy0;
    uiDirty = false;
    gfxPresent(x, y, w, h, pageDrawFn);
  } else halIdle(4);
  halFrameEnd();
}
