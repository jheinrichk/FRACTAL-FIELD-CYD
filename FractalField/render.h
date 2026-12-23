// render.h - the index field, the geometry task, palette animation and the transfer to the screen.
//
// Memory: one 8-bit index per picture element (the "field") plus one selector bit per element that says
// which of the two palettes colours it. Colour never lives in the field: every frame a 256 entry lookup
// table is rebuilt from the palette and the current phase, and the field is sent through it strip by strip.
// The field is 320 x 240 unless Bluetooth scanning needs the memory (then 240 x 180, see fieldBegin).
#pragma once
#include "scene.h"

// ---------------------------------------------------------------- field
static uint8_t* fld = nullptr;            // FW * FH indices
static uint8_t* selBits = nullptr;        // FW * FH / 8 selector bits
static int FW = SCREEN_W, FH = SCREEN_H;
static uint16_t fxMap[SCREEN_W];          // screen column to field column
static uint8_t  fyMap[SCREEN_H];          // screen row to field row
// A field smaller than the screen is stretched with a blend between neighbours (FIELD_SMOOTH). The tables for
// it are taken from the heap only when the field is a reduced one, so the full field pays nothing for them:
// left or upper element of every screen column and row, the weight of the next element in quarters, and two
// screen rows of colours.
struct FieldSmooth { uint16_t xa[SCREEN_W]; uint8_t xw[SCREEN_W]; uint8_t ya[SCREEN_H], yw[SCREEN_H]; uint16_t wide[2][SCREEN_W]; };
static FieldSmooth* fsm = nullptr;
static const int FIELD_TIERS[3][2] = { { 320, 240 }, { 240, 180 }, { 160, 120 } };
static uint8_t fieldTier = 0;

// Use w x h elements of the field block. Never more than the block holds (FIELD_TIERS[fieldTier]).
// The geometry task must be at rest (engineHalt) when this is called.
static void fieldSetSize(int w, int h) {
  FW = w; FH = h;
  memset(fld, 0, (size_t)w * h); memset(selBits, 0, (size_t)w * h / 8);
  for (int x = 0; x < SCREEN_W; x++) fxMap[x] = (uint16_t)(x * w / SCREEN_W);
  for (int y = 0; y < SCREEN_H; y++) fyMap[y] = (uint8_t)(y * h / SCREEN_H);
}
// tables for the blended stretch of the w x h field (a reduced field tier). Without memory for them the field is
// shown by plain element doubling.
static void fieldSmoothSetup(int w, int h) {
  if (!FIELD_SMOOTH || w >= SCREEN_W) return;
  if (!fsm) fsm = (FieldSmooth*)malloc(sizeof(FieldSmooth));
  if (!fsm) return;
  // centre of a screen element in field elements, in quarters: (x + 0.5) * w / SCREEN_W - 0.5
  for (int x = 0; x < SCREEN_W; x++) {
    int q = ((2 * x + 1) * w * 2) / SCREEN_W - 2;
    if (q < 0) q = 0;
    int a = q >> 2, f = q & 3;
    if (a >= w - 1) { a = w - 1; f = 0; }
    fsm->xa[x] = (uint16_t)a; fsm->xw[x] = (uint8_t)f;
  }
  for (int y = 0; y < SCREEN_H; y++) {
    int q = ((2 * y + 1) * h * 2) / SCREEN_H - 2;
    if (q < 0) q = 0;
    int a = q >> 2, f = q & 3;
    if (a >= h - 1) { a = h - 1; f = 0; }
    fsm->ya[y] = (uint8_t)a; fsm->yw[y] = (uint8_t)f;
  }
}
static bool fieldBegin(int tier) {
  for (; tier < 3; tier++) {
    int w = FIELD_TIERS[tier][0], h = FIELD_TIERS[tier][1];
    uint8_t* a = (uint8_t*)malloc((size_t)w * h);
    uint8_t* b = a ? (uint8_t*)malloc((size_t)w * h / 8) : nullptr;
    if (a && b) {
      fld = a; selBits = b; fieldTier = (uint8_t)tier;
      fieldSetSize(w, h);
      fieldSmoothSetup(w, h);
      return true;
    }
    if (a) free(a);
  }
  return false;
}
static inline uint8_t fieldAt(int sx, int sy) {            // index under a screen position
  if (sx < 0 || sy < 0 || sx >= SCREEN_W || sy >= SCREEN_H) return 0;
  return fld[fyMap[sy] * FW + fxMap[sx]];
}

// ---------------------------------------------------------------- geometry job
struct Geom {                       // everything the geometry depends on; compared and hashed as bytes
  Layer   L[2];
  uint8_t mix, mixAmt, profile, hybridVar, phaseOn, pad[3];
  float   focX, focY;
  uint32_t dfVer;
};
struct RenderJob { Geom g; uint8_t startStep, endStep, dissolve, skipDone, fresh; int8_t sub; };
// sub: -1 = every pass fills whole blocks. 0 and up = motion pass that refreshes one element of each block
// (element number sub of step x step), so a slowly moving picture keeps its full detail.

static RenderJob rjPending;
static volatile uint32_t rjReqGen = 0, rjDoneGen = 0;
static volatile uint8_t  rjDoneStep = 8;        // step size of the last finished pass (1 = full detail)
static volatile uint16_t rjPassMs = 0;          // duration of the last finished pass
static volatile uint8_t  rjChanged = 255;       // motion pass: share of the samples that changed clearly, 0..255
static volatile uint8_t  fldTwo = 0;            // the field in memory uses both palettes
static volatile uint8_t  fldPoint[2] = { 0, 0 };// slot is a point family (7-bit indices)
static volatile uint8_t  rjProgress = 0;        // 0..100 of the running job

static void geomFromScene(Geom& g, const Scene& s) {
  memset(&g, 0, sizeof(g));
  g.L[0] = s.L[0];
  if (s.mix != MIX_SINGLE) g.L[1] = s.L[1];
  g.L[0].preset = g.L[1].preset = 0;             // the name does not change the picture
  g.mix = s.mix; g.mixAmt = s.mixAmt; g.profile = s.profile; g.hybridVar = s.hybridVar; g.phaseOn = s.phaseOn;
  g.focX = s.focX; g.focY = s.focY;
  bool usesDf = s.L[0].family == FAM_DRAWING || (s.mix != MIX_SINGLE && s.L[1].family == FAM_DRAWING);
  g.dfVer = usesDf ? dfVersion : 0;
}

static const uint8_t BAYER4[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
static inline bool mixIsRegion(uint8_t m) { return m == MIX_WEIGHT || m == MIX_SWITCH || m == MIX_BANDS || m == MIX_RADIAL || m == MIX_CELLS; }
// which slot owns an element in the region mixers
static inline int mixOwner(const Geom& G, int fx, int fy, float u, float v) {
  switch (G.mix) {
    case MIX_BANDS:  { float w = 0.04f + (float)G.mixAmt * 0.0016f; return ifloor((v + u * 0.35f + 4.0f) / w) & 1; }
    case MIX_RADIAL: { float w = 0.05f + (float)G.mixAmt * 0.0016f; return ((int)(fSqrt(u * u + v * v) / w)) & 1; }
    case MIX_CELLS:  { float w = 0.04f + (float)G.mixAmt * 0.0012f; return (ifloor((u + 4.0f) / w) ^ ifloor((v + 4.0f) / w)) & 1; }
    default:         return ((int)G.mixAmt * 17 / 256) > BAYER4[fy & 3][fx & 3] ? 1 : 0;      // weighted blend, switch
  }
}
static inline void selWrite(int i, int s) {
  if (s) selBits[i >> 3] |= (uint8_t)(1u << (i & 7)); else selBits[i >> 3] &= (uint8_t)~(1u << (i & 7));
}
static inline int selRead(int i) { return (selBits[i >> 3] >> (i & 7)) & 1; }

// state of the geometry task
static LCtx rCtx[2];
static uint32_t rStructKey = 0;
static uint8_t rGenBit[2] = { 0, 0 };

static inline bool renderAbort(uint32_t gen) { halWorkerBreath(); return rjReqGen != gen; }

// One pass over the field in blocks of step x step. Returns false when a newer job arrived.
// the order in which the elements of a block are refreshed by interleaved motion passes
static const uint8_t SUB2[4][2] = { { 0, 0 }, { 1, 1 }, { 1, 0 }, { 0, 1 } };
static const uint8_t SUB4[16][2] = { { 0, 0 }, { 2, 2 }, { 2, 0 }, { 0, 2 }, { 1, 1 }, { 3, 3 }, { 3, 1 }, { 1, 3 },
                                     { 1, 0 }, { 3, 2 }, { 3, 0 }, { 1, 2 }, { 0, 1 }, { 2, 3 }, { 2, 1 }, { 0, 3 } };
#define MOTION_CLEAR 20          // index distance from which a sample counts as clearly changed
static bool pixelPass(const Geom& G, int mode, int step, bool skipDone, bool dissolve, bool fresh, int sub, uint32_t gen) {
  // mode: 0 slot A alone, 1 region mix, 2 arithmetic mix, 3 base slot under an overlay (slot in baseSlot)
  const bool two = G.mix != MIX_SINGLE;
  const bool ptA = rCtx[0].point, ptB = two && rCtx[1].point;
  const bool exactOwner = (mode == 1) && (ptA || ptB);
  const int baseSlot = ptA ? 1 : 0;
  const int rows = (FH + step - 1) / step;
  const float du = 2.666667f / (float)FW, dv = 2.0f / (float)FH;
  // one element per block (interleaved motion pass) is possible for blocks of 2 and 4
  const bool single = sub >= 0 && (step == 2 || step == 4) && !exactOwner && !fresh;
  const int ox = single ? (step == 2 ? SUB2[sub & 3][0] : SUB4[sub & 15][0]) : 0;
  const int oy = single ? (step == 2 ? SUB2[sub & 3][1] : SUB4[sub & 15][1]) : 0;
  const bool measure = dissolve && !fresh && !exactOwner;
  uint32_t nSamples = 0, nChanged = 0;
  // Order of the blocks. A motion pass visits them scattered evenly over the whole picture, so a pass under
  // way never shows as rows or bands of a different age (until r4 it went row by row in a shuffled order, which
  // could be seen as thin horizontal lines in a moving picture). Every other pass goes from the top down.
  const int cols = (FW + step - 1) / step;
  const uint32_t n = (uint32_t)cols * (uint32_t)rows;
  int dC = 1, dR = 0;
  if (dissolve) {
    uint32_t jump = (uint32_t)((rows * 583) >> 10) * (uint32_t)cols + (uint32_t)((cols * 773) >> 10);
    for (;;) {                                     // the jump must share no factor with the number of blocks
      uint32_t a = jump, b = n;
      while (b) { uint32_t t = a % b; a = b; b = t; }
      if (a == 1) break;
      jump++;
    }
    dC = (int)(jump % (uint32_t)cols); dR = (int)((jump / (uint32_t)cols) % (uint32_t)rows);
  }
  int r = 0, c = 0, tick = 0;
  for (uint32_t bi = 0; bi < n; bi++) {
    if (tick == cols) {
      tick = 0;
      rjProgress = (uint8_t)(bi * 100u / n);
      if (renderAbort(gen)) return false;
    }
    tick++;
    const int cr = r, cc = c;
    c += dC; if (c >= cols) { c -= cols; r++; }
    r += dR; if (r >= rows) r -= rows;
    {
      const int fx = cc * step, fy = cr * step;
      if (skipDone && ((cr & 1) == 0) && ((cc & 1) == 0)) continue;
      const int sx = fx + ox, sy = fy + oy;
      if (sx >= FW || sy >= FH) continue;
      const float u = ((float)sx + 0.5f) * du - 1.333333f, v = ((float)sy + 0.5f) * dv - 1.0f;
      uint8_t val = 0; int s = 0; bool keep = false;
      if (mode == 0) {
        val = layerEval(rCtx[0], u, v);
      } else if (mode == 1) {
        s = mixOwner(G, sx, sy, u, v);
        if (s ? ptB : ptA) { if (fresh) val = 0; else keep = true; }
        else val = layerEval(rCtx[s], u, v);
      } else if (mode == 2) {
        uint8_t b = layerEval(rCtx[1], u, v);
        if (G.mix == MIX_MASK) {
          if (b > G.mixAmt) val = layerEval(rCtx[0], u, v); else { val = b; s = 1; }
        } else {
          uint8_t a = layerEval(rCtx[0], u, v);
          if (G.mix == MIX_ORBIT) val = a == 0 ? b : (uint8_t)(1 + ((a - 1 + (((int)b * (int)G.mixAmt) >> 7)) % 255));
          else { int d = (int)a - (int)b; if (d < 0) d = -d; val = (a == 0 && b == 0) ? 0 : (uint8_t)(1 + ((d * 2) % 255)); }
        }
      } else {
        s = baseSlot;
        val = (ptA && ptB) ? 0 : layerEval(rCtx[baseSlot], u, v);
      }
      if (keep && !exactOwner) continue;
      if (measure) {
        // the element under the sample holds the sample of the pass (or the round of passes) before
        const int i = sy * FW + sx;
        const uint8_t old = fld[i];
        int d = (int)old - (int)val; if (d < 0) d = -d; if (d > 127) d = 255 - d;
        nSamples++;
        if ((old == 0) != (val == 0) || d > MOTION_CLEAR || (two && selRead(i) != s)) nChanged++;
      }
      if (single) {
        const int i = sy * FW + sx;
        fld[i] = val;
        if (two) selWrite(i, s);
        continue;
      }
      int x1 = fx + step > FW ? FW : fx + step, y1 = fy + step > FH ? FH : fy + step;
      if (!exactOwner) {
        for (int yy = fy; yy < y1; yy++) {
          int i0 = yy * FW + fx;
          if (step == 1) fld[i0] = val; else memset(fld + i0, val, (size_t)(x1 - fx));
          if (two) for (int xx = fx; xx < x1; xx++) selWrite(yy * FW + xx, s);
        }
      } else {
        // a point family shares the picture: write only the elements that belong to the sampled slot
        for (int yy = fy; yy < y1; yy++) {
          float vv = ((float)yy + 0.5f) * dv - 1.0f;
          for (int xx = fx; xx < x1; xx++) {
            int o = (step == 1) ? s : mixOwner(G, xx, yy, ((float)xx + 0.5f) * du - 1.333333f, vv);
            if (o != s) continue;
            int i = yy * FW + xx;
            if (keep) { if (selRead(i) != s) { fld[i] = 0; selWrite(i, s); } continue; }
            fld[i] = val; selWrite(i, s);
          }
        }
      }
    }
  }
  if (renderAbort(gen)) return false;
  rjChanged = (measure && nSamples) ? (uint8_t)(nChanged * 255u / nSamples) : 255;
  return true;
}

// Plot a point family into the elements it owns. own: 0 every element, 1 elements whose selector bit
// equals slot, 2 on top of the other slot (sets the selector bit).
static bool plotLayer(const Geom& G, int slot, int own, bool persistent, uint32_t gen) {
  const LCtx& c = rCtx[slot];
  static PointGen pg;
  pointGenInit(pg, c);
  if (persistent) rGenBit[slot] ^= 0x80;
  const uint8_t gb = rGenBit[slot];
  const Layer& L = c.L;
  const float dscale = (float)(L.density ? L.density : 1) * 6.0f;
  int budget = POINT_BUDGET * FW / SCREEN_W;
  const int nf = (L.folds >= 2 && L.polar == POL_NONE) ? (L.folds > 12 ? 12 : L.folds) : 0;
  const float wedge = nf ? FF_TAU / (float)nf : 0.0f;
  const int tiles = L.tile >= 2 ? (L.tile > 6 ? 6 : L.tile) : 0;
  if (tiles) budget = budget * 2 / (tiles + 1);
  const float tk = (float)tiles * 0.25f;
  const float sx = 0.375f * (float)FW, sy = 0.5f * (float)FH;
  for (int n = 0; n < budget; n++) {
    float px, py, ph;
    pointGenStep(pg, px, py, ph);
    float u, v;
    patternToView(c, px, py, u, v);
    int hv = (int)(ph * dscale) % 127; if (hv < 0) hv += 127;
    const uint8_t val = (uint8_t)(1 + hv);
    // undo repeat tiling: one point appears in every tile
    float tu[14], tv[12]; int nu = 1, nv = 1;
    tu[0] = u; tv[0] = v;
    if (tiles) {
      if (u < -1.0f || u > 1.0f || v < -1.0f || v > 1.0f) continue;
      float qu = (u + 1.0f) * 0.5f, qv = (v + 1.0f) * 0.5f;
      nu = nv = 0;
      for (int k = -5; k <= 5 && nu < 13; k++) {
        float a = ((float)k + (1.0f + qu) * 0.5f) / tk, b = ((float)k + (1.0f - qu) * 0.5f) / tk;
        if (a > -1.34f && a < 1.34f) tu[nu++] = a;
        if (b > -1.34f && b < 1.34f && nu < 13) tu[nu++] = b;
      }
      for (int k = -4; k <= 4 && nv < 11; k++) {
        float a = ((float)k + (1.0f + qv) * 0.5f) / tk, b = ((float)k + (1.0f - qv) * 0.5f) / tk;
        if (a > -1.0f && a < 1.0f) tv[nv++] = a;
        if (b > -1.0f && b < 1.0f && nv < 11) tv[nv++] = b;
      }
    }
    for (int iu = 0; iu < nu; iu++) for (int iv = 0; iv < nv; iv++) {
      float cu[24], cv[24]; int nc = 0;
      float bu = tu[iu], bv = tv[iv];
      if (nf) {
        // only the first half wedge is visible through the kaleidoscope; it is mirrored into all wedges
        float a = fAtan2(bv, bu), r = fSqrt(bu * bu + bv * bv);
        if (a < 0.0f || a > 0.5f * wedge) continue;
        for (int k = 0; k < nf; k++) {
          float a1 = (float)k * wedge + 0.5f * wedge + a, a2 = (float)k * wedge + 0.5f * wedge - a;
          cu[nc] = r * fCos(a1); cv[nc++] = r * fSin(a1);
          cu[nc] = r * fCos(a2); cv[nc++] = r * fSin(a2);
        }
      } else {
        if ((L.mirror & 1) && bu < 0.0f) continue;
        if ((L.mirror & 2) && bv < 0.0f) continue;
        cu[nc] = bu; cv[nc++] = bv;
        if (L.mirror & 1) { cu[nc] = -bu; cv[nc++] = bv; }
        if (L.mirror & 2) { int m = nc; for (int k = 0; k < m; k++) { cu[nc] = cu[k]; cv[nc++] = -cv[k]; } }
      }
      for (int k = 0; k < nc; k++) {
        float qu = cu[k], qv = cv[k];
        if (c.tw != 0.0f) {                       // the view twist turns by tw*r; undo it
          float a = -c.tw * fSqrt(qu * qu + qv * qv);
          float s = fSin(a), co = fCos(a), t = qu * co - qv * s;
          qv = qu * s + qv * co; qu = t;
        }
        if (c.rp > 0.0f) { float t = qu - c.rp * fSin(qv * 5.0f + 0.4f); qv -= c.rp * fSin(qu * 5.0f + 1.3f); qu = t; }
        int ix = (int)(qu * sx + 0.5f * (float)FW), iy = (int)(qv * sy + 0.5f * (float)FH);
        if (qu * sx + 0.5f * (float)FW < 0.0f || qv * sy + 0.5f * (float)FH < 0.0f || ix >= FW || iy >= FH) continue;
        int i = iy * FW + ix;
        if (own == 1 && selRead(i) != slot) continue;
        if (own == 2) selWrite(i, slot);
        uint8_t old = fld[i];
        if ((old & 0x7F) && (old & 0x80) == gb && own != 2) fld[i] = (uint8_t)((((old & 0x7F) + val + 1) >> 1) | gb);
        else fld[i] = (uint8_t)(val | gb);
      }
    }
    if ((n & 1023) == 1023) { rjProgress = (uint8_t)(n * 100 / budget); if (renderAbort(gen)) return false; }
  }
  if (persistent) {                               // remove what the previous plot left behind
    const int total = FW * FH;
    for (int i = 0; i < total; i++) {
      uint8_t o = fld[i];
      if ((o & 0x7F) && (o & 0x80) != gb && (own == 0 || selRead(i) == slot)) fld[i] = 0;
      if ((i & 8191) == 8191 && renderAbort(gen)) return false;
    }
  }
  return true;
}

static void renderRun(const RenderJob& job, uint32_t gen) {
  const Geom& G = job.g;
  const bool two = G.mix != MIX_SINGLE;
  lctxInit(rCtx[0], G.L[0], G.profile, G.hybridVar, G.phaseOn != 0, G.focX, G.focY);
  if (two) lctxInit(rCtx[1], G.L[1], G.profile, G.hybridVar, G.phaseOn != 0, G.focX, G.focY); else rCtx[1].point = false;
  const bool ptA = rCtx[0].point, ptB = two && rCtx[1].point;
  uint8_t key[8] = { G.L[0].family, G.L[0].sub, two ? G.L[1].family : (uint8_t)255, two ? G.L[1].sub : (uint8_t)255, G.mix, G.mixAmt, (uint8_t)FW, 0 };
  uint32_t sk = fnv1a(key, sizeof(key));
  bool fresh = job.fresh || sk != rStructKey;
  rStructKey = sk;
  int mode;                                        // see pixelPass
  if (!two) mode = 0;
  else if (mixIsRegion(G.mix)) mode = 1;
  else mode = (ptA || ptB) ? 3 : 2;
  fldTwo = two ? 1 : 0;
  fldPoint[0] = ptA ? 1 : 0; fldPoint[1] = ptB ? 1 : 0;
  uint32_t t0 = millis();
  const bool needPixels = !(mode == 0 && ptA) && !(mode == 1 && ptA && ptB && !fresh);
  if (mode == 0 && ptA && fresh) memset(fld, 0, (size_t)FW * FH);
  // a new structure is always drawn completely, coarse to fine
  int step = fresh ? 8 : job.startStep;
  const int endStep = fresh ? 1 : job.endStep;
  const bool dissolve = !fresh && job.dissolve != 0;
  bool skip = !fresh && job.skipDone != 0;
  bool first = true;
  if (needPixels) {
    for (;; step >>= 1) {
      t0 = millis();
      if (!pixelPass(G, mode, step, skip, dissolve && first, fresh, first ? job.sub : -1, gen)) return;
      rjPassMs = (uint16_t)imin(60000, (int)(millis() - t0));
      rjDoneStep = (uint8_t)step;
      first = false; skip = true;
      if (step <= endStep || step <= 1) break;
    }
  }
  // point families are plotted when every element knows its owner
  if (ptA) { if (!plotLayer(G, 0, mode == 0 ? 0 : (mode == 1 ? 1 : 2), mode != 3, gen)) return; }
  if (ptB) { if (!plotLayer(G, 1, mode == 1 ? 1 : 2, mode != 3, gen)) return; }
  if (!needPixels) { rjPassMs = (uint16_t)imin(60000, (int)(millis() - t0)); rjDoneStep = 1; }
  rjProgress = 100;
}

static void renderWorker(void*) {
  static RenderJob job;
  uint32_t myGen = 0;
  for (;;) {
    if (rjReqGen == myGen) { halWorkerWait(40); continue; }
    halLock();
    job = rjPending; myGen = rjReqGen;
    halUnlock();
    if (job.startStep) renderRun(job, myGen);            // startStep 0 is the "stop" job
    if (rjReqGen == myGen) rjDoneGen = myGen;
  }
}
static void renderSubmit(const RenderJob& job) {
  halLock();
  rjPending = job;
  rjReqGen = rjReqGen + 1;
  halUnlock();
  halWorkerWake();
}
static inline bool renderIdle() { return rjDoneGen == rjReqGen; }

// ---------------------------------------------------------------- colour animation
struct Anim {
  float phase[2];          // colour phase of each slot, index units
  float t;                 // animation clock in seconds (stands still while frozen)
  float morphT;            // geometry drift clock
  float modV, modTarget;   // random speed modulation
  float switchT;           // "Switch families" mixer clock
  float kickWarp;          // decaying warp left behind by a drag
  uint8_t frozen;
};
static Anim anim;

// what the radios ask for; neutral values mean no influence (rf.h fills this in)
struct RfMod {
  float speedMul, morphMul, bright, pulse, depthMul, rot;
  int   folds, density, ripple, mixAmt, bandMul, family;      // -1 = leave alone
  uint8_t active;
};
static RfMod rfMod;
static void rfModNeutral() {
  rfMod.speedMul = 1; rfMod.morphMul = 1; rfMod.bright = 1; rfMod.pulse = 1; rfMod.depthMul = 1; rfMod.rot = 0;
  rfMod.folds = -1; rfMod.density = -1; rfMod.ripple = -1; rfMod.mixAmt = -1; rfMod.bandMul = -1; rfMod.family = -1; rfMod.active = 0;
}

static uint8_t gradA[256][3], gradB[256][3];
static uint8_t gradScratch[256][3];       // work space for drawing a palette that is not the live one
static uint16_t lutA[256], lutB[256];
static uint8_t cfgSafeLimit = 60;         // Settings: safe brightness limit for rapid colour motion, 0..100
static uint8_t cfgBrightCap = 100;        // Settings: overall colour brightness, 30..100
static float engSpeedScale = 1.0f;        // clock "quiet animation" slows the colour travel
static float engPhaseLock = -1.0f;        // clock: colour bands follow the time (0..256), below 0 = free
static uint8_t engRfVisualOnly = 0;       // game: RF may change colour and pulse but not the geometry

// colour travel in cycles per second for a 0..100 speed setting
static inline float speedToRate(int s) { return s <= 0 ? 0.0f : 0.012f * powf(250.0f, (float)s * 0.01f); }

static void lutBuild(uint16_t* lut, const uint8_t grad[256][3], const Pal& p, float phase, uint8_t style, bool stepped, bool point,
                     float t, float bright, float pulse, int bandMul) {
  int band = bandMul > 0 ? bandMul : p.band;
  if (stepped) phase = (float)(ifloor(phase / 8.0f) * 8);
  int ph = ifloor(phase);
  uint32_t fr = (uint32_t)((phase - (float)ph) * 32.0f);
  int pulsePos = ((int)(t * 70.0f * pulse)) & 255;
  uint32_t bq = (uint32_t)(fclampf(bright, 0.05f, 1.0f) * 256.0f);
  for (int i = 1; i < 256; i++) {
    int base = point ? ((i & 127) * 2) : i;
    if (point && (i & 127) == 0) { lut[i] = 0; continue; }
    int j = base * band + p.ofs;
    int d = ph;
    switch (style) {
      case FLOW_ALTERNATE: j += ((base >> 5) & 1) ? -d : d; break;
      case FLOW_RIPPLE:    j += d + (int)(16.0f * fSin((float)base * (FF_TAU / 64.0f) + t * 2.2f)); break;
      default:             j += d; break;
    }
    const uint8_t* a = grad[j & 255];
    const uint8_t* b = grad[(j + (style == FLOW_ALTERNATE && ((base >> 5) & 1) ? -1 : 1)) & 255];
    uint32_t r = a[0], g = a[1], bl = a[2];
    if (fr && !stepped) {
      r = (r * (32 - fr) + b[0] * fr) >> 5; g = (g * (32 - fr) + b[1] * fr) >> 5; bl = (bl * (32 - fr) + b[2] * fr) >> 5;
    }
    if (style == FLOW_PULSE) {
      int dd = (base - pulsePos) & 255; if (dd > 128) dd = 256 - dd;
      if (dd < 14) { uint32_t k = (uint32_t)(14 - dd) * 14u; r += ((255 - r) * k) >> 8; g += ((255 - g) * k) >> 8; bl += ((255 - bl) * k) >> 8; }
    }
    r = (r * bq) >> 8; g = (g * bq) >> 8; bl = (bl * bq) >> 8;
    lut[i] = RGB565(r, g, bl);
  }
  if (p.interior) {                                   // luminous interior: a slow glow taken from the palette
    const uint8_t* a = grad[(ph * 2 + 128 + p.ofs) & 255];
    lut[0] = RGB565(((uint32_t)a[0] * bq) >> 9, ((uint32_t)a[1] * bq) >> 9, ((uint32_t)a[2] * bq) >> 9);
  } else lut[0] = 0;
}

// ---------------------------------------------------------------- field to screen
// a tap starts a ring of shifted colour that runs outward from the touch point
struct Wave { int16_t x, y; uint32_t t0; uint8_t on; };
static Wave wave;

// mean of two colours, and a blend with q quarters of b
static inline uint16_t mix565(uint16_t a, uint16_t b) { return (uint16_t)((a & b) + (((a ^ b) & 0xF7DEu) >> 1)); }
static inline uint16_t blend565(uint16_t a, uint16_t b, int q) {
  if (q == 0 || a == b) return a;
  const uint16_t m = mix565(a, b);
  return q == 2 ? m : (q == 1 ? mix565(a, m) : mix565(b, m));
}
// one field row in colours, stretched to the screen columns x0..x1
static void fieldRowWide(int fy, uint16_t* out, int x0, int x1, bool two) {
  const uint8_t* src = fld + fy * FW;
  const int rowBit = fy * FW;
  for (int x = x0; x < x1; x++) {
    const int a = fsm->xa[x], q = fsm->xw[x];
    uint16_t c0, c1;
    if (!two) { c0 = lutA[src[a]]; c1 = q ? lutA[src[a + 1]] : c0; }
    else {
      const int i = rowBit + a;
      c0 = ((selBits[i >> 3] >> (i & 7)) & 1) ? lutB[src[a]] : lutA[src[a]];
      c1 = q ? ((((selBits[(i + 1) >> 3] >> ((i + 1) & 7)) & 1) ? lutB[src[a + 1]] : lutA[src[a + 1]])) : c0;
    }
    out[x] = blend565(c0, c1, q);
  }
}
static void fieldBlitSmooth(Gfx& g) {
  uint16_t (*fieldWide)[SCREEN_W] = fsm->wide;
  const bool two = fldTwo != 0;
  const int x0 = g.cx, x1 = g.cx + g.cw;
  int have[2] = { -1, -1 };                          // field row held in each of the two row stores
  for (int y = g.cy; y < g.cy + g.ch; y++) {
    uint16_t* dst = g.row(y);
    const int a = fsm->ya[y], q = fsm->yw[y];
    int sa = have[0] == a ? 0 : (have[1] == a ? 1 : -1);
    if (sa < 0) { sa = (q && have[0] == a + 1) ? 1 : 0; fieldRowWide(a, fieldWide[sa], x0, x1, two); have[sa] = a; }
    if (!q) { memcpy(dst + x0, fieldWide[sa] + x0, (size_t)(x1 - x0) * 2); continue; }
    const int sb = 1 - sa;
    if (have[sb] != a + 1) { fieldRowWide(a + 1, fieldWide[sb], x0, x1, two); have[sb] = a + 1; }
    const uint16_t* ra = fieldWide[sa]; const uint16_t* rb = fieldWide[sb];
    for (int x = x0; x < x1; x++) dst[x] = blend565(ra[x], rb[x], q);
  }
}
static void fieldWave(Gfx& g);
static void fieldBlit(Gfx& g) {
  const bool two = fldTwo != 0;
  const bool direct = (FW == SCREEN_W);
  // the blended stretch is for the artwork field at its own size (the game uses the block at another size)
  if (!direct && fsm && FW == FIELD_TIERS[fieldTier][0]) { fieldBlitSmooth(g); fieldWave(g); return; }
  for (int y = g.cy; y < g.cy + g.ch; y++) {
    uint16_t* dst = g.row(y);
    int fy = fyMap[y];
    const uint8_t* src = fld + fy * FW;
    int x0 = g.cx, x1 = g.cx + g.cw;
    if (!two) {
      if (direct) for (int x = x0; x < x1; x++) dst[x] = lutA[src[x]];
      else for (int x = x0; x < x1; x++) dst[x] = lutA[src[fxMap[x]]];
    } else {
      int rowBit = fy * FW;
      for (int x = x0; x < x1; x++) {
        int fx = direct ? x : fxMap[x];
        int i = rowBit + fx;
        dst[x] = ((selBits[i >> 3] >> (i & 7)) & 1) ? lutB[src[fx]] : lutA[src[fx]];
      }
    }
  }
  fieldWave(g);
}
// the ring that runs out from a tap
static void fieldWave(Gfx& g) {
  const bool two = fldTwo != 0;
  if (wave.on) {
    float age = (float)(millis() - wave.t0) * 0.001f;
    float r = 10.0f + age * 150.0f, w = 12.0f;
    if (age > 1.6f) { wave.on = 0; return; }
    int shift = (int)(70.0f * (1.0f - age / 1.6f)) + 8;
    float ro2 = (r + w) * (r + w), ri = r - w > 0 ? r - w : 0, ri2 = ri * ri;
    int y0 = imax(g.cy, (int)((float)wave.y - r - w)), y1 = imin(g.cy + g.ch, (int)((float)wave.y + r + w) + 1);
    for (int y = y0; y < y1; y++) {
      float dy = (float)(y - wave.y), dy2 = dy * dy;
      if (dy2 >= ro2) continue;
      float half = fSqrt(ro2 - dy2);
      int xa = imax(g.cx, (int)((float)wave.x - half)), xb = imin(g.cx + g.cw, (int)((float)wave.x + half) + 1);
      uint16_t* dst = g.row(y);
      const uint8_t* src = fld + fyMap[y] * FW;
      int rowBit = fyMap[y] * FW;
      for (int x = xa; x < xb; x++) {
        float dx = (float)(x - wave.x), d2 = dx * dx + dy2;
        if (d2 < ri2 || d2 > ro2) continue;
        int fx = fxMap[x];
        uint8_t v = src[fx];
        if (!v) continue;
        bool b = two && selRead(rowBit + fx);
        bool pt = fldPoint[b ? 1 : 0] != 0;
        int nv;
        if (pt) { if (!(v & 127)) continue; nv = 1 + (((v & 127) - 1 + shift / 2) % 127); }
        else nv = 1 + ((v - 1 + shift) % 255);
        dst[x] = b ? lutB[nv] : lutA[nv];
      }
    }
  }
}
// the whole field scaled into a rectangle (menu and console preview, thumbnails)
static void fieldBlitRect(Gfx& g, int dx, int dy, int dw, int dh) {
  const bool two = fldTwo != 0;
  int y0 = imax(dy, g.cy), y1 = imin(dy + dh, g.cy + g.ch), x0 = imax(dx, g.cx), x1 = imin(dx + dw, g.cx + g.cw);
  for (int y = y0; y < y1; y++) {
    int fy = (y - dy) * FH / dh;
    const uint8_t* src = fld + fy * FW;
    uint16_t* dst = g.row(y);
    for (int x = x0; x < x1; x++) {
      int fx = (x - dx) * FW / dw;
      int i = fy * FW + fx;
      dst[x] = (two && ((selBits[i >> 3] >> (i & 7)) & 1)) ? lutB[src[fx]] : lutA[src[fx]];
    }
  }
}
// colour of one screen position as it is shown now (PNG export, thumbnails)
static inline uint16_t fieldColor(int sx, int sy) {
  int fx = fxMap[sx], fy = fyMap[sy], i = fy * FW + fx;
  return (fldTwo && selRead(i)) ? lutB[fld[i]] : lutA[fld[i]];
}

// ---------------------------------------------------------------- engine: scene to pictures
static Scene S;                           // the composition on screen
static Scene effScene;                    // S plus motion and RF influence, as last sent to the geometry task
static Geom  lastGeom;
static bool  engHaveGeom = false;
static uint8_t engWant = 0;               // 1 = full redraw requested, 2 = interactive (coarse first)
static uint8_t engMorphStep = 2;          // adaptive detail while the geometry is moving: block size of a motion pass
static uint8_t engFine = 0;               // 1 = motion passes refresh one element per block, so the picture keeps full detail
static uint8_t engSub = 0;                // element of the block the next interleaved pass refreshes
static uint8_t engMotionSharp = 1;        // Settings "Moving pictures": 1 = sharp (the motion waits for the drawing), 0 = fast and coarse
static float   engRate = 1.0f;            // sharp mode: how fast the geometry may move at present, 0.05 .. 1
static uint32_t engLastSubmit = 0;
static uint8_t engFresh = 0;
static bool engFullBusy = false;          // a complete redraw is under way (not just the running motion)
static uint8_t engPalDirty = 3;

enum { KICK_FULL = 1, KICK_DRAG = 2 };
static void engineKick(int how) { if (how == KICK_FULL || engWant == 0) engWant = (uint8_t)how; }
static void enginePalChanged() { engPalDirty = 3; }
static void engineFreshNext() { engFresh = 1; }

static void engineBuildEffective(Scene& e) {
  e = S;
  {
    for (int k = 0; k < 2; k++) {
      Layer& L = e.L[k];
      float a = anim.morphT * (k ? 0.83f : 1.0f) + (float)(L.seed & 255) * 0.0245f;
      if (S.morph && !(S.locks & LOCK_COEFF)) {
        // the deeper the zoom, the smaller the drift, so a zoomed view is not thrown off its subject
        float amp = (float)S.morph * 0.0006f * (L.scale < 1.0f ? L.scale : 1.0f);
        if (L.family == FAM_MANDEL || L.family == FAM_SHIP || L.family == FAM_TRICORN) amp *= 3.0f;
        if (L.family == FAM_KIFS || L.family == FAM_IFS || L.family == FAM_ATTRACTOR || L.family == FAM_NEWTON || L.family == FAM_NOVA) amp *= 4.0f;
        L.ca += amp * fSin(a); L.cb += amp * fCos(a * 0.77f);
      }
      if (!(S.locks & LOCK_CAMERA)) {
        if (S.spin) L.rot += anim.morphT * (float)S.spin * 0.08f * (k ? -1.0f : 1.0f);
        if (S.breathe) L.scale *= 1.0f + (float)S.breathe * 0.004f * fSin(anim.morphT * 0.35f);
        if (rfMod.active && !engRfVisualOnly) { L.scale *= rfMod.depthMul; if (k == 0) L.rot += rfMod.rot; }
      }
      if (S.tileAnim && !(S.locks & LOCK_SYMMETRY)) L.tile = (uint8_t)(2 + (((int)(anim.morphT * 0.25f)) & 3));
      if (anim.kickWarp > 0.5f) L.warp = (uint8_t)imin(100, (int)L.warp + (int)anim.kickWarp);
      if (rfMod.active && !engRfVisualOnly) {
        if (rfMod.density > 0) L.density = (uint8_t)iclamp(rfMod.density, 1, 60);
        if (k == 0 && !(S.locks & LOCK_SYMMETRY)) {
          if (rfMod.folds >= 0) L.folds = (uint8_t)(rfMod.folds < 2 ? 0 : imin(12, rfMod.folds));
          if (rfMod.ripple >= 0) L.ripple = (uint8_t)iclamp(rfMod.ripple, 0, 100);
        }
        if (k == 0 && rfMod.family >= 0 && !(S.locks & LOCK_FAMILY) && rfMod.family < FAM_COUNT) { L.family = (uint8_t)rfMod.family; L.sub = 0; }
      }
    }
    if (rfMod.active && !engRfVisualOnly && rfMod.mixAmt >= 0 && e.mix != MIX_SINGLE) e.mixAmt = (uint8_t)iclamp(rfMod.mixAmt, 0, 255);
    if (e.mix == MIX_SWITCH) e.mixAmt = (uint8_t)(128.0f + 127.0f * fSin(anim.switchT));
  }
}

// call once per frame: advances the colour phases, keeps the geometry task supplied and rebuilds the tables
static void engineTick(uint32_t dtMs) {
  float dt = (float)dtMs * 0.001f;
  if (dt > 0.25f) dt = 0.25f;
  if (!anim.frozen) {
    anim.t += dt;
    float mod = 1.0f;
    if (S.speedMod == SMOD_SINE) mod = 1.0f + 0.85f * fSin(anim.t * 0.9f);
    else if (S.speedMod == SMOD_RANDOM) {
      if (fabsq(anim.modV - anim.modTarget) < 0.05f) anim.modTarget = 0.2f + (float)(halRand() % 1000) * 0.0018f;
      anim.modV += (anim.modTarget - anim.modV) * fclampf(dt * 1.5f, 0.0f, 1.0f);
      mod = anim.modV;
    }
    float rm = rfMod.active ? rfMod.speedMul : 1.0f;
    for (int k = 0; k < 2; k++) {
      int dir = S.dir[k];
      if (k == 1 && S.opposing) dir = -S.dir[0];
      anim.phase[k] += (float)dir * speedToRate(S.speed[k]) * 256.0f * mod * rm * dt * engSpeedScale;
      if (anim.phase[k] > 65536.0f) anim.phase[k] -= 65536.0f;
      if (anim.phase[k] < -65536.0f) anim.phase[k] += 65536.0f;
    }
    anim.morphT += dt * (rfMod.active ? rfMod.morphMul : 1.0f) * (engMotionSharp ? engRate : 1.0f);
    anim.switchT += dt * (0.15f + (float)S.mixAmt * 0.002f);
    if (anim.kickWarp > 0.0f) { anim.kickWarp -= dt * 40.0f; if (anim.kickWarp < 0) anim.kickWarp = 0; }
  }
  // geometry
  Geom g;
  engineBuildEffective(effScene);
  geomFromScene(g, effScene);
  bool changed = !engHaveGeom || memcmp(&g, &lastGeom, sizeof(Geom)) != 0;
  uint32_t now = millis();
  if (engWant == KICK_FULL || !engHaveGeom) {
    RenderJob j; j.g = g; j.startStep = 8; j.endStep = 1; j.dissolve = 0; j.skipDone = 0; j.fresh = engFresh; j.sub = -1;
    renderSubmit(j); lastGeom = g; engHaveGeom = true; engWant = 0; engFresh = 0; engLastSubmit = now; engFullBusy = true;
    engFine = 0; engRate = 0.3f;                 // a new picture starts to move gently; the rate is found from there
  } else if (engWant == KICK_DRAG) {
    if (changed && (uint32_t)(now - engLastSubmit) >= 45) {
      RenderJob j; j.g = g; j.startStep = 8; j.endStep = 1; j.dissolve = 0; j.skipDone = 0; j.fresh = 0; j.sub = -1;
      renderSubmit(j); lastGeom = g; engLastSubmit = now;
      engFine = 0;
    }
    if (!changed) engWant = 0;
  } else if (changed) {
    const bool idle = renderIdle();
    if (idle || (rjDoneStep <= engMorphStep && (uint32_t)(now - engLastSubmit) > 1500)) {
      // Block size: a pass should take roughly 50 to 250 ms. Halving the block costs four times the work, so the
      // finer size is taken only when its pass will still fit (until r4 the two limits were closer than that
      // and the picture could jump between coarse and fine at every pass).
      const uint8_t was = engMorphStep;
      if (rjPassMs > 250 && engMorphStep < 8) engMorphStep = (uint8_t)(engMorphStep * 2);
      else if (idle && rjPassMs < 50 && engMorphStep > 1 && rjDoneStep == engMorphStep) engMorphStep = (uint8_t)(engMorphStep / 2);
      if (engMorphStep != was) engSub = 0;
      // Sharp mode: a motion pass refreshes one element of every block (blocks of 2 or 4), so the picture keeps its
      // full detail and its elements only differ in age. That looks right as long as little changes during one
      // round of passes, so the speed of the geometry follows what the board can draw: rjChanged of the finished
      // pass is the share of the elements that changed clearly since their last refresh.
      const bool fine = engMotionSharp && (engMorphStep == 2 || engMorphStep == 4);
      if (fine && idle && engFine && rjChanged != 255) {
        // small steps: the measure looks back over a whole round, so a quick correction would overshoot
        if (rjChanged > 56) engRate *= rjChanged > 120 ? 0.75f : 0.9f;           // more than 22 percent: slower
        else if (rjChanged < 26) engRate *= 1.04f;                                // less than 10 percent: faster
        engRate = fclampf(engRate, 0.05f, 1.0f);
      }
      if (!fine) engRate = engRate + 0.1f > 1.0f ? 1.0f : engRate + 0.1f;
      engFine = fine ? 1 : 0;
      RenderJob j; j.g = g; j.startStep = engMorphStep; j.endStep = engMorphStep; j.dissolve = 1; j.skipDone = 0; j.fresh = 0;
      j.sub = fine ? (int8_t)engSub : (int8_t)-1;
      if (fine) engSub = (uint8_t)((engSub + 1) % (engMorphStep * engMorphStep));
      renderSubmit(j); lastGeom = g; engLastSubmit = now;
    }
  } else if (renderIdle() && rjDoneStep > 1) {
    // the picture stands still: finish it to full detail. After interleaved passes every element is drawn again,
    // because the elements are of different age.
    RenderJob j; j.g = g; j.startStep = (uint8_t)(rjDoneStep / 2); j.endStep = 1; j.dissolve = 0; j.skipDone = engFine ? 0 : 1; j.fresh = 0; j.sub = -1;
    renderSubmit(j); engLastSubmit = now;
    engFine = 0;
  }
  if (engFullBusy && (renderIdle() || rjDoneStep == 1)) engFullBusy = false;
  // palettes and tables
  if (engPalDirty & 1) palBuild(S.pal[0], gradA);
  if (engPalDirty & 2) palBuild(S.pal[1], gradB);
  engPalDirty = 0;
  float bright = (float)cfgBrightCap * 0.01f * (rfMod.active ? rfMod.bright : 1.0f);
  float fastest = speedToRate(imax(S.speed[0], fldTwo ? S.speed[1] : 0)) * (rfMod.active ? rfMod.speedMul : 1.0f);
  if (fastest > 1.2f && cfgSafeLimit) bright *= 1.0f - (float)cfgSafeLimit * 0.005f * fclampf((fastest - 1.2f) / 1.8f, 0.0f, 1.0f);
  float ph0 = anim.phase[0], ph1 = anim.phase[1];
  if (engPhaseLock >= 0.0f) { ph0 = engPhaseLock; ph1 = 256.0f - engPhaseLock; }
  if (S.flowStyle == FLOW_PALINDROME) {            // run forward, then back again
    float a = ph0 / 192.0f; a -= (float)ifloor(a); ph0 = fabsq(a * 2.0f - 1.0f) * 192.0f;
    float b = ph1 / 192.0f; b -= (float)ifloor(b); ph1 = fabsq(b * 2.0f - 1.0f) * 192.0f;
  }
  float pulse = rfMod.active ? rfMod.pulse : 1.0f;
  int bm = (rfMod.active && rfMod.bandMul > 0 && !(S.locks & LOCK_PALETTE)) ? rfMod.bandMul : 0;
  lutBuild(lutA, gradA, S.pal[0], ph0, S.flowStyle, S.stepped != 0, fldPoint[0] != 0, anim.t, bright, pulse, bm);
  if (fldTwo) lutBuild(lutB, gradB, S.pal[1], ph1, S.flowStyle, S.stepped != 0, fldPoint[1] != 0, anim.t, bright, pulse, bm);
}

// stop the geometry task and wait until it rests (before the distance field or the field size changes)
static void engineHalt() {
  RenderJob j;
  memset(&j, 0, sizeof(j));
  j.sub = -1;
  engFine = 0;
  renderSubmit(j);
  for (int i = 0; i < 2000 && !renderIdle(); i++) halIdle(2);
  engHaveGeom = false;
}

static void engineBegin() {
  memset(&anim, 0, sizeof(anim));
  anim.modV = anim.modTarget = 1.0f;
  rfModNeutral();
  wave.on = 0;
  engPalDirty = 3; engHaveGeom = false; engWant = KICK_FULL;
  halWorkerStart(renderWorker);
}
