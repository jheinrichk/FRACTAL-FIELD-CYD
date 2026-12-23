// game.h - RECURSIVE DRIFT, a tube shooter inside a living fractal.
//
// The ship flies down a tube and stays at the bottom of the screen. A drag turns the tube and everything
// on its wall around the ship; while the stylus is down the ship fires up the tube.
//
// The wall is the fractal. While a game runs, the engine draws its patterns into a small texture instead
// of the full picture, and this file lays that texture on the tube point by point. The rest of the field
// block holds a map: the angle and the radius of every screen point of one quadrant (the other three are
// mirror images). Colour still comes from the engine's palette table, so palette travel, the flow styles
// and the RF colour response all act on the wall.
//
// A beat clock keeps the look moving: every bar two things change (palette, flow, the number of mirrored
// segments, twist, swirl, ribs, the shape of the pattern itself) and every fourth bar, and at every gate,
// the tube moves on to a new pattern.
//
// Collisions never use the picture. Everything that matters is a lane angle and a depth, so no change of
// colour or pattern can change what hits what.
#pragma once
#include "scratch.h"

enum { GS_BUILD, GS_INTRO, GS_PLAY, GS_CLEAR, GS_DONE, GS_LOST };

// ---------------------------------------------------------------- the tube
#define GT_CX 160            // the far end of the tube on screen
#define GT_CY 106
#define GT_RP 170.0f         // half width of the wall ring under the ship: wider than the screen
#define GT_YS 1.5f           // the tube is an ellipse, its height is 1/YS of its width
#define GT_ZK 3.0f           // depth to size: ring radius = RP / (1 + depth * ZK / 2)^2. Softer than true perspective,
                             // so far things are not too small and the texture is not squeezed as hard in the distance
#define GT_ZFAR 2.4f         // beyond this depth there is only the light at the end
#define GT_ZDARK 1.3f        // the wall has faded out here; nothing farther is drawn
#define GT_ZNEW 1.25f        // new things appear here
#define GT_TURN 0.018f       // radians per pixel of drag: about 350 pixels for a full turn
#define GT_SWAY_X 14         // the far end may wander this far (the map has this much margin)
#define GT_SWAY_Y 8
#define GT_MAPW 176          // quadrant map at full resolution
#define GT_MAPH 144
#define GT_RMAX 279.0f       // largest radius the map holds
#define GT_ROWS_Z 240.0f     // texture rows per unit of depth (for a texture 120 rows high)
#define GT_WRAP 12.0f        // the distance counter wraps here: a whole number of texture and rib periods
#define GT_MAX_ENT 30
#define GT_MAX_SHOT 16
#define GT_MAX_SPARK 28
#define GT_MAX_POP 5
#define GT_MAX_STREAK 10
#define GT_SHIELD 5
#define GT_HYPER_S 16.0f     // seconds a hypernode lasts
#define GT_NITRO_S 6.0f

enum { ET_NONE, ET_MITE, ET_WEAVER, ET_SHELL, ET_SPITTER, ET_THORN, ET_LIGHT, ET_CELL, ET_POD, ET_NITRO, ET_PRISM, ET_WARDEN, ET_COUNT };
struct GtKind {
  uint8_t  hp;        // hits it takes
  uint16_t pts;
  float    rad;       // half width on the wall, radians
  float    size;      // radius on screen at the ship, pixels
  float    crawl;     // its own speed toward the ship, depth units per second
  uint8_t  dmg;       // shield cells it costs
  uint8_t  shoot;     // can be shot
  uint8_t  pick;      // is collected by flying over it
};
static const GtKind GT_KIND[ET_COUNT] = {
  { 0, 0, 0.0f, 0.0f, 0.0f, 0, 0, 0 },
  { 1, 60, 0.15f, 10.0f, 0.10f, 1, 1, 0 },        // mite: rows, columns, spirals and rings
  { 2, 100, 0.17f, 12.0f, 0.06f, 1, 1, 0 },       // weaver: slides sideways while it comes
  { 5, 180, 0.22f, 16.0f, -0.10f, 2, 1, 0 },      // shell: slow and tough
  { 3, 220, 0.17f, 13.0f, 0.05f, 1, 1, 0 },       // spitter: stops and fires at the ship
  { 0, 35, 0.16f, 12.0f, 0.0f, 1, 0, 0 },         // thorn: cannot be shot
  { 0, 25, 0.20f, 5.0f, 0.0f, 0, 0, 1 },          // light: rows of ten
  { 0, 100, 0.24f, 10.0f, 0.0f, 0, 0, 1 },        // shield cell
  { 0, 100, 0.24f, 10.0f, 0.0f, 0, 0, 1 },        // weapon pod
  { 0, 100, 0.24f, 10.0f, 0.0f, 0, 0, 1 },        // nitro
  { 0, 500, 0.26f, 12.0f, 0.0f, 0, 0, 1 },        // prism: the hypernode
  { 60, 1200, 0.30f, 78.0f, 0.0f, 2, 1, 0 },      // warden
};
struct Ent { uint8_t type, hp, flag, grp, hit; float ang, z, a0, va, t, ph; float sx, sy, sr; };
struct Shot { uint8_t live, foe; float ang, z, va, zl, ta; float sx, sy, tx, ty, sr; };      // a bolt swings into the lane ta until depth zl, then flies straight
struct Gate { uint8_t live, gaps, passed; float z, ang, half, spin; };
struct Spark { float x, y, vx, vy; uint16_t col; uint8_t life; };
struct Pop { int16_t x, y; uint16_t col; uint8_t life; char txt[10]; };
struct Streak { float ang, z; int16_t x0, y0, x1, y1; };

// what the tube looks like now, and where each value is heading
struct Tube {
  float   twist, twistT;      // turn of the wall per unit of depth, radians
  float   swirl, swirlT;      // a wave of turn that runs along the tube
  float   swirlK, swirlPh, swirlV;
  float   spanMul, panPh, panV, fold;
  uint8_t seg, segNext;       // mirrored parts round the tube
  uint8_t rib;                // 0 none, 1 dark rings, 2 lit rings
  float   ribInv;             // 1 / spacing of the rings
  float   swayA, swayPh;
  float   roll;               // the tube turns by itself, radians per second
  int8_t  rollMode;           // 0 steady, 1 and -1 turning, 2 swaying
};

struct Game {
  uint8_t  state, stage, shield, weapon, mult, kills, place, gateN, stride;
  bool     active, holdFired, steer, bossDue, prismDone, failed, relaxed;
  int8_t   press, boss;
  int16_t  lastX;
  uint32_t score, scoreAtStage, seed;
  float    t, st, time;                      // seconds: in this state, of flight in this stage, of the whole game
  float    dist, speed, drive, intensity;
  float    rot, bank, turnAcc;
  float    fireT, inv, nitro, hyper, nova, shake, flash, pulse, beatT, placeT;
  uint16_t beat;
  float    flashT[3], flashRest, burstT;
  uint8_t  flashI, burstN;
  float    spawnAt, pickAt, prismAt, bossAt, bossHp0;
  int16_t  cxS, cyS, shipX, shipY;
  uint8_t  grp, grpGot[4], nOrder;
  Ent*     e;                                // the lists of things live in GtMem (heap, only while a game exists)
  uint8_t* order;                            // what to draw, far things first
  Shot*    s;
  Spark*   sp;
  Pop*     pop;
  Streak*  stk;
  Gate     gate;
  float    ringZ[3], ringV[3];
  int16_t  aimX[4], aimY[4];
  char     banner[24], sub[40];
  float    bannerT;
  uint16_t fps, fpsN;
  uint32_t fpsT0;
  uint8_t  hurtBy[ET_COUNT + 2];             // what has hit the ship in this game: by kind, then bolts, then gates
};
static Game gm;
static Tube tb;
static Rng gmR(1), gmFx(2);               // what comes down the tube; how the tube looks
static Scene gmBackup; static bool gmHaveBackup = false;
#define GM_BASE_SEED 0x52444654u          // "RDFT"

// tables of a running game: on the heap, only while a game exists
struct GtC { uint16_t row; int16_t tw; const uint16_t* lut; };
struct GtMem {
  uint16_t lut[11][256];      // 0..7 near to far, 8 a ring of light, 9 a lit rib, 10 the light at the far end
  GtC      ct[256];           // for each radius: texture row, turn and colour table of this frame
  float    zOf[256];          // depth of each radius
  uint8_t  col[1024];         // wall angle to texture column
  Ent      e[GT_MAX_ENT];     // everything on the wall
  Shot     s[GT_MAX_SHOT];
  Spark    sp[GT_MAX_SPARK];
  Pop      pop[GT_MAX_POP];
  Streak   stk[GT_MAX_STREAK];
  uint8_t  order[GT_MAX_ENT];
};
static GtMem* gtm = nullptr;
static uint8_t* gtMap = nullptr;          // inside the field block, after the texture
static int gtTW = 160, gtTH = 120, gtMW = GT_MAPW, gtMH = GT_MAPH;
static uint8_t gtHalf = 0;
static bool gtOn = false;                 // the field block is laid out for the game

// the patterns the tube passes through: presets of the composition engine, used as wall textures
#define GT_PLACES 22
static const uint8_t GT_PLACE[GT_PLACES] = { 0, 24, 11, 13, 4, 20, 1, 9, 14, 6, 3, 19, 25, 18, 7, 16, 10, 5, 17, 28, 12, 23 };

static const uint16_t GC_MITE = RGB565(0xFF, 0x48, 0xB0), GC_WEAVE = RGB565(0x40, 0xE0, 0xFF), GC_SHELL = RGB565(0xFF, 0x9A, 0x20), GC_SPIT = RGB565(0xFF, 0x50, 0x40),
                      GC_LIGHT = RGB565(0xFF, 0xF0, 0x80), GC_POD = RGB565(0xFF, 0xC8, 0x40), GC_NITRO = RGB565(0x60, 0xD8, 0xFF), GC_WARD = RGB565(0x58, 0x1C, 0x88);

static inline float gtAd(float a, float b) {          // a - b, brought into -pi..pi
  float d = a - b;
  return d - FF_TAU * (float)ifloor((d + FF_PI) * (1.0f / FF_TAU));
}
static inline float gtWrap(float a) { return a - FF_TAU * (float)ifloor(a * (1.0f / FF_TAU)); }
// how far the wall is turned at a depth. Zero at the ship, so the ship's lane is always straight below.
static inline float gtTwist(float z) {
  float t = tb.twist * z;
  if (z > 0.0f) { float k = z * 5.0f; if (k > 1.0f) k = 1.0f; t += tb.swirl * k * fSin(tb.swirlK * z - tb.swirlPh); }
  return t;
}
static inline float gtScale(float z) { float d = 1.0f + (z < -0.3f ? -0.3f : z) * (GT_ZK * 0.5f); return 1.0f / (d * d); }
// a lane angle, a depth and a height above the wall (0..1) to the screen
static void gtProj(float ang, float z, float h, float& x, float& y, float& s) {
  s = gtScale(z);
  const float phi = ang - gm.rot + 1.5707963f - gtTwist(z);
  const float r = GT_RP * (1.0f - h) * s;
  x = (float)gm.cxS + r * fCos(phi);
  y = (float)gm.cyS + r * fSin(phi) * (1.0f / GT_YS);
}

// ---------------------------------------------------------------- field block: texture and map
static void gtBuildMap() {
  const int step = gtHalf ? 2 : 1;
  const float cs = 255.0f / GT_RMAX;
  uint8_t* m = gtMap;
  for (int my = 0; my < gtMH; my++) {
    const float dy = ((float)(my * step) + 0.5f * (float)step) * GT_YS;
    for (int mx = 0; mx < gtMW; mx++) {
      const float dx = (float)(mx * step) + 0.5f * (float)step;
      const int a = (int)(atan2f(dy, dx) * (512.0f / FF_PI) + 0.5f);
      const int c = (int)(sqrtf(dx * dx + dy * dy) * cs);
      *m++ = (uint8_t)iclamp(a, 0, 255);
      *m++ = (uint8_t)iclamp(c, 0, 255);
    }
  }
  for (int c = 0; c < 256; c++) { const float r = ((float)c + 0.5f) / cs; gtm->zOf[c] = (sqrtf(GT_RP / r) - 1.0f) * (2.0f / GT_ZK); }
}
// Give the field block to the game: a small texture for the engine, the map behind it.
static bool gtFieldOn() {
  if (gtOn) return true;
  if (!gtm) gtm = (GtMem*)malloc(sizeof(GtMem));
  if (!gtm) return false;
  engineHalt();
  const int blk = FIELD_TIERS[fieldTier][0] * FIELD_TIERS[fieldTier][1];
  gtTW = 160; gtTH = 120; gtHalf = 0; gtMW = GT_MAPW; gtMH = GT_MAPH;
  if (blk < gtTW * gtTH + 2 * gtMW * gtMH) { gtHalf = 1; gtMW = GT_MAPW / 2; gtMH = GT_MAPH / 2; }      // smaller field: the tube is drawn in 2 x 2 blocks
  if (blk < gtTW * gtTH + 2 * gtMW * gtMH) { gtTW = 96; gtTH = 64; }
  fieldSetSize(gtTW, gtTH);
  gtMap = fld + gtTW * gtTH;
  gtBuildMap();
  wave.on = 0;
  engMotionSharp = 0;                    // the wall texture is small and changes in jumps: plain passes at full speed
  gtOn = true;
  return true;
}
// the lists of the game are part of the table block
static void gtBind() {
  memset(gtm->e, 0, sizeof(gtm->e)); memset(gtm->s, 0, sizeof(gtm->s)); memset(gtm->sp, 0, sizeof(gtm->sp));
  memset(gtm->pop, 0, sizeof(gtm->pop)); memset(gtm->stk, 0, sizeof(gtm->stk)); memset(gtm->order, 0, sizeof(gtm->order));
  gm.e = gtm->e; gm.s = gtm->s; gm.sp = gtm->sp; gm.pop = gtm->pop; gm.stk = gtm->stk; gm.order = gtm->order; gm.nOrder = 0;
}
static void gtFieldOff() {
  if (gtOn) { engineHalt(); fieldSetSize(FIELD_TIERS[fieldTier][0], FIELD_TIERS[fieldTier][1]); gtOn = false; engMotionSharp = cfg.motion == 0; }
  gm.e = nullptr; gm.s = nullptr; gm.sp = nullptr; gm.pop = nullptr; gm.stk = nullptr; gm.order = nullptr; gm.nOrder = 0;
  if (gtm) { free(gtm); gtm = nullptr; }
}

// ---------------------------------------------------------------- small effects
static void gtSpark(float x, float y, uint16_t col, int n, float v0) {
  for (int i = 0; i < GT_MAX_SPARK && n > 0; i++) if (!gm.sp[i].life) {
    const float a = (float)(halRand() % 628) * 0.01f, v = v0 * (0.4f + (float)(halRand() % 100) * 0.008f);
    Spark& p = gm.sp[i];
    p.x = x; p.y = y; p.vx = fCos(a) * v; p.vy = fSin(a) * v; p.col = col; p.life = (uint8_t)(9 + halRand() % 10);
    n--;
  }
}
static void gtPop(float x, float y, const char* txt, uint16_t col) {
  int best = 0;
  for (int i = 0; i < GT_MAX_POP; i++) { if (!gm.pop[i].life) { best = i; break; } if (gm.pop[i].life < gm.pop[best].life) best = i; }
  Pop& p = gm.pop[best];
  p.x = (int16_t)iclamp((int)x, 24, SCREEN_W - 24); p.y = (int16_t)iclamp((int)y, 30, 196); p.col = col; p.life = 26;
  snprintf(p.txt, sizeof(p.txt), "%s", txt);
}
static void gtBanner(const char* a, const char* b, float secs) {
  snprintf(gm.banner, sizeof(gm.banner), "%s", a);
  snprintf(gm.sub, sizeof(gm.sub), "%s", b ? b : "");
  gm.bannerT = secs;
}
static void gtRing(float z, float v) {               // a ring of light that runs along the wall
  for (int i = 0; i < 3; i++) if (gm.ringZ[i] < -0.5f) { gm.ringZ[i] = z; gm.ringV[i] = v; return; }
}
// A flash of the whole wall. Never more than three in any one second, and after three in close order a
// second of rest. Safe flash limit in the Settings scales it; GAME_STROBE 0 removes it.
static void gtFlash(float amt) {
#if GAME_STROBE
  if (gm.time < gm.flashRest) return;
  if (gm.time - gm.flashT[gm.flashI] < 1.0f) return;          // flashI is the oldest of the last three
  gm.flashT[gm.flashI] = gm.time;
  gm.flashI = (uint8_t)((gm.flashI + 1) % 3);
  if (gm.time - gm.flashT[gm.flashI] < 1.25f) gm.flashRest = gm.time + 1.0f;
  const float k = 1.0f - (float)cfgSafeLimit * 0.008f;
  if (amt * k > gm.flash) gm.flash = amt * k;
#else
  (void)amt;
#endif
}
static void gtScore(uint32_t pts, float x, float y, bool pop) {
  uint32_t v = pts * gm.mult;
  if (gm.hyper > 0.0f) v *= 3u;
  if (gm.nitro > 0.0f) v *= 2u;
  gm.score += v;
  if (pop) { char b[24]; snprintf(b, sizeof(b), "%lu", (unsigned long)v); gtPop(x, y, b, C_WHITE); }
}

// ---------------------------------------------------------------- the look of the tube
enum { GX_PAL, GX_FLOW, GX_SEG, GX_TWIST, GX_SWIRL, GX_RIB, GX_SPAN, GX_SWAY, GX_BAND, GX_WARP, GX_SHAPE, GX_ROLL, GX_COUNT };
static void gtMicro(int k) {
  Rng& r = gmFx;
  switch (k) {
    case GX_PAL: {
      int id = r.pick(PAL_COUNT);
      if (id == S.pal[0].id) id = (id + 1 + r.pick(PAL_COUNT - 1)) % PAL_COUNT;
      const uint8_t band = S.pal[0].band ? S.pal[0].band : 1;
      palFromDef(S.pal[0], id); S.pal[0].band = band; S.pal[0].interior = 1;
      enginePalChanged();
    } break;
    case GX_FLOW: S.flowStyle = (uint8_t)r.pick(FLOW_COUNT); S.dir[0] = r.pick(2) ? 1 : -1; S.speed[0] = (uint8_t)(48 + r.pick(24)); break;
    case GX_SEG: {
      static const uint8_t segs[8] = { 2, 4, 4, 6, 8, 8, 12, 16 };
      uint8_t n = segs[r.pick(8)];
      if (n == tb.seg) n = segs[(n + 3) & 7];
      tb.segNext = n;
    } break;
    case GX_TWIST: tb.twistT = r.pick(4) ? r.range(-2.6f, 2.6f) : 0.0f; break;
    case GX_SWIRL: tb.swirlT = r.pick(3) ? r.range(0.15f, 0.55f) : 0.0f; tb.swirlK = r.range(3.0f, 9.0f); tb.swirlV = r.range(-4.0f, 4.0f); break;
    case GX_RIB: { static const float per[4] = { 0.2f, 0.3f, 0.4f, 0.6f }; tb.rib = (uint8_t)r.pick(3); tb.ribInv = 1.0f / per[r.pick(4)]; } break;
    case GX_SPAN: tb.spanMul = r.range(0.55f, 1.0f); tb.panV = r.range(-0.9f, 0.9f); break;
    case GX_SWAY: tb.swayA = r.range(0.25f, 1.0f); break;
    case GX_BAND: S.pal[0].band = (uint8_t)(1 + r.pick(3)); enginePalChanged(); break;
    case GX_WARP: anim.kickWarp = 70.0f; break;                      // the pattern is pulled out of shape and settles again
    case GX_SHAPE: {
      Layer& L = S.L[0];
      switch (r.pick(5)) {
        case 0:  L.ripple = (uint8_t)(r.pick(4) * 14); break;
        case 1:  L.twist = (int8_t)(r.pick(81) - 40); break;
        case 2:  L.fold = (uint8_t)r.pick(3); break;
        case 3:  L.rot += r.range(-0.9f, 0.9f); break;
        default: L.tile = (uint8_t)(r.pick(3) ? 0 : 2 + r.pick(2)); break;
      }
    } break;
    default:                                                         // the tube turns by itself (from stage 2 on)
      if (gm.state == GS_PLAY && gm.stage >= 2 && gm.boss < 0) {
        static const int8_t modes[6] = { 0, 1, -1, 2, 0, 0 };
        const int8_t m = modes[r.pick(6)];
        if (m != tb.rollMode) { tb.rollMode = m; gtBanner(m == 0 ? "STEADY NOW" : (m == 2 ? "THE TUBE SWAYS" : "THE TUBE TURNS"), nullptr, 1.1f); }
      }
      break;
  }
}
// a new pattern for the wall
static void gtPlace(int idx) {
  PresetExtra e;
  Layer& L = S.L[0];
  gm.place = (uint8_t)(idx % GT_PLACES);
  presetGet(GT_PLACE[gm.place], L, e);
  L.polar = POL_NONE;                                 // the tube itself is the projection
  if (L.iters > 72) L.iters = 72;                     // the texture is small and is drawn again often
  S.mix = MIX_SINGLE; S.phaseOn = e.phaseOn; S.profile = PROF_GLIDE; S.hybridVar = 0; S.overlay = OVL_NONE;
  S.morph = (uint8_t)(gmFx.pick(3) ? 0 : 14 + gmFx.pick(18));
  S.spin = 0; S.breathe = 0; S.tileAnim = 0; S.autoVary = 0; S.locks = 0;
  S.speedMod = SMOD_NONE; S.stepped = 0; S.opposing = 0; S.hasSource = 0; S.focX = 0; S.focY = 0;
  engineFreshNext(); engineKick(KICK_FULL);
  gm.placeT = 1.8f;
}
// full = the next pattern; otherwise two things about the present one change
static void gtMood(bool full) {
  if (!full) { const int a = gmFx.pick(GX_COUNT), b = gmFx.pick(GX_COUNT); gtMicro(a); if (b != a) gtMicro(b); return; }
  gtPlace(gm.place + gm.stride);
  gtMicro(GX_PAL); gtMicro(GX_FLOW); gtMicro(GX_SEG); gtMicro(GX_TWIST); gtMicro(GX_SWIRL); gtMicro(GX_RIB); gtMicro(GX_SPAN);
  gtRing(GT_ZDARK, -(gm.speed * 2.0f + 1.4f));
}
static void gtTubeDefaults() {
  memset(&tb, 0, sizeof(tb));
  tb.seg = tb.segNext = 4; tb.fold = 1.0f; tb.spanMul = 1.0f; tb.swayA = 0.6f; tb.swirlK = 5.0f; tb.ribInv = 1.0f / 0.3f;
}
static void gtBeat(float dt) {
  const float bp = 60.0f / (float)GAME_BPM;
  gm.beatT += dt;
  if (gm.beatT < bp) return;
  gm.beatT -= bp;
  if (gm.beatT > bp) gm.beatT = 0.0f;
  gm.beat++;
  gm.pulse = 1.0f;
  if (gm.state == GS_BUILD || gm.state == GS_DONE || gm.state == GS_LOST) return;      // under a panel the look rests
  if ((gm.beat & 3) == 0) {                                                             // a new bar
    gtRing(GT_ZDARK, -(gm.speed * 2.0f + 0.9f));
    gtMood((gm.beat & 15) == 0);
  } else if (gm.state == GS_CLEAR && (gm.beat & 1) == 0) gtMood(false);
}
static void gtTubeTick(float dt) {
  const float k = fclampf(dt * 2.5f, 0.0f, 1.0f);
  tb.twist += (tb.twistT - tb.twist) * k;
  tb.swirl += (tb.swirlT - tb.swirl) * k;
  tb.swirlPh = gtWrap(tb.swirlPh + tb.swirlV * dt);
  if (tb.seg != tb.segNext) { tb.fold -= dt * 7.0f; if (tb.fold <= 0.0f) { tb.fold = 0.0f; tb.seg = tb.segNext; } }      // the segments fold shut, change, and open
  else if (tb.fold < 1.0f) { tb.fold += dt * 4.0f; if (tb.fold > 1.0f) tb.fold = 1.0f; }
  tb.panPh = gtWrap(tb.panPh + tb.panV * dt);
  tb.swayPh += dt; if (tb.swayPh > 1000.0f) tb.swayPh -= 1000.0f;
  // the tube turns by itself; the ship is carried round the wall
  float want = 0.0f;
  if (gm.state == GS_PLAY && tb.rollMode) {
    const float base = fclampf(0.16f + 0.04f * (float)gm.stage, 0.0f, 0.45f);
    want = tb.rollMode == 2 ? base * 1.5f * fSin(gm.time * 0.8f) : base * (float)tb.rollMode;
    if (gm.gate.live && gm.gate.z < 0.5f) want *= 0.5f;
  }
  tb.roll += (want - tb.roll) * fclampf(dt * 1.6f, 0.0f, 1.0f);
  gm.rot = gtWrap(gm.rot + tb.roll * dt);
  // where the far end is: a slow wander, and a shake after a hit
  float sx = tb.swayA * (9.0f * fSin(tb.swayPh * 0.83f) + 4.0f * fSin(tb.swayPh * 2.1f));
  float sy = tb.swayA * 5.0f * fSin(tb.swayPh * 1.13f + 1.0f);
  if (gm.shake > 0.0f) {
    sx += gm.shake * ((float)(halRand() % 200) * 0.01f - 1.0f) * 7.0f; sy += gm.shake * ((float)(halRand() % 200) * 0.01f - 1.0f) * 5.0f;
    gm.shake -= dt * 3.0f;
  }
  gm.cxS = (int16_t)(GT_CX + iclamp((int)sx, -GT_SWAY_X, GT_SWAY_X));
  gm.cyS = (int16_t)(GT_CY + iclamp((int)sy, -GT_SWAY_Y, GT_SWAY_Y));
  gm.shipX = gm.cxS; gm.shipY = (int16_t)(gm.cyS + (int)(GT_RP * 0.83f / GT_YS));
  gm.dist += gm.speed * dt;
  if (gm.dist >= GT_WRAP) gm.dist -= GT_WRAP;
  for (int i = 0; i < 3; i++) if (gm.ringZ[i] > -0.5f) { gm.ringZ[i] += gm.ringV[i] * dt; if (gm.ringZ[i] < -0.14f || gm.ringZ[i] > GT_ZDARK + 0.05f) gm.ringZ[i] = -1.0f; }
  if (gm.pulse > 0.0f) { gm.pulse -= dt * 3.2f; if (gm.pulse < 0.0f) gm.pulse = 0.0f; }
  if (gm.flash > 0.0f) { gm.flash -= dt * 6.0f; if (gm.flash < 0.0f) gm.flash = 0.0f; }
  if (gm.burstN) { gm.burstT -= dt; if (gm.burstT <= 0.0f) { gtFlash(1.0f); gm.burstN--; gm.burstT = 0.2f; } }
  if (gm.placeT > 0.0f) gm.placeT -= dt;
  if (gm.bannerT > 0.0f) gm.bannerT -= dt;
}
// the tables of this frame: colour by depth, and for every radius its texture row and its turn
static void gtFrameTables() {
  GtMem& M = *gtm;
  static const uint8_t FOGW[8] = { 32, 29, 25, 21, 16, 11, 7, 3 };
  const bool inv = gm.hyper > 0.0f;
  const float kSafe = 1.0f - (float)cfgSafeLimit * 0.006f;
  const float br = 1.0f - 0.16f * kSafe * (1.0f - gm.pulse);            // the wall breathes with the beat
  const uint32_t fl = (uint32_t)(gm.flash * 20.0f);
  for (int f = 0; f < 8; f++) {
    const uint32_t w = (uint32_t)((float)FOGW[f] * br);
    uint16_t* d = M.lut[f];
    for (int i = 0; i < 256; i++) {
      uint16_t c = lutA[i];
      if (inv) c = (uint16_t)~c;
      c = blend565(C_BLACK, c, w);
      if (fl) c = blend565(c, C_WHITE, fl);
      d[i] = c;
    }
  }
  const uint16_t ribCol = ACCENTS[1 + (gm.beat >> 2) % 7];
  uint16_t mc = lutA[(uint8_t)(40u + gm.beat * 29u)];
  if (inv) mc = (uint16_t)~mc;
  mc = blend565(mc, C_WHITE, 8u + (uint32_t)(gm.pulse * 14.0f));
  for (int i = 0; i < 256; i++) {
    uint16_t c = lutA[i];
    if (inv) c = (uint16_t)~c;
    M.lut[8][i] = blend565(c, C_WHITE, 18);
    M.lut[9][i] = blend565(c, ribCol, 22);
    M.lut[10][i] = mc;
  }
  // wall angle to texture column: seg mirrored parts round the tube, each showing span columns
  {
    float span = (float)(gtTW * 4) / (float)tb.seg;
    if (span > (float)(gtTW - 1)) span = (float)(gtTW - 1);
    span *= tb.spanMul * (0.06f + 0.94f * tb.fold) * (1.0f + 0.08f * fSin(gm.time * 1.3f));
    span = fclampf(span, 2.0f, (float)(gtTW - 1));
    const float lo = (0.5f + 0.5f * fSin(tb.panPh)) * ((float)(gtTW - 1) - span);
    const uint32_t spanQ = (uint32_t)(span * 64.0f), loQ = (uint32_t)(lo * 65536.0f), m = tb.seg;
    for (uint32_t u = 0; u < 1024u; u++) {
      const uint32_t q = u * m;
      uint32_t fr = q & 1023u;
      if ((q >> 10) & 1u) fr = 1023u - fr;
      M.col[u] = (uint8_t)((loQ + fr * spanQ) >> 16);
    }
  }
  const float rowsZ = GT_ROWS_Z * (float)gtTH / 120.0f;
  const int per = 2 * gtTH;
  float scroll = gm.dist * rowsZ;
  scroll -= (float)per * (float)ifloor(scroll / (float)per);
  const float rotB = gm.rot - 1.5707963f;
  for (int c = 0; c < 256; c++) {
    GtC& e = M.ct[c];
    const float z = M.zOf[c];
    if (z > GT_ZFAR) { e.row = 0; e.tw = 0; e.lut = M.lut[10]; continue; }
    const int k = (int)(z * rowsZ + scroll + (float)(per * 2)) % per;
    e.row = (uint16_t)((k < gtTH ? k : per - 1 - k) * gtTW);
    e.tw = (int16_t)((rotB + gtTwist(z)) * 162.9747f);
    const int f = iclamp((int)((z - 0.05f) * 6.5f), 0, 7);
    const uint16_t* L = M.lut[f];
    if (tb.rib) {
      float q = (z + gm.dist) * tb.ribInv;
      q -= (float)ifloor(q);
      if (q < 0.07f) L = (tb.rib == 2) ? M.lut[9] : M.lut[imin(7, f + 4)];
    }
    for (int j = 0; j < 3; j++) if (gm.ringZ[j] > -0.5f && fabsq(z - gm.ringZ[j]) < 0.007f + z * 0.04f) L = M.lut[8];
    e.lut = L;
  }
}
// The wall, point by point: map -> turn -> texture -> colour. This loop runs 76,800 times a frame, so it is
// kept out of line and works with running pointers. The angle of a point is 512 + a, 512 - a, 1024 - a or a,
// depending on the quadrant; a and the radius come from the map.
#define GT_RUN(ANGLE, MSTEP) \
  do { const GtC* e = ct + m[1]; *d++ = e->lut[tex[e->row + col[(unsigned)(ANGLE (int)m[0] + e->tw) & 1023u]]]; m += (MSTEP); } while (d != de)
static void __attribute__((noinline)) gtBlit(Gfx& g) {
  const GtC* const ct = gtm->ct;
  const uint8_t* const col = gtm->col;
  const uint8_t* const tex = fld;
  const int cx = gm.cxS, cy = gm.cyS;
  const int xa = g.cx, xb = g.cx + g.cw;
  const int xl = xb < cx ? xb : cx;                     // where the part left of the far end stops
  const int xr = xa > cx ? xa : cx;                     // where the part right of it starts
  for (int y = g.cy; y < g.cy + g.ch; y++) {
    uint16_t* const dst = g.row(y);
    const bool up = y < cy;
    int my = up ? cy - 1 - y : y - cy;
    if (gtHalf) {                                       // half map: every entry serves a block of 2 x 2 points
      my >>= 1;
      if (my >= gtMH) my = gtMH - 1;
      const uint8_t* mrow = gtMap + (size_t)my * (size_t)gtMW * 2u;
      const int sg = up ? 1 : -1, baseR = up ? 1024 : 0;
      for (int x = xa; x < xl; x++) {
        const uint8_t* m = mrow + (((cx - 1 - x) >> 1) << 1);
        const GtC* e = ct + m[1];
        dst[x] = e->lut[tex[e->row + col[(unsigned)(512 + sg * (int)m[0] + e->tw) & 1023u]]];
      }
      for (int x = xr; x < xb; x++) {
        const uint8_t* m = mrow + (((x - cx) >> 1) << 1);
        const GtC* e = ct + m[1];
        dst[x] = e->lut[tex[e->row + col[(unsigned)(baseR - sg * (int)m[0] + e->tw) & 1023u]]];
      }
      continue;
    }
    if (my >= gtMH) my = gtMH - 1;
    const uint8_t* mrow = gtMap + (size_t)my * (size_t)gtMW * 2u;
    if (xa < xl) {
      uint16_t* d = dst + xa; uint16_t* const de = dst + xl;
      const uint8_t* m = mrow + 2 * (cx - 1 - xa);
      if (up) GT_RUN(512 +, -2); else GT_RUN(512 -, -2);
    }
    if (xr < xb) {
      uint16_t* d = dst + xr; uint16_t* const de = dst + xb;
      const uint8_t* m = mrow + 2 * (xr - cx);
      if (up) GT_RUN(1024 -, 2); else GT_RUN(0 +, 2);
    }
  }
}
#undef GT_RUN

// ---------------------------------------------------------------- things in the tube
static Ent* gtAdd(uint8_t type, float ang, float z) {
  for (int i = 0; i < GT_MAX_ENT; i++) if (!gm.e[i].type) {
    Ent& e = gm.e[i];
    memset(&e, 0, sizeof(e));
    e.type = type; e.hp = GT_KIND[type].hp; e.ang = e.a0 = ang; e.z = z; e.ph = gmR.range(0.0f, FF_TAU);
    return &e;
  }
  return nullptr;
}
static void gtBolt(float ang, float z, float target) {
  for (int i = 0; i < GT_MAX_SHOT; i++) if (!gm.s[i].live) {
    Shot& s = gm.s[i];
    memset(&s, 0, sizeof(s));
    s.live = 1; s.foe = 1; s.ang = ang; s.z = z;
    s.zl = z * 0.6f; s.ta = target;
    s.va = gtAd(target, ang) * (gm.speed * 0.5f + 0.7f) / (z > 0.1f ? z * 0.4f : 0.04f);
    return;
  }
}
static bool gtGateSafe(const Gate& G, float a) {
  for (int k = 0; k < G.gaps; k++) if (fabsq(gtAd(a, G.ang + (float)k * FF_TAU / (float)G.gaps)) < G.half) return true;
  return false;
}
static uint16_t gtColorOf(uint8_t type) {
  switch (type) {
    case ET_MITE: return GC_MITE; case ET_WEAVER: return GC_WEAVE; case ET_SHELL: return GC_SHELL; case ET_SPITTER: return GC_SPIT;
    case ET_LIGHT: return GC_LIGHT; case ET_CELL: return C_GOOD; case ET_POD: return GC_POD; case ET_NITRO: return GC_NITRO; default: return C_WHITE;
  }
}
static void gmFinishStage();
static void gtHurt(int dmg, int by) {
  if (gm.inv > 0.0f || gm.hyper > 0.0f || gm.state != GS_PLAY) return;
  if (gm.hurtBy[by] < 255) gm.hurtBy[by]++;
  gm.inv = 1.3f; gm.shake = 1.0f; gm.mult = 1; gm.kills = 0; gm.drive *= 0.5f;
  gtFlash(0.6f);
  gtSpark((float)gm.shipX, (float)gm.shipY, C_WARN, 10, 120.0f);
  if (cfg.gameRelaxed) { gm.relaxed = true; return; }  // relaxed play: the shield does not go down, and this game sets no high score
  gm.shield = (uint8_t)(gm.shield > dmg ? gm.shield - dmg : 0);
  if (!gm.shield) {
    gm.state = GS_LOST; gm.t = 0.0f; gm.nitro = 0.0f; gm.steer = false;
    gtSpark((float)gm.shipX, (float)gm.shipY, C_WHITE, 14, 160.0f);
    if (!gm.relaxed && gm.score > cfg.gameHigh) { cfg.gameHigh = gm.score; cfgSave(); }
  }
}
static void gtKill(Ent& e) {
  const GtKind& K = GT_KIND[e.type];
  gtScore(K.pts, e.sx, e.sy, K.pts >= 100);
  gtSpark(e.sx, e.sy, gtColorOf(e.type), 5 + (int)(K.size * 0.3f), 100.0f);
  gm.nova = fclampf(gm.nova + 3.0f + (float)K.hp * 1.5f, 0.0f, 100.0f);
  gm.drive = fclampf(gm.drive + 0.035f, 0.0f, 1.0f);
  if (++gm.kills >= 8) {
    gm.kills = 0;
    if (gm.mult < 9) { gm.mult++; char b[6]; snprintf(b, sizeof(b), "x%d", gm.mult); gtPop((float)gm.shipX, (float)gm.shipY - 34.0f, b, C_MINT); }
  }
  const bool warden = e.type == ET_WARDEN;
  e.type = ET_NONE;
  if (warden) {
    gm.boss = -1;
    for (int i = 0; i < 3; i++) gtSpark(e.sx, e.sy, ACCENTS[1 + i * 2], 8, 170.0f);
    for (int i = 0; i < GT_MAX_SHOT; i++) if (gm.s[i].foe) gm.s[i].live = 0;
    gm.burstN = 3; gm.burstT = 0.0f;
    gmFinishStage();
  }
}
static void gtCollect(Ent& e) {
  const GtKind& K = GT_KIND[e.type];
  gtSpark(e.sx, e.sy, gtColorOf(e.type), e.type == ET_LIGHT ? 2 : 8, 80.0f);
  switch (e.type) {
    case ET_LIGHT: {
      gtScore(K.pts, e.sx, e.sy, false);
      gm.nova = fclampf(gm.nova + 1.5f, 0.0f, 100.0f);
      uint8_t& n = gm.grpGot[e.grp & 3];
      if (++n == 10) { gtScore(500, (float)gm.shipX, (float)gm.shipY - 40.0f, true); gm.nova = fclampf(gm.nova + 10.0f, 0.0f, 100.0f); gtRing(0.0f, 2.6f); }
    } break;
    case ET_CELL:  gtScore(K.pts, e.sx, e.sy, false); if (gm.shield < GT_SHIELD) gm.shield++; gtPop((float)gm.shipX, (float)gm.shipY - 34.0f, "SHIELD", C_GOOD); break;
    case ET_POD:   gtScore(K.pts, e.sx, e.sy, false); if (gm.weapon < 3) gm.weapon++; gtPop((float)gm.shipX, (float)gm.shipY - 34.0f, "WEAPON", GC_POD); break;
    case ET_NITRO: gtScore(K.pts, e.sx, e.sy, false); gm.nitro = GT_NITRO_S; gtPop((float)gm.shipX, (float)gm.shipY - 34.0f, "NITRO", GC_NITRO); gtRing(0.0f, 3.0f); break;
    default:                                           // the prism: colours turn over, triple points, nothing can hurt the ship
      gtScore(K.pts, e.sx, e.sy, true);
      gm.hyper = GT_HYPER_S; gm.inv = 0.0f;
      gtBanner("HYPERNODE", "Triple points. Nothing can hurt you.", 1.6f);
      gtFlash(0.8f); gtMood(true);
      break;
  }
}
static void gtNova() {
  if (gm.state != GS_PLAY || gm.nova < 100.0f) return;
  gm.nova = 0.0f; gm.shake = 0.5f;
  gtFlash(0.8f); gtRing(0.0f, 2.8f);
  for (int i = 0; i < GT_MAX_SHOT; i++) if (gm.s[i].foe) gm.s[i].live = 0;
  for (int i = 0; i < GT_MAX_ENT; i++) {
    Ent& e = gm.e[i];
    if (!e.type || GT_KIND[e.type].pick || e.z > 1.1f) continue;
    if (e.type == ET_THORN) { gtSpark(e.sx, e.sy, C_WHITE, 4, 80.0f); e.type = ET_NONE; continue; }
    const int d = e.type == ET_WARDEN ? 12 : 6;
    e.hit = 4;
    if (e.hp > d) e.hp = (uint8_t)(e.hp - d); else gtKill(e);
  }
}
// ---- what the stage sends down the tube
static void gtFormation() {
  const float in = fclampf(gm.intensity, 0.0f, 1.0f);
  const float base = gm.rot + gmR.range(-1.3f, 1.3f);
  const int st = gm.stage;
  const int w[9] = { 4, 3, 3, (st >= 2 || gm.st > 12.0f) ? 3 : 0, gm.st > 8.0f ? 3 : 0, (st >= 2 || gm.st > 30.0f) ? 2 : 0, (st >= 2 || gm.st > 40.0f) ? 2 : 0, 3, st >= 3 ? 2 : 0 };
  int total = 0;
  for (int i = 0; i < 9; i++) total += w[i];
  int pick = gmR.pick(total), kind = 0;
  while (kind < 8 && pick >= w[kind]) { pick -= w[kind]; kind++; }
  switch (kind) {
    case 0: {                                          // a row across the wall
      const int n = 3 + (int)(in * 3.0f);
      const float drift = gmR.pick(2) ? 0.0f : (gmR.pick(2) ? 0.3f : -0.3f);
      for (int i = 0; i < n; i++) { Ent* e = gtAdd(ET_MITE, base + ((float)i - (float)(n - 1) * 0.5f) * 0.34f, GT_ZNEW); if (e) e->va = drift; }
    } break;
    case 1: {                                          // a column down one lane, often the ship's own
      const int n = 4 + (int)(in * 3.0f);
      const float lane = gmR.pick(2) ? gm.rot : base;
      for (int i = 0; i < n; i++) gtAdd(ET_MITE, lane, GT_ZNEW + (float)i * 0.09f);
    } break;
    case 2: {                                          // a spiral
      const int n = 7 + (int)(in * 4.0f);
      const float dir = gmR.pick(2) ? 0.42f : -0.42f;
      for (int i = 0; i < n; i++) gtAdd(ET_MITE, base + dir * (float)i, GT_ZNEW + (float)i * 0.075f);
    } break;
    case 3: {
      const int n = 2 + (in > 0.6f ? 1 : 0);
      for (int i = 0; i < n; i++) { Ent* e = gtAdd(ET_WEAVER, base + (float)i * 1.1f, GT_ZNEW + (float)i * 0.12f); if (e) e->va = gmR.range(-0.3f, 0.3f); }
    } break;
    case 4: {                                          // thorns: a lane must be found between them
      const int n = 2 + (int)(in * 3.0f);
      float a = gm.rot + gmR.range(-0.5f, 0.5f);
      for (int i = 0; i < n; i++) { gtAdd(ET_THORN, a, GT_ZNEW + gmR.range(0.0f, 0.08f)); a += gmR.range(0.5f, 0.85f); }
    } break;
    case 5:
      gtAdd(ET_SHELL, base, GT_ZNEW);
      gtAdd(ET_MITE, base - 0.42f, GT_ZNEW + 0.04f); gtAdd(ET_MITE, base + 0.42f, GT_ZNEW + 0.04f);
      break;
    case 6: {
      const int n = 1 + (in > 0.7f ? 1 : 0);
      for (int i = 0; i < n; i++) { Ent* e = gtAdd(ET_SPITTER, base + (float)i * 2.0f, GT_ZNEW); if (e) { e->a0 = 0.0f; e->va = 0.6f; } }
    } break;
    case 7: {                                          // ten lights to fly over
      const float step = gmR.range(-0.13f, 0.13f);
      gm.grp++; gm.grpGot[gm.grp & 3] = 0;
      for (int i = 0; i < 10; i++) { Ent* e = gtAdd(ET_LIGHT, base + step * (float)i, GT_ZNEW + (float)i * 0.065f); if (e) e->grp = gm.grp; }
    } break;
    default: {                                         // a turning ring with one way through
      const float spin = gmR.pick(2) ? 0.4f : -0.4f;
      for (int i = 1; i < 10; i++) { Ent* e = gtAdd(ET_MITE, base + (float)i * (FF_TAU / 10.0f), GT_ZNEW); if (e) e->va = spin; }
    } break;
  }
}
static void gtDirector(float dt) {
  const float T = (float)GAME_STAGE_S;
  gm.st += dt;
  float rfBoost = 0.0f;
  if (cfg.gameRf) rfBoost = fclampf(rf.nets * 0.012f + rf.bleRate * 0.002f, 0.0f, 0.25f);      // RF challenge: a busy band sends more
  gm.intensity = 0.30f + 0.07f * (float)(gm.stage - 1) + 0.35f * fclampf(gm.st / T, 0.0f, 1.0f) + rfBoost;
  if (gm.st >= gm.pickAt) {                            // something to collect, also while the warden is there
    uint8_t type = ET_NITRO;
    const int r = gmR.pick(10);
    if (gm.weapon < 3 && r < 4) type = ET_POD; else if (gm.shield < GT_SHIELD && r < 7) type = ET_CELL;
    gtAdd(type, gm.rot + gmR.range(-0.9f, 0.9f), GT_ZNEW);
    gm.pickAt = gm.st + 7.0f + gmR.range(0.0f, 4.0f);
  }
  if (gm.boss >= 0) return;                            // the warden runs the rest of the stage
  if (gm.st >= T) {
    if (!gm.bossDue) { gm.bossDue = true; gm.bossAt = gm.st + 2.6f; gtBanner("WARDEN", "Its core takes triple while it shines.", 1.8f); tb.rollMode = 0; }
    else if (gm.st >= gm.bossAt) {
      Ent* e = gtAdd(ET_WARDEN, gm.rot + FF_PI, GT_ZNEW);
      if (e) { e->hp = (uint8_t)imin(240, 30 + 8 * gm.stage); gm.bossHp0 = (float)e->hp; e->va = 1.5f; e->a0 = 4.0f; gm.boss = (int8_t)(e - gm.e); gtMood(true); }
    }
    return;
  }
  if (gm.gateN < 5 && !gm.gate.live && gm.st >= (float)(gm.gateN + 1) * T / 6.0f) {
    Gate& G = gm.gate;
    G.live = 1; G.passed = 0; G.z = GT_ZNEW;
    G.gaps = (uint8_t)((gm.stage >= 3 && gmR.pick(5) < 2) ? 2 : 1);
    G.half = G.gaps == 2 ? 0.40f : fclampf(0.84f - 0.05f * (float)gm.stage, 0.44f, 0.8f);
    G.ang = gm.rot + (gmR.pick(2) ? 1.0f : -1.0f) * gmR.range(0.7f, 1.7f);
    G.spin = gm.stage >= 2 ? gmR.range(-0.45f, 0.45f) : 0.0f;
    gm.gateN++;
    if (gm.spawnAt < gm.st + 1.1f) gm.spawnAt = gm.st + 1.1f;
  }
  if (gm.st >= gm.spawnAt) {
    gtFormation();
    gm.spawnAt = gm.st + (1.55f - 0.75f * fclampf(gm.intensity, 0.0f, 1.0f)) * (gm.nitro > 0.0f ? 0.75f : 1.0f);
  }
  if (!gm.prismDone && gm.st >= gm.prismAt) { gm.prismDone = true; gtAdd(ET_PRISM, gm.rot + gmR.range(-1.2f, 1.2f), GT_ZNEW); }
}
static void gtWarden(Ent& e, float dt) {
  if (e.z > 0.5f) { e.z -= 0.45f * dt; if (e.z < 0.5f) e.z = 0.5f; }
  const float left = (float)e.hp / gm.bossHp0;
  const int phase = left > 0.6f ? 0 : (left > 0.28f ? 1 : 2);
  if (phase < 2) {                                     // it swings to and fro across the ship's lane; at the end it circles
    const float want = gm.rot + (0.8f + 0.3f * (float)phase) * fSin(e.t * (0.7f + 0.3f * (float)phase));
    e.ang += gtAd(want, e.ang) * fclampf(dt * 2.2f, 0.0f, 1.0f);
  } else e.ang += (1.5f + 0.1f * (float)gm.stage) * dt * (e.ph > FF_PI ? 1.0f : -1.0f);
  e.ang = gtWrap(e.ang);
  if (e.z > 0.5f) return;
  e.va -= dt;                                          // va is its fire clock, a0 the clock of its escorts
  if (e.va <= 0.0f) {
    const int n = 1 + 2 * imin(phase, gm.stage);      // one, three or five bolts; in stage 1 never five
    for (int k = 0; k < n; k++) gtBolt(e.ang, e.z, gm.rot + ((float)k - (float)(n - 1) * 0.5f) * 0.3f);
    e.va = fclampf(1.4f - 0.25f * (float)phase - 0.03f * (float)gm.stage, 0.6f, 2.0f);
  }
  e.a0 -= dt;
  if (e.a0 <= 0.0f) {
    e.a0 = 5.5f - (float)phase;
    for (int i = -1; i <= 1; i++) gtAdd(ET_MITE, gm.rot + (float)i * 0.5f + FF_PI * 0.5f * (gmR.pick(2) ? 1.0f : -1.0f), GT_ZNEW);
  }
}
static inline bool gtSilver(const Ent& e) { return fmodf(e.t, 5.0f) > 3.8f; }

static void gtPlay(float dt) {
  gtDirector(dt);
  if (gm.nitro > 0.0f) gm.nitro -= dt;
  if (gm.hyper > 0.0f) { gm.hyper -= dt; if (gm.hyper <= 0.0f) { gm.hyper = 0.0f; gm.inv = 1.0f; gtMood(true); } }      // the colours turn back
  if (gm.inv > 0.0f) gm.inv -= dt;
  gm.drive -= gm.drive * 0.05f * dt;
  // fire while the stylus is down
  gm.fireT -= dt;
  if (touch.down && gm.steer && gm.fireT <= 0.0f) {
    static const float o2[2] = { -0.085f, 0.085f }, o3[3] = { 0.0f, -0.17f, 0.17f };
    const int n = iclamp(gm.weapon, 1, 3);
    for (int k = 0; k < n; k++)
      for (int i = 0; i < GT_MAX_SHOT; i++) if (!gm.s[i].live) {
        Shot& s = gm.s[i];
        memset(&s, 0, sizeof(s));
        s.live = 1; s.ang = gm.rot + (n == 1 ? 0.0f : (n == 2 ? o2[k] : o3[k])); s.z = 0.03f;
        break;
      }
    gm.fireT = gm.hyper > 0.0f ? 0.10f : 0.16f;
  }
  // everything on the wall comes nearer
  for (int i = 0; i < GT_MAX_ENT; i++) {
    Ent& e = gm.e[i];
    if (!e.type) continue;
    const GtKind& K = GT_KIND[e.type];
    e.t += dt;
    if (e.hit) e.hit--;
    const float dz = (gm.speed + K.crawl) * dt;
    switch (e.type) {
      case ET_WEAVER: e.a0 += e.va * dt; e.ang = e.a0 + 0.55f * fSin(e.t * 2.6f + e.ph); e.z -= dz; break;
      case ET_SPITTER:                                 // a0 is the time it has stood, va the time of its next shot
        if (!(e.flag & 2) && e.z <= 0.62f) {
          e.z = 0.62f; e.a0 += dt;
          if (e.a0 >= e.va) { gtBolt(e.ang, e.z, gm.rot); e.va += 1.05f; }
          if (e.a0 > 3.4f) e.flag |= 2;
        } else e.z -= dz;
        break;
      case ET_WARDEN: gtWarden(e, dt); break;
      default: e.ang += e.va * dt; e.z -= dz; break;
    }
    if (!(e.flag & 1) && e.z <= (K.pick ? 0.05f : 0.03f)) {          // it reaches the ship
      e.flag |= 1;
      if (fabsq(gtAd(e.ang, gm.rot)) < K.rad) {
        if (K.pick) { gtCollect(e); e.type = ET_NONE; continue; }
        if (gm.hyper > 0.0f && K.shoot) { gtKill(e); continue; }
        gtSpark(e.sx, e.sy, gtColorOf(e.type), 6, 100.0f);
        gtHurt(K.dmg, e.type);
        e.type = ET_NONE;
        continue;
      }
      if (e.type == ET_THORN) gtScore(K.pts, 0.0f, 0.0f, false);      // turned away in time
    }
    if (e.z < -0.11f) e.type = ET_NONE;
  }
  // the gate
  if (gm.gate.live) {
    Gate& G = gm.gate;
    G.z -= gm.speed * dt; G.ang = gtWrap(G.ang + G.spin * dt);
    if (!G.passed && G.z <= 0.02f) {
      G.passed = 1;
      if (gtGateSafe(G, gm.rot)) { gtScore(150, (float)gm.shipX, (float)gm.shipY - 40.0f, true); gm.nova = fclampf(gm.nova + 12.0f, 0.0f, 100.0f); }
      else gtHurt(1, ET_COUNT + 1);
      gtFlash(0.5f);
      if (gm.state == GS_PLAY) gtMood(true);                            // every gate leads into another pattern
    }
    if (G.z < -0.13f) G.live = 0;
  }
  // shots
  for (int i = 0; i < GT_MAX_SHOT; i++) {
    Shot& s = gm.s[i];
    if (!s.live) continue;
    if (s.foe) {
      s.z -= (gm.speed * 0.5f + 0.7f) * dt;
      if (s.z > s.zl) s.ang += s.va * dt; else s.ang = s.ta;
      if (s.z <= 0.03f) { if (fabsq(gtAd(s.ang, gm.rot)) < 0.11f) gtHurt(1, ET_COUNT); s.live = 0; }
      continue;
    }
    const float z0 = s.z, z1 = s.z + 3.4f * dt;
    int hitE = -1, hitS = -1;
    float hz = 9.0f;
    for (int j = 0; j < GT_MAX_ENT; j++) {
      const Ent& e = gm.e[j];
      if (!e.type || (e.flag & 1) || !(GT_KIND[e.type].shoot || e.type == ET_THORN)) continue;
      if (e.z < z0 - 0.04f || e.z > z1 + 0.04f || e.z >= hz) continue;
      if (fabsq(gtAd(e.ang, s.ang)) < GT_KIND[e.type].rad + 0.03f) { hitE = j; hz = e.z; }
    }
    for (int j = 0; j < GT_MAX_SHOT; j++) {
      const Shot& b = gm.s[j];
      if (!b.live || !b.foe || b.z < z0 - 0.04f || b.z > z1 + 0.04f || b.z >= hz) continue;
      if (fabsq(gtAd(b.ang, s.ang)) < 0.13f) { hitS = j; hitE = -1; hz = b.z; }
    }
    if (hitS >= 0) { gtSpark(gm.s[hitS].sx, gm.s[hitS].sy, C_WARN, 3, 60.0f); gm.s[hitS].live = 0; gm.score += 10u * gm.mult; s.live = 0; continue; }
    if (hitE >= 0) {
      Ent& e = gm.e[hitE];
      s.live = 0;
      if (e.type == ET_THORN) { gtSpark(e.sx, e.sy, C_DIM, 2, 50.0f); continue; }
      const int d = (e.type == ET_WARDEN && gtSilver(e)) ? 3 : 1;
      e.hit = 3;
      if (e.hp > d) { e.hp = (uint8_t)(e.hp - d); gtSpark(e.sx, e.sy, C_WHITE, 1, 60.0f); } else gtKill(e);
      continue;
    }
    s.z = z1;
    if (s.z > GT_ZDARK) s.live = 0;
  }
}
// where everything is on screen in this frame
static void gtProjectAll(float dt) {
  float s;
  gm.nOrder = 0;
  for (int i = 0; i < GT_MAX_ENT; i++) {
    Ent& e = gm.e[i];
    if (!e.type) continue;
    if (e.z > GT_ZDARK) { e.sr = 0.0f; continue; }
    const float h = e.type == ET_WARDEN ? 0.22f : (GT_KIND[e.type].pick ? 0.10f : 0.07f);
    gtProj(e.ang, e.z, h, e.sx, e.sy, s);
    e.sr = GT_KIND[e.type].size * s;
    int k = gm.nOrder++;                               // far things first
    while (k > 0 && gm.e[gm.order[k - 1]].z < e.z) { gm.order[k] = gm.order[k - 1]; k--; }
    gm.order[k] = (uint8_t)i;
  }
  for (int i = 0; i < GT_MAX_SHOT; i++) {
    Shot& b = gm.s[i];
    if (!b.live) continue;
    gtProj(b.ang, b.z, 0.10f, b.sx, b.sy, s);
    b.sr = s;
    float s2;
    gtProj(b.ang, b.z > 0.07f ? b.z - 0.06f : 0.01f, 0.10f, b.tx, b.ty, s2);
  }
  static const float aimZ[4] = { 0.12f, 0.28f, 0.5f, 0.8f };
  for (int i = 0; i < 4; i++) { float x, y; gtProj(gm.rot, aimZ[i], 0.02f, x, y, s); gm.aimX[i] = (int16_t)x; gm.aimY[i] = (int16_t)y; }
  for (int i = 0; i < GT_MAX_STREAK; i++) {            // lines of speed
    Streak& k = gm.stk[i];
    k.z -= (gm.speed * 2.4f + 0.2f) * dt;
    if (k.z < -0.08f || k.z > GT_ZDARK) { k.z = 0.95f + (float)(halRand() % 30) * 0.01f; k.ang = (float)(halRand() % 628) * 0.01f; }
    float x, y;
    gtProj(k.ang, k.z, 0.12f, x, y, s); k.x0 = (int16_t)x; k.y0 = (int16_t)y;
    gtProj(k.ang, k.z + 0.02f + gm.speed * 0.05f, 0.12f, x, y, s); k.x1 = (int16_t)x; k.y1 = (int16_t)y;
  }
  for (int i = 0; i < GT_MAX_SPARK; i++) if (gm.sp[i].life) { Spark& p = gm.sp[i]; p.x += p.vx * dt; p.y += p.vy * dt; p.vx *= 0.93f; p.vy *= 0.93f; p.life--; }
  for (int i = 0; i < GT_MAX_POP; i++) if (gm.pop[i].life) { gm.pop[i].life--; if (gm.pop[i].life & 1) gm.pop[i].y--; }
}

// ---------------------------------------------------------------- stages
static void appOpenGameMenu();
static void gmStartStage(int stage) {
  stage = iclamp(stage, 1, 99);
  gm.stage = (uint8_t)stage; gm.state = GS_BUILD; gm.t = 0.0f; gm.st = 0.0f;
  memset(gm.e, 0, sizeof(Ent) * GT_MAX_ENT); memset(gm.s, 0, sizeof(Shot) * GT_MAX_SHOT); memset(&gm.gate, 0, sizeof(gm.gate));
  memset(gm.sp, 0, sizeof(Spark) * GT_MAX_SPARK); memset(gm.pop, 0, sizeof(Pop) * GT_MAX_POP);
  gm.nOrder = 0; gm.boss = -1; gm.bossDue = false; gm.gateN = 0; gm.prismDone = false;
  gm.nitro = gm.hyper = gm.inv = gm.shake = 0.0f; gm.fireT = 0.0f; gm.drive = 0.0f;
  gm.mult = 1; gm.kills = 0;
  if (!gm.shield) gm.shield = GT_SHIELD;
  if (!gm.weapon) gm.weapon = 1;
  uint32_t rfBits = 0;
  if (cfg.gameRf) rfBits = (uint32_t)(rf.nets + 0.5f) * 131u + (uint32_t)rf.domChan * 17u + (uint32_t)(rf.bleRate * 0.2f);
  gm.seed = hash32(GM_BASE_SEED + (uint32_t)stage * 7919u + rfBits * 104729u);
  gmR = Rng(gm.seed | 1u); gmFx = Rng(hash32(gm.seed + 0x51u) | 1u);
  static const uint8_t strides[4] = { 5, 7, 9, 13 };               // each walks through all the patterns
  gm.stride = strides[gm.seed & 3];
  gm.spawnAt = 0.8f; gm.pickAt = 6.0f; gm.prismAt = (float)GAME_STAGE_S * gmR.range(0.25f, 0.7f);
  gm.scoreAtStage = gm.score;
  gm.speed = 0.3f;
  for (int i = 0; i < 3; i++) gm.ringZ[i] = -1.0f;
  gtTubeDefaults();
  gtPlace(stage - 1);                                  // the pattern this stage is known by
  gtMicro(GX_PAL); gtMicro(GX_FLOW);
  char b[24]; snprintf(b, sizeof(b), "STAGE %d", stage);
  gtBanner(b, PRESET_NAMES[GT_PLACE[gm.place]], 2.4f);
}
static void gmFinishStage() {
  gm.state = GS_CLEAR; gm.t = 0.0f; gm.steer = false;
  gm.score += 1000u * gm.stage + 300u * gm.shield;
  if (!gm.relaxed && gm.score > cfg.gameHigh) cfg.gameHigh = gm.score;
  if (gm.stage > cfg.gameBest) cfg.gameBest = gm.stage;
  if (gm.stage > cfg.unlocked && cfg.unlocked < 30) cfg.unlocked = gm.stage;
  cfgSave();
  gtPlace(gm.stage - 1);                               // the stage ends in its own pattern
  if (gm.shield < GT_SHIELD) gm.shield = (uint8_t)imin(GT_SHIELD, gm.shield + 2);
}
static void gmTick(uint32_t dtMs) {
  if (gm.failed) { gm.failed = false; gm.active = false; appOpenMenu(); return; }
  if (!gtOn || !gtm) return;
  const float dt = fclampf((float)dtMs * 0.001f, 0.001f, 0.08f);
  const uint32_t now = millis();
  gm.fpsN++;
  if ((uint32_t)(now - gm.fpsT0) >= 1000u) { gm.fps = gm.fpsN; gm.fpsN = 0; gm.fpsT0 = now; }
  gm.t += dt; gm.time += dt;
  gtBeat(dt);
  // speed of flight
  const float base = fclampf(0.48f + 0.025f * (float)(gm.stage - 1), 0.0f, 0.8f);
  float want = base;
  switch (gm.state) {
    case GS_PLAY:  want = base * (1.0f + 0.35f * gm.drive) * (gm.nitro > 0.0f ? 1.7f : 1.0f); break;
    case GS_CLEAR: want = base * 2.3f; break;
    case GS_LOST:  want = 0.12f; break;
    case GS_DONE:  want = base * 0.6f; break;
    default:       want = base * 0.8f; break;
  }
  gm.speed += (want - gm.speed) * fclampf(dt * 3.0f, 0.0f, 1.0f);
  engSpeedScale = 1.0f + (gm.nitro > 0.0f ? 0.6f : 0.0f) + (gm.state == GS_CLEAR ? 0.8f : 0.0f);
  gm.bank += (fclampf(gm.turnAcc * 0.12f, -1.0f, 1.0f) - gm.bank) * fclampf(dt * 10.0f, 0.0f, 1.0f);
  gm.turnAcc = 0.0f;
  gtTubeTick(dt);
  switch (gm.state) {
    case GS_BUILD: if (gm.t > 0.2f && (renderIdle() || rjDoneStep <= 2 || gm.t > 2.5f)) { gm.state = GS_INTRO; gm.t = 0.0f; } break;
    case GS_INTRO: if (gm.t > 1.8f) { gm.state = GS_PLAY; gm.t = 0.0f; } break;
    case GS_PLAY:  gtPlay(dt); break;
    case GS_CLEAR: if (gm.t > 4.2f) { gm.state = GS_DONE; gm.t = 0.0f; } break;
    default: break;
  }
  gtProjectAll(dt);
  gtFrameTables();
  // a still hold in the top band opens the game menu, as the five second hold does everywhere else
  if (gm.state == GS_PLAY && touch.down && !gm.holdFired && !touch.dragging && touch.sy < 30 && gm.press < 0 && (uint32_t)(now - touch.t0) >= HOLD_MENU_MS) {
    gm.holdFired = true; appOpenGameMenu();
  }
}

// ---------------------------------------------------------------- drawing
static inline bool gtVis(const Gfx& g, float y, float r) { return y + r >= (float)g.cy && y - r < (float)(g.cy + g.ch); }
static void gtDrawEnt(Gfx& g, const Ent& e) {
  const float x = e.sx, y = e.sy, r = e.sr;
  if (r < 0.7f || !gtVis(g, y, r * 1.8f + 3.0f)) return;
  const uint16_t body = e.hit ? C_WHITE : gtColorOf(e.type);
  if (r < 2.6f && e.type != ET_LIGHT) { g.disc(x, y, r + 0.8f, C_BLACK); g.disc(x, y, r, body); return; }
  float ux = x - (float)gm.cxS, uy = y - (float)gm.cyS;                 // pointing away from the far end: toward the player
  const float ul = fSqrt(ux * ux + uy * uy);
  if (ul > 0.5f) { ux /= ul; uy /= ul; } else { ux = 0.0f; uy = 1.0f; }
  const float tx = -uy, ty = ux;
  switch (e.type) {
    case ET_MITE: {
      const float w = fSin(e.t * 16.0f + e.ph) * 0.35f;
      g.capsule(x - (tx + ux * w) * r * 1.5f, y - (ty + uy * w) * r * 1.5f, x + (tx - ux * w) * r * 1.5f, y + (ty - uy * w) * r * 1.5f, r * 0.2f + 0.6f, C_BLACK);
      g.disc(x, y, r + 1.3f, C_BLACK); g.disc(x, y, r, body);
      g.disc(x + ux * r * 0.3f, y + uy * r * 0.3f, r * 0.45f, C_WHITE);
      g.disc(x + ux * r * 0.45f, y + uy * r * 0.45f, r * 0.2f, C_BLACK);
    } break;
    case ET_WEAVER: {
      const float ax = x + ux * r * 1.3f, ay = y + uy * r * 1.3f, bx = x - ux * r * 1.3f, by = y - uy * r * 1.3f;
      const float cx = x + tx * r * 0.9f, cy = y + ty * r * 0.9f, dx = x - tx * r * 0.9f, dy = y - ty * r * 0.9f;
      for (int p = 0; p < 2; p++) {
        const float th = p ? r * 0.2f : r * 0.2f + 1.4f;
        const uint16_t c = p ? body : C_BLACK;
        g.capsule(ax, ay, cx, cy, th, c); g.capsule(cx, cy, bx, by, th, c); g.capsule(bx, by, dx, dy, th, c); g.capsule(dx, dy, ax, ay, th, c);
      }
      g.disc(x, y, r * 0.4f, C_WHITE);
    } break;
    case ET_SHELL:
      g.disc(x, y, r + 1.5f, C_BLACK); g.disc(x, y, r, body);
      g.ring(x, y, r * 0.62f, r * 0.2f, C_BLACK);
      g.disc(x, y, r * 0.3f, e.hit ? C_BLACK : C_WHITE);
      break;
    case ET_SPITTER: {
      const bool aiming = !(e.flag & 2) && e.z <= 0.63f;
      g.capsule(x, y, x + ux * r * 1.6f, y + uy * r * 1.6f, r * 0.34f + 1.2f, C_BLACK);
      g.disc(x, y, r + 1.3f, C_BLACK); g.disc(x, y, r, body);
      g.capsule(x, y, x + ux * r * 1.6f, y + uy * r * 1.6f, r * 0.3f, C_WARN);
      if (aiming) g.ring(x, y, r * (1.5f + 0.3f * fSin(e.t * 12.0f)), 1.2f, C_WHITE);
    } break;
    case ET_THORN:
      for (int p = 0; p < 2; p++)
        for (int k = 0; k < 3; k++) {
          const float a = (float)k * 1.0472f + e.ph, cxk = fCos(a) * r * 1.4f, syk = fSin(a) * r * 1.4f;
          g.capsule(x - cxk, y - syk, x + cxk, y + syk, p ? r * 0.12f + 0.4f : r * 0.12f + 1.6f, p ? C_WHITE : C_BLACK);
        }
      g.disc(x, y, r * 0.45f, C_BAD);
      break;
    case ET_LIGHT:
      g.discA(x, y, r * 2.2f + 1.0f, GC_LIGHT, 9);
      g.disc(x, y, r + 0.3f, C_WHITE);
      break;
    case ET_CELL:
      g.disc(x, y, r + 1.4f, C_BLACK); g.disc(x, y, r, body);
      g.capsule(x - r * 0.55f, y, x + r * 0.55f, y, r * 0.16f + 0.4f, C_WHITE); g.capsule(x, y - r * 0.55f, x, y + r * 0.55f, r * 0.16f + 0.4f, C_WHITE);
      break;
    case ET_POD:
      g.disc(x, y, r + 1.4f, C_BLACK); g.disc(x, y, r, body);
      g.capsule(x - r * 0.5f, y + r * 0.3f, x, y - r * 0.45f, r * 0.14f + 0.4f, C_BLACK); g.capsule(x + r * 0.5f, y + r * 0.3f, x, y - r * 0.45f, r * 0.14f + 0.4f, C_BLACK);
      break;
    case ET_NITRO:
      g.disc(x, y, r + 1.4f, C_BLACK); g.disc(x, y, r, body);
      for (int k = -1; k <= 1; k += 2) {
        const float oy = (float)k * r * 0.25f;
        g.capsule(x - r * 0.45f, y + oy + r * 0.25f, x, y + oy - r * 0.2f, r * 0.12f + 0.4f, C_WHITE); g.capsule(x + r * 0.45f, y + oy + r * 0.25f, x, y + oy - r * 0.2f, r * 0.12f + 0.4f, C_WHITE);
      }
      break;
    case ET_PRISM: {
      float px[3], py[3];
      for (int k = 0; k < 3; k++) { const float a = e.t * 2.4f + (float)k * 2.0944f; px[k] = x + fCos(a) * r * 1.25f; py[k] = y + fSin(a) * r * 1.25f; }
      g.discA(x, y, r * 1.9f, C_WHITE, 9);
      for (int p = 0; p < 2; p++)
        for (int k = 0; k < 3; k++) g.capsule(px[k], py[k], px[(k + 1) % 3], py[(k + 1) % 3], p ? r * 0.14f + 0.5f : r * 0.14f + 1.8f, p ? ACCENTS[1 + ((gm.beat + k) % 7)] : C_BLACK);
      g.disc(x, y, r * 0.3f, C_WHITE);
    } break;
    default: {                                         // warden
      const bool silver = gtSilver(e);
      g.disc(x, y, r + 2.0f, C_BLACK); g.disc(x, y, r, GC_WARD);
      g.ring(x, y, r * 0.78f, r * 0.14f, e.hit ? C_WHITE : GC_MITE);
      for (int k = 0; k < 3; k++) {
        const float a = e.t * 2.0f + (float)k * 2.0944f, nx = x + fCos(a) * r * 1.25f, ny = y + fSin(a) * r * 1.25f;
        g.disc(nx, ny, r * 0.3f + 1.2f, C_BLACK); g.disc(nx, ny, r * 0.3f, GC_SHELL);
      }
      g.disc(x, y, r * (silver ? 0.42f + 0.08f * fSin(e.t * 20.0f) : 0.36f), silver ? C_WHITE : C_BAD);
    } break;
  }
}
static void gtDrawGate(Gfx& g) {
  const Gate& G = gm.gate;
  if (!G.live || G.z > GT_ZDARK) return;
  const float s = gtScale(G.z), rx = GT_RP * s, ry = rx / GT_YS;
  const float cx = (float)gm.cxS, cy = (float)gm.cyS;
  const float th = fclampf(4.5f * s, 0.8f, 5.0f);
  if (!gtVis(g, cy, ry + th + 4.0f)) return;
  const float off = -gm.rot + 1.5707963f - gtTwist(G.z);
  const uint16_t col = gtGateSafe(G, gm.rot) ? C_GOOD : ((gm.beat & 1) ? C_WARN : C_WHITE);
  const float arc = FF_TAU / (float)G.gaps - 2.0f * G.half;            // the closed part between two gaps
  const int n = iclamp((int)(arc * rx / 14.0f) + 1, 3, 56);
  const float top = (float)g.cy - th - 3.0f, bot = (float)(g.cy + g.ch) + th + 3.0f;
  for (int p = 0; p < 2; p++) {                        // dark edge first, then the bar itself
    if (!p && th < 1.3f) continue;
    for (int k = 0; k < G.gaps; k++) {
      const float a0 = G.ang + (float)k * FF_TAU / (float)G.gaps + G.half + off;
      float px = cx + rx * fCos(a0), py = cy + ry * fSin(a0);
      for (int i = 1; i <= n; i++) {
        const float a = a0 + arc * (float)i / (float)n;
        const float qx = cx + rx * fCos(a), qy = cy + ry * fSin(a);
        if (!((py < top && qy < top) || (py > bot && qy > bot))) g.capsule(px, py, qx, qy, p ? th : th + 1.4f, p ? col : C_BLACK);
        if (p && (i == 1 || i == n)) { const float ex = i == 1 ? px : qx, ey = i == 1 ? py : qy; if (gtVis(g, ey, th * 2.0f + 2.0f)) g.disc(ex, ey, th * 1.6f + 0.6f, C_WHITE); }
        px = qx; py = qy;
      }
    }
  }
}
static void gtDrawShip(Gfx& g) {
  const float x = (float)gm.shipX, y = (float)gm.shipY, b = gm.bank;
  if (!gtVis(g, y, 26.0f)) return;
  if (gm.state == GS_LOST) return;
  g.discA(x, (float)gm.cyS + GT_RP / GT_YS - 5.0f, 11.0f, C_BLACK, 12);                    // its shadow on the wall
  if (gm.inv > 0.0f && ((int)(gm.inv * 12.0f) & 1)) return;                                 // it blinks after a hit
  static const uint16_t wc[4] = { C_MINT, C_MINT, GC_POD, GC_MITE };
  const uint16_t jet = gm.nitro > 0.0f ? GC_NITRO : wc[gm.weapon & 3];
  const float nx = x + b * 5.0f, ny = y - 15.0f, lx = x - 13.0f, ly = y + 7.0f + b * 4.0f, rx = x + 13.0f, ry = y + 7.0f - b * 4.0f, tx = x - b * 2.0f, ty = y + 2.0f;
  const float fl = 2.4f + (float)(halRand() % 16) * 0.1f + (gm.nitro > 0.0f ? 2.0f : 0.0f);
  g.disc(lx + 6.0f, ly + 3.0f, fl, jet); g.disc(rx - 6.0f, ry + 3.0f, fl, jet);
  for (int p = 0; p < 2; p++) {
    const float th = p ? 1.3f : 2.8f;
    const uint16_t c = p ? C_WHITE : C_BLACK;
    g.capsule(nx, ny, lx, ly, th, c); g.capsule(nx, ny, rx, ry, th, c); g.capsule(lx, ly, tx, ty, th, c); g.capsule(rx, ry, tx, ty, th, c);
  }
  g.disc(x + b * 2.0f, y - 3.0f, 2.3f, jet);
  if (gm.hyper > 0.0f) g.ring(x, y - 2.0f, 20.0f + 1.5f * fSin(gm.time * 14.0f), 1.6f, ACCENTS[1 + (gm.beat % 7)]);
}
static void gtDrawHud(Gfx& g) {
  char b[32];
  if (g.cy < 30) {
    snprintf(b, sizeof(b), "%lu", (unsigned long)gm.score);
    g.textOutline(FONT_M, 4, 3, b, C_WHITE, C_BLACK);
    const int x = 4 + textW(FONT_M, b);
    if (gm.mult > 1) { snprintf(b, sizeof(b), "x%d", gm.mult); g.textOutline(FONT_M, x + 8, 3, b, C_MINT, C_BLACK); }
    // the way to the warden, or what is left of it
    g.fillRect(117, 5, 86, 6, C_BLACK);
    if (gm.boss >= 0 && gm.e[gm.boss].type == ET_WARDEN) g.fillRect(118, 6, (int)(84.0f * (float)gm.e[gm.boss].hp / gm.bossHp0), 4, gtSilver(gm.e[gm.boss]) ? C_WHITE : C_BAD);
    else g.fillRect(118, 6, (int)(84.0f * fclampf(gm.st / (float)GAME_STAGE_S, 0.0f, 1.0f)), 4, C_MINT);
    snprintf(b, sizeof(b), "S%d", gm.stage);
    g.textOutline(FONT_S, 210, 2, b, C_TEXT, C_BLACK);
    if (gm.placeT > 0.0f) g.textOutline(FONT_S, 160, 15, PRESET_NAMES[GT_PLACE[gm.place]], C_TEXT, C_BLACK, AL_CENTER);
    // pause
    g.dimRect(292, 3, 25, 20, gm.press == 1 ? 1 : 2);
    g.fillRect(300, 8, 3, 10, C_WHITE); g.fillRect(306, 8, 3, 10, C_WHITE);
  }
  if (g.cy + g.ch > 188) {
    // NOVA: fills with kills, lights and gates
    const bool full = gm.nova >= 100.0f;
    g.discA(24.0f, 215.0f, 21.0f, C_BLACK, gm.press == 0 ? 22 : 14);
    g.ring(24.0f, 215.0f, 18.0f, 3.0f, C_FAINT);
    g.ring(24.0f, 215.0f, 18.0f, 3.0f, full ? ((gm.beat & 1) ? C_WHITE : C_MINT) : C_ACC_HI, fclampf(gm.nova * 0.01f, 0.0f, 1.0f));
    g.text(FONT_S, 24, 209, "NOVA", full ? C_WHITE : C_FAINT, AL_CENTER);
    // shield cells, weapon, and the clocks of nitro and hypernode
    for (int i = 0; i < GT_SHIELD; i++) { g.fillRect(250 + i * 13, 227, 11, 8, C_BLACK); g.fillRect(251 + i * 13, 228, 9, 6, i < gm.shield ? (gm.shield == 1 ? C_BAD : C_GOOD) : C_KEY_LO); }
    for (int i = 0; i < 3; i++) { g.fillRect(276 + i * 13, 217, 11, 6, C_BLACK); g.fillRect(277 + i * 13, 218, 9, 4, i < gm.weapon ? GC_POD : C_KEY_LO); }
    if (gm.nitro > 0.0f) { g.fillRect(250, 208, 65, 5, C_BLACK); g.fillRect(251, 209, (int)(63.0f * gm.nitro / GT_NITRO_S), 3, GC_NITRO); }
    if (gm.hyper > 0.0f) { g.fillRect(250, 200, 65, 5, C_BLACK); g.fillRect(251, 201, (int)(63.0f * gm.hyper / GT_HYPER_S), 3, C_WHITE); }
    if (cfg.gameRelaxed) g.textOutline(FONT_S, 246, 225, "relaxed", C_DIM, C_BLACK, AL_RIGHT);
    if (cfg.showFps) { snprintf(b, sizeof(b), "%u fps  1/%u", (unsigned)gm.fps, (unsigned)rjDoneStep); g.textOutline(FONT_S, 60, 225, b, C_TEXT, C_BLACK); }
  }
}
static void gmDraw(Gfx& g) {
  if (!gtOn || !gtm) { g.fill(C_BG); toastDraw(g); return; }
  gtBlit(g);
  for (int i = 0; i < GT_MAX_STREAK; i++) {
    const Streak& k = gm.stk[i];
    if ((k.y0 < g.cy - 2 && k.y1 < g.cy - 2) || (k.y0 > g.cy + g.ch + 2 && k.y1 > g.cy + g.ch + 2)) continue;
    g.capsule((float)k.x0, (float)k.y0, (float)k.x1, (float)k.y1, 0.6f, C_WHITE);
  }
  gtDrawGate(g);
  for (int i = 0; i < gm.nOrder; i++) gtDrawEnt(g, gm.e[gm.order[i]]);
  for (int i = 0; i < GT_MAX_SHOT; i++) {
    const Shot& b = gm.s[i];
    if (!b.live) continue;
    if (b.foe) {
      const float r = 5.0f * b.sr + 1.0f;
      if (!gtVis(g, b.sy, r + 2.0f)) continue;
      g.disc(b.sx, b.sy, r + 1.2f, C_BLACK); g.disc(b.sx, b.sy, r, C_WARN); g.disc(b.sx, b.sy, r * 0.45f, C_WHITE);
    } else {
      if ((b.sy < (float)g.cy - 5.0f && b.ty < (float)g.cy - 5.0f) || (b.sy > (float)(g.cy + g.ch) + 5.0f && b.ty > (float)(g.cy + g.ch) + 5.0f)) continue;
      const float th = 0.8f + 1.8f * b.sr;
      g.capsule(b.sx, b.sy, b.tx, b.ty, th + 1.0f, C_BLACK);
      g.capsule(b.sx, b.sy, b.tx, b.ty, th, gm.weapon >= 3 ? GC_MITE : (gm.weapon == 2 ? GC_POD : C_MINT));
    }
  }
  if (gm.state == GS_PLAY || gm.state == GS_INTRO)
    for (int i = 0; i < 4; i++) if (gtVis(g, (float)gm.aimY[i], 3.0f)) { g.disc((float)gm.aimX[i], (float)gm.aimY[i], 2.4f - (float)i * 0.4f, C_BLACK); g.disc((float)gm.aimX[i], (float)gm.aimY[i], 1.5f - (float)i * 0.3f, C_WHITE); }
  gtDrawShip(g);
  for (int i = 0; i < GT_MAX_SPARK; i++) if (gm.sp[i].life && gtVis(g, gm.sp[i].y, 3.0f)) g.disc(gm.sp[i].x, gm.sp[i].y, 1.2f + (float)gm.sp[i].life * 0.07f, gm.sp[i].col);
  for (int i = 0; i < GT_MAX_POP; i++) if (gm.pop[i].life) g.textOutline(FONT_S, gm.pop[i].x, gm.pop[i].y, gm.pop[i].txt, gm.pop[i].col, C_BLACK, AL_CENTER);
  gtDrawHud(g);
  if (gm.bannerT > 0.0f && gm.state != GS_DONE && gm.state != GS_LOST) {
    g.textOutline(FONT_L, 160, 52, gm.banner, C_WHITE, C_BLACK, AL_CENTER);
    if (gm.sub[0]) g.textOutline(FONT_S, 160, 82, gm.sub, C_TEXT, C_BLACK, AL_CENTER);
  }
  if (gm.state == GS_BUILD || gm.state == GS_INTRO) {
    g.textOutline(FONT_S, 160, 150, "Drag left or right: the tube turns.", C_TEXT, C_BLACK, AL_CENTER);
    g.textOutline(FONT_S, 160, 164, "Stylus down: the ship fires.", C_TEXT, C_BLACK, AL_CENTER);
  }
  if (gm.state == GS_CLEAR) g.textOutline(FONT_L, 160, 52, "Stage complete", C_WHITE, C_BLACK, AL_CENTER);
  if (gm.state == GS_DONE || gm.state == GS_LOST) {
    g.dimRect(30, 60, 260, 124, 2); g.roundFrame(30, 60, 260, 124, 7, C_ACC_HI);
    char b[40];
    g.text(FONT_L, 160, 68, gm.state == GS_DONE ? "Stage complete" : "Shield lost", gm.state == GS_DONE ? C_WHITE : C_WARN, AL_CENTER);
    snprintf(b, sizeof(b), "Score %lu    Best %lu", (unsigned long)gm.score, (unsigned long)cfg.gameHigh);
    g.text(FONT_S, 160, 100, b, C_TEXT, AL_CENTER);
    uiKey(g, 40, 122, 116, 26, gm.state == GS_DONE ? "Next stage" : "Try again", BF_ACCENT, gm.press == 10);
    uiKey(g, 164, 122, 116, 26, gm.state == GS_DONE ? "Save to Gallery" : "Game menu", BF_SMALL, gm.press == 11);
    if (gm.state == GS_DONE) uiKey(g, 102, 152, 116, 26, "Game menu", BF_SMALL, gm.press == 12);
  }
  // hold ring of the top band
  if (gm.state == GS_PLAY && touch.down && !touch.dragging && touch.sy < 30 && gm.press < 0) {
    const uint32_t held = millis() - touch.t0;
    if (held >= HOLD_SHOW_MS) {
      const float p = (float)(held - HOLD_SHOW_MS) / (float)(HOLD_MENU_MS - HOLD_SHOW_MS), mx = (float)iclamp(touch.x, 22, SCREEN_W - 22), my = (float)touch.y + 34.0f;
      g.ring(mx, my, 11.0f, 3.0f, C_FAINT); g.ring(mx, my, 11.0f, 3.0f, C_MINT, p > 1.0f ? 1.0f : p);
    }
  }
  toastDraw(g);
}

// ---------------------------------------------------------------- touch
static int gmKeyAt(int x, int y) {
  if (gm.state == GS_DONE || gm.state == GS_LOST) {
    if (y >= 122 && y < 148) { if (x >= 40 && x < 156) return 10; if (x >= 164 && x < 280) return 11; }
    if (gm.state == GS_DONE && y >= 152 && y < 178 && x >= 102 && x < 218) return 12;
    return -1;
  }
  if (x < 50 && y >= SCREEN_H - 50) return 0;          // NOVA
  if (x >= SCREEN_W - 34 && y < 28) return 1;          // pause
  return -1;
}
static void gmSaveStage() {
  char nm[24]; snprintf(nm, sizeof(nm), "Drift %.17s", PRESET_NAMES[GT_PLACE[gm.place]]);
  uint16_t keepId = curFileId; uint8_t keepVol = curFileVol; char keepName[24]; memcpy(keepName, curFileName, 24);
  const Layer keepL = S.L[0];
  S.L[0].polar = POL_TUNNEL;                           // opened as artwork, the pattern is seen down a tube again
  bool ok = compSaveNew(nm, FT_COMP, nullptr);
  S.L[0] = keepL;
  curFileId = keepId; curFileVol = keepVol; memcpy(curFileName, keepName, 24);
  toast(ok ? "Pattern saved to the Gallery" : stError);
}
static void gmTouch(const TEvent& e) {
  if (!gtOn || !gtm) return;
  const int k = gmKeyAt(e.x, e.y);
  if (e.type == TE_DOWN) { gm.holdFired = false; gm.press = (int8_t)k; gm.steer = k < 0 && gm.state != GS_DONE && gm.state != GS_LOST; gm.lastX = e.x; return; }
  if (e.type == TE_MOVE) {
    if (gm.press >= 0 && k != gm.press) gm.press = -1;
    if (gm.steer && (gm.state == GS_PLAY || gm.state == GS_INTRO)) {     // a drag turns the tube; only the movement counts, not the place
      const int dx = e.x - gm.lastX;
      gm.rot = gtWrap(gm.rot - (float)dx * GT_TURN);
      gm.turnAcc += (float)dx;
    }
    gm.lastX = e.x;
    return;
  }
  const int was = gm.press;
  gm.press = -1; gm.steer = false;
  if (was < 0 || was != k) return;
  if (k == 0) gtNova();
  else if (k == 1) appOpenGameMenu();
  else if (k == 10) { if (gm.state == GS_LOST) { gm.score = gm.scoreAtStage; gm.shield = 0; gm.weapon = 0; gmStartStage(gm.stage); } else gmStartStage(gm.stage + 1); }
  else if (k == 11) { if (gm.state == GS_DONE) gmSaveStage(); else appOpenGameMenu(); }
  else if (k == 12) appOpenGameMenu();
}
static void gmEnter() {
  engRfVisualOnly = 1;
  gm.press = -1; gm.steer = false;
  if (gm.active && gtOn) return;                       // back from the game menu: time stood still
  if (!gmHaveBackup) { gmBackup = S; gmHaveBackup = true; }      // the composition in use is put aside
  if (!gtFieldOn()) { toast("Not enough memory for the game"); gmHaveBackup = false; gm.failed = true; return; }
  memset(&gm, 0, sizeof(gm));
  gtBind();
  gm.active = true; gm.press = -1; gm.boss = -1;
  for (int i = 0; i < 3; i++) gm.flashT[i] = -10.0f;
  for (int i = 0; i < GT_MAX_STREAK; i++) gm.stk[i].z = -1.0f;
  gm.fpsT0 = millis();
  gmStartStage(1);
}
static void gmLeave() { engRfVisualOnly = 0; engSpeedScale = 1.0f; }
static const Page PAGE_GAME = { gmEnter, gmTick, gmDraw, gmTouch, gmLeave, 1 };
// end the game: the field block and the composition go back to the artwork
static void gmQuit() {
  gtFieldOff();
  engSpeedScale = 1.0f; anim.kickWarp = 0.0f;
  if (gmHaveBackup) { S = gmBackup; if (S.hasSource) dfBuild(drawSrc); gmHaveBackup = false; }
  enginePalChanged(); engineFreshNext(); engineKick(KICK_FULL);
  gm.active = false;
}

// ---------------------------------------------------------------- game menu
enum { GM_RESUME = 400, GM_RELAX, GM_RFCH, GM_RESTART, GM_NEW, GM_SAVE, GM_REWARD, GM_HIGH, GM_BEST, GM_UNLOCK, GM_QUIT };
static const Prop GM_PROPS[] = {
  { "Resume", GM_RESUME, PT_ACTION, 0, 0, 0 },
  { "Relaxed play", GM_RELAX, PT_TOGGLE, 0, 1, 1 }, { "RF challenge", GM_RFCH, PT_TOGGLE, 0, 1, 1 },
  { "Start this stage again", GM_RESTART, PT_ACTION, 0, 0, 0 }, { "New game", GM_NEW, PT_ACTION, 0, 0, 0 },
  { "Save this pattern", GM_SAVE, PT_ACTION, 0, 0, 0 }, { "Open a reward pattern", GM_REWARD, PT_ACTION, 0, 0, 0 },
  { "High score", GM_HIGH, PT_INFO, 0, 0, 0 }, { "Best stage", GM_BEST, PT_INFO, 0, 0, 0 }, { "Reward patterns", GM_UNLOCK, PT_INFO, 0, 0, 0 },
  { "Leave the game", GM_QUIT, PT_ACTION, 0, 0, 0 },
};
static Sheet gmSheet;
static int gmGet(uint16_t id) { return id == GM_RELAX ? cfg.gameRelaxed : (id == GM_RFCH ? cfg.gameRf : 0); }
static void gmSet(uint16_t id, int v) { if (id == GM_RELAX) cfg.gameRelaxed = (uint8_t)v; else if (id == GM_RFCH) cfg.gameRf = (uint8_t)v; cfgDirty = true; uiInvalidateAll(); }
static void gmText(uint16_t id, int, char* out, int cap) {
  out[0] = 0;
  if (id == GM_HIGH) snprintf(out, (size_t)cap, "%lu", (unsigned long)cfg.gameHigh);
  else if (id == GM_BEST) snprintf(out, (size_t)cap, "%d", cfg.gameBest);
  else if (id == GM_UNLOCK) snprintf(out, (size_t)cap, "%d unlocked", cfg.unlocked);
}
static void gmRewardText(int i, char* out, int cap) { snprintf(out, (size_t)cap, "%d  %s", i + 1, PRESET_NAMES[GT_PLACE[i % GT_PLACES]]); }
static void gmRewardDone(int i) {
  // a reward is the pattern of a cleared stage, seen down a tube and opened as ordinary artwork
  gmQuit();
  histPush();
  sceneApplyPreset(S, 0, GT_PLACE[i % GT_PLACES]);
  S.mix = MIX_SINGLE; S.hasSource = 0;
  S.L[0].polar = POL_TUNNEL; S.L[0].twist = 30; S.morph = 8;
  curFileId = 0; curFileName[0] = 0; sceneDirty = true;
  enginePalChanged(); engineFreshNext(); engineKick(KICK_FULL);
  pageGo(&PAGE_ART);
}
static void gmAction(uint16_t id) {
  switch (id) {
    case GM_RESUME: pageGo(&PAGE_GAME); break;
    case GM_RESTART: if (gm.active && gtOn) { gm.score = gm.scoreAtStage; gm.shield = 0; gm.weapon = 0; gmStartStage(gm.stage ? gm.stage : 1); } pageGo(&PAGE_GAME); break;
    case GM_NEW: gm.active = false; pageGo(&PAGE_GAME); break;
    case GM_SAVE: if (gm.active && gtOn) gmSaveStage(); uiInvalidateAll(); break;
    case GM_REWARD: if (cfg.unlocked) pickOpen("REWARD PATTERNS", cfg.unlocked, -1, gmRewardText, gmRewardDone); else toast("Clear a stage to unlock one"); break;
    case GM_QUIT: gmQuit(); appOpenMenu(); break;
    default: break;
  }
}
static void gmMenuEnter() {
  sheetInit(gmSheet, GM_PROPS, (int)(sizeof(GM_PROPS) / sizeof(Prop)), 4, 28, 312, 210);
  gmSheet.get = gmGet; gmSheet.set = gmSet; gmSheet.text = gmText; gmSheet.action = gmAction;
}
static void gmMenuDraw(Gfx& g) {
  g.fill(C_BG); sheetDraw(g, gmSheet);
  char b[28]; snprintf(b, sizeof(b), "stage %d", gm.stage);
  uiTitle(g, "RECURSIVE DRIFT", gm.active ? b : nullptr);
  toastDraw(g);
}
static void gmMenuTouch(const TEvent& e) { if (sheetTouch(gmSheet, e)) uiInvalidateAll(); }
static void gmMenuLeave() { if (cfgDirty) { cfgSave(); cfgDirty = false; } }
static const Page PAGE_GAMEMENU = { gmMenuEnter, nullptr, gmMenuDraw, gmMenuTouch, gmMenuLeave, 0 };
static void appOpenGameMenu() { pageGo(&PAGE_GAMEMENU); }
