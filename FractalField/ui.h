// ui.h - the instrument panel toolkit: pages, keys, property sheets, list picker, stylus keyboard,
// confirmation dialog and short notices. Dark slate, bevelled panels, high-contrast keys.
#pragma once
#include "touch.h"

// ---------------------------------------------------------------- pages
struct Page {
  void (*enter)();
  void (*tick)(uint32_t dtMs);
  void (*draw)(Gfx& g);
  void (*touch)(const TEvent& e);
  void (*leave)();
  uint8_t anim;                 // 1 = full-screen artwork page, composed again every frame
};
static const Page* pageCur = nullptr;
static const Page* pageStack[8];
static int pageSp = 0;
static bool uiDirty = true;
static int16_t uiDx0 = 0, uiDy0 = 0, uiDx1 = SCREEN_W, uiDy1 = SCREEN_H;

static void uiInvalidate(int x, int y, int w, int h) {
  if (!uiDirty) { uiDx0 = (int16_t)x; uiDy0 = (int16_t)y; uiDx1 = (int16_t)(x + w); uiDy1 = (int16_t)(y + h); uiDirty = true; return; }
  if (x < uiDx0) uiDx0 = (int16_t)x;
  if (y < uiDy0) uiDy0 = (int16_t)y;
  if (x + w > uiDx1) uiDx1 = (int16_t)(x + w);
  if (y + h > uiDy1) uiDy1 = (int16_t)(y + h);
}
static void uiInvalidateAll() { uiDx0 = 0; uiDy0 = 0; uiDx1 = SCREEN_W; uiDy1 = SCREEN_H; uiDirty = true; }

static int8_t uiPressed = -1;       // id of the key under the stylus
static void pageSet(const Page* p) {
  if (pageCur && pageCur->leave) pageCur->leave();
  pageCur = p;
  uiPressed = -1;
  touchFlush();
  uiInvalidateAll();
  if (p->enter) p->enter();
}
static void pageGo(const Page* p) { pageSp = 0; pageSet(p); }                       // new root
static void pagePush(const Page* p) { if (pageSp < 8 && pageCur) pageStack[pageSp++] = pageCur; pageSet(p); }
static const Page* pageHome = nullptr;
static void pagePop() { if (pageSp > 0) pageSet(pageStack[--pageSp]); else if (pageHome) pageSet(pageHome); }

// ---------------------------------------------------------------- notices
static char toastMsg[44];
static uint32_t toastUntil = 0;
static bool toastShown = false;
static void toast(const char* m) {
  snprintf(toastMsg, sizeof(toastMsg), "%s", m);
  toastUntil = millis() + 2200;
  toastShown = true;
  uiInvalidate(0, SCREEN_H - 26, SCREEN_W, 26);
}
static void toastDraw(Gfx& g) {
  if (!toastShown) return;
  int w = textW(FONT_M, toastMsg) + 24;
  if (w > SCREEN_W - 8) w = SCREEN_W - 8;
  int x = (SCREEN_W - w) / 2, y = SCREEN_H - 24;
  g.roundRect(x, y, w, 20, 6, C_KEY_LO);
  g.roundFrame(x, y, w, 20, 6, C_ACC_HI);
  g.text(FONT_M, SCREEN_W / 2, y + 3, toastMsg, C_TEXT, AL_CENTER);
}
static void toastTick() {
  if (toastShown && (int32_t)(millis() - toastUntil) >= 0) { toastShown = false; uiInvalidate(0, SCREEN_H - 26, SCREEN_W, 26); }
}

// ---------------------------------------------------------------- keys
enum { BF_ACCENT = 1, BF_ON = 2, BF_OFF = 4, BF_SMALL = 8, BF_HIDE = 16, BF_WARN = 32 };
struct Btn { int16_t x, y, w, h; const char* label; int8_t id; uint8_t flags; };

static void uiPanel(Gfx& g, int x, int y, int w, int h) {
  g.roundRect(x, y, w, h, 6, C_PANEL);
  g.roundFrame(x, y, w, h, 6, C_EDGE);
}
static void uiKey(Gfx& g, int x, int y, int w, int h, const char* label, uint8_t flags, bool pressed, const Font& f = FONT_M) {
  if (y >= g.cy + g.ch || y + h <= g.cy || x >= g.cx + g.cw || x + w <= g.cx) return;
  uint16_t face = C_KEY, hi = C_KEY_HI, lo = C_KEY_LO, tc = C_TEXT;
  if (flags & (BF_ACCENT | BF_ON)) { face = C_ACCENT; hi = C_ACC_HI; lo = C_ACC_LO; }
  if (flags & BF_WARN) { face = RGB565(0x80, 0x30, 0x28); hi = RGB565(0xC0, 0x60, 0x50); lo = RGB565(0x40, 0x14, 0x10); }
  if (flags & BF_OFF) { face = C_PANEL; hi = C_EDGE; tc = C_FAINT; }
  if (pressed) { uint16_t t = hi; hi = lo; lo = t; face = (flags & (BF_ACCENT | BF_ON)) ? C_ACC_LO : C_KEY_DN; }
  g.key(x, y, w, h, face, hi, lo, h < 22 ? 4 : 5);
  if (label && *label) {
    const Font& ff = (flags & BF_SMALL) ? FONT_S : f;
    int ty = y + (h - ff.ascent) / 2 - (ff.height - ff.ascent) / 4 + (pressed ? 1 : 0);
    g.text(ff, x + w / 2, ty, label, tc, AL_CENTER);
  }
}
static void uiBtns(Gfx& g, const Btn* b, int n) {
  for (int i = 0; i < n; i++) if (!(b[i].flags & BF_HIDE)) uiKey(g, b[i].x, b[i].y, b[i].w, b[i].h, b[i].label, b[i].flags, uiPressed == b[i].id);
}
static int uiBtnAt(const Btn* b, int n, int x, int y) {
  for (int i = 0; i < n; i++)
    if (!(b[i].flags & (BF_HIDE | BF_OFF)) && x >= b[i].x && x < b[i].x + b[i].w && y >= b[i].y && y < b[i].y + b[i].h) return b[i].id;
  return -1;
}
static void uiBtnInvalidate(const Btn* b, int n, int id) {
  for (int i = 0; i < n; i++) if (b[i].id == id) uiInvalidate(b[i].x, b[i].y, b[i].w, b[i].h);
}
// standard key handling: returns the id of a key that was tapped, or -1
static int uiBtnTouch(const Btn* b, int n, const TEvent& e) {
  int hit = uiBtnAt(b, n, e.x, e.y);
  if (e.type == TE_DOWN) {
    uiPressed = (int8_t)hit;
    if (hit >= 0) uiBtnInvalidate(b, n, hit);
  } else if (e.type == TE_MOVE) {
    if (uiPressed >= 0 && hit != uiPressed) { uiBtnInvalidate(b, n, uiPressed); uiPressed = -1; }
  } else {
    int was = uiPressed;
    uiPressed = -1;
    if (was >= 0) { uiBtnInvalidate(b, n, was); if (hit == was) return was; }
  }
  return -1;
}
// title bar; the optional note on the right ends at rightX (252 leaves room for a Back key)
static void uiTitle(Gfx& g, const char* title, const char* right = nullptr, int rightX = 252) {
  g.fillRect(0, 0, SCREEN_W, 24, C_PANEL);
  g.hline(0, 24, SCREEN_W, C_EDGE);
  g.text(FONT_M, 8, 5, title, C_MINT);
  if (right) g.text(FONT_S, rightX, 7, right, C_DIM, AL_RIGHT);
}

// ---------------------------------------------------------------- property sheets
// A sheet is a scrolling list of rows: label, minus key, value bar, plus key. Values are whole numbers;
// the page supplies get, set and text functions.
enum { PT_INT, PT_ENUM, PT_TOGGLE, PT_ACTION, PT_INFO, PT_HEAD };
struct Prop { const char* label; uint16_t id; uint8_t type; int16_t lo, hi, step; };
struct Sheet {
  const Prop* props; int n;
  int16_t x, y, w, h;
  int (*get)(uint16_t id);
  void (*set)(uint16_t id, int v);
  void (*text)(uint16_t id, int v, char* out, int cap);
  void (*action)(uint16_t id);
  void (*pick)(uint16_t id);              // called for long ENUM lists instead of stepping; may be null
  int16_t scroll;
  // interaction
  int8_t row; uint8_t part; uint8_t mode; int16_t sx, sy, s0; uint32_t tRep; uint8_t reps;
};
#define SH_ROW 28
enum { SP_NONE, SP_MINUS, SP_BAR, SP_PLUS };
enum { SM_NONE, SM_PRESS, SM_SLIDE, SM_SCROLL };

static void sheetInit(Sheet& s, const Prop* p, int n, int x, int y, int w, int h) {
  s.props = p; s.n = n; s.x = (int16_t)x; s.y = (int16_t)y; s.w = (int16_t)w; s.h = (int16_t)h;
  s.scroll = 0; s.row = -1; s.part = SP_NONE; s.mode = SM_NONE; s.pick = nullptr; s.reps = 0;
}
static inline int sheetLabelW(const Sheet& s) { return s.w * 36 / 100; }
#define SH_KEY 22
// text centred in a field; shortened with two dots when it is too wide
static void textFit(Gfx& g, const Font& f, int xMid, int y, const char* s, uint16_t c, int maxW) {
  if (textW(f, s) <= maxW) { g.text(f, xMid, y, s, c, AL_CENTER); return; }
  char b[32]; snprintf(b, sizeof(b), "%.28s", s);
  int n = (int)strlen(b);
  while (n > 1) { b[--n] = 0; b[n] = '.'; b[n + 1] = '.'; b[n + 2] = 0; if (textW(f, b) <= maxW) break; b[n] = 0; }
  g.text(f, xMid, y, b, c, AL_CENTER);
}
static inline int sheetMaxScroll(const Sheet& s) { int m = s.n * SH_ROW - s.h; return m > 0 ? m : 0; }
static void sheetDraw(Gfx& g, Sheet& s) {
  if (s.y >= g.cy + g.ch || s.y + s.h <= g.cy) return;
  g.fillRect(s.x, s.y, s.w, s.h, C_BG);
  int lw = sheetLabelW(s);
  char buf[28];
  // rows are clipped to the sheet by composing only the rows that intersect it
  Gfx c = g;
  int cy0 = imax(g.cy, s.y), cy1 = imin(g.cy + g.ch, s.y + s.h);
  if (cy1 <= cy0) return;
  c.buf = g.buf + (cy0 - g.cy) * g.cw; c.cy = (int16_t)cy0; c.ch = (int16_t)(cy1 - cy0);
  for (int i = 0; i < s.n; i++) {
    int ry = s.y + i * SH_ROW - s.scroll;
    if (ry + SH_ROW <= c.cy || ry >= c.cy + c.ch) continue;
    const Prop& p = s.props[i];
    bool sel = (s.row == i && s.mode != SM_SCROLL);
    if (p.type == PT_HEAD) {
      c.hline(s.x + 2, ry + SH_ROW - 6, s.w - 12, C_EDGE);
      c.text(FONT_S, s.x + 4, ry + 8, p.label, C_MINT);
      continue;
    }
    if (p.type == PT_ACTION) {
      uiKey(c, s.x + 2, ry + 2, s.w - 12, SH_ROW - 4, p.label, 0, sel && s.part == SP_BAR);
      continue;
    }
    c.text(FONT_S, s.x + 4, ry + 8, p.label, C_DIM);
    int v = s.get ? s.get(p.id) : 0;
    buf[0] = 0;
    if (s.text) s.text(p.id, v, buf, sizeof(buf));
    if (!buf[0]) {
      if (p.type == PT_TOGGLE) snprintf(buf, sizeof(buf), "%s", v ? "On" : "Off"); else snprintf(buf, sizeof(buf), "%d", v);
    }
    int bx = s.x + lw, bw = s.w - lw - 10;
    if (p.type == PT_INFO) { c.text(FONT_S, bx + 4, ry + 8, buf, C_TEXT); continue; }
    if (p.type == PT_TOGGLE) {
      uiKey(c, bx, ry + 3, bw, SH_ROW - 6, buf, v ? BF_ON : 0, sel);
      continue;
    }
    const int kw = SH_KEY;
    uiKey(c, bx, ry + 3, kw, SH_ROW - 6, "-", 0, sel && s.part == SP_MINUS);
    uiKey(c, bx + bw - kw, ry + 3, kw, SH_ROW - 6, "+", 0, sel && s.part == SP_PLUS);
    int vx = bx + kw + 2, vw = bw - 2 * kw - 4;
    c.roundRect(vx, ry + 3, vw, SH_ROW - 6, 4, C_KEY_LO);
    if (p.type == PT_INT && p.hi > p.lo) {
      int fw = (int)((long)(v - p.lo) * (vw - 4) / (p.hi - p.lo));
      if (fw > 0) c.roundRect(vx + 2, ry + 5, imin(fw, vw - 4), SH_ROW - 10, 3, (sel && s.part == SP_BAR) ? C_ACCENT : C_ACC_LO);
    }
    c.roundFrame(vx, ry + 3, vw, SH_ROW - 6, 4, C_EDGE);
    textFit(c, FONT_S, vx + vw / 2, ry + 8, buf, C_TEXT, vw - 6);
  }
  int ms = sheetMaxScroll(s);
  if (ms > 0) {                                   // scroll bar
    int bh = imax(16, s.h * s.h / (s.n * SH_ROW)), by = s.y + (int)((long)(s.h - bh) * s.scroll / ms);
    c.fillRect(s.x + s.w - 5, s.y, 3, s.h, C_PANEL);
    c.fillRect(s.x + s.w - 5, by, 3, bh, C_ACC_HI);
  }
}
static void sheetStep(Sheet& s, int row, int dir) {
  const Prop& p = s.props[row];
  if (!s.get || !s.set) return;
  int v = s.get(p.id), st = p.step ? p.step : 1, nv = v + dir * st;
  if (p.type == PT_ENUM) { if (nv > p.hi) nv = p.lo; if (nv < p.lo) nv = p.hi; }
  else nv = iclamp(nv, p.lo, p.hi);
  if (nv != v) s.set(p.id, nv);
}
// returns true when something changed and the sheet must be drawn again
static bool sheetTouch(Sheet& s, const TEvent& e) {
  int lw = sheetLabelW(s);
  int bx = s.x + lw, bw = s.w - lw - 10;
  const int kw = SH_KEY;
  if (e.type == TE_DOWN) {
    s.row = -1; s.mode = SM_NONE; s.part = SP_NONE;
    if (e.x < s.x || e.x >= s.x + s.w || e.y < s.y || e.y >= s.y + s.h) return false;
    int r = (e.y - s.y + s.scroll) / SH_ROW;
    s.sx = e.x; s.sy = e.y; s.s0 = s.scroll; s.mode = SM_PRESS; s.tRep = millis(); s.reps = 0;
    if (r < 0 || r >= s.n) { s.row = -1; return false; }
    const Prop& p = s.props[r];
    s.row = (int8_t)r;
    if (p.type == PT_HEAD || p.type == PT_INFO) s.part = SP_NONE;
    else if (p.type == PT_ACTION || p.type == PT_TOGGLE) s.part = (e.x >= (p.type == PT_ACTION ? s.x : bx)) ? SP_BAR : SP_NONE;
    else if (e.x >= bx && e.x < bx + kw) s.part = SP_MINUS;
    else if (e.x >= bx + bw - kw && e.x < bx + bw) s.part = SP_PLUS;
    else if (e.x >= bx + kw) s.part = SP_BAR;
    else s.part = SP_NONE;
    return true;
  }
  if (s.mode == SM_NONE) return false;
  if (e.type == TE_MOVE) {
    int dx = e.x - s.sx, dy = e.y - s.sy;
    if (s.mode == SM_PRESS) {
      if (abs(dy) > 9 && abs(dy) > abs(dx) && sheetMaxScroll(s) > 0) s.mode = SM_SCROLL;
      else if (abs(dx) > 6 && s.row >= 0 && s.part == SP_BAR && s.props[s.row].type == PT_INT) s.mode = SM_SLIDE;
      else if (abs(dx) > 14 || abs(dy) > 14) { if (s.part != SP_BAR || s.props[s.row < 0 ? 0 : s.row].type != PT_INT) { s.part = SP_NONE; return true; } }
    }
    if (s.mode == SM_SCROLL) { int ns = iclamp(s.s0 - dy, 0, sheetMaxScroll(s)); if (ns != s.scroll) { s.scroll = (int16_t)ns; return true; } return false; }
    if (s.mode == SM_SLIDE && s.row >= 0) {
      const Prop& p = s.props[s.row];
      int vx = bx + kw + 2, vw = bw - 2 * kw - 4;
      int v = p.lo + (int)((long)(iclamp(e.x - vx - 2, 0, vw - 4)) * (p.hi - p.lo) / (vw - 4));
      if (p.step > 1) v = p.lo + ((v - p.lo + p.step / 2) / p.step) * p.step;
      v = iclamp(v, p.lo, p.hi);
      if (s.get && s.set && v != s.get(p.id)) { s.set(p.id, v); return true; }
    }
    return false;
  }
  // TE_UP
  bool changed = (s.row >= 0);
  if (s.mode == SM_PRESS && s.row >= 0 && s.part != SP_NONE) {
    const Prop& p = s.props[s.row];
    if (p.type == PT_ACTION) { if (s.action) s.action(p.id); }
    else if (p.type == PT_TOGGLE) { if (s.get && s.set) s.set(p.id, s.get(p.id) ? 0 : 1); }
    else if (s.part == SP_MINUS) { if (!s.reps) sheetStep(s, s.row, -1); }
    else if (s.part == SP_PLUS) { if (!s.reps) sheetStep(s, s.row, 1); }
    else if (s.part == SP_BAR) {
      if (p.type == PT_ENUM) { if (s.pick && p.hi - p.lo >= 5) s.pick(p.id); else sheetStep(s, s.row, 1); }
      else if (p.type == PT_INT && s.get && s.set) {
        int vx = bx + kw + 2, vw = bw - 2 * kw - 4;
        int v = p.lo + (int)((long)(iclamp(e.x - vx - 2, 0, vw - 4)) * (p.hi - p.lo) / (vw - 4));
        if (p.step > 1) v = p.lo + ((v - p.lo + p.step / 2) / p.step) * p.step;
        s.set(p.id, iclamp(v, p.lo, p.hi));
      }
    }
  }
  s.row = -1; s.mode = SM_NONE; s.part = SP_NONE;
  return changed;
}
// press and hold on minus or plus repeats the step
static bool sheetTick(Sheet& s) {
  if (s.mode != SM_PRESS || s.row < 0 || (s.part != SP_MINUS && s.part != SP_PLUS)) return false;
  uint32_t now = millis();
  uint32_t wait = s.reps ? 90u : 450u;
  if ((uint32_t)(now - s.tRep) < wait) return false;
  s.tRep = now;
  if (s.reps < 255) s.reps++;
  int before = s.get ? s.get(s.props[s.row].id) : 0;
  sheetStep(s, s.row, s.part == SP_MINUS ? -1 : 1);
  if (s.reps > 12) sheetStep(s, s.row, s.part == SP_MINUS ? -1 : 1);
  return s.get && s.get(s.props[s.row].id) != before;
}

// ---------------------------------------------------------------- list picker
static const char* pkTitle;
static int pkCount, pkSel, pkScroll, pkS0, pkSy; static bool pkDrag; static int pkPress;
static void (*pkText)(int i, char* out, int cap);
static void (*pkDone)(int i);
#define PK_ROW 26
#define PK_TOP 28
static const Btn pkBtns[] = { { 244, 2, 72, 20, "Back", 1, BF_SMALL } };
static void pkDraw(Gfx& g) {
  g.fill(C_BG);
  char buf[36];
  for (int i = 0; i < pkCount; i++) {
    int y = PK_TOP + i * PK_ROW - pkScroll;
    if (y + PK_ROW <= imax(g.cy, 25) || y >= g.cy + g.ch) continue;
    buf[0] = 0; pkText(i, buf, sizeof(buf));
    uiKey(g, 6, y + 1, SCREEN_W - 20, PK_ROW - 2, buf, i == pkSel ? BF_ON : 0, pkPress == i);
  }
  int total = pkCount * PK_ROW, view = SCREEN_H - PK_TOP;
  if (total > view) {
    int bh = imax(16, view * view / total), by = PK_TOP + (int)((long)(view - bh) * pkScroll / (total - view));
    g.fillRect(SCREEN_W - 8, PK_TOP, 4, view, C_PANEL);
    g.fillRect(SCREEN_W - 8, by, 4, bh, C_ACC_HI);
  }
  uiTitle(g, pkTitle);
  uiBtns(g, pkBtns, 1);
}
static void pkTouch(const TEvent& e) {
  int maxS = imax(0, pkCount * PK_ROW - (SCREEN_H - PK_TOP));
  if (e.y < 25 && e.type == TE_DOWN) pkPress = -1;
  if (uiBtnTouch(pkBtns, 1, e) == 1) { pagePop(); return; }
  if (e.type == TE_DOWN) {
    pkDrag = false; pkSy = e.y; pkS0 = pkScroll;
    pkPress = (e.y >= PK_TOP) ? (e.y - PK_TOP + pkScroll) / PK_ROW : -1;
    if (pkPress >= pkCount) pkPress = -1;
    uiInvalidateAll();
  } else if (e.type == TE_MOVE) {
    if (!pkDrag && abs(e.y - pkSy) > 8) { pkDrag = true; pkPress = -1; }
    if (pkDrag) { int ns = iclamp(pkS0 - (e.y - pkSy), 0, maxS); if (ns != pkScroll) { pkScroll = ns; uiInvalidateAll(); } }
  } else {
    int p = pkPress; pkPress = -1;
    if (!pkDrag && p >= 0) { void (*done)(int) = pkDone; pagePop(); if (done) done(p); return; }
    uiInvalidateAll();
  }
}
static const Page PAGE_PICK = { nullptr, nullptr, pkDraw, pkTouch, nullptr, 0 };
static void pickOpen(const char* title, int count, int selected, void (*textFn)(int, char*, int), void (*done)(int)) {
  pkTitle = title; pkCount = count; pkSel = selected; pkText = textFn; pkDone = done; pkPress = -1; pkDrag = false;
  int maxS = imax(0, count * PK_ROW - (SCREEN_H - PK_TOP));
  pkScroll = iclamp(selected * PK_ROW - 3 * PK_ROW, 0, maxS);
  pagePush(&PAGE_PICK);
}

// ---------------------------------------------------------------- stylus keyboard
static char kbText[66]; static int kbMax; static const char* kbTitle;
static void (*kbDone)(bool ok, const char* text);
static uint8_t kbLayer;          // 0 lower, 1 upper, 2 symbols
static int kbPress;
static bool kbSecret;
static const char* const KB_ROWS[3][4] = {
  { "1234567890", "qwertyuiop", "asdfghjkl'", "zxcvbnm,.-" },
  { "1234567890", "QWERTYUIOP", "ASDFGHJKL\"", "ZXCVBNM;:_" },
  { "1234567890", "!@#$%^&*()", "+=/\\<>[]{}", "?~`|'\"-_.," },
};
enum { KB_SHIFT = 100, KB_SYM, KB_SPACE, KB_DEL, KB_CANCEL, KB_OK };
static const Btn kbCtl[] = {
  { 2, 198, 44, 38, "Shift", KB_SHIFT, BF_SMALL }, { 48, 198, 40, 38, "#+=", KB_SYM, BF_SMALL }, { 90, 198, 72, 38, "Space", KB_SPACE, BF_SMALL },
  { 164, 198, 40, 38, "Del", KB_DEL, BF_SMALL }, { 206, 198, 56, 38, "Cancel", KB_CANCEL, BF_SMALL }, { 264, 198, 54, 38, "OK", KB_OK, BF_ACCENT },
};
static int kbKeyAt(int x, int y) {
  if (y < 42 || y >= 42 + 4 * 39) return uiBtnAt(kbCtl, 6, x, y);
  int r = (y - 42) / 39, c = x / 32;
  return (c >= 0 && c < 10) ? r * 10 + c : -1;
}
static void kbDraw(Gfx& g) {
  g.fill(C_BG);
  g.text(FONT_S, 6, 2, kbTitle, C_DIM);
  g.roundRect(4, 15, SCREEN_W - 8, 24, 4, C_KEY_LO);
  g.roundFrame(4, 15, SCREEN_W - 8, 24, 4, C_ACC_HI);
  char shown[66];
  int n = (int)strlen(kbText);
  if (kbSecret) { for (int i = 0; i < n; i++) shown[i] = (i == n - 1) ? kbText[i] : '*'; shown[n] = 0; } else snprintf(shown, sizeof(shown), "%s", kbText);
  const char* p = shown;
  while (textW(FONT_M, p) > SCREEN_W - 28 && *p) p++;
  int ex = g.text(FONT_M, 10, 20, p, C_TEXT);
  if ((millis() / 500) & 1) g.fillRect(ex + 1, 19, 2, 16, C_MINT);
  char one[2] = { 0, 0 };
  for (int r = 0; r < 4; r++)
    for (int c = 0; c < 10; c++) {
      one[0] = KB_ROWS[kbLayer][r][c];
      uiKey(g, c * 32 + 1, 42 + r * 39, 30, 37, one, 0, kbPress == r * 10 + c);
    }
  for (int i = 0; i < 6; i++) {
    uint8_t f = kbCtl[i].flags;
    if ((kbCtl[i].id == KB_SHIFT && kbLayer == 1) || (kbCtl[i].id == KB_SYM && kbLayer == 2)) f |= BF_ON;
    uiKey(g, kbCtl[i].x, kbCtl[i].y, kbCtl[i].w, kbCtl[i].h, kbCtl[i].label, f, kbPress == kbCtl[i].id);
  }
}
static uint32_t kbBlink = 0;
static void kbTick(uint32_t) { if ((uint32_t)(millis() - kbBlink) >= 500) { kbBlink = millis(); uiInvalidate(4, 15, SCREEN_W - 8, 24); } }
static void kbTouch(const TEvent& e) {
  int k = kbKeyAt(e.x, e.y);
  if (e.type == TE_DOWN) { kbPress = k; uiInvalidateAll(); return; }
  if (e.type == TE_MOVE) { if (k != kbPress && kbPress != -1) { kbPress = -1; uiInvalidateAll(); } return; }
  int was = kbPress; kbPress = -1;
  uiInvalidateAll();
  if (was < 0 || was != k) return;
  int n = (int)strlen(kbText);
  if (k < 40) {
    if (n < kbMax) { kbText[n] = KB_ROWS[kbLayer][k / 10][k % 10]; kbText[n + 1] = 0; }
    if (kbLayer == 1) kbLayer = 0;
  } else if (k == KB_SHIFT) kbLayer = kbLayer == 1 ? 0 : 1;
  else if (k == KB_SYM) kbLayer = kbLayer == 2 ? 0 : 2;
  else if (k == KB_SPACE) { if (n < kbMax && n > 0) { kbText[n] = ' '; kbText[n + 1] = 0; } }
  else if (k == KB_DEL) { if (n > 0) kbText[n - 1] = 0; }
  else if (k == KB_CANCEL) { void (*d)(bool, const char*) = kbDone; pagePop(); if (d) d(false, kbText); }
  else if (k == KB_OK) {
    while (n > 0 && kbText[n - 1] == ' ') kbText[--n] = 0;
    void (*d)(bool, const char*) = kbDone; pagePop(); if (d) d(true, kbText);
  }
}
static const Page PAGE_KB = { nullptr, kbTick, kbDraw, kbTouch, nullptr, 0 };
static void kbOpen(const char* title, const char* initial, int maxLen, void (*done)(bool, const char*), bool secret = false) {
  kbTitle = title; kbMax = imin(maxLen, 64); kbDone = done; kbLayer = 0; kbPress = -1; kbSecret = secret;
  snprintf(kbText, sizeof(kbText), "%s", initial ? initial : "");
  kbText[kbMax] = 0;
  pagePush(&PAGE_KB);
}

// ---------------------------------------------------------------- confirmation
static char cfLine1[44], cfLine2[44]; static const char* cfYes;
static void (*cfDone)();
static const Btn cfBtnsT[] = { { 40, 150, 110, 40, "Cancel", 1, 0 }, { 170, 150, 110, 40, "Yes", 2, BF_WARN } };
static void cfDraw(Gfx& g) {
  g.fill(C_BG);
  uiPanel(g, 20, 40, 280, 164);
  g.text(FONT_M, 160, 62, cfLine1, C_TEXT, AL_CENTER);
  g.text(FONT_S, 160, 92, cfLine2, C_DIM, AL_CENTER);
  uiKey(g, cfBtnsT[0].x, cfBtnsT[0].y, cfBtnsT[0].w, cfBtnsT[0].h, "Cancel", 0, uiPressed == 1);
  uiKey(g, cfBtnsT[1].x, cfBtnsT[1].y, cfBtnsT[1].w, cfBtnsT[1].h, cfYes, BF_WARN, uiPressed == 2);
}
static void cfTouch(const TEvent& e) {
  int id = uiBtnTouch(cfBtnsT, 2, e);
  if (id == 1) pagePop();
  else if (id == 2) { void (*d)() = cfDone; pagePop(); if (d) d(); }
}
static const Page PAGE_CONFIRM = { nullptr, nullptr, cfDraw, cfTouch, nullptr, 0 };
static void confirmOpen(const char* l1, const char* l2, const char* yes, void (*done)()) {
  snprintf(cfLine1, sizeof(cfLine1), "%s", l1); snprintf(cfLine2, sizeof(cfLine2), "%s", l2 ? l2 : "");
  cfYes = yes; cfDone = done;
  pagePush(&PAGE_CONFIRM);
}
