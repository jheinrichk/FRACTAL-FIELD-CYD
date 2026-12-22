// scratch.h - stylus scratchpad and Fractalize.
//
// The drawing is kept as strokes (points plus pen attributes), so it stays editable after it is saved
// and opened again. Fractalize never changes the drawing: it copies a simplified version into the
// composition and builds a new animated pattern from it.
#pragma once
#include "clock.h"

static uint8_t padTool = 0, padColor = 0, padWidth = 3, padSmooth = 1;
static bool padDrawer = true;
static bool padStroke = false;            // a stroke is being drawn
static float padFx, padFy;
static int8_t padPress = -1;
static bool padHoldFired = false;
static const uint16_t PAD_BG = 0x0000;
enum { PD_PEN, PD_ERASE, PD_THIN, PD_THICK, PD_COLOR, PD_UNDO, PD_REDO, PD_CLEAR, PD_SAVE, PD_FRACT, PD_SMOOTH, PD_MENU, PD_HIDE, PD_SHOW };
#define PAD_DRAWER_H 58

// A page as a 40 x 30 thumbnail. Each thumbnail element takes the brightest of its 8 x 8 screen
// elements, so thin pen lines do not vanish.
static void thumbCompose(uint16_t* out, GfxDrawFn fn) {
  Gfx g; g.buf = gfxBuf; g.cx = 0; g.cw = SCREEN_W; g.ch = 8;
  for (int ty = 0; ty < THUMB_H; ty++) {
    g.cy = (int16_t)(ty * 8);
    fn(g);
    for (int tx = 0; tx < THUMB_W; tx++) {
      uint16_t best = 0; int bl = -1;
      for (int j = 0; j < 8; j++) for (int i = 0; i < 8; i++) {
        uint16_t c = gfxBuf[j * SCREEN_W + tx * 8 + i];
        int l = ((c >> 11) * 2) + ((c >> 5) & 63) + (c & 31);
        if (l > bl) { bl = l; best = c; }
      }
      out[ty * THUMB_W + tx] = best;
    }
  }
}
static void padDrawStrokesOnly(Gfx& g) { g.fill(PAD_BG); drawStrokes(g, drawPad, PAD_BG); }

static inline int padKeyAt(int x, int y) {
  if (!padDrawer) return (x >= SCREEN_W - 34 && y < 24) ? PD_SHOW : -1;
  if (y >= PAD_DRAWER_H) return -1;
  int row = y / 29, col = x / 45;
  if (col > 6) return -1;
  if (row == 0) return col;                                   // PD_PEN .. PD_REDO
  switch (col) { case 0: return PD_CLEAR; case 1: return PD_SAVE; case 2: case 3: return PD_FRACT; case 4: return PD_SMOOTH; case 5: return PD_MENU; default: return PD_HIDE; }
}
static void padDraw(Gfx& g) {
  g.fill(PAD_BG);
  drawStrokes(g, drawPad, PAD_BG);
  if (!padDrawer) {
    if (g.cy < 24) uiKey(g, SCREEN_W - 32, 2, 30, 20, "Tools", BF_SMALL, padPress == PD_SHOW);
    toastDraw(g);
    return;
  }
  if (g.cy < PAD_DRAWER_H + 2) {
    g.fillRect(0, 0, SCREEN_W, PAD_DRAWER_H, C_PANEL);
    g.hline(0, PAD_DRAWER_H, SCREEN_W, C_EDGE);
    static const char* const r1[7] = { "Pen", "Erase", "Thin", "Thick", "", "Undo", "Redo" };
    for (int i = 0; i < 7; i++) {
      uint8_t f = BF_SMALL;
      if ((i == PD_PEN && padTool == 0) || (i == PD_ERASE && padTool == 1)) f |= BF_ON;
      if ((i == PD_UNDO && !drawPad.nStrokes) || (i == PD_REDO && !drawPad.redoStrokes)) f |= BF_OFF;
      uiKey(g, i * 45 + 2, 2, 43, 25, r1[i], f, padPress == i);
    }
    // the Colour key shows the pen as it will draw: colour and thickness
    if (g.cy < 28) { g.disc(4 * 45 + 13.0f, 14.5f, (float)imin(padWidth, 12) * 0.5f + 0.6f, ACCENTS[padColor & 7]); g.text(FONT_S, 4 * 45 + 22, 8, "Ink", C_TEXT); }
    char sm[16]; snprintf(sm, sizeof(sm), "Soft %d", (int)(padSmooth & 3));
    uiKey(g, 2, 31, 43, 25, "Clear", BF_SMALL | (drawPad.nStrokes ? 0 : BF_OFF), padPress == PD_CLEAR);
    uiKey(g, 47, 31, 43, 25, "Save", BF_SMALL | (drawPad.nStrokes ? 0 : BF_OFF), padPress == PD_SAVE);
    uiKey(g, 92, 31, 88, 25, "Fractalize", BF_SMALL | (drawPad.nStrokes ? BF_ACCENT : BF_OFF), padPress == PD_FRACT);
    uiKey(g, 182, 31, 43, 25, sm, BF_SMALL, padPress == PD_SMOOTH);
    uiKey(g, 227, 31, 43, 25, "Menu", BF_SMALL, padPress == PD_MENU);
    uiKey(g, 272, 31, 43, 25, "Hide", BF_SMALL, padPress == PD_HIDE);
  }
  toastDraw(g);
}
static void padInvalidateDrawer() { uiInvalidate(0, 0, SCREEN_W, PAD_DRAWER_H + 2); }

static void padSaveNamed(bool ok, const char* name) {
  if (!ok || !name[0]) return;
  uint8_t* buf = (uint8_t*)malloc(ST_BUF_MAX);
  if (!buf) { toast("Not enough memory"); return; }
  Wr w(buf + HDR_SIZE, ST_BUF_MAX - HDR_SIZE);
  size_t m;
  thumbCompose(thumbBuf, padDrawStrokesOnly);
  chunkBegin(w, CH_THUMB, m); w.bytes(thumbBuf, sizeof(thumbBuf)); chunkEnd(w, m);
  chunkBegin(w, CH_STROKES, m); serStrokes(w, drawPad); chunkEnd(w, m);
  bool okw = w.ok;
  if (okw) {
    int vol = drawPadId ? drawPadVol : stSaveVol();
    uint16_t id = drawPadId ? drawPadId : stNewId(vol);
    FileHdr h; memset(&h, 0, sizeof(h));
    h.type = FT_DRAWING; snprintf(h.name, sizeof(h.name), "%s", name);
    char path[32]; stPath(path, sizeof(path), id);
    okw = id && stSaveFile(vol, path, buf, w.n, h);
    if (okw) { drawPadId = id; drawPadVol = (uint8_t)vol; snprintf(drawPadName, sizeof(drawPadName), "%s", name); }
  } else snprintf(stError, sizeof(stError), "Drawing is too large");
  free(buf);
  toast(okw ? "Drawing saved" : stError);
}
static void padClearYes() { drawClear(drawPad); drawPadId = 0; drawPadName[0] = 0; }
static void appOpenFractalize();
static void padCommand(int k) {
  char nm[24];
  switch (k) {
    case PD_PEN: padTool = 0; break;
    case PD_ERASE: padTool = 1; break;
    case PD_THIN: if (padWidth > 1) padWidth--; break;
    case PD_THICK: if (padWidth < 14) padWidth++; break;
    case PD_COLOR: padColor = (uint8_t)((padColor + 1) & 7); padTool = 0; break;
    case PD_SMOOTH: padSmooth = (uint8_t)((padSmooth + 1) & 3); break;
    case PD_UNDO:
      if (drawPad.nStrokes) { drawPad.nStrokes--; drawPad.redoStrokes++; drawPad.nPts = drawPad.st[drawPad.nStrokes].start; uiInvalidateAll(); }
      break;
    case PD_REDO:
      if (drawPad.redoStrokes) { const StrokeHdr& s = drawPad.st[drawPad.nStrokes]; drawPad.nPts = (uint16_t)(s.start + s.count); drawPad.nStrokes++; drawPad.redoStrokes--; uiInvalidateAll(); }
      break;
    case PD_CLEAR: if (drawPad.nStrokes) confirmOpen("Clear the whole drawing?", "This cannot be undone.", "Clear", padClearYes); break;
    case PD_SAVE:
      if (drawPad.nStrokes) { if (drawPadName[0]) snprintf(nm, sizeof(nm), "%s", drawPadName); else defaultName(nm, sizeof(nm), "Drawing"); kbOpen("Name of the drawing", nm, 22, padSaveNamed); }
      break;
    case PD_FRACT: if (drawPad.nStrokes) appOpenFractalize(); break;
    case PD_MENU: appOpenMenu(); break;
    case PD_HIDE: padDrawer = false; uiInvalidateAll(); break;
    case PD_SHOW: padDrawer = true; uiInvalidateAll(); break;
    default: break;
  }
  padInvalidateDrawer();
}
static void padAddPoint(int x, int y) {
  if (drawPad.nPts >= drawPad.capPts) return;
  StrokeHdr& s = drawPad.st[drawPad.nStrokes - 1];
  drawPad.x[drawPad.nPts] = (uint16_t)x; drawPad.y[drawPad.nPts] = (uint8_t)y;
  drawPad.nPts++; s.count++;
}
static void padTouch(const TEvent& e) {
  int key = padKeyAt(e.x, e.y);
  if (e.type == TE_DOWN) {
    padHoldFired = false;
    if (key >= 0 || (padDrawer && e.y < PAD_DRAWER_H)) { padPress = (int8_t)key; padInvalidateDrawer(); return; }
    padPress = -1;
    if (!drawPad.x) return;
    if (drawPad.nStrokes >= drawPad.capStrokes || drawPad.nPts >= drawPad.capPts) { toast("The drawing is full"); return; }
    StrokeHdr& s = drawPad.st[drawPad.nStrokes];
    s.start = drawPad.nPts; s.count = 0; s.color = ACCENTS[padColor & 7]; s.width = (uint8_t)(padTool ? padWidth * 2 + 4 : padWidth); s.tool = padTool;
    drawPad.nStrokes++; drawPad.redoStrokes = 0;
    padStroke = true; padFx = (float)e.x; padFy = (float)e.y;
    padAddPoint(e.x, e.y);
    int r = s.width / 2 + 3;
    uiInvalidate(e.x - r, e.y - r, 2 * r + 1, 2 * r + 1);
    return;
  }
  if (e.type == TE_MOVE) {
    if (padPress >= 0) { if (key != padPress) { padPress = -1; padInvalidateDrawer(); } return; }
    if (!padStroke) return;
    StrokeHdr& s = drawPad.st[drawPad.nStrokes - 1];
    float k = 1.0f - (float)padSmooth * 0.22f;
    padFx += ((float)e.x - padFx) * k; padFy += ((float)e.y - padFy) * k;
    int nx = (int)(padFx + 0.5f), ny = (int)(padFy + 0.5f);
    if (padDrawer && ny < PAD_DRAWER_H + 1) ny = PAD_DRAWER_H + 1;
    int lx = drawPad.x[drawPad.nPts - 1], ly = drawPad.y[drawPad.nPts - 1];
    if (abs(nx - lx) + abs(ny - ly) < 3) return;
    if (drawPad.nPts >= drawPad.capPts) { padStroke = false; toast("The drawing is full"); return; }
    padAddPoint(nx, ny);
    int r = s.width / 2 + 3;
    uiInvalidate(imin(lx, nx) - r, imin(ly, ny) - r, abs(nx - lx) + 2 * r + 1, abs(ny - ly) + 2 * r + 1);
    return;
  }
  if (padPress >= 0) { int k = padPress; padPress = -1; padInvalidateDrawer(); if (k == key) padCommand(k); return; }
  if (padStroke) { padStroke = false; padInvalidateDrawer(); }
}
static void padTick(uint32_t) {
  // five seconds of stationary contact return to the menu without leaving a mark
  if (touch.down && padStroke && !padHoldFired && !touch.dragging && (uint32_t)(millis() - touch.t0) >= HOLD_MENU_MS) {
    padHoldFired = true; padStroke = false;
    if (drawPad.nStrokes) { drawPad.nStrokes--; drawPad.nPts = drawPad.st[drawPad.nStrokes].start; }
    appOpenMenu();
  }
}
static void padEnter() {
  if (!drawPadBegin()) toast("Not enough memory for the scratchpad");
  padStroke = false; padPress = -1;
}
static const Page PAGE_PAD = { padEnter, padTick, padDraw, padTouch, nullptr, 0 };

// ---------------------------------------------------------------- Fractalize
static uint8_t fzMethod = 1;
static bool fzActive = false;           // the composition on screen is the fractalize preview
static Scene fzBackup; static bool fzHaveBackup = false;
static uint16_t fzFileId = 0; static uint8_t fzFileVol = 0; static char fzFileName[24] = "";
static const char* const FZ_NAMES[5] = { "Recursive echo", "Kaleidoscope", "Orbit trap", "Organic growth", "Blend with geometry" };
static void fzApplyMethod() {
  Scene keep = fzBackup;
  Layer& A = S.L[0]; Layer& B = S.L[1];
  S.mix = MIX_SINGLE; S.hasSource = 1; S.morph = 0; S.spin = 0; S.breathe = 0; S.phaseOn = 0; S.profile = PROF_GLIDE;
  layerDefault(A);
  A.family = FAM_DRAWING; A.cx = 0; A.cy = 0; A.scale = 1.0f; A.ca = 0; A.cb = 0; A.p1 = 0; A.p2 = 0; A.preset = 255;
  switch (fzMethod) {
    case 0: A.sub = 0; A.iters = 40; A.density = 14; A.ca = 0.08f; A.cb = 0.1f; A.p1 = 0.35f; A.p2 = 0.1f; A.scale = 1.25f; S.flowStyle = FLOW_STEADY; break;
    case 1: A.sub = 1; A.folds = 6; A.density = 16; A.scale = 1.0f; S.flowStyle = FLOW_STEADY; break;
    case 2: A.sub = 2; A.iters = 40; A.density = 14; A.ca = -0.8f; A.cb = 0.156f; A.scale = 1.3f; break;
    case 3: A.sub = 3; A.iters = 60; A.density = 22; A.ca = 0.0f; A.cb = 0.3f; S.pal[0].interior = 0; break;
    default: {
      PresetExtra e;
      B = A; B.sub = 1; B.folds = 6; B.density = 16;
      if (keep.L[0].family != FAM_DRAWING) A = keep.L[0]; else presetGet(0, A, e);
      S.mix = MIX_MASK; S.mixAmt = 46; S.opposing = 1;
      break;
    }
  }
  S.L[0].field = FLD_RADIAL;
  S.dir[0] = -1;                                      // colour runs outward from the strokes
  engineFreshNext(); engineKick(KICK_FULL);
}
enum { F_METHOD = 380, F_CREATE, F_BACK };
static const Prop FZ_PROPS_A[] = {
  { "Method", F_METHOD, PT_ENUM, 0, 4, 1 },
  { "Reflections", P_FOLDS, PT_INT, 0, 12, 1 }, { "Tiles", P_TILE, PT_INT, 0, 6, 1 }, { "Depth", P_ITERS, PT_INT, 8, 96, 4 },
  { "Rotation", P_CA, PT_INT, -1000, 1000, 10 }, { "Spread", P_CB, PT_INT, -500, 1300, 10 }, { "Zoom", P_ZOOM, PT_INT, 0, 60, 1 },
  { "Turn", P_ROT, PT_INT, 0, 355, 5 }, { "Twist", P_TWIST, PT_INT, -100, 100, 2 }, { "Density", P_DENS, PT_INT, 1, 60, 1 },
  { "Palette", P_PAL, PT_ENUM, 0, PAL_COUNT - 1, 1 }, { "Colour flow", P_FLOW, PT_ENUM, 0, FLOW_COUNT - 1, 1 },
  { "Phase field", P_FIELD, PT_ENUM, 0, FLD_COUNT - 1, 1 }, { "Phase on", P_PHASE, PT_TOGGLE, 0, 1, 1 }, { "Speed", P_SPEED, PT_INT, 0, 100, 1 },
};
static Sheet fzSheet;
static int fzGet(uint16_t id) { return id == F_METHOD ? fzMethod : propGet(id); }
static void fzSet(uint16_t id, int v) {
  if (id == F_METHOD) { fzMethod = (uint8_t)v; fzApplyMethod(); propSlot = fzMethod == 4 ? 1 : 0; }
  else propSet(id, v);
  uiInvalidateAll();
}
static void fzText(uint16_t id, int v, char* out, int cap) { if (id == F_METHOD) snprintf(out, (size_t)cap, "%s", FZ_NAMES[iclamp(v, 0, 4)]); else propText(id, v, out, cap); }
static const Btn fzBtns[] = { { 2, 114, 108, 36, "Create", 1, BF_ACCENT }, { 2, 154, 108, 28, "Back to drawing", 2, BF_SMALL } };
static uint32_t fzPrevT = 0;
static void fzEnter() {
  if (!fzActive) {
    // first entry from the scratchpad: keep the previous composition, embed a simplified drawing
    fzBackup = S; fzHaveBackup = true;
    engineHalt();
    srcBackupTake();
    drawSimplify(drawPad, drawSrc);
    srcRefId = drawPadId;
    dfBuild(drawSrc);
    fzActive = true;
    fzApplyMethod();
    fzFileId = curFileId; fzFileVol = curFileVol; memcpy(fzFileName, curFileName, sizeof(fzFileName));
    curFileId = 0; curFileName[0] = 0;
  }
  propSlot = fzMethod == 4 ? 1 : 0;
  int keep = fzSheet.props == FZ_PROPS_A ? fzSheet.scroll : 0;
  sheetInit(fzSheet, FZ_PROPS_A, (int)(sizeof(FZ_PROPS_A) / sizeof(Prop)), 114, 26, 204, 212);
  fzSheet.get = fzGet; fzSheet.set = fzSet; fzSheet.text = fzText; fzSheet.pick = nullptr;
  fzSheet.scroll = (int16_t)iclamp(keep, 0, sheetMaxScroll(fzSheet));
}
static void fzDraw(Gfx& g) {
  g.fill(C_BG);
  sheetDraw(g, fzSheet);
  uiTitle(g, "FRACTALIZE", drawPadName[0] ? drawPadName : "new drawing");
  g.rect(1, 27, 110, 83, C_EDGE);
  fieldBlitRect(g, 2, 28, 108, 81);
  uiBtns(g, fzBtns, 2);
  g.text(FONT_S, 4, 190, "The drawing itself", C_FAINT);
  g.text(FONT_S, 4, 202, "is not changed.", C_FAINT);
  toastDraw(g);
}
static void fzTouch(const TEvent& e) {
  int id = uiBtnTouch(fzBtns, 2, e);
  if (id == 1) { fzActive = false; fzHaveBackup = false; srcBackupDrop(); sceneDirty = true; pageGo(&PAGE_ART); return; }
  if (id == 2) {
    if (fzHaveBackup) {
      engineHalt(); S = fzBackup; srcBackupRestore(); enginePalChanged(); engineFreshNext(); engineKick(KICK_FULL);
      curFileId = fzFileId; curFileVol = fzFileVol; memcpy(curFileName, fzFileName, sizeof(curFileName));
    }
    fzActive = false; fzHaveBackup = false;
    pageGo(&PAGE_PAD);
    return;
  }
  if (sheetTouch(fzSheet, e)) uiInvalidateAll();
}
static void fzTick(uint32_t) {
  if (sheetTick(fzSheet)) uiInvalidateAll();
  if ((uint32_t)(millis() - fzPrevT) >= 70u) { fzPrevT = millis(); uiInvalidate(2, 28, 108, 81); }
}
static const Page PAGE_FRACT = { fzEnter, fzTick, fzDraw, fzTouch, nullptr, 0 };
static void appOpenFractalize() { fzActive = false; pageGo(&PAGE_FRACT); }
