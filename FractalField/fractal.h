// fractal.h - the pattern mathematics: families, coordinate transforms and the mapping to a colour index.
//
// Every pattern slot (layer A or B) is described by a Layer. For each picture element the renderer calls
// layerEval(), which returns an index 0..255: 0 is the "interior", 1..255 run through the cycling palette.
// The geometry never contains colours, so colour animation needs no recalculation.
#pragma once
#include "fmath.h"

enum Family : uint8_t {
  FAM_MANDEL, FAM_JULIA, FAM_PHOENIX, FAM_SHIP, FAM_TRICORN, FAM_NEWTON, FAM_NOVA,
  FAM_TRAP, FAM_BIOMORPH, FAM_KIFS, FAM_IFS, FAM_ATTRACTOR, FAM_DRAWING, FAM_COUNT
};
static const char* const FAM_NAMES[FAM_COUNT] = {
  "Mandelbrot", "Julia", "Phoenix", "Burning Ship", "Tricorn", "Newton", "Nova",
  "Orbit trap", "Biomorph", "Recursive", "Iterated fn", "Attractor", "Drawing"
};
static const char* const SUB_TRAP[]  = { "Ring", "Cross", "Petals", "Composite", "Stalks" };
static const char* const SUB_KIFS[]  = { "Sierpinski", "Koch", "Tree", "Carpet", "Lace" };
static const char* const SUB_IFS[]   = { "Fern", "Dragon", "Levy C", "Seeded" };
static const char* const SUB_ATTR[]  = { "De Jong", "Clifford", "Flame" };
static const char* const SUB_DRAW[]  = { "Echo", "Kaleidoscope", "Orbit trap", "Growth" };
static int famSubCount(uint8_t fam) {
  switch (fam) { case FAM_TRAP: return 5; case FAM_KIFS: return 5; case FAM_IFS: return 4; case FAM_ATTRACTOR: return 3; case FAM_DRAWING: return 4; default: return 1; }
}
static const char* famSubName(uint8_t fam, uint8_t sub) {
  if (sub >= famSubCount(fam)) return "Standard";
  switch (fam) { case FAM_TRAP: return SUB_TRAP[sub]; case FAM_KIFS: return SUB_KIFS[sub]; case FAM_IFS: return SUB_IFS[sub];
                 case FAM_ATTRACTOR: return SUB_ATTR[sub]; case FAM_DRAWING: return SUB_DRAW[sub]; default: return "Standard"; }
}
// families drawn by plotting points instead of evaluating every picture element
static inline bool famIsPoint(uint8_t fam, uint8_t sub) {
  return fam == FAM_IFS || fam == FAM_ATTRACTOR || (fam == FAM_DRAWING && sub == 3);
}

enum { CM_SMOOTH, CM_TRAP, CM_ANGLE, CM_DECOMP, CM_COUNT };
static const char* const CM_NAMES[CM_COUNT] = { "Smooth", "Orbit distance", "Angle", "Decomposition" };
enum { FLD_RADIAL, FLD_ANGULAR, FLD_RIPPLE, FLD_RISE, FLD_SWEEP, FLD_TUNNEL, FLD_COUNT };
static const char* const FLD_NAMES[FLD_COUNT] = { "Radial", "Angular", "Ripple", "Rising", "Sweep", "Tunnel" };
enum { POL_NONE, POL_TUNNEL, POL_GLOBE, POL_COUNT };
static const char* const POL_NAMES[POL_COUNT] = { "Flat", "Log tunnel", "Globe" };
enum { PROF_GLIDE, PROF_SURGE, PROF_HYBRID, PROF_COUNT };
static const char* const PROF_NAMES[PROF_COUNT] = { "Glide", "Surge", "Hybrid" };

struct Layer {
  uint8_t  family;      // Family
  uint8_t  sub;         // variant inside the family
  uint8_t  iters;       // iteration depth, 8..ITER_MAX
  uint8_t  power;       // exponent 2..6 (Multibrot, Julia, Biomorph) or degree 3..6 (Newton, Nova)
  float    cx, cy;      // centre of the view in pattern space
  float    scale;       // half height of the view (smaller is deeper zoom)
  float    rot;         // rotation of the view, radians
  float    ca, cb;      // complex coefficient
  float    p1, p2;      // further parameters, meaning depends on the family
  uint32_t seed;
  uint8_t  mirror;      // 0 off, 1 left-right, 2 top-bottom, 3 both
  uint8_t  folds;       // radial kaleidoscope: 0 off, 2..12 mirrored wedges
  uint8_t  tile;        // repeat tiling: 0 off, 2..6
  int8_t   twist;       // spiral twist, -100..100
  uint8_t  warp;        // elastic warp around the focal point, 0..100
  uint8_t  ripple;      // 0..100
  uint8_t  fold;        // coordinate folding passes, 0..3
  uint8_t  polar;       // POL_*
  uint8_t  colorMode;   // CM_*
  uint8_t  density;     // colour bands per iteration, 1..60
  uint8_t  field;       // FLD_*: spatial phase field used when Phase is on
  uint8_t  fieldAmt;    // 0..100
  uint8_t  preset;      // preset this slot started from (for the name), 255 = custom
};

static void layerDefault(Layer& L) {
  memset(&L, 0, sizeof(L));
  L.family = FAM_JULIA; L.iters = 48; L.power = 2;
  L.scale = 1.3f; L.ca = -0.8f; L.cb = 0.156f; L.p1 = 0.5f; L.p2 = 0.5f;
  L.seed = 1; L.density = 16; L.field = FLD_RADIAL; L.fieldAmt = 50; L.preset = 255;
}

// ---- a drawing as pattern source: distance field made by scratch.h ---------------------------
static uint8_t* dfBuf = nullptr;             // DF_W x DF_H, 0 = on a stroke, 255 = far away
static volatile uint16_t dfVersion = 0;
static inline float dfSample(float u, float v) {      // u -1.333..1.333, v -1..1
  if (!dfBuf) return 255.0f;
  float x = (u * 0.375f + 0.5f) * (float)(DF_W - 1), y = (v * 0.5f + 0.5f) * (float)(DF_H - 1);
  if (x < 0 || y < 0 || x >= (float)(DF_W - 1) || y >= (float)(DF_H - 1)) return 255.0f;
  int ix = (int)x, iy = (int)y;
  float fx = x - (float)ix, fy = y - (float)iy;
  const uint8_t* p = dfBuf + iy * DF_W + ix;
  float a = (float)p[0] + ((float)p[1] - (float)p[0]) * fx;
  float b = (float)p[DF_W] + ((float)p[DF_W + 1] - (float)p[DF_W]) * fx;
  return a + (b - a) * fy;
}

// ---- per job constants of one layer ----------------------------------------------------------
struct LCtx {
  Layer L;
  float mxx, mxy, myx, myy;      // view to pattern space
  float dens;                    // index units per iteration
  float tw, wp, rp, tri;         // twist, warp, ripple, angular (Surge) distortion
  float wedge, invWedge;
  float tileK;
  float fieldK;                  // 0 when Phase is off
  float focX, focY;
  float invLogP;                 // 1 / log2(power)
  float globeLon;
  uint8_t prof, hyb;
  int   maxIt;
  bool  point;
};

static void lctxInit(LCtx& c, const Layer& L, uint8_t profile, uint8_t hybridVar, bool phaseOn, float focX, float focY) {
  c.L = L;
  float sc = L.scale < 1e-6f ? 1e-6f : L.scale;
  float rot = (L.polar == POL_GLOBE) ? 0.0f : L.rot;
  float cs = cosf(rot) * sc, sn = sinf(rot) * sc;
  c.mxx = cs; c.mxy = -sn; c.myx = sn; c.myy = cs;
  c.globeLon = L.rot;
  c.dens = (float)(L.density ? L.density : 1) * 0.25f;
  c.tw = (float)L.twist * 0.03f;
  c.wp = (float)L.warp * 0.008f;
  c.rp = (float)L.ripple * 0.0022f + (profile == PROF_GLIDE ? 0.012f : 0.0f);
  c.tri = (profile == PROF_SURGE) ? 0.035f : ((profile == PROF_HYBRID) ? 0.015f : 0.0f);
  int n = L.folds < 2 ? 0 : (L.folds > 12 ? 12 : L.folds);
  c.wedge = n ? FF_TAU / (float)n : 0.0f;
  c.invWedge = n ? (float)n / FF_TAU : 0.0f;
  c.tileK = L.tile >= 2 ? (float)(L.tile > 6 ? 6 : L.tile) * 0.25f : 0.0f;
  c.fieldK = phaseOn ? (float)L.fieldAmt * 0.02f : 0.0f;
  c.focX = focX; c.focY = focY;
  int p = L.power < 2 ? 2 : (L.power > 6 ? 6 : L.power);
  c.L.power = (uint8_t)p;
  c.invLogP = 1.0f / log2f((float)p);
  c.prof = profile; c.hyb = hybridVar;
  c.maxIt = L.iters < 4 ? 4 : L.iters;
  c.point = famIsPoint(L.family, L.sub);
}

// Coordinate transforms in view space (u -1.333..1.333, v -1..1), then the camera.
// Returns false for places with no pattern (outside the globe).
static inline bool viewToPattern(const LCtx& c, float u, float v, float& x, float& y) {
  if (c.rp > 0.0f) { float a = u + c.rp * fSin(v * 5.0f + 0.4f); v += c.rp * fSin(u * 5.0f + 1.3f); u = a; }
  if (c.tri > 0.0f) {
    float a = v * 2.5f, b = u * 2.5f;
    a -= (float)ifloor(a); b -= (float)ifloor(b);
    u += c.tri * (fabsq(a * 2.0f - 1.0f) - 0.5f);
    v += c.tri * (fabsq(b * 2.0f - 1.0f) - 0.5f);
  }
  if (c.wp > 0.0f) {
    float dx = u - c.focX, dy = v - c.focY;
    float k = c.wp / (1.0f + 4.0f * (dx * dx + dy * dy));
    u -= dx * k; v -= dy * k;
  }
  if (c.tw != 0.0f) {
    float a = c.tw * fSqrt(u * u + v * v);
    float s = fSin(a), co = fCos(a), t = u * co - v * s;
    v = u * s + v * co; u = t;
  }
  if (c.L.polar == POL_TUNNEL) {
    float r2 = u * u + v * v + 1e-9f;
    float lr = 0.5f * fLog2(r2);
    float a = fAtan2(v, u) * (1.0f / FF_TAU);          // -0.5..0.5
    int n = c.L.folds >= 2 ? c.L.folds : 3;
    a *= (float)n; a -= (float)ifloor(a);
    float t = lr * 0.5f; t -= (float)ifloor(t);
    u = fabsq(t * 2.0f - 1.0f) * 2.0f - 1.0f;
    v = fabsq(a * 2.0f - 1.0f) * 2.0f - 1.0f;
  } else if (c.L.polar == POL_GLOBE) {
    const float R = 0.94f;
    float r2 = u * u + v * v;
    if (r2 >= R * R) return false;
    float z = fSqrt(R * R - r2);
    float lon = fAtan2(u, z) + c.globeLon, lat = fAtan2(v, fSqrt(R * R - v * v));
    u = lon * (2.0f / FF_PI); v = lat * (2.0f / FF_PI);
    u = u * 0.5f; u -= (float)ifloor(u); u = fabsq(u * 2.0f - 1.0f) * 2.0f - 1.0f;      // seamless around the sphere
  } else {
    if (c.L.mirror & 1) u = fabsq(u);
    if (c.L.mirror & 2) v = fabsq(v);
    if (c.wedge > 0.0f) {
      float a = fAtan2(v, u), r = fSqrt(u * u + v * v);
      a -= c.wedge * (float)ifloor(a * c.invWedge);
      a = fabsq(a - 0.5f * c.wedge);
      u = r * fCos(a); v = r * fSin(a);
    }
  }
  if (c.tileK > 0.0f) {
    float a = u * c.tileK, b = v * c.tileK;
    a -= (float)ifloor(a); b -= (float)ifloor(b);
    u = fabsq(a * 2.0f - 1.0f) * 2.0f - 1.0f;
    v = fabsq(b * 2.0f - 1.0f) * 2.0f - 1.0f;
  }
  for (int i = 0; i < c.L.fold && i < 3; i++) {
    u = fabsq(u) - 0.55f; v = fabsq(v) - 0.35f;
    float t = u * 0.87758f - v * 0.47943f;
    v = u * 0.47943f + v * 0.87758f; u = t;
  }
  x = c.L.cx + c.mxx * u + c.mxy * v;
  y = c.L.cy + c.myx * u + c.myy * v;
  return true;
}

// spatial phase field: added to the index when Phase is on, so colour waves travel across the picture
static inline float phaseField(const LCtx& c, float u, float v) {
  switch (c.L.field) {
    case FLD_RADIAL:  return fSqrt(u * u + v * v) * 150.0f;
    case FLD_ANGULAR: return fAtan2(v, u) * (512.0f / FF_TAU);
    case FLD_RIPPLE:  return (fSin(u * 5.5f) + fSin(v * 5.5f) + fSin((u + v) * 3.5f)) * 30.0f;
    case FLD_RISE:    return -v * 110.0f;
    case FLD_SWEEP:   return u * 90.0f;
    default:          return fLog2(u * u + v * v + 1e-4f) * 38.0f;        // tunnel
  }
}

static inline uint8_t toIndex(float f) {
  int i = (int)f;
  i %= 255;
  if (i < 0) i += 255;
  return (uint8_t)(i + 1);
}

// distance to the trap shape of the orbit trap family
static inline float trapDist(int shape, float zx, float zy, float R) {
  switch (shape) {
    case 0: return fabsq(fSqrt(zx * zx + zy * zy) - R);
    case 1: { float a = fabsq(zx), b = fabsq(zy); return a < b ? a : b; }
    case 2: { float r = fSqrt(zx * zx + zy * zy), a = fAtan2(zy, zx); return fabsq(r - R * fabsq(fCos(a * 1.5f))); }
    case 3: { float a = fabsq(zx), b = fabsq(zy), m = (a < b ? a : b) * 1.5f, d = fabsq(fSqrt(zx * zx + zy * zy) - R); return m < d ? m : d; }
    default: { float a = fabsq(zx), b = fabsq(zy); return a < b ? a : b; }
  }
}

// z = z^p for a small whole exponent
static inline void cpow(float& zx, float& zy, int p) {
  float rx = zx, ry = zy;
  for (int i = 1; i < p; i++) { float t = rx * zx - ry * zy; ry = rx * zy + ry * zx; rx = t; }
  zx = rx; zy = ry;
}

// Finish an escape-time result: smooth, stepped or hybrid banding, colour mode, phase field.
static inline uint8_t finishEscape(const LCtx& c, int n, float zx, float zy, float r2, float dmin, int nMin, float u, float v) {
  if (n >= c.maxIt && c.L.colorMode != CM_TRAP) return 0;
  float mu = (float)n;
  if (n < c.maxIt && r2 > 1.0f) mu = (float)n + 1.0f - fLog2(0.5f * fLog2(r2)) * c.invLogP;
  float fs, ft;
  if (c.L.colorMode == CM_TRAP) {
    fs = -fLog2(dmin + 1e-5f) * c.dens * 6.0f + (float)nMin * 5.0f;
    ft = (float)((int)(-fLog2(dmin + 1e-5f) * 1.5f)) * c.dens * 5.0f;
  } else {
    fs = mu * c.dens * 4.0f;
    ft = (float)n * c.dens * 6.0f;
    if (c.L.colorMode == CM_ANGLE) { float a = fAtan2(zy, zx) * (64.0f / FF_TAU); fs += a; ft += a; }
    else if (c.L.colorMode == CM_DECOMP && zy > 0) { fs += 96.0f; ft += 96.0f; }
  }
  float f;
  if (c.prof == PROF_GLIDE) f = fs;
  else if (c.prof == PROF_SURGE) f = ft;
  else {
    switch (c.hyb % 3) {
      case 0: f = 0.5f * (fs + ft); break;
      case 1: f = (((int)(fSqrt(u * u + v * v) * 3.0f)) & 1) ? ft : fs; break;
      default: f = (zy > 0) ? fs : ft; break;
    }
  }
  if (c.fieldK != 0.0f) f += phaseField(c, u, v) * c.fieldK;
  return toIndex(f);
}
static inline uint8_t finishScalar(const LCtx& c, float f, float u, float v) {
  if (c.prof == PROF_SURGE) f = (float)(((int)f) & ~15);
  else if (c.prof == PROF_HYBRID && ((((int)(fSqrt(u * u + v * v) * 3.0f)) + c.hyb) & 1)) f = (float)(((int)f) & ~15);
  if (c.fieldK != 0.0f) f += phaseField(c, u, v) * c.fieldK;
  return toIndex(f);
}

// ---- recursive (folded) forms -----------------------------------------------------------------
static inline float kifsEval(const LCtx& c, float x, float y, bool& bg) {
  bg = false;
  const float D = c.dens * 4.0f;
  switch (c.L.sub) {
    case 0: {                                   // Sierpinski lattice
      float a = x * 0.5f - y * 0.288675f + 0.5f, b = y * 0.57735f + 0.42f;
      a -= (float)ifloor(a); b -= (float)ifloor(b);
      if (a + b > 1.0f) { a = 1.0f - a; b = 1.0f - b; }
      int depth = c.maxIt / 6; if (depth > 8) depth = 8; if (depth < 2) depth = 2;
      for (int i = 1; i <= depth; i++) {
        a *= 2.0f; b *= 2.0f;
        int ia = (int)a, ib = (int)b;
        a -= (float)ia; b -= (float)ib;
        if (a + b > 1.0f) {                       // the centre hole of this level
          float m = 1.0f - a, n2 = 1.0f - b, k = a + b - 1.0f;
          float d = m < n2 ? m : n2; if (k < d) d = k;
          return (float)i * 7.0f * D + d * 60.0f;
        }
      }
      return (float)depth * 7.0f * D + 120.0f;
    }
    case 1: {                                   // Koch snowflake distance
      float ux = fabsq(x) * 0.62f, uy = -y * 0.62f - 0.288675f;
      float d = (ux - 0.5f) * 0.5f + uy * -0.8660254f;
      if (d > 0) { ux -= d * 1.0f; uy -= d * -1.7320508f; }
      ux += 0.5f;
      float s = 1.0f;
      int depth = c.maxIt / 8; if (depth > 6) depth = 6; if (depth < 1) depth = 1;
      for (int i = 0; i < depth; i++) {
        ux *= 3.0f; uy *= 3.0f; s *= 3.0f;
        ux -= 1.5f; ux = fabsq(ux); ux -= 0.5f;
        d = ux * 0.8660254f + uy * -0.5f;
        if (d < 0) { ux -= d * 1.7320508f; uy -= d * -1.0f; }
      }
      float cxl = ux < -1.0f ? -1.0f : (ux > 1.0f ? 1.0f : ux);
      float dx = ux - cxl, dist = fSqrt(dx * dx + uy * uy) / s;
      return -fLog2(dist + 0.0006f) * D * 3.0f + (ux * 0.5f + 0.5f) * 20.0f + (uy > 0 ? 40.0f : 0.0f);
    }
    case 2: {                                   // branching tree
      float px = x, py = -y + 0.95f;
      float ang = 0.46f + c.L.ca * 0.5f, ratio = fclampf(0.70f + c.L.cb * 0.2f, 0.45f, 0.82f);
      float cs = fCos(ang), sn = fSin(ang);
      float len = 0.52f, sc = 1.0f, best = 1e9f, lvl = 0.0f;
      int depth = c.maxIt / 5; if (depth > 11) depth = 11; if (depth < 3) depth = 3;
      for (int i = 0; i < depth; i++) {
        float t = py / len; t = t < 0 ? 0 : (t > 1 ? 1 : t);
        float dy = py - t * len;
        float d = fSqrt(px * px + dy * dy) * sc;
        float w = 0.034f * sc + 0.004f;
        if (d - w < best) { best = d - w; lvl = (float)i + t; }
        py -= len; px = fabsq(px);
        float nx = px * cs - py * sn, ny = px * sn + py * cs;
        float inv = 1.0f / ratio;
        px = nx * inv; py = ny * inv; sc *= ratio;
      }
      float dl = fSqrt(px * px + py * py) * sc - 0.05f * sc * 3.0f;      // leaf cluster at the tips
      if (dl < best) { best = dl; lvl = (float)depth + 0.5f; }
      if (best > 0.03f) { bg = true; return 0.0f; }
      if (best > 0.0f) return lvl * 5.0f * D + 70.0f;                       // glow around the wood
      return lvl * 5.0f * D;
    }
    case 3: {                                   // carpet tiling
      float a = x * 0.5f + 0.5f, b = y * 0.5f + 0.5f;
      a -= (float)ifloor(a); b -= (float)ifloor(b);
      int depth = c.maxIt / 8; if (depth > 5) depth = 5; if (depth < 1) depth = 1;
      for (int i = 1; i <= depth; i++) {
        a *= 3.0f; b *= 3.0f;
        int ia = (int)a, ib = (int)b;
        if (ia == 1 && ib == 1) {
          float m = fabsq(a - 1.5f), n2 = fabsq(b - 1.5f);
          return (float)i * 8.0f * D + (m > n2 ? m : n2) * 90.0f;
        }
        a -= (float)ia; b -= (float)ib;
      }
      return (float)depth * 8.0f * D + 150.0f + (a + b) * 20.0f;
    }
    default: {                                  // lace: folded, rotated, scaled orbit with a point trap
      float ang = 0.62f + c.L.ca, sc = 1.55f + c.L.cb * 0.4f;
      float cs = fCos(ang), sn = fSin(ang);
      float ox = c.L.p1 * 1.6f + 0.2f, oy = c.L.p2 * 0.9f + 0.1f;
      float dmin = 1e9f; int nMin = 0;
      int depth = c.maxIt / 3; if (depth > 20) depth = 20; if (depth < 4) depth = 4;
      for (int i = 0; i < depth; i++) {
        x = fabsq(x); y = fabsq(y);
        float t = x * cs - y * sn; y = x * sn + y * cs; x = t;
        x = x * sc - ox; y = y * sc - oy;
        float r2 = x * x + y * y;
        if (r2 < dmin) { dmin = r2; nMin = i; }
        if (r2 > 1e6f) break;
      }
      return -fLog2(dmin + 1e-6f) * D * 2.2f + (float)nMin * 9.0f;
    }
  }
}

// ---- one picture element ---------------------------------------------------------------------
static uint8_t layerEval(const LCtx& c, float u, float v) {
  float x, y;
  if (!viewToPattern(c, u, v, x, y)) return 0;
  const Layer& L = c.L;
  const int maxIt = c.maxIt;
  const bool trapOn = (L.colorMode == CM_TRAP);
  float dmin = 1e9f; int nMin = 0;
  switch (L.family) {
    case FAM_MANDEL:
    case FAM_JULIA: {
      float zx, zy, kx, ky;
      if (L.family == FAM_MANDEL) { zx = L.ca; zy = L.cb; kx = x; ky = y; } else { zx = x; zy = y; kx = L.ca; ky = L.cb; }
      int n = 0; float x2 = zx * zx, y2 = zy * zy;
      if (L.power == 2 && !trapOn) {
        if (L.family == FAM_MANDEL && L.ca == 0.0f && L.cb == 0.0f) {       // main cardioid and period 2 bulb
          float q = (kx - 0.25f) * (kx - 0.25f) + ky * ky;
          if (q * (q + (kx - 0.25f)) < 0.25f * ky * ky || (kx + 1.0f) * (kx + 1.0f) + ky * ky < 0.0625f) return 0;
        }
        while (n < maxIt && x2 + y2 < 256.0f) { zy = 2.0f * zx * zy + ky; zx = x2 - y2 + kx; x2 = zx * zx; y2 = zy * zy; n++; }
      } else {
        while (n < maxIt && x2 + y2 < 256.0f) {
          if (L.power == 2) { zy = 2.0f * zx * zy + ky; zx = x2 - y2 + kx; }
          else { cpow(zx, zy, L.power); zx += kx; zy += ky; }
          x2 = zx * zx; y2 = zy * zy; n++;
          if (trapOn) { float d = trapDist(L.sub % 5, zx, zy, L.p1); if (d < dmin) { dmin = d; nMin = n; } }
        }
      }
      return finishEscape(c, n, zx, zy, x2 + y2, dmin, nMin, u, v);
    }
    case FAM_PHOENIX: {
      float zx = y, zy = x, px = 0, py = 0;
      int n = 0; float r2 = zx * zx + zy * zy;
      while (n < maxIt && r2 < 256.0f) {
        float nx = zx * zx - zy * zy + L.ca + L.cb * px, ny = 2.0f * zx * zy + L.cb * py;
        px = zx; py = zy; zx = nx; zy = ny;
        r2 = zx * zx + zy * zy; n++;
        if (trapOn) { float d = trapDist(L.sub % 5, zx, zy, L.p1); if (d < dmin) { dmin = d; nMin = n; } }
      }
      return finishEscape(c, n, zx, zy, r2, dmin, nMin, u, v);
    }
    case FAM_SHIP:
    case FAM_TRICORN: {
      float zx = L.ca, zy = L.cb;
      int n = 0; float x2 = zx * zx, y2 = zy * zy;
      const bool ship = L.family == FAM_SHIP;
      while (n < maxIt && x2 + y2 < 256.0f) {
        float t = zx * zy;
        zy = ship ? (2.0f * fabsq(t) + y) : (-2.0f * t + y);
        zx = x2 - y2 + x;
        x2 = zx * zx; y2 = zy * zy; n++;
        if (trapOn) { float d = trapDist(L.sub % 5, zx, zy, L.p1); if (d < dmin) { dmin = d; nMin = n; } }
      }
      return finishEscape(c, n, zx, zy, x2 + y2, dmin, nMin, u, v);
    }
    case FAM_NEWTON:
    case FAM_NOVA: {
      const int deg = L.power < 3 ? 3 : L.power;
      const bool nova = L.family == FAM_NOVA;
      float zx = nova ? 1.0f : x, zy = nova ? 0.0f : y;
      const float ax = 1.0f + (nova ? L.ca : L.ca * 0.5f), ay = nova ? L.cb : L.cb * 0.5f;
      float q2 = 1.0f; int n = 0;
      for (; n < maxIt; n++) {
        float px = zx, py = zy;
        cpow(px, py, deg - 1);                                  // z^(deg-1)
        float nx = px * zx - py * zy - 1.0f, ny = px * zy + py * zx;   // z^deg - 1
        float dx = px * (float)deg, dy = py * (float)deg;
        float den = dx * dx + dy * dy;
        if (den < 1e-12f) break;
        float inv = 1.0f / den;
        float qx = (nx * dx + ny * dy) * inv, qy = (ny * dx - nx * dy) * inv;
        float sx = qx * ax - qy * ay, sy = qx * ay + qy * ax;
        zx -= sx; zy -= sy;
        if (nova) { zx += x; zy += y; q2 = (sx - x) * (sx - x) + (sy - y) * (sy - y); }
        else q2 = sx * sx + sy * sy;
        if (q2 < 1e-6f) break;
        if (zx * zx + zy * zy > 1e8f) { n = maxIt; break; }
      }
      if (n >= maxIt) return 0;
      float mu = (float)n + 4.0f - fLog2(-0.5f * fLog2(q2 + 1e-30f) + 1e-3f);
      float a = fAtan2(zy, zx) * ((float)deg / FF_TAU);
      int root = ifloor(a + 0.5f) % deg; if (root < 0) root += deg;
      float f = (float)root * (255.0f / (float)deg) + mu * c.dens * (c.prof == PROF_SURGE ? 6.0f : 4.0f);
      if (c.prof == PROF_SURGE) f = (float)root * (255.0f / (float)deg) + (float)n * c.dens * 6.0f;
      if (c.fieldK != 0.0f) f += phaseField(c, u, v) * c.fieldK;
      return toIndex(f);
    }
    case FAM_TRAP: {
      float zx = x, zy = y;
      int n = 0; float r2 = 0;
      for (; n < maxIt; n++) {
        float t = zx * zx - zy * zy + L.ca; zy = 2.0f * zx * zy + L.cb; zx = t;
        r2 = zx * zx + zy * zy;
        float d = trapDist(L.sub, zx, zy, L.p1);
        if (d < dmin) { dmin = d; nMin = n; }
        if (r2 > 1e4f) break;
      }
      float f = -fLog2(dmin + 1e-5f) * c.dens * 6.0f + (float)nMin * (L.sub == 4 ? 14.0f : 5.0f);
      return finishScalar(c, f, u, v);
    }
    case FAM_BIOMORPH: {
      float zx = x, zy = y;
      int n = 0;
      for (; n < maxIt; n++) {
        cpow(zx, zy, L.power);
        zx += L.ca; zy += L.cb;
        if (fabsq(zx) > 10.0f || fabsq(zy) > 10.0f || zx * zx + zy * zy > 100.0f) break;
      }
      if (n >= maxIt) return 0;
      float ax = fabsq(zx), ay = fabsq(zy);
      float f = (float)n * c.dens * 5.0f;
      if (ax < 10.0f || ay < 10.0f) f += 128.0f + (ax < ay ? ax : ay) * 6.0f;      // the body of the creature
      return finishScalar(c, f, u, v);
    }
    case FAM_KIFS: {
      bool bg;
      float f = kifsEval(c, x, y, bg);
      if (bg) return 0;
      return finishScalar(c, f, u, v);
    }
    case FAM_DRAWING: {
      float f;
      if (L.sub == 0) {                          // recursive echo: smaller copies of the drawing
        float ratio = fclampf(1.7f + L.cb, 1.2f, 3.0f), ang = L.ca * FF_PI;
        float cs = fCos(ang), sn = fSin(ang);
        int depth = maxIt / 8; if (depth > 7) depth = 7; if (depth < 2) depth = 2;
        float best = 1e9f, sc = 1.0f; int lv = 0;
        for (int i = 0; i < depth; i++) {
          float d = dfSample(x, y) * sc;
          if (d < best) { best = d; lv = i; }
          float t = x * cs - y * sn; y = x * sn + y * cs; x = t;
          x = x * ratio + L.p1 * 0.8f; y = y * ratio + L.p2 * 0.8f;
          sc /= ratio;
          if (fabsq(x) > 3.0f && fabsq(y) > 3.0f) break;
        }
        f = best * c.dens * 1.3f + (float)lv * 28.0f;
      } else if (L.sub == 2) {                   // orbit trap: the drawing catches the orbit
        float zx = x, zy = y;
        int n = 0;
        for (; n < maxIt; n++) {
          float t = zx * zx - zy * zy + L.ca; zy = 2.0f * zx * zy + L.cb; zx = t;
          if (zx * zx + zy * zy > 100.0f) break;
          float d = dfSample(zx * 0.75f, zy * 0.75f);
          if (d < dmin) { dmin = d; nMin = n; }
        }
        if (dmin > 250.0f) f = (float)n * c.dens * 5.0f + 128.0f;
        else f = dmin * c.dens * 0.5f + (float)nMin * 12.0f;
      } else {                                   // kaleidoscope and tiling of the drawing itself
        f = dfSample(x, y) * c.dens * 1.0f;
      }
      return finishScalar(c, f, u, v);
    }
    default:
      return 0;
  }
}

// stroke points of the embedded drawing, for the "Growth" method (set by drawing.h)
static const uint16_t* growPx = nullptr;
static const uint8_t*  growPy = nullptr;
static uint16_t        growN = 0;

// ---- point families ---------------------------------------------------------------------------
// The generator calls plot(px, py, h) with positions in pattern space (the default view shows -1..1)
// and a colour coordinate h 0..1 that follows the structure, so colour can travel from base to tip.
struct PointGen {
  const LCtx* c;
  Rng rng;
  float x, y, h;
  float m[4][6];          // affine maps for seeded sets
  float nx, ny, ns;       // normalisation of seeded sets
  int   kind;             // variation of flame-like sets
  uint32_t count;
  float gdir; int glife, gage;      // growing filament (drawing family)
  PointGen() : c(nullptr), rng(1), x(0), y(0), h(0), nx(0), ny(0), ns(1), kind(0), count(0), gdir(0), glife(0), gage(0) {}
};

static void pointGenStep(PointGen& g, float& ox, float& oy, float& oh) {
  const Layer& L = g.c->L;
  if (L.family == FAM_IFS) {
    float r = g.rng.unit(), x = g.x, y = g.y;
    switch (L.sub) {
      case 0: {                                   // Barnsley fern; ca sways the fronds
        float k = 0.04f + L.ca * 0.12f;
        if (r < 0.01f)      { g.x = 0.0f; g.y = 0.16f * y; g.h *= 0.16f; }
        else if (r < 0.86f) { g.x = 0.85f * x + k * y; g.y = -k * x + 0.85f * y + 1.6f; g.h = g.h * 0.85f + 0.15f; }
        else if (r < 0.93f) { g.x = 0.2f * x - 0.26f * y; g.y = 0.23f * x + 0.22f * y + 1.6f; g.h *= 0.3f; }
        else                { g.x = -0.15f * x + 0.28f * y; g.y = 0.26f * x + 0.24f * y + 0.44f; g.h *= 0.3f; }
        ox = g.x * 0.19f; oy = (5.0f - g.y) * 0.19f; oh = g.h;
        return;
      }
      case 1:                                     // Heighway dragon
        if (r < 0.5f) { g.x = 0.5f * (x - y); g.y = 0.5f * (x + y); g.h *= 0.5f; }
        else          { g.x = 1.0f - 0.5f * (x + y); g.y = 0.5f * (x - y); g.h = g.h * 0.5f + 0.5f; }
        ox = (g.x - 0.42f) * 1.25f; oy = -(g.y - 0.17f) * 1.25f; oh = g.h;
        return;
      case 2:                                     // Levy C curve
        if (r < 0.5f) { g.x = 0.5f * (x - y); g.y = 0.5f * (x + y); g.h *= 0.5f; }
        else          { g.x = 0.5f * (x + y) + 0.5f; g.y = 0.5f * (y - x) + 0.5f; g.h = g.h * 0.5f + 0.5f; }
        ox = (g.x - 0.5f) * 0.95f; oy = -(g.y - 0.35f) * 0.95f; oh = g.h;
        return;
      default: {                                  // seeded affine set
        int k = (int)(r * 3.0f); if (k > 2) k = 2;
        const float* m = g.m[k];
        g.x = m[0] * x + m[1] * y + m[4]; g.y = m[2] * x + m[3] * y + m[5];
        g.h = (g.h + (float)k * 0.5f) * 0.5f;
        ox = (g.x - g.nx) * g.ns; oy = (g.y - g.ny) * g.ns; oh = g.h;
        return;
      }
    }
  }
  if (L.family == FAM_ATTRACTOR) {
    float x = g.x, y = g.y;
    if (L.sub == 0) {                             // De Jong
      float a = 1.4f + L.ca * 1.5f, b = -2.3f + L.cb * 1.5f, cc = 2.4f + L.p1 * 0.6f - 0.3f, d = -2.1f + L.p2 * 0.6f - 0.3f;
      g.x = fSin(a * y) - fCos(b * x); g.y = fSin(cc * x) - fCos(d * y);
      ox = g.x * 0.47f; oy = g.y * 0.47f;
    } else if (L.sub == 1) {                      // Clifford
      float a = -1.4f + L.ca, b = 1.6f + L.cb, cc = 1.0f + (L.p1 - 0.5f) * 0.6f, d = 0.7f + (L.p2 - 0.5f) * 0.6f;
      g.x = fSin(a * y) + cc * fCos(a * x); g.y = fSin(b * x) + d * fCos(b * y);
      float s = 0.92f / (1.0f + (fabsq(cc) > fabsq(d) ? fabsq(cc) : fabsq(d)));
      ox = g.x * s; oy = g.y * s;
    } else {                                      // flame-like: affine map followed by a nonlinear variation
      int k = (int)(g.rng.unit() * 3.0f); if (k > 2) k = 2;
      const float* m = g.m[k];
      float ax = m[0] * x + m[1] * y + m[4], ay = m[2] * x + m[3] * y + m[5];
      switch ((g.kind + k) % 3) {
        case 0: g.x = fSin(ax * 1.6f); g.y = fSin(ay * 1.6f); break;                            // sinusoidal
        case 1: { float r2 = ax * ax + ay * ay + 0.08f, inv = 1.0f / r2; g.x = ax * inv * 0.6f; g.y = ay * inv * 0.6f; break; }   // spherical
        default: { float r2 = ax * ax + ay * ay, s = fSin(r2), co = fCos(r2); g.x = ax * s - ay * co; g.y = ax * co + ay * s; break; }  // swirl
      }
      if (!(fabsq(g.x) < 8.0f) || !(fabsq(g.y) < 8.0f)) { g.x = g.rng.range(-1, 1); g.y = g.rng.range(-1, 1); }
      g.h = (g.h + (float)k * 0.5f) * 0.5f;
      ox = (g.x - g.nx) * g.ns; oy = (g.y - g.ny) * g.ns; oh = g.h;
      return;
    }
    float dx = g.x - x, dy = g.y - y;
    oh = fclampf(fSqrt(dx * dx + dy * dy) * 0.3f, 0.0f, 1.0f);
    return;
  }
  if (L.family == FAM_DRAWING) {
    // organic growth: filaments start on the strokes, wander outward and branch
    if (!growN) { ox = oy = 5.0f; oh = 0; return; }
    if (g.glife <= 0) {
      int i = g.rng.pick(growN);
      g.x = ((float)growPx[i] / (float)(SCREEN_W - 1) - 0.5f) * 2.666667f;
      g.y = ((float)growPy[i] / (float)(SCREEN_H - 1) - 0.5f) * 2.0f;
      g.gdir = g.rng.range(0.0f, FF_TAU);
      g.glife = 16 + g.rng.pick(40 + L.iters);
      g.gage = 0;
      ox = g.x; oy = g.y; oh = 0.0f;
      return;
    }
    float d0 = dfSample(g.x, g.y);
    float gx = dfSample(g.x + 0.04f, g.y) - d0, gy = dfSample(g.x, g.y + 0.04f) - d0;
    float out = fAtan2(gy, gx);                       // away from the drawing
    float want = out + (L.ca * 3.0f);
    float diff = want - g.gdir;
    while (diff > FF_PI) diff -= FF_TAU;
    while (diff < -FF_PI) diff += FF_TAU;
    g.gdir += diff * 0.12f + g.rng.range(-0.45f, 0.45f) * (0.6f + L.cb);
    if (g.rng.pick(28) == 0) g.gdir += (g.rng.pick(2) ? 0.8f : -0.8f);      // a branch
    g.x += fCos(g.gdir) * 0.011f; g.y += fSin(g.gdir) * 0.011f;
    g.gage++; g.glife--;
    ox = g.x; oy = g.y; oh = fclampf((float)g.gage * (1.0f / 150.0f) + 0.02f, 0.0f, 1.0f);
    return;
  }
  ox = oy = oh = 0;
}

static void pointGenInit(PointGen& g, const LCtx& c) {
  g.c = &c;
  const Layer& L = c.L;
  g.rng = Rng(hash32(L.seed + 0x51u) | 1u);
  g.x = 0.1f; g.y = 0.1f; g.h = 0.5f; g.count = 0; g.gdir = 0; g.glife = 0; g.gage = 0;
  if (L.family == FAM_DRAWING) return;
  g.nx = g.ny = 0; g.ns = 1; g.kind = (int)(hash32(L.seed) % 3u);
  bool seeded = (L.family == FAM_IFS && L.sub == 3) || (L.family == FAM_ATTRACTOR && L.sub == 2);
  if (seeded) {
    Rng r(hash32(L.seed * 2654435761u + 7u) | 1u);
    for (int k = 0; k < 3; k++) {
      float ang = r.range(-FF_PI, FF_PI) + L.ca * 2.0f, s1 = r.range(0.42f, 0.78f), s2 = r.range(0.42f, 0.78f) + L.cb * 0.1f;
      float sk = r.range(-0.3f, 0.3f);
      g.m[k][0] = cosf(ang) * s1; g.m[k][1] = -sinf(ang + sk) * s2;
      g.m[k][2] = sinf(ang) * s1; g.m[k][3] = cosf(ang + sk) * s2;
      g.m[k][4] = r.range(-0.7f, 0.7f); g.m[k][5] = r.range(-0.7f, 0.7f);
    }
    // frame the set: run a short orbit and take its bounding box
    float lox = 1e9f, hix = -1e9f, loy = 1e9f, hiy = -1e9f, ox, oy, oh;
    Rng keep = g.rng;
    for (int i = 0; i < 2600; i++) {
      pointGenStep(g, ox, oy, oh);
      if (i < 40) continue;
      if (g.x < lox) lox = g.x; if (g.x > hix) hix = g.x;
      if (g.y < loy) loy = g.y; if (g.y > hiy) hiy = g.y;
    }
    g.rng = keep;
    float w = hix - lox, h = hiy - loy, m = w * 0.75f > h ? w * 0.75f : h;
    if (!(m > 1e-4f)) m = 1.0f;
    g.nx = 0.5f * (lox + hix); g.ny = 0.5f * (loy + hiy); g.ns = 1.85f / m;
  }
  float ox, oy, oh;
  for (int i = 0; i < 24; i++) pointGenStep(g, ox, oy, oh);        // settle onto the attractor
}

// pattern space to view space (inverse camera), for point families
static inline void patternToView(const LCtx& c, float x, float y, float& u, float& v) {
  float dx = x - c.L.cx, dy = y - c.L.cy;
  float det = c.mxx * c.myy - c.mxy * c.myx;
  float inv = fabsq(det) > 1e-18f ? 1.0f / det : 0.0f;
  u = (c.myy * dx - c.mxy * dy) * inv;
  v = (-c.myx * dx + c.mxx * dy) * inv;
}
