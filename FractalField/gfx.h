// gfx.h - the sketch's own drawing code.
//
// Nothing is drawn straight onto the display. A screen region is composed in strips of rows in a small
// RGB565 buffer and each finished strip is sent to the panel in one piece (halPush). The artwork, the
// Quick Controls, the clock face and the game sprites are all composed this way, so nothing flickers and
// overlays never disturb the fractal underneath. Text is anti-aliased (fonts.h).
#pragma once
#include "fmath.h"
#include "fonts.h"

#define RGB565(r, g, b) ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))

// ---- instrument colours: dark slate, bevelled keys, teal accents ----------------------------
static const uint16_t C_BLACK  = 0x0000;
static const uint16_t C_WHITE  = 0xFFFF;
static const uint16_t C_BG     = RGB565(0x0C, 0x14, 0x1C);
static const uint16_t C_PANEL  = RGB565(0x14, 0x22, 0x2E);
static const uint16_t C_EDGE   = RGB565(0x2C, 0x44, 0x54);
static const uint16_t C_KEY    = RGB565(0x24, 0x40, 0x50);
static const uint16_t C_KEY_HI = RGB565(0x44, 0x68, 0x7C);
static const uint16_t C_KEY_LO = RGB565(0x10, 0x20, 0x2A);
static const uint16_t C_KEY_DN = RGB565(0x18, 0x2C, 0x38);
static const uint16_t C_ACCENT = RGB565(0x00, 0x86, 0x88);
static const uint16_t C_ACC_HI = RGB565(0x38, 0xC8, 0xC0);
static const uint16_t C_ACC_LO = RGB565(0x00, 0x4C, 0x50);
static const uint16_t C_MINT   = RGB565(0x80, 0xF4, 0xDC);
static const uint16_t C_TEXT   = RGB565(0xEE, 0xF4, 0xF6);
static const uint16_t C_DIM    = RGB565(0x90, 0xA6, 0xB2);
static const uint16_t C_FAINT  = RGB565(0x50, 0x66, 0x74);
static const uint16_t C_WARN   = RGB565(0xFF, 0xB4, 0x30);
static const uint16_t C_BAD    = RGB565(0xFF, 0x58, 0x58);
static const uint16_t C_GOOD   = RGB565(0x60, 0xE8, 0x80);

// blend two RGB565 colours, a = 0 (all bg) .. 32 (all fg)
static inline uint16_t blend565(uint16_t bg, uint16_t fg, uint32_t a) {
  uint32_t b = bg, f = fg;
  b = (b | (b << 16)) & 0x07E0F81Fu;
  f = (f | (f << 16)) & 0x07E0F81Fu;
  b += ((f - b) * a) >> 5;
  b &= 0x07E0F81Fu;
  return (uint16_t)(b | (b >> 16));
}
static inline uint16_t rgbTo565(uint8_t r, uint8_t g, uint8_t b) { return RGB565(r, g, b); }
static inline uint16_t dim565(uint16_t c, int level) {          // level 1 = half, 2 = quarter
  return level >= 2 ? (uint16_t)((c >> 2) & 0x39E7) : (uint16_t)((c >> 1) & 0x7BEF);
}

enum { AL_LEFT = 0, AL_CENTER = 1, AL_RIGHT = 2 };

static const Glyph* fontGlyph(const Font& f, char ch) {
  if (f.count == 95) {
    if (ch < 32 || ch > 126) ch = '?';
    return &f.glyphs[ch - 32];
  }
  const char* p = strchr(f.chars, ch);
  return (p && ch) ? &f.glyphs[p - f.chars] : nullptr;
}
static int textW(const Font& f, const char* s) {
  int w = 0;
  for (; *s; s++) { const Glyph* g = fontGlyph(f, *s); if (g) w += g->adv; }
  return w;
}

// A strip: the part of the screen being composed right now. Every primitive clips to it.
struct Gfx {
  uint16_t* buf;
  int16_t cx, cy, cw, ch;

  inline uint16_t* row(int y) { return buf + (y - cy) * cw - cx; }      // row(y)[x] for cx <= x < cx+cw
  inline bool rowIn(int y) const { return y >= cy && y < cy + ch; }

  void fill(uint16_t c) { int n = cw * ch; for (int i = 0; i < n; i++) buf[i] = c; }

  inline void px(int x, int y, uint16_t c) {
    if (x >= cx && x < cx + cw && y >= cy && y < cy + ch) row(y)[x] = c;
  }
  inline void pxA(int x, int y, uint16_t c, uint32_t a) {
    if (x >= cx && x < cx + cw && y >= cy && y < cy + ch) { uint16_t* p = row(y) + x; *p = blend565(*p, c, a); }
  }
  // clip a rectangle to the strip; false when nothing is left
  inline bool clip(int& x, int& y, int& w, int& h) const {
    if (x < cx) { w -= cx - x; x = cx; }
    if (y < cy) { h -= cy - y; y = cy; }
    if (x + w > cx + cw) w = cx + cw - x;
    if (y + h > cy + ch) h = cy + ch - y;
    return w > 0 && h > 0;
  }
  void fillRect(int x, int y, int w, int h, uint16_t c) {
    if (!clip(x, y, w, h)) return;
    for (int j = y; j < y + h; j++) { uint16_t* p = row(j) + x; for (int i = 0; i < w; i++) p[i] = c; }
  }
  void blendRect(int x, int y, int w, int h, uint16_t c, uint32_t a) {
    if (!clip(x, y, w, h)) return;
    for (int j = y; j < y + h; j++) { uint16_t* p = row(j) + x; for (int i = 0; i < w; i++) p[i] = blend565(p[i], c, a); }
  }
  void dimRect(int x, int y, int w, int h, int level) {
    if (!clip(x, y, w, h)) return;
    for (int j = y; j < y + h; j++) { uint16_t* p = row(j) + x; for (int i = 0; i < w; i++) p[i] = dim565(p[i], level); }
  }
  void hline(int x, int y, int w, uint16_t c) { fillRect(x, y, w, 1, c); }
  void vline(int x, int y, int h, uint16_t c) { fillRect(x, y, 1, h, c); }
  void rect(int x, int y, int w, int h, uint16_t c) {
    hline(x, y, w, c); hline(x, y + h - 1, w, c); vline(x, y, h, c); vline(x + w - 1, y, h, c);
  }
  // corner inset of a rounded rectangle of radius r at row j (0 = top row of the corner)
  static inline int cornerInset(int r, int j) {
    if (j >= r) return 0;
    float d = (float)(r - j) - 0.5f;
    float s = (float)r * (float)r - d * d;
    return r - (int)(fSqrt(s > 0 ? s : 0) + 0.5f);
  }
  void roundRect(int x, int y, int w, int h, int r, uint16_t c) {
    if (r * 2 > h) r = h / 2;
    if (r * 2 > w) r = w / 2;
    int y0 = imax(y, cy), y1 = imin(y + h, cy + ch);
    for (int j = y0; j < y1; j++) {
      int k = j - y, in = 0;
      if (k < r) in = cornerInset(r, k); else if (k >= h - r) in = cornerInset(r, h - 1 - k);
      int xa = imax(x + in, cx), xb = imin(x + w - in, cx + cw);
      uint16_t* p = row(j);
      for (int i = xa; i < xb; i++) p[i] = c;
    }
  }
  void roundFrame(int x, int y, int w, int h, int r, uint16_t c) {
    if (r * 2 > h) r = h / 2;
    if (r * 2 > w) r = w / 2;
    int y0 = imax(y, cy), y1 = imin(y + h, cy + ch);
    for (int j = y0; j < y1; j++) {
      int k = j - y, in = 0, inN = 0;
      if (k < r) { in = cornerInset(r, k); inN = k > 0 ? cornerInset(r, k - 1) : w / 2; }
      else if (k >= h - r) { in = cornerInset(r, h - 1 - k); inN = k < h - 1 ? cornerInset(r, h - 2 - k) : w / 2; }
      if (k == 0 || k == h - 1) { for (int i = x + in; i < x + w - in; i++) px(i, j, c); continue; }
      int span = imax(1, inN - in);
      for (int i = 0; i < span; i++) { px(x + in + i, j, c); px(x + w - 1 - in - i, j, c); }
    }
  }
  // a bevelled key: face colour with a light top edge and a dark bottom edge
  void key(int x, int y, int w, int h, uint16_t face, uint16_t hi, uint16_t lo, int r = 5) {
    roundRect(x, y, w, h, r, lo);
    roundRect(x, y, w, h - 1, r, hi);
    roundRect(x, y + 1, w, h - 2, r, face);
  }
  // filled circle with a soft edge
  void disc(float mx, float my, float r, uint16_t c) {
    int y0 = imax((int)(my - r - 1), cy), y1 = imin((int)(my + r + 2), cy + ch);
    int x0 = imax((int)(mx - r - 1), cx), x1 = imin((int)(mx + r + 2), cx + cw);
    for (int j = y0; j < y1; j++) {
      uint16_t* p = row(j);
      float dy = (float)j - my;
      for (int i = x0; i < x1; i++) {
        float dx = (float)i - mx, d2 = dx * dx + dy * dy;
        if (d2 <= (r - 0.5f) * (r - 0.5f)) p[i] = c;
        else if (d2 < (r + 0.5f) * (r + 0.5f)) { float a = r + 0.5f - fSqrt(d2); p[i] = blend565(p[i], c, (uint32_t)(a * 32.0f)); }
      }
    }
  }
  void discA(float mx, float my, float r, uint16_t c, uint32_t alpha) {
    int y0 = imax((int)(my - r - 1), cy), y1 = imin((int)(my + r + 2), cy + ch);
    int x0 = imax((int)(mx - r - 1), cx), x1 = imin((int)(mx + r + 2), cx + cw);
    for (int j = y0; j < y1; j++) {
      uint16_t* p = row(j);
      float dy = (float)j - my;
      for (int i = x0; i < x1; i++) {
        float dx = (float)i - mx, d2 = dx * dx + dy * dy;
        if (d2 <= r * r) p[i] = blend565(p[i], c, alpha);
      }
    }
  }
  // ring (circle outline) of the given thickness; sweep < 1 draws only part of it, clockwise from 12 o'clock
  void ring(float mx, float my, float r, float thick, uint16_t c, float sweep = 1.0f) {
    float ro = r + thick * 0.5f, ri = r - thick * 0.5f;
    int y0 = imax((int)(my - ro - 1), cy), y1 = imin((int)(my + ro + 2), cy + ch);
    int x0 = imax((int)(mx - ro - 1), cx), x1 = imin((int)(mx + ro + 2), cx + cw);
    for (int j = y0; j < y1; j++) {
      uint16_t* p = row(j);
      float dy = (float)j - my;
      for (int i = x0; i < x1; i++) {
        float dx = (float)i - mx, d2 = dx * dx + dy * dy;
        if (d2 > (ro + 0.5f) * (ro + 0.5f) || d2 < (ri - 0.5f) * (ri - 0.5f)) continue;
        if (sweep < 1.0f) {
          float a = fAtan2(dx, -dy);                 // 0 at 12 o'clock, clockwise positive
          if (a < 0) a += FF_TAU;
          if (a > sweep * FF_TAU) continue;
        }
        float d = fSqrt(d2);
        float a = (d > r) ? (ro + 0.5f - d) : (d - ri + 0.5f);
        if (a >= 1.0f) p[i] = c; else if (a > 0) p[i] = blend565(p[i], c, (uint32_t)(a * 32.0f));
      }
    }
  }
  // line with round ends, r = half thickness (0.6 gives a fine anti-aliased line)
  void capsule(float ax, float ay, float bx, float by, float r, uint16_t c) {
    float lox = ax < bx ? ax : bx, hix = ax < bx ? bx : ax, loy = ay < by ? ay : by, hiy = ay < by ? by : ay;
    int y0 = imax((int)(loy - r - 1), cy), y1 = imin((int)(hiy + r + 2), cy + ch);
    int x0 = imax((int)(lox - r - 1), cx), x1 = imin((int)(hix + r + 2), cx + cw);
    if (y0 >= y1 || x0 >= x1) return;
    float vx = bx - ax, vy = by - ay, l2 = vx * vx + vy * vy, inv = l2 > 1e-6f ? 1.0f / l2 : 0.0f;
    float rin = (r - 0.5f), rout = (r + 0.5f);
    float rin2 = rin > 0 ? rin * rin : -1.0f, rout2 = rout * rout;
    for (int j = y0; j < y1; j++) {
      uint16_t* p = row(j);
      float py = (float)j - ay;
      for (int i = x0; i < x1; i++) {
        float pxx = (float)i - ax;
        float t = (pxx * vx + py * vy) * inv;
        t = t < 0 ? 0 : (t > 1 ? 1 : t);
        float dx = pxx - vx * t, dy = py - vy * t, d2 = dx * dx + dy * dy;
        if (d2 >= rout2) continue;
        if (d2 <= rin2) p[i] = c;
        else { float a = rout - fSqrt(d2); if (a > 1) a = 1; p[i] = blend565(p[i], c, (uint32_t)(a * 32.0f)); }
      }
    }
  }
  // text: y is the top of the line. Returns the x position after the last character.
  int text(const Font& f, int x, int y, const char* s, uint16_t c, int align = AL_LEFT) {
    if (align == AL_CENTER) x -= textW(f, s) / 2; else if (align == AL_RIGHT) x -= textW(f, s);
    if (y >= cy + ch || y + f.height + 2 <= cy) {            // whole line outside the strip
      return x + textW(f, s);
    }
    for (; *s; s++) {
      const Glyph* g = fontGlyph(f, *s);
      if (!g) continue;
      if (g->w && x + g->dx < cx + cw && x + g->dx + g->w > cx) {
        const uint8_t* d = f.data + g->ofs;
        int stride = (g->w + 1) >> 1;
        int gy0 = y + g->dy;
        for (int j = 0; j < g->h; j++) {
          int yy = gy0 + j;
          if (yy < cy || yy >= cy + ch) continue;
          const uint8_t* src = d + j * stride;
          uint16_t* p = row(yy);
          for (int i = 0; i < g->w; i++) {
            int xx = x + g->dx + i;
            if (xx < cx || xx >= cx + cw) continue;
            uint8_t a = (i & 1) ? (src[i >> 1] & 15) : (src[i >> 1] >> 4);
            if (a == 0) continue;
            if (a == 15) p[xx] = c; else p[xx] = blend565(p[xx], c, (uint32_t)a * 2u);
          }
        }
      }
      x += g->adv;
    }
    return x;
  }
  // text with a dark contour so it stays readable on any artwork
  void textOutline(const Font& f, int x, int y, const char* s, uint16_t c, uint16_t oc, int align = AL_LEFT) {
    if (align == AL_CENTER) x -= textW(f, s) / 2; else if (align == AL_RIGHT) x -= textW(f, s);
    static const int8_t O[8][2] = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 }, { -1, -1 }, { 1, -1 }, { -1, 1 }, { 1, 1 } };
    for (int k = 0; k < 8; k++) text(f, x + O[k][0], y + O[k][1], s, oc);
    text(f, x, y, s, c);
  }
  // RGB565 picture, drawn enlarged by whole factors (thumbnails)
  void image(int x, int y, int w, int h, const uint16_t* data, int scale = 1) {
    int y0 = imax(y, cy), y1 = imin(y + h * scale, cy + ch);
    int x0 = imax(x, cx), x1 = imin(x + w * scale, cx + cw);
    for (int j = y0; j < y1; j++) {
      const uint16_t* s = data + ((j - y) / scale) * w;
      uint16_t* p = row(j);
      for (int i = x0; i < x1; i++) p[i] = s[(i - x) / scale];
    }
  }
};

// ---- presenting a region ---------------------------------------------------------------------
static uint16_t gfxBuf[SCREEN_W * STRIP_H];
typedef void (*GfxDrawFn)(Gfx& g);
static void (*gfxStripHook)() = nullptr;      // called between strips (touch sampling)
static bool gfxSwapRB = false;                // Settings "Swap red and blue": for a panel wired for the other colour order
static void halPush(int x, int y, int w, int h, const uint16_t* px);

static void gfxPresent(int x, int y, int w, int h, GfxDrawFn fn) {
  if (x < 0) { w += x; x = 0; }
  if (y < 0) { h += y; y = 0; }
  if (x + w > SCREEN_W) w = SCREEN_W - x;
  if (y + h > SCREEN_H) h = SCREEN_H - y;
  if (w <= 0 || h <= 0) return;
  Gfx g;
  g.buf = gfxBuf; g.cx = (int16_t)x; g.cw = (int16_t)w;
  int rows = (SCREEN_W * STRIP_H) / w;
  if (rows > 48) rows = 48;
  for (int sy = y; sy < y + h; sy += rows) {
    g.cy = (int16_t)sy; g.ch = (int16_t)imin(rows, y + h - sy);
    fn(g);
    if (gfxSwapRB) {
      const int n = w * g.ch;
      for (int i = 0; i < n; i++) { const uint16_t c = gfxBuf[i]; gfxBuf[i] = (uint16_t)((c << 11) | (c & 0x07E0u) | (c >> 11)); }
    }
    halPush(x, sy, w, g.ch, gfxBuf);
    if (gfxStripHook) gfxStripHook();
  }
}
static inline void gfxPresentAll(GfxDrawFn fn) { gfxPresent(0, 0, SCREEN_W, SCREEN_H, fn); }
