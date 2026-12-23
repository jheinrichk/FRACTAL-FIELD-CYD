// scene.h - a composition (two pattern slots, mixer, palettes, motion, RF response), the built-in
// palettes and the 29 named presets.
#pragma once
#include "fractal.h"
#include "gfx.h"

// ---------------------------------------------------------------- palettes
#define PAL_STOPS 12
struct Pal {
  uint8_t n;                  // 2..12 colour stops
  uint8_t pos[PAL_STOPS];     // position of each stop on the 0..255 colour wheel, rising
  uint8_t rgb[PAL_STOPS][3];
  uint8_t interior;           // 0 black, 1 luminous
  uint8_t sat, con, bri;      // saturation, contrast, brightness: 0..200, 100 is neutral
  uint8_t band;               // band width: 1..8 repeats of the gradient
  uint8_t quant;              // colour quantisation: 0 off, 2..32 steps
  uint8_t ofs;                // phase offset 0..255
  uint8_t id;                 // built-in palette this started from, 255 = custom
};

struct PalDef { const char* name; uint8_t n; uint8_t stops[8][4]; };       // pos, r, g, b
#define PAL_COUNT 16
static const PalDef PALETTES[PAL_COUNT] = {
  { "Acid Spectrum",  7, { {0,255,0,64}, {36,255,128,0}, {72,255,232,0}, {108,32,224,64}, {146,0,208,255}, {184,40,64,255}, {220,168,32,255} } },
  { "Neon Vortex",    5, { {0,8,0,24}, {52,255,0,200}, {112,0,240,255}, {152,255,255,255}, {204,32,48,255} } },
  { "Coral",          5, { {0,26,10,46}, {60,255,94,98}, {122,255,210,154}, {172,255,138,90}, {222,106,48,147} } },
  { "Golden Fault",   5, { {0,10,5,0}, {70,138,75,0}, {132,255,192,0}, {172,255,242,176}, {216,176,48,0} } },
  { "Plasma",         5, { {0,13,8,135}, {62,126,3,168}, {124,204,71,120}, {186,248,149,64}, {236,240,249,33} } },
  { "Signal",         5, { {0,0,16,24}, {64,0,255,160}, {110,224,255,232}, {152,0,176,255}, {212,0,48,96} } },
  { "Midnight Reef",  5, { {0,0,8,20}, {70,0,53,102}, {132,0,180,216}, {182,144,224,239}, {226,2,62,138} } },
  { "Liquid Circuit", 5, { {0,0,20,10}, {60,0,255,102}, {102,200,255,0}, {142,0,255,224}, {202,0,102,68} } },
  { "Aurora",         5, { {0,2,0,36}, {60,0,212,154}, {110,158,255,160}, {162,138,43,226}, {216,255,95,208} } },
  { "Electric",       6, { {0,0,0,0}, {40,30,0,255}, {90,0,200,255}, {130,255,255,255}, {170,255,230,0}, {216,255,42,0} } },
  { "Ember",          5, { {0,0,0,0}, {70,122,0,0}, {130,255,69,0}, {182,255,208,0}, {228,255,248,224} } },
  { "Ice",            5, { {0,0,0,16}, {80,16,64,160}, {150,128,208,255}, {200,255,255,255}, {236,96,128,192} } },
  { "Phosphor",       3, { {0,0,0,0}, {128,0,255,80}, {200,192,255,200} } },
  { "Candy",          5, { {0,255,95,162}, {64,255,209,102}, {128,6,214,160}, {192,17,138,178}, {232,155,93,229} } },
  { "Sunset",         5, { {0,11,0,51}, {70,122,1,119}, {130,247,104,161}, {182,253,174,107}, {228,254,224,139} } },
  { "Toxic",          5, { {0,10,15,0}, {60,155,255,0}, {120,255,247,0}, {162,255,0,170}, {216,61,0,102} } },
};

static void palFromDef(Pal& p, int id) {
  if (id < 0 || id >= PAL_COUNT) id = 0;
  memset(&p, 0, sizeof(p));
  const PalDef& d = PALETTES[id];
  p.n = d.n;
  for (int i = 0; i < d.n; i++) { p.pos[i] = d.stops[i][0]; p.rgb[i][0] = d.stops[i][1]; p.rgb[i][1] = d.stops[i][2]; p.rgb[i][2] = d.stops[i][3]; }
  p.sat = p.con = p.bri = 100; p.band = 1; p.id = (uint8_t)id;
}
// keep a palette valid after loading or editing: 2..12 stops, rising positions
static void palSanitize(Pal& p) {
  if (p.n < 2) { palFromDef(p, 0); return; }
  if (p.n > PAL_STOPS) p.n = PAL_STOPS;
  for (int i = 1; i < p.n; i++)
    for (int j = i; j > 0 && p.pos[j] < p.pos[j - 1]; j--) {
      uint8_t t = p.pos[j]; p.pos[j] = p.pos[j - 1]; p.pos[j - 1] = t;
      for (int k = 0; k < 3; k++) { t = p.rgb[j][k]; p.rgb[j][k] = p.rgb[j - 1][k]; p.rgb[j - 1][k] = t; }
    }
  if (p.band < 1) p.band = 1;
  if (p.band > 8) p.band = 8;
  if (p.quant == 1 || p.quant > 32) p.quant = 0;
  if (p.sat > 200) p.sat = 200;
  if (p.con > 200) p.con = 200;
  if (p.bri > 200) p.bri = 200;
  if (p.interior > 1) p.interior = 1;
}
// the 256 step colour wheel of a palette (it closes on itself so cycling is seamless)
static void palBuild(const Pal& p, uint8_t grad[256][3]) {
  int n = p.n < 2 ? 2 : p.n;
  for (int i = 0; i < 256; i++) {
    int k = n - 1;                                   // segment k runs from stop k to stop k+1 (wrapping)
    for (int j = 0; j < n; j++) if (i >= p.pos[j]) k = j;
    if (i < p.pos[0]) k = n - 1;
    int k2 = (k + 1) % n;
    int a = p.pos[k], b = p.pos[k2];
    int span = b - a; if (span <= 0) span += 256;
    int off = i - a; if (off < 0) off += 256;
    int t = span > 0 ? (off * 256) / span : 0;
    for (int c = 0; c < 3; c++) {
      int v = p.rgb[k][c] + (((int)p.rgb[k2][c] - (int)p.rgb[k][c]) * t >> 8);
      grad[i][c] = (uint8_t)v;
    }
  }
  for (int i = 0; i < 256; i++) {
    int r = grad[i][0], g = grad[i][1], b = grad[i][2];
    int gray = (r * 77 + g * 150 + b * 29) >> 8;
    r = gray + (r - gray) * p.sat / 100; g = gray + (g - gray) * p.sat / 100; b = gray + (b - gray) * p.sat / 100;
    r = 128 + (r - 128) * p.con / 100; g = 128 + (g - 128) * p.con / 100; b = 128 + (b - 128) * p.con / 100;
    r = r * p.bri / 100; g = g * p.bri / 100; b = b * p.bri / 100;
    grad[i][0] = (uint8_t)iclamp(r, 0, 255); grad[i][1] = (uint8_t)iclamp(g, 0, 255); grad[i][2] = (uint8_t)iclamp(b, 0, 255);
  }
  if (p.quant >= 2) {
    uint8_t tmp[256][3];
    memcpy(tmp, grad, sizeof(tmp));
    for (int i = 0; i < 256; i++) { int q = (i * p.quant / 256) * 256 / p.quant; memcpy(grad[i], tmp[q], 3); }
  }
}

// ---------------------------------------------------------------- mixing, motion, RF
enum { MIX_SINGLE, MIX_ORBIT, MIX_WEIGHT, MIX_BANDS, MIX_RADIAL, MIX_DIFF, MIX_CELLS, MIX_MASK, MIX_SWITCH, MIX_COUNT };
static const char* const MIX_NAMES[MIX_COUNT] = { "Single field", "Orbit blend", "Weighted blend", "Alternating bands", "Radial regions",
                                                  "Difference", "Interleaved cells", "Mask", "Switch families" };
enum { FLOW_STEADY, FLOW_ALTERNATE, FLOW_PALINDROME, FLOW_RIPPLE, FLOW_PULSE, FLOW_COUNT };
static const char* const FLOW_NAMES[FLOW_COUNT] = { "Steady", "Alternating bands", "Palindromic", "Rippling", "Travelling pulse" };
enum { SMOD_NONE, SMOD_SINE, SMOD_RANDOM, SMOD_COUNT };
static const char* const SMOD_NAMES[SMOD_COUNT] = { "Even", "Sine wave", "Random" };
enum { OVL_NONE, OVL_ORBIT, OVL_PARTICLES, OVL_COUNT };
static const char* const OVL_NAMES[OVL_COUNT] = { "None", "Orbit trace", "Particles" };
enum { GES_EXPLORE, GES_SCULPT, GES_PAINT, GES_COUNT };
static const char* const GES_NAMES[GES_COUNT] = { "Explore", "Sculpt", "Paint Flow" };
enum { LOCK_FAMILY = 1, LOCK_COEFF = 2, LOCK_CAMERA = 4, LOCK_PALETTE = 8, LOCK_SPEED = 16, LOCK_SYMMETRY = 32 };

// what an RF measurement may drive
enum { RFT_NONE, RFT_FOLDS, RFT_ROTATION, RFT_FAMILY, RFT_DENSITY, RFT_RICHNESS, RFT_MORPH, RFT_SPEED, RFT_PULSE,
       RFT_BRIGHT, RFT_DEPTH, RFT_RIPPLE, RFT_MIX, RFT_ADVANCE, RFT_COUNT };
static const char* const RFT_NAMES[RFT_COUNT] = { "Nothing", "Fold count", "Orientation", "Layer A family", "Pattern density", "Palette richness",
                                                  "Morph speed", "Phase speed", "Pulse rate", "Brightness", "Depth", "Ripple size", "Mix ratio", "Advance family" };
enum { RFS_CHANNEL, RFS_WIFI, RFS_BLE, RFS_RSSI, RFS_BALANCE, RFS_COUNT };
static const char* const RFS_NAMES[RFS_COUNT] = { "Wi-Fi channel", "Wi-Fi beacons", "BLE adverts", "Signal level", "Wi-Fi/BLE balance" };

struct RfCfg {
  uint8_t on;                 // this composition responds to RF
  uint8_t sens;               // sensitivity 0..100
  uint8_t target[RFS_COUNT];  // RFT_* for each measurement
  uint8_t outMin, outMax;     // output range 0..100
  uint8_t interval;           // seconds between Wi-Fi sweeps, 3..8
  uint8_t smooth;             // 0..100
  uint8_t hyst;               // 0..50
  uint8_t influence;          // manual 0 .. RF 100
  uint8_t cooldown;           // seconds between family changes
};

struct Scene {
  Layer   L[2];
  Pal     pal[2];
  uint8_t mix, mixAmt;
  uint8_t profile, hybridVar, phaseOn, overlay;
  uint8_t speed[2];           // colour travel 0..100
  int8_t  dir[2];             // +1 or -1
  uint8_t flowStyle, stepped, speedMod, opposing;
  uint8_t morph;              // coefficient drift 0..100
  int8_t  spin;               // rotation -50..50
  uint8_t breathe;            // slow zoom 0..100
  uint8_t tileAnim, autoVary;
  uint8_t locks, gesture;
  float   focX, focY;         // focal point in view space
  RfCfg   rf;
  uint8_t hasSource;          // 1 = a drawing is embedded (drawing family)
};

static void rfDefault(RfCfg& r) {
  memset(&r, 0, sizeof(r));
  r.sens = 60;
  r.target[RFS_CHANNEL] = RFT_FOLDS; r.target[RFS_WIFI] = RFT_DENSITY; r.target[RFS_BLE] = RFT_SPEED;
  r.target[RFS_RSSI] = RFT_BRIGHT; r.target[RFS_BALANCE] = RFT_MIX;
  r.outMin = 0; r.outMax = 100; r.interval = 5; r.smooth = 60; r.hyst = 12; r.influence = 60; r.cooldown = 20;
}

// ---------------------------------------------------------------- presets
#define PRESET_COUNT 29
static const char* const PRESET_NAMES[PRESET_COUNT] = {
  "Neon Vortex", "Coral Cathedral", "Golden Fault", "Plasma Bloom", "Signal Lace", "Midnight Reef", "Liquid Circuit", "Aurora Fold", "Electric Fern",
  "3 Venus Flytraps", "Wadrand", "Hypnovision", "Going Up?", "Hula", "Intestines", "The Tongue", "Cobra Head", "Snake River", "Lom",
  "Bow Tie", "Julia Galaxy", "Twisty Tunnel", "Globe", "Nose", "Rabbit Hole", "Waves", "Mandel Tip", "Bonsai Tree", "Kidneys"
};
struct PresetExtra { uint8_t pal, speed, style, phaseOn, morph, breathe, band, interior; int8_t dir, spin; };

// All presets are original recipes. The twenty names from "3 Venus Flytraps" on were supplied from the
// historical pattern list; the constructions are new and are not copies of the original algorithms.
static void presetGet(int id, Layer& L, PresetExtra& e) {
  layerDefault(L);
  e.pal = 0; e.speed = 42; e.style = FLOW_STEADY; e.phaseOn = 0; e.morph = 12; e.breathe = 0; e.band = 1; e.interior = 0; e.dir = 1; e.spin = 0;
  if (id < 0 || id >= PRESET_COUNT) id = 0;
  L.preset = (uint8_t)id;
  L.seed = hash32(0xF2A0u + (uint32_t)id);
  switch (id) {
    case 0:   // Neon Vortex
      L.family = FAM_JULIA; L.ca = -0.8f; L.cb = 0.156f; L.scale = 1.15f; L.twist = 28; L.iters = 64; L.density = 20;
      L.field = FLD_TUNNEL; L.fieldAmt = 60; e.pal = 1; e.phaseOn = 1; e.dir = -1; e.speed = 46; e.spin = 3; e.interior = 1; break;
    case 1:   // Coral Cathedral
      L.family = FAM_JULIA; L.ca = -0.4f; L.cb = 0.6f; L.scale = 0.5f; L.folds = 8; L.iters = 56; L.density = 20;
      L.field = FLD_RADIAL; L.fieldAmt = 40; e.pal = 2; e.phaseOn = 1; e.speed = 36; break;
    case 2:   // Golden Fault
      L.family = FAM_SHIP; L.cx = -1.757f; L.cy = -0.033f; L.scale = 0.05f; L.iters = 100; L.density = 6; e.pal = 3; e.speed = 38; e.morph = 6; break;
    case 3:   // Plasma Bloom
      L.family = FAM_NEWTON; L.power = 5; L.ca = 0.0f; L.cb = 0.0f; L.scale = 1.1f; L.iters = 36; L.density = 14; L.twist = 20;
      L.field = FLD_RADIAL; L.fieldAmt = 45; e.pal = 4; e.phaseOn = 1; e.speed = 40; e.morph = 18; break;
    case 4:   // Signal Lace
      L.family = FAM_KIFS; L.sub = 4; L.ca = 0.0f; L.cb = 0.0f; L.p1 = 0.5f; L.p2 = 0.5f; L.scale = 0.55f; L.folds = 8; L.iters = 36; L.density = 10;
      e.pal = 5; e.speed = 34; e.morph = 14; break;
    case 5:   // Midnight Reef
      L.family = FAM_TRAP; L.sub = 2; L.ca = 0.285f; L.cb = 0.01f; L.p1 = 0.6f; L.scale = 0.8f; L.iters = 28; L.density = 11; L.ripple = 14;
      e.pal = 6; e.style = FLOW_RIPPLE; e.speed = 32; break;
    case 6:   // Liquid Circuit
      L.family = FAM_TRICORN; L.cx = -0.2f; L.scale = 1.6f; L.tile = 2; L.fold = 1; L.iters = 44; L.density = 14;
      e.pal = 7; e.style = FLOW_ALTERNATE; e.speed = 40; break;
    case 7:   // Aurora Fold
      L.family = FAM_PHOENIX; L.ca = 0.5667f; L.cb = -0.5f; L.scale = 1.35f; L.mirror = 2; L.fold = 1; L.iters = 60; L.density = 14;
      e.pal = 8; e.style = FLOW_PALINDROME; e.speed = 36; e.interior = 1; break;
    case 8:   // Electric Fern
      L.family = FAM_IFS; L.sub = 0; L.scale = 0.92f; L.density = 20; e.pal = 9; e.speed = 44; e.morph = 22; break;

    case 9:   // 3 Venus Flytraps: three recursive petal clusters with mirrored, tooth-like tips
      L.family = FAM_TRAP; L.sub = 2; L.ca = -0.12f; L.cb = 0.74f; L.p1 = 0.55f; L.scale = 0.45f; L.folds = 3; L.iters = 30; L.density = 12;
      L.field = FLD_RADIAL; L.fieldAmt = 50; e.pal = 15; e.phaseOn = 1; e.style = FLOW_PULSE; e.speed = 40; break;
    case 10:  // Wadrand: offset lattice with crooked, nested contours and asymmetric folds
      L.family = FAM_KIFS; L.sub = 4; L.ca = 0.31f; L.cb = -0.3f; L.p1 = 0.62f; L.p2 = 0.38f; L.cx = 0.18f; L.cy = -0.11f; L.scale = 1.4f; L.tile = 3; L.fold = 2;
      L.rot = 0.21f; L.iters = 30; L.density = 13; L.scale = 1.1f; e.pal = 9; e.style = FLOW_ALTERNATE; e.speed = 34; break;
    case 11:  // Hypnovision: radial orbit traps and logarithmic rings
      L.family = FAM_TRAP; L.sub = 0; L.ca = -0.75f; L.cb = 0.05f; L.p1 = 0.5f; L.scale = 1.2f; L.twist = 22; L.iters = 24; L.density = 12;
      L.field = FLD_TUNNEL; L.fieldAmt = 85; e.pal = 0; e.phaseOn = 1; e.dir = -1; e.speed = 50; break;
    case 12:  // Going Up?: vertically repeated recursive cells with rising, stair-like contours
      L.family = FAM_KIFS; L.sub = 3; L.scale = 1.15f; L.rot = 0.785f; L.cy = 0.2f; L.iters = 40; L.density = 12; L.mirror = 1;
      L.field = FLD_RISE; L.fieldAmt = 70; e.pal = 14; e.phaseOn = 1; e.speed = 44; break;
    case 13:  // Hula: nested elliptical ribbons and repeated orbit-trap loops
      L.family = FAM_TRAP; L.sub = 0; L.ca = -0.62f; L.cb = 0.43f; L.p1 = 0.85f; L.scale = 1.35f; L.iters = 22; L.density = 13; L.ripple = 8;
      e.pal = 13; e.style = FLOW_ALTERNATE; e.spin = 6; e.speed = 40; break;
    case 14:  // Intestines: meandering Julia filaments and tubular folds
      L.family = FAM_JULIA; L.ca = -0.7269f; L.cb = 0.1889f; L.scale = 1.05f; L.colorMode = CM_TRAP; L.sub = 1; L.iters = 60; L.density = 8; L.p1 = 0.4f;
      e.pal = 2; e.speed = 36; break;
    case 15:  // The Tongue: elongated biomorph with a rounded lobe and a tapering spine
      L.family = FAM_BIOMORPH; L.power = 3; L.ca = 0.5f; L.cb = 0.0f; L.scale = 1.5f; L.rot = 1.5708f; L.cy = 0.0f; L.iters = 26; L.density = 11;
      L.field = FLD_RISE; L.fieldAmt = 55; e.pal = 10; e.phaseOn = 1; e.speed = 24; break;
    case 16:  // Cobra Head: mirrored lobes with hood-like flares
      L.family = FAM_JULIA; L.ca = -0.1f; L.cb = 0.8f; L.scale = 1.25f; L.mirror = 1; L.rot = 1.5708f; L.iters = 60; L.density = 14;
      L.field = FLD_SWEEP; L.fieldAmt = 65; e.pal = 7; e.phaseOn = 1; e.style = FLOW_PULSE; e.speed = 40; break;
    case 17:  // Snake River: a sinuous orbit-trap path with banks and forked tributaries
      L.family = FAM_TRAP; L.sub = 1; L.ca = 0.37f; L.cb = 0.1f; L.p1 = 0.5f; L.scale = 1.1f; L.ripple = 30; L.rot = 0.5f; L.iters = 30; L.density = 9;
      e.pal = 6; e.speed = 40; break;
    case 18:  // Lom: sculpted, asymmetrical orbit field with compact cellular knots
      L.family = FAM_TRAP; L.sub = 3; L.ca = -0.54f; L.cb = 0.54f; L.p1 = 0.42f; L.scale = 1.1f; L.tile = 2; L.rot = 0.35f; L.cx = 0.1f; L.iters = 24; L.density = 11;
      e.pal = 9; e.style = FLOW_ALTERNATE; e.speed = 34; e.band = 2; break;
    case 19:  // Bow Tie: two opposing saddle-shaped lobes with a folded central junction
      L.family = FAM_JULIA; L.ca = -1.0f; L.cb = 0.0f; L.scale = 1.25f; L.mirror = 3; L.fold = 1; L.iters = 48; L.density = 9;
      L.colorMode = CM_TRAP; L.sub = 0; L.p1 = 0.5f;
      L.field = FLD_RADIAL; L.fieldAmt = 55; e.pal = 4; e.phaseOn = 1; e.style = FLOW_PALINDROME; e.speed = 40; break;
    case 20:  // Julia Galaxy: spiral orbits with clustered stars and nested arms
      L.family = FAM_JULIA; L.ca = -0.75f; L.cb = 0.11f; L.scale = 0.9f; L.colorMode = CM_ANGLE; L.twist = 14; L.iters = 110; L.density = 10;
      e.pal = 11; e.style = FLOW_ALTERNATE; e.spin = -4; e.speed = 42; break;
    case 21:  // Twisty Tunnel: log-polar mapping and recursive rings with a twisting opening
      L.family = FAM_KIFS; L.sub = 3; L.polar = POL_TUNNEL; L.folds = 4; L.twist = 40; L.scale = 1.0f; L.iters = 32; L.density = 12;
      L.field = FLD_TUNNEL; L.fieldAmt = 90; e.pal = 1; e.phaseOn = 1; e.dir = -1; e.speed = 54; e.spin = 5; break;
    case 22:  // Globe: spherical projection of a repeated orbit field
      L.family = FAM_TRAP; L.sub = 3; L.polar = POL_GLOBE; L.ca = -0.4f; L.cb = 0.6f; L.p1 = 0.5f; L.scale = 1.3f; L.tile = 2; L.iters = 22; L.density = 10;
      L.field = FLD_RISE; L.fieldAmt = 40; e.pal = 6; e.phaseOn = 1; e.spin = 8; e.speed = 36; break;
    case 23:  // Nose: rounded twin folds, tapered bridge and small nested contour details
      L.family = FAM_MANDEL; L.power = 3; L.scale = 1.0f; L.rot = 1.5708f; L.cx = 0.0f; L.cy = 0.0f; L.mirror = 1; L.iters = 48; L.density = 20;
      L.field = FLD_RISE; L.fieldAmt = 50; e.pal = 14; e.phaseOn = 1; e.dir = -1; e.speed = 36; break;
    case 24:  // Rabbit Hole: concentric spiral funnel with smaller nested offsets
      L.family = FAM_JULIA; L.ca = -0.123f; L.cb = 0.745f; L.scale = 1.2f; L.twist = 45; L.iters = 60; L.density = 14;
      L.field = FLD_TUNNEL; L.fieldAmt = 80; e.pal = 8; e.phaseOn = 1; e.dir = -1; e.speed = 48; e.breathe = 20; break;
    case 25:  // Waves: sinusoidal distortion over a repeated fractal contour field
      L.family = FAM_MANDEL; L.cx = -0.6f; L.scale = 1.3f; L.ripple = 60; L.tile = 2; L.iters = 40; L.density = 16;
      L.field = FLD_SWEEP; L.fieldAmt = 70; e.pal = 11; e.phaseOn = 1; e.speed = 46; break;
    case 26:  // Mandel Tip: zoomed Mandelbrot boundary near a branching cusp with small satellites
      L.family = FAM_MANDEL; L.cx = -0.1011f; L.cy = 0.9563f; L.scale = 0.085f; L.iters = 120; L.density = 8; e.pal = 0; e.speed = 52; e.morph = 5; break;
    case 27:  // Bonsai Tree: recursive branch canopy with a tapering trunk
      L.family = FAM_KIFS; L.sub = 2; L.ca = 0.0f; L.cb = 0.0f; L.scale = 1.0f; L.iters = 50; L.density = 12; e.pal = 3; e.speed = 40; e.morph = 26; break;
    default:  // Kidneys: paired curved lobes with mirrored orbit contours
      L.family = FAM_JULIA; L.ca = 0.28f; L.cb = 0.008f; L.scale = 1.2f; L.mirror = 1; L.rot = 1.5708f; L.colorMode = CM_TRAP; L.sub = 0; L.p1 = 0.45f; L.iters = 44; L.density = 9;
      e.pal = 2; e.style = FLOW_ALTERNATE; e.speed = 38; break;
  }
}

static void sceneDefault(Scene& s) {
  memset(&s, 0, sizeof(s));
  PresetExtra e;
  presetGet(0, s.L[0], e);
  palFromDef(s.pal[0], e.pal); s.pal[0].interior = e.interior;
  s.speed[0] = e.speed; s.dir[0] = e.dir; s.flowStyle = e.style; s.phaseOn = e.phaseOn; s.morph = e.morph; s.spin = e.spin;
  presetGet(1, s.L[1], e);
  palFromDef(s.pal[1], e.pal);
  s.speed[1] = e.speed; s.dir[1] = e.dir;
  s.mix = MIX_SINGLE; s.mixAmt = 128; s.profile = PROF_GLIDE;
  s.gesture = GES_EXPLORE;
  rfDefault(s.rf);
}
// put a preset into slot A (0) or B (1). Scene-wide motion follows slot A.
static void sceneApplyPreset(Scene& s, int slot, int id) {
  PresetExtra e;
  presetGet(id, s.L[slot], e);
  if (!(s.locks & LOCK_PALETTE)) { palFromDef(s.pal[slot], e.pal); s.pal[slot].band = e.band; s.pal[slot].interior = e.interior; }
  if (!(s.locks & LOCK_SPEED)) { s.speed[slot] = e.speed; s.dir[slot] = e.dir; }
  if (slot == 0) { s.flowStyle = e.style; s.phaseOn = e.phaseOn; s.morph = e.morph; s.spin = e.spin; s.breathe = e.breathe; }
}
// clamp everything after loading a file, so a damaged recipe cannot crash the renderer
static void sceneSanitize(Scene& s) {
  for (int k = 0; k < 2; k++) {
    Layer& L = s.L[k];
    if (L.family >= FAM_COUNT) L.family = FAM_JULIA;
    if (L.sub >= famSubCount(L.family) && L.family != FAM_MANDEL && L.family != FAM_JULIA && L.family != FAM_PHOENIX && L.family != FAM_SHIP && L.family != FAM_TRICORN) L.sub = 0;
    if (L.sub > 4) L.sub = 0;
    L.iters = (uint8_t)iclamp(L.iters, 8, ITER_MAX);
    L.power = (uint8_t)iclamp(L.power, 2, 6);
    if (!(L.scale > 1e-6f) || !(L.scale < 50.0f)) L.scale = 1.3f;
    if (!(fabsq(L.cx) < 100.0f)) L.cx = 0;
    if (!(fabsq(L.cy) < 100.0f)) L.cy = 0;
    if (!(fabsq(L.rot) < 1000.0f)) L.rot = 0;
    if (!(fabsq(L.ca) < 10.0f)) L.ca = 0;
    if (!(fabsq(L.cb) < 10.0f)) L.cb = 0;
    if (!(fabsq(L.p1) < 10.0f)) L.p1 = 0.5f;
    if (!(fabsq(L.p2) < 10.0f)) L.p2 = 0.5f;
    if (L.mirror > 3) L.mirror = 0;
    if (L.folds > 12) L.folds = 12;
    if (L.folds == 1) L.folds = 0;
    if (L.tile > 6) L.tile = 6;
    if (L.tile == 1) L.tile = 0;
    L.twist = (int8_t)iclamp(L.twist, -100, 100);
    if (L.warp > 100) L.warp = 100;
    if (L.ripple > 100) L.ripple = 100;
    if (L.fold > 3) L.fold = 3;
    if (L.polar >= POL_COUNT) L.polar = 0;
    if (L.colorMode >= CM_COUNT) L.colorMode = 0;
    L.density = (uint8_t)iclamp(L.density, 1, 60);
    if (L.field >= FLD_COUNT) L.field = 0;
    if (L.fieldAmt > 100) L.fieldAmt = 100;
    if (L.preset >= PRESET_COUNT) L.preset = 255;
    palSanitize(s.pal[k]);
    if (s.speed[k] > 100) s.speed[k] = 100;
    s.dir[k] = s.dir[k] < 0 ? -1 : 1;
  }
  if (s.mix >= MIX_COUNT) s.mix = MIX_SINGLE;
  if (s.profile >= PROF_COUNT) s.profile = 0;
  if (s.overlay >= OVL_COUNT) s.overlay = 0;
  if (s.flowStyle >= FLOW_COUNT) s.flowStyle = 0;
  if (s.speedMod >= SMOD_COUNT) s.speedMod = 0;
  if (s.gesture >= GES_COUNT) s.gesture = 0;
  s.phaseOn = s.phaseOn ? 1 : 0; s.stepped = s.stepped ? 1 : 0; s.opposing = s.opposing ? 1 : 0; s.tileAnim = s.tileAnim ? 1 : 0;
  if (s.morph > 100) s.morph = 100;
  s.spin = (int8_t)iclamp(s.spin, -50, 50);
  if (s.breathe > 100) s.breathe = 100;
  if (s.autoVary > 30) s.autoVary = 30;
  if (!(fabsq(s.focX) < 2.0f)) s.focX = 0;
  if (!(fabsq(s.focY) < 2.0f)) s.focY = 0;
  RfCfg& r = s.rf;
  r.on = r.on ? 1 : 0;
  if (r.sens > 100) r.sens = 100;
  for (int i = 0; i < RFS_COUNT; i++) if (r.target[i] >= RFT_COUNT) r.target[i] = RFT_NONE;
  if (r.outMin > 100) r.outMin = 100;
  if (r.outMax > 100) r.outMax = 100;
  if (r.outMax < r.outMin) r.outMax = r.outMin;
  r.interval = (uint8_t)iclamp(r.interval, 3, 8);
  if (r.smooth > 100) r.smooth = 100;
  if (r.hyst > 50) r.hyst = 50;
  if (r.influence > 100) r.influence = 100;
  r.cooldown = (uint8_t)iclamp(r.cooldown, 2, 120);
}

// Surprise: a new composition from a seed. The same seed always gives the same composition.
static void sceneSurprise(Scene& s, uint32_t seed) {
  Rng r(hash32(seed) | 1u);
  static const uint8_t fams[] = { FAM_JULIA, FAM_JULIA, FAM_JULIA, FAM_MANDEL, FAM_PHOENIX, FAM_SHIP, FAM_TRICORN, FAM_NEWTON, FAM_NOVA,
                                  FAM_TRAP, FAM_TRAP, FAM_BIOMORPH, FAM_KIFS, FAM_KIFS, FAM_ATTRACTOR, FAM_IFS };
  static const float juliaC[][2] = { {-0.8f,0.156f}, {-0.4f,0.6f}, {0.285f,0.01f}, {-0.70176f,-0.3842f}, {-0.835f,-0.2321f}, {0.355f,0.355f},
                                     {-0.54f,0.54f}, {0.37f,0.1f}, {-0.75f,0.11f}, {-0.123f,0.745f}, {-0.1f,0.651f}, {-1.0f,0.0f} };
  for (int k = 0; k < 2; k++) {
    Layer& L = s.L[k];
    uint8_t keepFam = L.family, keepSub = L.sub;
    layerDefault(L);
    L.seed = r.next();
    L.family = (s.locks & LOCK_FAMILY) ? keepFam : fams[r.pick((int)sizeof(fams))];
    L.sub = (s.locks & LOCK_FAMILY) ? keepSub : (uint8_t)r.pick(famSubCount(L.family));
    if (L.family == FAM_DRAWING) L.family = FAM_JULIA;
    int j = r.pick(12);
    L.ca = juliaC[j][0] + r.range(-0.02f, 0.02f); L.cb = juliaC[j][1] + r.range(-0.02f, 0.02f);
    L.scale = r.range(1.0f, 1.5f); L.iters = (uint8_t)(32 + r.pick(48)); L.density = (uint8_t)(8 + r.pick(14));
    switch (L.family) {
      case FAM_MANDEL: L.ca = 0; L.cb = 0; L.cx = -0.6f; L.power = (uint8_t)(r.pick(4) == 0 ? 3 : 2); if (L.power > 2) L.cx = 0; break;
      case FAM_PHOENIX: L.ca = 0.5667f + r.range(-0.05f, 0.05f); L.cb = -0.5f + r.range(-0.08f, 0.08f); break;
      case FAM_SHIP: L.ca = 0; L.cb = 0; L.cx = -0.4f; L.cy = -0.5f; L.scale = 1.4f; break;
      case FAM_TRICORN: L.ca = 0; L.cb = 0; L.cx = -0.2f; L.scale = 1.6f; break;
      case FAM_NEWTON: L.power = (uint8_t)(3 + r.pick(4)); L.ca = r.range(-0.3f, 0.3f); L.cb = r.range(-0.3f, 0.3f); L.iters = 36; L.density = 10; break;
      case FAM_NOVA: L.power = (uint8_t)(3 + r.pick(2)); L.ca = 0; L.cb = 0; L.cx = -0.3f; L.scale = 1.2f; L.iters = 40; L.density = 10; break;
      case FAM_TRAP: L.p1 = r.range(0.3f, 0.9f); L.iters = (uint8_t)(20 + r.pick(14)); L.density = (uint8_t)(8 + r.pick(6)); break;
      case FAM_BIOMORPH: L.power = (uint8_t)(2 + r.pick(3)); L.ca = r.range(-0.6f, 0.6f); L.cb = r.range(-0.4f, 0.4f); L.scale = 1.6f; L.iters = 26; break;
      case FAM_KIFS: L.ca = r.range(-0.3f, 0.3f); L.cb = r.range(-0.3f, 0.3f); L.p1 = r.range(0.3f, 0.7f); L.p2 = r.range(0.3f, 0.7f); L.iters = 40; L.density = 10; break;
      case FAM_ATTRACTOR: L.ca = r.range(-0.4f, 0.4f); L.cb = r.range(-0.4f, 0.4f); L.p1 = r.unit(); L.p2 = r.unit(); L.scale = 1.0f; L.density = 20; break;
      case FAM_IFS: L.ca = r.range(-0.3f, 0.3f); L.cb = r.range(-0.3f, 0.3f); L.scale = 1.05f; L.density = 20; break;
      default: break;
    }
    if (!(s.locks & LOCK_SYMMETRY)) {
      int sym = r.pick(8);
      if (sym == 0) L.folds = (uint8_t)(3 + r.pick(6)); else if (sym == 1) L.mirror = (uint8_t)(1 + r.pick(3)); else if (sym == 2) L.tile = (uint8_t)(2 + r.pick(2));
      if (r.pick(5) == 0) L.twist = (int8_t)(r.pick(60) - 30);
      if (r.pick(6) == 0) L.ripple = (uint8_t)r.pick(40);
    }
    // phase field: the three ring-shaped ones (radial, ripple, tunnel) together come up once in five
    static const uint8_t flds[] = { FLD_ANGULAR, FLD_ANGULAR, FLD_ANGULAR, FLD_ANGULAR, FLD_RISE, FLD_RISE, FLD_RISE, FLD_RISE,
                                    FLD_SWEEP, FLD_SWEEP, FLD_SWEEP, FLD_SWEEP, FLD_RADIAL, FLD_RIPPLE, FLD_TUNNEL };
    L.field = flds[r.pick((int)sizeof(flds))]; L.fieldAmt = (uint8_t)(30 + r.pick(60));
    L.colorMode = (uint8_t)(r.pick(5) == 0 ? CM_ANGLE : CM_SMOOTH);
    if (!(s.locks & LOCK_PALETTE)) { palFromDef(s.pal[k], r.pick(PAL_COUNT)); s.pal[k].band = (uint8_t)(1 + (r.pick(4) == 0)); }
    if (!(s.locks & LOCK_SPEED)) { s.speed[k] = (uint8_t)(28 + r.pick(30)); s.dir[k] = r.pick(2) ? 1 : -1; }
  }
  int m = r.pick(10);
  // two-layer mixers: "Radial regions" (rings) is one choice in nineteen, the others three each
  static const uint8_t mixes[] = { MIX_ORBIT, MIX_ORBIT, MIX_ORBIT, MIX_WEIGHT, MIX_WEIGHT, MIX_WEIGHT, MIX_BANDS, MIX_BANDS, MIX_BANDS, MIX_DIFF, MIX_DIFF, MIX_DIFF,
                                   MIX_CELLS, MIX_CELLS, MIX_CELLS, MIX_MASK, MIX_MASK, MIX_MASK, MIX_RADIAL };
  s.mix = (uint8_t)(m < 5 ? (int)MIX_SINGLE : (int)mixes[r.pick((int)sizeof(mixes))]);
  if (famIsPoint(s.L[0].family, s.L[0].sub) || famIsPoint(s.L[1].family, s.L[1].sub)) { if (s.mix == MIX_ORBIT || s.mix == MIX_DIFF || s.mix == MIX_MASK) s.mix = MIX_SINGLE; }
  s.mixAmt = (uint8_t)(80 + r.pick(100));
  s.phaseOn = (uint8_t)r.pick(2);
  s.flowStyle = (uint8_t)r.pick(FLOW_COUNT);
  s.hybridVar = (uint8_t)r.pick(3);
  s.morph = (uint8_t)(r.pick(3) ? 10 + r.pick(20) : 0);
  s.spin = (int8_t)(r.pick(4) == 0 ? r.pick(13) - 6 : 0);
  s.focX = s.focY = 0;
  s.hasSource = 0;
}
// a composition whose picture is ruled by concentric rings
static bool sceneRingLike(const Scene& s) {
  if (s.mix == MIX_RADIAL) return true;
  const int layers = s.mix == MIX_SINGLE ? 1 : 2;
  for (int k = 0; k < layers; k++) {
    const Layer& L = s.L[k];
    if (s.phaseOn && (L.field == FLD_RADIAL || L.field == FLD_RIPPLE || L.field == FLD_TUNNEL)) return true;
    if (L.family == FAM_TRAP && L.sub == 0) return true;                    // orbit trap "Ring"
  }
  return false;
}
