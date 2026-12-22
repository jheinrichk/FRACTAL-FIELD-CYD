// store.h - saved files: composition recipes, drawings and clock themes, the session autosave, the
// Gallery index and PNG export.
//
// One file per item, named by an internal id ("f0012.ffl"); the name the user typed lives inside the file.
// Layout: 64 byte header (magic, format version, type, name, date, counters, payload length and CRC-32),
// then tagged chunks (thumbnail, composition, strokes, clock settings). Unknown chunks are skipped, a
// wrong check sum rejects the file. A file is written under a temporary name, read back and checked, and
// only then put in place of the old one, so a power cut never destroys the previous save.
#pragma once
#include "drawing.h"

#define FF_FMT_VERSION 1
enum { FT_COMP = 1, FT_DRAWING = 2, FT_CLOCK = 3, FT_SESSION = 5 };
static const char* const FT_NAMES[] = { "", "Fractal", "Drawing", "Clock theme", "", "Session" };
enum { CH_THUMB = 1, CH_SCENE = 2, CH_STROKES = 3, CH_CLOCK = 4 };
#define THUMB_W 40
#define THUMB_H 30
#define HDR_SIZE 64

// clock appearance, saved as part of a clock theme
struct ClockCfg {
  uint8_t face;        // 0 digital, 1 analog
  uint8_t h24, showSec, showDate, showDay;
  uint8_t dateFmt;     // 0 US, 1 international, 2 ISO
  uint8_t pos;         // 0..8, 3 x 3 grid
  uint8_t size;        // 0 small, 1 medium, 2 large
  uint8_t accent;      // accent colour 0..7
  uint8_t backdrop;    // 0 contour only, 1 translucent panel
  uint8_t bandSync;    // colour bands follow: 0 free, 1 seconds, 2 minutes, 3 hours, 4 day
  uint8_t quiet;       // slower colour motion behind the clock
  uint8_t dailySeed, seasonPal, hourlyGeo;
  uint8_t bgMode;      // 0 current composition, 1 rotate saved favourites
  uint8_t rotateMin;   // minutes between favourites
  uint8_t shift;       // slow shift of the stationary face
  uint8_t lockBg;      // touch does not change the background recipe
  uint8_t numStyle;    // numerals and hands: 0 solid, 1 outline, 2 light
  uint8_t dial;        // analog dial marks: 0 hours, 1 quarters, 2 minutes, 3 none
};
static void clockCfgDefault(ClockCfg& c) {
  memset(&c, 0, sizeof(c));
  c.face = 0; c.h24 = 0; c.showSec = 1; c.showDate = 1; c.showDay = 1; c.pos = 4; c.size = 2; c.accent = 0; c.backdrop = 1;
  c.quiet = 1; c.rotateMin = 10; c.shift = 1;
}

struct FileHdr {
  uint8_t  type, flags;           // flags bit 0: favourite
  char     name[24];
  uint32_t mtime, seq, len, crc;
  uint16_t srcId;
};
struct GalItem { uint16_t id; uint8_t vol, type, flags; char name[24]; uint32_t mtime, seq; };

// ---- byte writer and reader --------------------------------------------------------------------
struct Wr {
  uint8_t* p; size_t cap, n; bool ok;
  Wr(uint8_t* b, size_t c) : p(b), cap(c), n(0), ok(true) {}
  void u8(uint8_t v) { if (n + 1 > cap) { ok = false; return; } p[n++] = v; }
  void u16(uint16_t v) { u8((uint8_t)v); u8((uint8_t)(v >> 8)); }
  void u32(uint32_t v) { u16((uint16_t)v); u16((uint16_t)(v >> 16)); }
  void f32(float v) { uint32_t u; memcpy(&u, &v, 4); u32(u); }
  void bytes(const void* b, size_t len) { if (n + len > cap) { ok = false; return; } memcpy(p + n, b, len); n += len; }
};
struct Rd {
  const uint8_t* p; size_t len, i; bool ok;
  Rd(const uint8_t* b, size_t l) : p(b), len(l), i(0), ok(true) {}
  uint8_t u8() { if (i + 1 > len) { ok = false; return 0; } return p[i++]; }
  uint16_t u16() { uint16_t a = u8(); return (uint16_t)(a | (u8() << 8)); }
  uint32_t u32() { uint32_t a = u16(); return a | ((uint32_t)u16() << 16); }
  float f32() { uint32_t u = u32(); float v; memcpy(&v, &u, 4); return v; }
  void bytes(void* b, size_t n) { if (i + n > len) { ok = false; memset(b, 0, n); return; } memcpy(b, p + i, n); i += n; }
};

static void serLayer(Wr& w, const Layer& L) {
  w.u8(L.family); w.u8(L.sub); w.u8(L.iters); w.u8(L.power);
  w.f32(L.cx); w.f32(L.cy); w.f32(L.scale); w.f32(L.rot); w.f32(L.ca); w.f32(L.cb); w.f32(L.p1); w.f32(L.p2);
  w.u32(L.seed);
  w.u8(L.mirror); w.u8(L.folds); w.u8(L.tile); w.u8((uint8_t)L.twist); w.u8(L.warp); w.u8(L.ripple); w.u8(L.fold); w.u8(L.polar);
  w.u8(L.colorMode); w.u8(L.density); w.u8(L.field); w.u8(L.fieldAmt); w.u8(L.preset);
}
static void desLayer(Rd& r, Layer& L) {
  memset(&L, 0, sizeof(L));
  L.family = r.u8(); L.sub = r.u8(); L.iters = r.u8(); L.power = r.u8();
  L.cx = r.f32(); L.cy = r.f32(); L.scale = r.f32(); L.rot = r.f32(); L.ca = r.f32(); L.cb = r.f32(); L.p1 = r.f32(); L.p2 = r.f32();
  L.seed = r.u32();
  L.mirror = r.u8(); L.folds = r.u8(); L.tile = r.u8(); L.twist = (int8_t)r.u8(); L.warp = r.u8(); L.ripple = r.u8(); L.fold = r.u8(); L.polar = r.u8();
  L.colorMode = r.u8(); L.density = r.u8(); L.field = r.u8(); L.fieldAmt = r.u8(); L.preset = r.u8();
}
static void serPal(Wr& w, const Pal& p) {
  w.u8(p.n); w.bytes(p.pos, PAL_STOPS); w.bytes(p.rgb, PAL_STOPS * 3);
  w.u8(p.interior); w.u8(p.sat); w.u8(p.con); w.u8(p.bri); w.u8(p.band); w.u8(p.quant); w.u8(p.ofs); w.u8(p.id);
}
static void desPal(Rd& r, Pal& p) {
  memset(&p, 0, sizeof(p));
  p.n = r.u8(); r.bytes(p.pos, PAL_STOPS); r.bytes(p.rgb, PAL_STOPS * 3);
  p.interior = r.u8(); p.sat = r.u8(); p.con = r.u8(); p.bri = r.u8(); p.band = r.u8(); p.quant = r.u8(); p.ofs = r.u8(); p.id = r.u8();
}
static void serScene(Wr& w, const Scene& s) {
  for (int k = 0; k < 2; k++) serLayer(w, s.L[k]);
  for (int k = 0; k < 2; k++) serPal(w, s.pal[k]);
  w.u8(s.mix); w.u8(s.mixAmt); w.u8(s.profile); w.u8(s.hybridVar); w.u8(s.phaseOn); w.u8(s.overlay);
  w.u8(s.speed[0]); w.u8(s.speed[1]); w.u8((uint8_t)s.dir[0]); w.u8((uint8_t)s.dir[1]);
  w.u8(s.flowStyle); w.u8(s.stepped); w.u8(s.speedMod); w.u8(s.opposing);
  w.u8(s.morph); w.u8((uint8_t)s.spin); w.u8(s.breathe); w.u8(s.tileAnim); w.u8(s.autoVary); w.u8(s.locks); w.u8(s.gesture);
  w.f32(s.focX); w.f32(s.focY);
  const RfCfg& r = s.rf;
  w.u8(r.on); w.u8(r.sens); w.bytes(r.target, RFS_COUNT); w.u8(r.outMin); w.u8(r.outMax); w.u8(r.interval); w.u8(r.smooth); w.u8(r.hyst); w.u8(r.influence); w.u8(r.cooldown);
  w.u8(s.hasSource);
  w.f32(anim.phase[0]); w.f32(anim.phase[1]); w.f32(anim.morphT); w.u8(anim.frozen);
}
static bool desScene(Rd& rd, Scene& s, float phase[2], float& morphT, uint8_t& frozen) {
  memset(&s, 0, sizeof(s));
  for (int k = 0; k < 2; k++) desLayer(rd, s.L[k]);
  for (int k = 0; k < 2; k++) desPal(rd, s.pal[k]);
  s.mix = rd.u8(); s.mixAmt = rd.u8(); s.profile = rd.u8(); s.hybridVar = rd.u8(); s.phaseOn = rd.u8(); s.overlay = rd.u8();
  s.speed[0] = rd.u8(); s.speed[1] = rd.u8(); s.dir[0] = (int8_t)rd.u8(); s.dir[1] = (int8_t)rd.u8();
  s.flowStyle = rd.u8(); s.stepped = rd.u8(); s.speedMod = rd.u8(); s.opposing = rd.u8();
  s.morph = rd.u8(); s.spin = (int8_t)rd.u8(); s.breathe = rd.u8(); s.tileAnim = rd.u8(); s.autoVary = rd.u8(); s.locks = rd.u8(); s.gesture = rd.u8();
  s.focX = rd.f32(); s.focY = rd.f32();
  RfCfg& r = s.rf;
  r.on = rd.u8(); r.sens = rd.u8(); rd.bytes(r.target, RFS_COUNT); r.outMin = rd.u8(); r.outMax = rd.u8(); r.interval = rd.u8(); r.smooth = rd.u8(); r.hyst = rd.u8(); r.influence = rd.u8(); r.cooldown = rd.u8();
  s.hasSource = rd.u8();
  phase[0] = rd.f32(); phase[1] = rd.f32(); morphT = rd.f32(); frozen = rd.u8();
  if (!rd.ok) return false;
  if (!(fabsq(phase[0]) < 70000.0f)) phase[0] = 0;
  if (!(fabsq(phase[1]) < 70000.0f)) phase[1] = 0;
  if (!(morphT >= 0.0f && morphT < 1e7f)) morphT = 0;
  sceneSanitize(s);
  return true;
}
// strokes are stored with positions normalised to 0..65535 so they do not depend on the screen size
static void serStrokes(Wr& w, const DrawSet& d) {
  w.u16(d.nStrokes); w.u16(d.nPts);
  for (int i = 0; i < d.nStrokes; i++) { const StrokeHdr& s = d.st[i]; w.u16(s.start); w.u16(s.count); w.u16(s.color); w.u8(s.width); w.u8(s.tool); }
  for (int i = 0; i < d.nPts; i++) { w.u16((uint16_t)((uint32_t)d.x[i] * 65535u / (SCREEN_W - 1))); w.u16((uint16_t)((uint32_t)d.y[i] * 65535u / (SCREEN_H - 1))); }
}
static bool desStrokes(Rd& r, DrawSet& d) {
  int ns = r.u16(), np = r.u16();
  if (!r.ok || ns > d.capStrokes || np > d.capPts) return false;
  for (int i = 0; i < ns; i++) {
    StrokeHdr& s = d.st[i];
    s.start = r.u16(); s.count = r.u16(); s.color = r.u16(); s.width = r.u8(); s.tool = r.u8();
    if ((int)s.start + (int)s.count > np) return false;
    s.width = (uint8_t)iclamp(s.width, 1, 24); s.tool = s.tool ? 1 : 0;
  }
  for (int i = 0; i < np; i++) {
    uint32_t x = r.u16(), y = r.u16();
    d.x[i] = (uint16_t)((x * (SCREEN_W - 1) + 32767u) / 65535u); d.y[i] = (uint8_t)((y * (SCREEN_H - 1) + 32767u) / 65535u);
  }
  if (!r.ok) return false;
  d.nStrokes = (uint16_t)ns; d.nPts = (uint16_t)np; d.redoStrokes = 0;
  return true;
}
static void serClock(Wr& w, const ClockCfg& c) {
  w.u8(c.face); w.u8(c.h24); w.u8(c.showSec); w.u8(c.showDate); w.u8(c.showDay); w.u8(c.dateFmt); w.u8(c.pos); w.u8(c.size); w.u8(c.accent); w.u8(c.backdrop);
  w.u8(c.bandSync); w.u8(c.quiet); w.u8(c.dailySeed); w.u8(c.seasonPal); w.u8(c.hourlyGeo); w.u8(c.bgMode); w.u8(c.rotateMin); w.u8(c.shift); w.u8(c.lockBg);
  w.u8(c.numStyle); w.u8(c.dial);
}
static void clockCfgSanitize(ClockCfg& c) {
  if (c.face > 1) c.face = 0;
  if (c.dateFmt > 2) c.dateFmt = 0;
  if (c.pos > 8) c.pos = 4;
  if (c.size > 2) c.size = 2;
  if (c.accent > 7) c.accent = 0;
  if (c.backdrop > 1) c.backdrop = 1;
  if (c.bandSync > 4) c.bandSync = 0;
  if (c.bgMode > 1) c.bgMode = 0;
  if (c.numStyle > 2) c.numStyle = 0;
  if (c.dial > 3) c.dial = 0;
  c.rotateMin = (uint8_t)iclamp(c.rotateMin, 1, 120);
}
static bool desClock(Rd& r, ClockCfg& c) {
  c.face = r.u8(); c.h24 = r.u8(); c.showSec = r.u8(); c.showDate = r.u8(); c.showDay = r.u8(); c.dateFmt = r.u8(); c.pos = r.u8(); c.size = r.u8(); c.accent = r.u8(); c.backdrop = r.u8();
  c.bandSync = r.u8(); c.quiet = r.u8(); c.dailySeed = r.u8(); c.seasonPal = r.u8(); c.hourlyGeo = r.u8(); c.bgMode = r.u8(); c.rotateMin = r.u8(); c.shift = r.u8(); c.lockBg = r.u8();
  c.numStyle = r.u8(); c.dial = r.u8();
  if (!r.ok) return false;
  clockCfgSanitize(c);
  return true;
}

// ---- header ------------------------------------------------------------------------------------
static void hdrWrite(uint8_t* b, const FileHdr& h) {
  memset(b, 0, HDR_SIZE);
  memcpy(b, "FFLD", 4);
  Wr w(b + 4, HDR_SIZE - 4);
  w.u16(FF_FMT_VERSION); w.u8(h.type); w.u8(h.flags); w.bytes(h.name, 24);
  w.u32(h.mtime); w.u32(h.seq); w.u32(h.len); w.u32(h.crc); w.u16(h.srcId);
  uint32_t hc = crc32Update(0, b, 56);
  b[56] = (uint8_t)hc; b[57] = (uint8_t)(hc >> 8); b[58] = (uint8_t)(hc >> 16); b[59] = (uint8_t)(hc >> 24);
}
// 0 ok, 1 not one of our files or damaged, 2 made by a newer version
static int hdrRead(const uint8_t* b, size_t n, FileHdr& h) {
  if (n < HDR_SIZE || memcmp(b, "FFLD", 4) != 0) return 1;
  uint32_t hc = (uint32_t)b[56] | ((uint32_t)b[57] << 8) | ((uint32_t)b[58] << 16) | ((uint32_t)b[59] << 24);
  if (hc != crc32Update(0, b, 56)) return 1;
  Rd r(b + 4, HDR_SIZE - 4);
  uint16_t ver = r.u16();
  h.type = r.u8(); h.flags = r.u8(); r.bytes(h.name, 24); h.name[23] = 0;
  h.mtime = r.u32(); h.seq = r.u32(); h.len = r.u32(); h.crc = r.u32(); h.srcId = r.u16();
  if (ver > FF_FMT_VERSION) return 2;
  if (h.type != FT_COMP && h.type != FT_DRAWING && h.type != FT_CLOCK && h.type != FT_SESSION) return 1;
  return 0;
}

// ---- state of the store ------------------------------------------------------------------------
static uint32_t stSeq = 0;              // save counter, used to sort by recent activity when the clock is not set
static uint16_t stNextId = 1;
static uint8_t  cfgStoreVol = 0;        // Settings: 0 = card when present, 1 = always internal
static uint16_t curFileId = 0;          // file the composition on screen was loaded from or saved to
static uint8_t  curFileVol = 0;
static char     curFileName[24] = "";
static bool     sceneDirty = false;     // changed since the last save
static char     stError[44] = "";
static bool     clockTimeValid();       // clock.h

#define ST_BUF_MAX 13700
static uint16_t thumbBuf[THUMB_W * THUMB_H];      // one thumbnail: the Gallery's selected item, or the one being saved
static void stPath(char* out, size_t cap, uint16_t id) { snprintf(out, cap, FF_DIR "/f%04u.ffl", (unsigned)id); }
static int stSaveVol() { return (cfgStoreVol == 0 && stOk(1)) ? 1 : 0; }
static void stCountersSave() { uint32_t v[2] = { stSeq, stNextId }; halPrefPut("stcnt", v, sizeof(v)); }
static void stCountersLoad() { uint32_t v[2]; if (halPrefGet("stcnt", v, sizeof(v))) { stSeq = v[0]; stNextId = (uint16_t)v[1]; } if (!stNextId) stNextId = 1; }
static uint16_t stNewId(int vol) {
  char path[32];
  for (int tries = 0; tries < 20000; tries++) {
    uint16_t id = stNextId++;
    if (!stNextId) stNextId = 1;
    stPath(path, sizeof(path), id);
    if (!stExists(vol, path) && !stExists(vol ^ 1, path)) return id;
  }
  return 0;
}

// Put a finished temporary file in place. The old file stays until the new one is safe.
static bool stCommit(int vol, const char* tmp, const char* fin) {
  char bak[40];
  snprintf(bak, sizeof(bak), "%s.bak", fin);
  if (!stExists(vol, fin)) return stRename(vol, tmp, fin);
  stRemove(vol, bak);
  if (!stRename(vol, fin, bak)) return false;
  if (!stRename(vol, tmp, fin)) { stRename(vol, bak, fin); return false; }
  stRemove(vol, bak);
  return true;
}
// after a power cut: a ".bak" without its file is the last good version
static void stRecoverOne(const char* name, uint32_t, void* user) {
  int vol = *(int*)user;
  size_t n = strlen(name);
  char a[48], b[48];
  if (n > 4 && !strcmp(name + n - 4, ".bak")) {
    snprintf(a, sizeof(a), FF_DIR "/%s", name);
    snprintf(b, sizeof(b), FF_DIR "/%.*s", (int)(n - 4), name);
    if (stExists(vol, b)) stRemove(vol, a); else stRename(vol, a, b);
  } else if (n > 4 && !strcmp(name + n - 4, ".new")) {
    snprintf(a, sizeof(a), FF_DIR "/%s", name);
    stRemove(vol, a);
  }
}
static void stRecover() { for (int v = 0; v < 2; v++) if (stOk(v)) { int vol = v; stList(v, FF_DIR, stRecoverOne, &vol); } }

// write header + payload safely; buf holds HDR_SIZE free bytes followed by the payload
static bool stSaveFile(int vol, const char* fin, uint8_t* buf, size_t payLen, FileHdr& h) {
  stError[0] = 0;
  if (!stOk(vol)) { snprintf(stError, sizeof(stError), "No storage available"); return false; }
  uint64_t total = stTotal(vol), used = stUsed(vol);
  if (total && used + payLen + HDR_SIZE + 8192 > total) { snprintf(stError, sizeof(stError), "Storage is full"); return false; }
  h.len = (uint32_t)payLen; h.crc = crc32Update(0, buf + HDR_SIZE, payLen);
  h.seq = ++stSeq;
  h.mtime = clockTimeValid() ? halEpoch() : 0;
  hdrWrite(buf, h);
  const char* tmp = FF_DIR "/_save.new";
  stRemove(vol, tmp);
  if (!stWrite(vol, tmp, buf, HDR_SIZE + payLen)) { stRemove(vol, tmp); snprintf(stError, sizeof(stError), "Write failed"); return false; }
  // read back and compare the check sum before the old file is replaced
  size_t got = 0;
  uint32_t want = crc32Update(0, buf, HDR_SIZE + payLen);
  if (!stRead(vol, tmp, buf, HDR_SIZE + payLen, got) || got != HDR_SIZE + payLen || crc32Update(0, buf, got) != want) {
    stRemove(vol, tmp); snprintf(stError, sizeof(stError), "Verify failed"); return false;
  }
  if (!stCommit(vol, tmp, fin)) { stRemove(vol, tmp); snprintf(stError, sizeof(stError), "Could not replace file"); return false; }
  stCountersSave();
  return true;
}

static void thumbMake(uint16_t* t) {
  for (int y = 0; y < THUMB_H; y++)
    for (int x = 0; x < THUMB_W; x++) t[y * THUMB_W + x] = fieldColor(x * SCREEN_W / THUMB_W + 4, y * SCREEN_H / THUMB_H + 4);
}
static void chunkBegin(Wr& w, uint8_t tag, size_t& mark) { w.u8(tag); mark = w.n; w.u16(0); }
static void chunkEnd(Wr& w, size_t mark) { if (!w.ok) return; size_t len = w.n - mark - 2; w.p[mark] = (uint8_t)len; w.p[mark + 1] = (uint8_t)(len >> 8); }

// what a file holds, after loading
struct Loaded { bool scene, strokes, clock, thumb; float phase[2], morphT; uint8_t frozen; };

static bool stParse(const uint8_t* pay, size_t len, Scene* sc, DrawSet* ds, ClockCfg* cc, uint16_t* thumb, Loaded& out) {
  memset(&out, 0, sizeof(out));
  Rd r(pay, len);
  while (r.i + 3 <= len) {
    uint8_t tag = r.u8(); uint16_t cl = r.u16();
    if (!r.ok || r.i + cl > len) return false;
    Rd c(pay + r.i, cl);
    if (tag == CH_SCENE && sc) { if (!desScene(c, *sc, out.phase, out.morphT, out.frozen)) return false; out.scene = true; }
    else if (tag == CH_STROKES && ds) { if (!desStrokes(c, *ds)) return false; out.strokes = true; }
    else if (tag == CH_CLOCK && cc) { if (!desClock(c, *cc)) return false; out.clock = true; }
    else if (tag == CH_THUMB && thumb && cl == THUMB_W * THUMB_H * 2) { memcpy(thumb, pay + r.i, cl); out.thumb = true; }
    r.i += cl;
  }
  return true;
}
// load a file completely. Returns 0 ok, else an error code and stError.
static int stLoad(int vol, const char* path, FileHdr& h, Scene* sc, DrawSet* ds, ClockCfg* cc, uint16_t* thumb, Loaded& out) {
  stError[0] = 0;
  uint8_t* buf = (uint8_t*)malloc(ST_BUF_MAX);
  if (!buf) { snprintf(stError, sizeof(stError), "Not enough memory"); return 5; }
  size_t n = 0;
  int rc = 0;
  if (!stRead(vol, path, buf, ST_BUF_MAX, n)) { snprintf(stError, sizeof(stError), "File could not be read"); rc = 1; }
  else {
    int hr = hdrRead(buf, n, h);
    if (hr == 2) { snprintf(stError, sizeof(stError), "Made by a newer version"); rc = 2; }
    else if (hr || h.len != n - HDR_SIZE || crc32Update(0, buf + HDR_SIZE, h.len) != h.crc) { snprintf(stError, sizeof(stError), "File is damaged"); rc = 3; }
    else if (!stParse(buf + HDR_SIZE, h.len, sc, ds, cc, thumb, out)) { snprintf(stError, sizeof(stError), "File content is not valid"); rc = 4; }
  }
  free(buf);
  return rc;
}

// ---- compositions ------------------------------------------------------------------------------
static bool saveComposition(uint8_t type, const char* name, uint16_t id, int vol, const ClockCfg* cc, uint8_t flags) {
  uint8_t* buf = (uint8_t*)malloc(ST_BUF_MAX);
  if (!buf) { snprintf(stError, sizeof(stError), "Not enough memory"); return false; }
  Wr w(buf + HDR_SIZE, ST_BUF_MAX - HDR_SIZE);
  size_t m;
  if (type != FT_SESSION) {
    chunkBegin(w, CH_THUMB, m);
    thumbMake(thumbBuf);
    w.bytes(thumbBuf, sizeof(thumbBuf));
    chunkEnd(w, m);
  }
  chunkBegin(w, CH_SCENE, m); serScene(w, S); chunkEnd(w, m);
  if (S.hasSource && drawSrc.nStrokes) { chunkBegin(w, CH_STROKES, m); serStrokes(w, drawSrc); chunkEnd(w, m); }
  if (cc) { chunkBegin(w, CH_CLOCK, m); serClock(w, *cc); chunkEnd(w, m); }
  bool ok = w.ok;
  if (!ok) snprintf(stError, sizeof(stError), "Composition is too large");
  if (ok) {
    FileHdr h; memset(&h, 0, sizeof(h));
    h.type = type; h.flags = flags; snprintf(h.name, sizeof(h.name), "%s", name); h.srcId = S.hasSource ? srcRefId : 0;
    char path[32];
    if (type == FT_SESSION) snprintf(path, sizeof(path), FF_DIR "/session.ffl"); else stPath(path, sizeof(path), id);
    ok = stSaveFile(vol, path, buf, w.n, h);
  }
  free(buf);
  return ok;
}
static void sessionSave() {
  if (!stOk(0)) return;
  uint32_t keep = stSeq;
  saveComposition(FT_SESSION, curFileName, 0, 0, nullptr, 0);
  stSeq = keep;                           // the autosave does not count as user activity
  uint16_t ref[3] = { curFileId, curFileVol, srcRefId };
  halPrefPut("sessref", ref, sizeof(ref));
}
static void applyLoadedScene(const Scene& sc, const Loaded& ld, bool keepPhase) {
  engineHalt();
  S = sc;
  if (keepPhase) { anim.phase[0] = ld.phase[0]; anim.phase[1] = ld.phase[1]; anim.morphT = ld.morphT; }
  anim.frozen = 0;
  if (S.hasSource && drawSrc.nStrokes) dfBuild(drawSrc);
  else if (S.L[0].family == FAM_DRAWING || S.L[1].family == FAM_DRAWING) { drawClear(drawSrc); dfBuild(drawSrc); }
  enginePalChanged(); engineFreshNext(); engineKick(KICK_FULL);
}
static bool sessionLoad() {
  static Scene sc; FileHdr h; Loaded ld;
  drawClear(drawSrc);
  if (stLoad(0, FF_DIR "/session.ffl", h, &sc, &drawSrc, nullptr, nullptr, ld) != 0 || !ld.scene) { drawClear(drawSrc); return false; }
  if (!ld.strokes) { drawClear(drawSrc); sc.hasSource = 0; }
  applyLoadedScene(sc, ld, true);
  uint16_t ref[3];
  if (halPrefGet("sessref", ref, sizeof(ref))) { curFileId = ref[0]; curFileVol = (uint8_t)(ref[1] & 1); srcRefId = ref[2]; }
  snprintf(curFileName, sizeof(curFileName), "%s", h.name);
  sceneDirty = false;
  return true;
}

// ---- gallery index -----------------------------------------------------------------------------
static GalItem* gal = nullptr;
static int galCount = 0;
static void galScanOne(const char* name, uint32_t size, void* user) {
  int vol = *(int*)user;
  unsigned id = 0;
  if (galCount >= GALLERY_MAX || size < HDR_SIZE) return;
  if (strlen(name) != 9 || name[0] != 'f' || strcmp(name + 5, ".ffl") != 0 || sscanf(name + 1, "%4u", &id) != 1 || id == 0) return;
  uint8_t hb[HDR_SIZE]; size_t n = 0; FileHdr h;
  char path[32];
  stPath(path, sizeof(path), (uint16_t)id);
  if (!stReadHead(vol, path, hb, HDR_SIZE, n) || hdrRead(hb, n, h) != 0 || h.type == FT_SESSION) return;
  GalItem& g = gal[galCount++];
  g.id = (uint16_t)id; g.vol = (uint8_t)vol; g.type = h.type; g.flags = h.flags; g.mtime = h.mtime; g.seq = h.seq;
  snprintf(g.name, sizeof(g.name), "%s", h.name[0] ? h.name : "(no name)");
}
// rebuild the index from the files themselves; sort: 0 recent, 1 name, 2 type
static bool galBuild(int sortMode) {
  if (!gal) gal = (GalItem*)malloc(sizeof(GalItem) * GALLERY_MAX);
  if (!gal) return false;
  galCount = 0;
  for (int v = 0; v < 2; v++) if (stOk(v)) { int vol = v; stList(v, FF_DIR, galScanOne, &vol); }
  for (int i = 1; i < galCount; i++) {
    GalItem t = gal[i]; int j = i;
    for (; j > 0; j--) {
      const GalItem& a = gal[j - 1];
      bool after;
      if (sortMode == 1) after = strcasecmp(a.name, t.name) > 0;
      else if (sortMode == 2) after = a.type > t.type || (a.type == t.type && strcasecmp(a.name, t.name) > 0);
      else after = a.seq < t.seq;
      if (!after) break;
      gal[j] = gal[j - 1];
    }
    gal[j] = t;
  }
  return true;
}
static void galFree() { if (gal) { free(gal); gal = nullptr; } galCount = 0; }

// rewrite only the header of a file (rename, favourite) with the safe commit
static bool stRewriteHeader(int vol, uint16_t id, const char* newName, int favourite) {
  uint8_t* buf = (uint8_t*)malloc(ST_BUF_MAX);
  if (!buf) { snprintf(stError, sizeof(stError), "Not enough memory"); return false; }
  char path[32]; stPath(path, sizeof(path), id);
  size_t n = 0; FileHdr h; bool ok = false;
  if (stRead(vol, path, buf, ST_BUF_MAX, n) && hdrRead(buf, n, h) == 0 && h.len == n - HDR_SIZE) {
    if (newName) snprintf(h.name, sizeof(h.name), "%s", newName);
    if (favourite >= 0) h.flags = (uint8_t)((h.flags & ~1) | (favourite ? 1 : 0));
    ok = stSaveFile(vol, path, buf, h.len, h);
  } else snprintf(stError, sizeof(stError), "File could not be read");
  free(buf);
  return ok;
}
// Save Copy: an independent duplicate under a new id
static bool stDuplicate(int vol, uint16_t id, const char* newName) {
  uint8_t* buf = (uint8_t*)malloc(ST_BUF_MAX);
  if (!buf) { snprintf(stError, sizeof(stError), "Not enough memory"); return false; }
  char path[32]; stPath(path, sizeof(path), id);
  size_t n = 0; FileHdr h; bool ok = false;
  if (stRead(vol, path, buf, ST_BUF_MAX, n) && hdrRead(buf, n, h) == 0 && h.len == n - HDR_SIZE) {
    uint16_t nid = stNewId(vol);
    if (nid) {
      snprintf(h.name, sizeof(h.name), "%s", newName);
      h.flags &= (uint8_t)~1;
      stPath(path, sizeof(path), nid);
      ok = stSaveFile(vol, path, buf, h.len, h);
    }
  } else snprintf(stError, sizeof(stError), "File could not be read");
  free(buf);
  return ok;
}

// ---- PNG export ---------------------------------------------------------------------------------
// Stored (uncompressed) deflate blocks keep the encoder tiny. One palette: 8-bit indexed PNG. Two
// palettes on screen: 24-bit PNG. The picture is taken at the current colour phase, without overlays.
static uint32_t pngCrc;
static bool pngOut(const uint8_t* p, size_t n) { pngCrc = crc32Update(pngCrc, p, n); return stStreamWrite(p, n); }
static bool pngBE32(uint32_t v) { uint8_t b[4] = { (uint8_t)(v >> 24), (uint8_t)(v >> 16), (uint8_t)(v >> 8), (uint8_t)v }; return pngOut(b, 4); }
static bool pngChunk(const char* type, const uint8_t* data, uint32_t len) {
  uint8_t l[4] = { (uint8_t)(len >> 24), (uint8_t)(len >> 16), (uint8_t)(len >> 8), (uint8_t)len };
  if (!stStreamWrite(l, 4)) return false;
  pngCrc = 0;
  if (!pngOut((const uint8_t*)type, 4)) return false;
  if (len && !pngOut(data, len)) return false;
  uint32_t c = pngCrc;
  uint8_t cb[4] = { (uint8_t)(c >> 24), (uint8_t)(c >> 16), (uint8_t)(c >> 8), (uint8_t)c };
  return stStreamWrite(cb, 4);
}
static bool exportPng(int vol, const char* path) {
  stError[0] = 0;
  const bool indexed = !fldTwo;
  const int bpp = indexed ? 1 : 3;
  const uint32_t rowLen = 1 + SCREEN_W * bpp;
  const uint32_t zlen = 2 + SCREEN_H * (5 + rowLen) + 4;
  uint64_t total = stTotal(vol), used = stUsed(vol);
  if (!stOk(vol)) { snprintf(stError, sizeof(stError), "No storage available"); return false; }
  if (total && used + zlen + 1200 + 8192 > total) { snprintf(stError, sizeof(stError), "Not enough space for the picture"); return false; }
  if (!stStreamOpen(vol, path)) { snprintf(stError, sizeof(stError), "Could not create the file"); return false; }
  static const uint8_t sig[8] = { 0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A };
  bool ok = stStreamWrite(sig, 8);
  uint8_t ihdr[13] = { 0, 0, (uint8_t)(SCREEN_W >> 8), (uint8_t)SCREEN_W, 0, 0, (uint8_t)(SCREEN_H >> 8), (uint8_t)SCREEN_H, 8, (uint8_t)(indexed ? 3 : 2), 0, 0, 0 };
  ok = ok && pngChunk("IHDR", ihdr, 13);
  uint8_t* row = (uint8_t*)gfxBuf;                    // the strip buffer is free while a dialog is open
  if (indexed && ok) {
    for (int i = 0; i < 256; i++) { uint16_t c = lutA[i]; row[i * 3] = (uint8_t)(((c >> 11) * 527 + 23) >> 6); row[i * 3 + 1] = (uint8_t)((((c >> 5) & 63) * 259 + 33) >> 6); row[i * 3 + 2] = (uint8_t)(((c & 31) * 527 + 23) >> 6); }
    ok = pngChunk("PLTE", row, 768);
  }
  // IDAT: length, type, zlib header, one stored block per row, Adler-32
  uint8_t l[4] = { (uint8_t)(zlen >> 24), (uint8_t)(zlen >> 16), (uint8_t)(zlen >> 8), (uint8_t)zlen };
  ok = ok && stStreamWrite(l, 4);
  pngCrc = 0;
  ok = ok && pngOut((const uint8_t*)"IDAT", 4);
  static const uint8_t zh[2] = { 0x78, 0x01 };
  ok = ok && pngOut(zh, 2);
  uint32_t a1 = 1, a2 = 0;
  for (int y = 0; y < SCREEN_H && ok; y++) {
    uint8_t bh[5] = { (uint8_t)(y == SCREEN_H - 1 ? 1 : 0), (uint8_t)rowLen, (uint8_t)(rowLen >> 8), (uint8_t)~rowLen, (uint8_t)(~rowLen >> 8) };
    row[0] = 0;                                       // filter type none
    if (indexed) { const uint8_t* src = fld + fyMap[y] * FW; for (int x = 0; x < SCREEN_W; x++) row[1 + x] = src[fxMap[x]]; }
    else for (int x = 0; x < SCREEN_W; x++) {
      uint16_t c = fieldColor(x, y);
      row[1 + x * 3] = (uint8_t)(((c >> 11) * 527 + 23) >> 6); row[2 + x * 3] = (uint8_t)((((c >> 5) & 63) * 259 + 33) >> 6); row[3 + x * 3] = (uint8_t)(((c & 31) * 527 + 23) >> 6);
    }
    for (uint32_t i = 0; i < rowLen; i++) { a1 += row[i]; if (a1 >= 65521) a1 -= 65521; a2 += a1; if (a2 >= 65521) a2 -= 65521; }
    ok = pngOut(bh, 5) && pngOut(row, rowLen);
  }
  ok = ok && pngBE32((a2 << 16) | a1);
  uint32_t c = pngCrc;
  uint8_t cb[4] = { (uint8_t)(c >> 24), (uint8_t)(c >> 16), (uint8_t)(c >> 8), (uint8_t)c };
  ok = ok && stStreamWrite(cb, 4);
  ok = ok && pngChunk("IEND", nullptr, 0);
  stStreamClose();
  if (!ok) { stRemove(vol, path); snprintf(stError, sizeof(stError), "Write failed"); }
  return ok;
}
