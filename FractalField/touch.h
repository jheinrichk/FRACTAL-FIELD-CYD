// touch.h - stylus input: calibration, filtering of the resistive panel and a small event queue.
#pragma once
#include "gfx.h"

// screen = A * raw + B, stored for the normal (not flipped) orientation
struct Cal { float ax, bx, cx, ay, by, cy; uint8_t valid; uint8_t pad[3]; };
static Cal cal;

enum { TE_DOWN, TE_MOVE, TE_UP };
struct TEvent { uint8_t type; int16_t x, y; };

struct TouchState {
  bool     down;
  int16_t  x, y;          // current position
  int16_t  sx, sy;        // where the stroke started
  uint32_t t0;            // when it started
  int16_t  maxDist;       // farthest distance from the start so far
  bool     dragging;      // moved more than DRAG_START_PX
};
static TouchState touch;

static TEvent tq[32];
static uint8_t tqHead = 0, tqTail = 0;
static bool tPend = false; static int16_t tPendX, tPendY;
static uint8_t tMiss = 0;
static uint32_t tLastSample = 0;
static float tFx, tFy;                 // smoothed position
static uint8_t cfgDragSmooth = 30;     // Settings: drag smoothing 0..90
static bool touchRawMode = false;      // calibration page reads the chip itself

static void calDefault() {             // typical CYD values, used until the touch setup has been done
  cal.ax = 320.0f / 3500.0f; cal.bx = 0; cal.cx = -200.0f * 320.0f / 3500.0f;
  cal.ay = 0; cal.by = 240.0f / 3560.0f; cal.cy = -240.0f * 240.0f / 3560.0f;
  cal.valid = 0;
}
static inline void calMap(uint16_t rx, uint16_t ry, int& x, int& y) {
  float fx = cal.ax * (float)rx + cal.bx * (float)ry + cal.cx, fy = cal.ay * (float)rx + cal.by * (float)ry + cal.cy;
  x = (int)(fx + 0.5f); y = (int)(fy + 0.5f);
  if (halFlipped) { x = SCREEN_W - 1 - x; y = SCREEN_H - 1 - y; }
  x = iclamp(x, 0, SCREEN_W - 1); y = iclamp(y, 0, SCREEN_H - 1);
}
// three reference points: raw r[i] was measured while the stylus was on screen point s[i]
static bool calSolve(const float r[3][2], const float s[3][2], Cal& out) {
  float det = r[0][0] * (r[1][1] - r[2][1]) - r[0][1] * (r[1][0] - r[2][0]) + (r[1][0] * r[2][1] - r[2][0] * r[1][1]);
  if (fabsq(det) < 20000.0f) return false;          // points too close together or one axis dead
  for (int k = 0; k < 2; k++) {
    float s0 = s[0][k], s1 = s[1][k], s2 = s[2][k];
    float a = (s0 * (r[1][1] - r[2][1]) - r[0][1] * (s1 - s2) + (s1 * r[2][1] - s2 * r[1][1])) / det;
    float b = (r[0][0] * (s1 - s2) - s0 * (r[1][0] - r[2][0]) + (r[1][0] * s2 - r[2][0] * s1)) / det;
    float c = (r[0][0] * (r[1][1] * s2 - r[2][1] * s1) - r[0][1] * (r[1][0] * s2 - r[2][0] * s1) + s0 * (r[1][0] * r[2][1] - r[2][0] * r[1][1])) / det;
    if (k == 0) { out.ax = a; out.bx = b; out.cx = c; } else { out.ay = a; out.by = b; out.cy = c; }
  }
  out.valid = 1;
  return true;
}

static inline void tqPush(uint8_t type, int x, int y) {
  uint8_t n = (uint8_t)((tqHead + 1) & 31);
  if (n == tqTail) {                                 // queue full: keep DOWN and UP, drop a MOVE
    if (type == TE_MOVE) return;
    tqTail = (uint8_t)((tqTail + 1) & 31);
  }
  tq[tqHead].type = type; tq[tqHead].x = (int16_t)x; tq[tqHead].y = (int16_t)y;
  tqHead = n;
}
static bool touchNext(TEvent& e) {
  if (tqTail == tqHead) return false;
  e = tq[tqTail];
  tqTail = (uint8_t)((tqTail + 1) & 31);
  return true;
}
static void touchFlush() { tqHead = tqTail = 0; }

// Read the panel (at most every 6 ms). A touch counts after two pressed readings in a row, and the
// last reading before the stylus lifts is thrown away, because a resistive panel reports a wrong
// position while the pressure drops.
static void touchSample() {
  if (touchRawMode) return;
  uint32_t now = millis();
  if ((uint32_t)(now - tLastSample) < 6) return;
  tLastSample = now;
  uint16_t rx, ry, rz;
  if (halTouchRaw(rx, ry, rz)) {
    int x, y;
    calMap(rx, ry, x, y);
    tMiss = 0;
    if (!touch.down) {
      if (tPend) {
        touch.down = true; touch.dragging = false; touch.maxDist = 0;
        touch.x = touch.sx = tPendX; touch.y = touch.sy = tPendY; touch.t0 = now;
        tFx = (float)tPendX; tFy = (float)tPendY;
        tqPush(TE_DOWN, tPendX, tPendY);
      }
    } else {
      float k = 1.0f - (float)cfgDragSmooth * 0.01f;
      tFx += ((float)tPendX - tFx) * k; tFy += ((float)tPendY - tFy) * k;
      int nx = (int)(tFx + 0.5f), ny = (int)(tFy + 0.5f);
      int d = abs(nx - touch.sx) > abs(ny - touch.sy) ? abs(nx - touch.sx) : abs(ny - touch.sy);
      if (d > touch.maxDist) touch.maxDist = (int16_t)d;
      if (touch.maxDist > DRAG_START_PX) touch.dragging = true;
      if (nx != touch.x || ny != touch.y) { touch.x = (int16_t)nx; touch.y = (int16_t)ny; tqPush(TE_MOVE, nx, ny); }
    }
    tPend = true; tPendX = (int16_t)x; tPendY = (int16_t)y;
  } else {
    tPend = false;
    if (touch.down && ++tMiss >= 2) { touch.down = false; tqPush(TE_UP, touch.x, touch.y); }
  }
}
static inline bool touchIsTap() { return !touch.dragging && (uint32_t)(millis() - touch.t0) <= TAP_MAX_MS; }
