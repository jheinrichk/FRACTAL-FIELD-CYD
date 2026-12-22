// drawing.h - stylus strokes as data: the scratchpad drawing, the simplified copy that travels inside a
// fractalized composition, and the distance field the pattern code samples (fractal.h, family "Drawing").
#pragma once
#include "render.h"

struct StrokeHdr { uint16_t start, count; uint16_t color; uint8_t width; uint8_t tool; };   // tool 0 pen, 1 eraser
struct DrawSet {
  uint16_t* x; uint8_t* y; StrokeHdr* st;
  uint16_t nPts, nStrokes;        // in use
  uint16_t redoStrokes;           // strokes that Undo removed and Redo can bring back
  uint16_t capPts, capStrokes;
};
#define SRC_MAX_STROKES 64
static uint16_t srcX[SRC_MAX_PTS]; static uint8_t srcY[SRC_MAX_PTS]; static StrokeHdr srcSt[SRC_MAX_STROKES];
static DrawSet drawSrc = { srcX, srcY, srcSt, 0, 0, 0, SRC_MAX_PTS, SRC_MAX_STROKES };   // source of the current composition
static DrawSet drawPad = { nullptr, nullptr, nullptr, 0, 0, 0, 0, 0 };                    // the scratchpad
static uint16_t drawPadId = 0;     // gallery id of the drawing on the scratchpad, 0 = not saved yet
static uint8_t  drawPadVol = 0;
static char     drawPadName[24] = "";
static uint16_t srcRefId = 0;      // drawing the current composition was made from

static bool drawPadBegin() {
  if (drawPad.x) return true;
  drawPad.x = (uint16_t*)malloc(sizeof(uint16_t) * DRAW_MAX_PTS);
  drawPad.y = (uint8_t*)malloc(DRAW_MAX_PTS);
  drawPad.st = (StrokeHdr*)malloc(sizeof(StrokeHdr) * DRAW_MAX_STROKES);
  if (!drawPad.x || !drawPad.y || !drawPad.st) {
    free(drawPad.x); free(drawPad.y); free(drawPad.st);
    drawPad.x = nullptr; drawPad.y = nullptr; drawPad.st = nullptr;
    return false;
  }
  drawPad.nPts = drawPad.nStrokes = drawPad.redoStrokes = 0;
  drawPad.capPts = DRAW_MAX_PTS; drawPad.capStrokes = DRAW_MAX_STROKES;
  return true;
}
static void drawClear(DrawSet& d) { d.nPts = d.nStrokes = d.redoStrokes = 0; }

// copy a drawing into the small source set, thinning the points evenly so it fits
static void drawSimplify(const DrawSet& from, DrawSet& to) {
  drawClear(to);
  int pens = 0, total = 0;
  for (int i = 0; i < from.nStrokes; i++) { pens++; total += from.st[i].count; }
  if (!pens) return;
  int skipStrokes = pens > to.capStrokes ? pens - to.capStrokes : 0;
  int keepEvery = 1;
  while (total / keepEvery + 2 * pens > to.capPts) keepEvery++;
  for (int i = skipStrokes; i < from.nStrokes && to.nStrokes < to.capStrokes; i++) {
    const StrokeHdr& s = from.st[i];
    if (!s.count) continue;
    StrokeHdr o = s;
    o.start = to.nPts; o.count = 0;
    for (int k = 0; k < s.count; k++) {
      if (!(k % keepEvery == 0 || k == s.count - 1)) continue;
      if (to.nPts >= to.capPts) break;
      to.x[to.nPts] = from.x[s.start + k]; to.y[to.nPts] = from.y[s.start + k];
      to.nPts++; o.count++;
    }
    if (o.count) to.st[to.nStrokes++] = o;
  }
}

static void drawStrokes(Gfx& g, const DrawSet& d, uint16_t bg) {
  for (int i = 0; i < d.nStrokes; i++) {
    const StrokeHdr& s = d.st[i];
    float r = (float)s.width * 0.5f + 0.2f;
    uint16_t c = s.tool ? bg : s.color;
    if (s.count == 1) { g.disc((float)d.x[s.start], (float)d.y[s.start], r + 0.3f, c); continue; }
    for (int k = 1; k < s.count; k++) {
      int a = s.start + k - 1, b = s.start + k;
      int lo = d.y[a] < d.y[b] ? d.y[a] : d.y[b], hi = d.y[a] < d.y[b] ? d.y[b] : d.y[a];
      if (hi + s.width + 2 < g.cy || lo - s.width - 2 >= g.cy + g.ch) continue;
      g.capsule((float)d.x[a], (float)d.y[a], (float)d.x[b], (float)d.y[b], r, c);
    }
  }
}

// Build the distance field of a drawing. The geometry task must be halted by the caller.
static bool dfBuild(const DrawSet& d) {
  if (!dfBuf) dfBuf = (uint8_t*)malloc(DF_W * DF_H);
  if (!dfBuf) return false;
  memset(dfBuf, 255, DF_W * DF_H);
  const float kx = (float)(DF_W - 1) / (float)(SCREEN_W - 1), ky = (float)(DF_H - 1) / (float)(SCREEN_H - 1);
  for (int i = 0; i < d.nStrokes; i++) {
    const StrokeHdr& s = d.st[i];
    float r = (float)s.width * 0.5f * kx + 0.35f;
    uint8_t val = s.tool ? 255 : 0;
    for (int k = 0; k < s.count; k++) {
      int a = s.start + (k ? k - 1 : 0), b = s.start + k;
      float ax = (float)d.x[a] * kx, ay = (float)d.y[a] * ky, bx = (float)d.x[b] * kx, by = (float)d.y[b] * ky;
      int x0 = imax(0, (int)((ax < bx ? ax : bx) - r - 1)), x1 = imin(DF_W - 1, (int)((ax > bx ? ax : bx) + r + 1));
      int y0 = imax(0, (int)((ay < by ? ay : by) - r - 1)), y1 = imin(DF_H - 1, (int)((ay > by ? ay : by) + r + 1));
      float vx = bx - ax, vy = by - ay, l2 = vx * vx + vy * vy, inv = l2 > 1e-6f ? 1.0f / l2 : 0.0f;
      for (int yy = y0; yy <= y1; yy++)
        for (int xx = x0; xx <= x1; xx++) {
          float px = (float)xx - ax, py = (float)yy - ay;
          float t = fclampf((px * vx + py * vy) * inv, 0.0f, 1.0f);
          float dx = px - vx * t, dy = py - vy * t;
          if (dx * dx + dy * dy <= r * r) dfBuf[yy * DF_W + xx] = val;
        }
    }
  }
  // chamfer distance transform: 3 per straight step, 4 per diagonal step
  for (int y = 0; y < DF_H; y++)
    for (int x = 0; x < DF_W; x++) {
      int v = dfBuf[y * DF_W + x];
      if (x > 0) v = imin(v, dfBuf[y * DF_W + x - 1] + 3);
      if (y > 0) {
        v = imin(v, dfBuf[(y - 1) * DF_W + x] + 3);
        if (x > 0) v = imin(v, dfBuf[(y - 1) * DF_W + x - 1] + 4);
        if (x < DF_W - 1) v = imin(v, dfBuf[(y - 1) * DF_W + x + 1] + 4);
      }
      dfBuf[y * DF_W + x] = (uint8_t)v;
    }
  for (int y = DF_H - 1; y >= 0; y--)
    for (int x = DF_W - 1; x >= 0; x--) {
      int v = dfBuf[y * DF_W + x];
      if (x < DF_W - 1) v = imin(v, dfBuf[y * DF_W + x + 1] + 3);
      if (y < DF_H - 1) {
        v = imin(v, dfBuf[(y + 1) * DF_W + x] + 3);
        if (x < DF_W - 1) v = imin(v, dfBuf[(y + 1) * DF_W + x + 1] + 4);
        if (x > 0) v = imin(v, dfBuf[(y + 1) * DF_W + x - 1] + 4);
      }
      dfBuf[y * DF_W + x] = (uint8_t)v;
    }
  growPx = d.x; growPy = d.y; growN = d.nPts;
  dfVersion = (uint16_t)(dfVersion + 1);
  return true;
}
// a spare copy of the embedded drawing, so a preview or a cancelled Fractalize can put it back
static uint8_t* srcBak = nullptr; static uint16_t srcBakPts = 0, srcBakStrokes = 0, srcBakRef = 0;
static void srcBackupDrop() { if (srcBak) { free(srcBak); srcBak = nullptr; } }
static void srcBackupTake() {
  srcBackupDrop();
  if (!drawSrc.nStrokes) { srcBakPts = srcBakStrokes = 0; srcBakRef = srcRefId; return; }
  size_t n = (size_t)drawSrc.nPts * 3 + (size_t)drawSrc.nStrokes * sizeof(StrokeHdr);
  srcBak = (uint8_t*)malloc(n);
  if (!srcBak) { srcBakPts = srcBakStrokes = 0; return; }
  memcpy(srcBak, drawSrc.x, (size_t)drawSrc.nPts * 2);
  memcpy(srcBak + (size_t)drawSrc.nPts * 2, drawSrc.y, drawSrc.nPts);
  memcpy(srcBak + (size_t)drawSrc.nPts * 3, drawSrc.st, (size_t)drawSrc.nStrokes * sizeof(StrokeHdr));
  srcBakPts = drawSrc.nPts; srcBakStrokes = drawSrc.nStrokes; srcBakRef = srcRefId;
}
static void srcBackupRestore() {             // the geometry task must be halted by the caller
  drawClear(drawSrc);
  if (srcBak && srcBakStrokes) {
    memcpy(drawSrc.x, srcBak, (size_t)srcBakPts * 2);
    memcpy(drawSrc.y, srcBak + (size_t)srcBakPts * 2, srcBakPts);
    memcpy(drawSrc.st, srcBak + (size_t)srcBakPts * 3, (size_t)srcBakStrokes * sizeof(StrokeHdr));
    drawSrc.nPts = srcBakPts; drawSrc.nStrokes = srcBakStrokes;
  }
  srcRefId = srcBakRef;
  srcBackupDrop();
  dfBuild(drawSrc);
}
