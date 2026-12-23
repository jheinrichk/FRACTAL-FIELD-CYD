// clock.h - fractal clock: readable time over the living artwork, clock settings, time by hand,
// network time, clock themes.
//
// A standard CYD has no battery-backed clock. After power-up the time is "not set" until it comes from
// the network or is entered by hand, and the face says so instead of showing a wrong time. The time is
// kept through a restart made by the program itself (see halClockKept).
#pragma once
#include "props.h"

enum { TS_UNSET, TS_MANUAL, TS_NTP };
static uint8_t  clkState = TS_UNSET;
static uint32_t clkSyncEpoch = 0;
static uint8_t  clkNtp = 0;              // 0 idle, 1 joining Wi-Fi, 2 waiting for the time
[[maybe_unused]] static uint32_t clkNtpT = 0;
static char     clkMsg[40] = "";
static bool clockTimeValid() { return clkState != TS_UNSET; }
[[maybe_unused]] static bool clockNtpBusy() { return clkNtp != 0; }

struct TzDef { const char* name; const char* posix; };
static const TzDef TZS[] = {
  { "Pacific (US)", "PST8PDT,M3.2.0,M11.1.0" }, { "Mountain (US)", "MST7MDT,M3.2.0,M11.1.0" }, { "Arizona", "MST7" },
  { "Central (US)", "CST6CDT,M3.2.0,M11.1.0" }, { "Eastern (US)", "EST5EDT,M3.2.0,M11.1.0" }, { "Alaska", "AKST9AKDT,M3.2.0,M11.1.0" },
  { "Hawaii", "HST10" }, { "UTC", "UTC0" }, { "UK and Ireland", "GMT0BST,M3.5.0/1,M10.5.0" }, { "Central Europe", "CET-1CEST,M3.5.0,M10.5.0/3" },
  { "Eastern Europe", "EET-2EEST,M3.5.0/3,M10.5.0/4" }, { "India", "IST-5:30" }, { "China, Singapore", "CST-8" }, { "Japan, Korea", "JST-9" },
  { "Sydney", "AEST-10AEDT,M10.1.0,M4.1.0/3" }, { "New Zealand", "NZST-12NZDT,M9.5.0,M4.1.0/3" },
};
#define TZ_COUNT ((int)(sizeof(TZS) / sizeof(TZS[0])))
static void clockApplyTz() { if (cfg.tzIdx >= TZ_COUNT) cfg.tzIdx = 0; halSetTz(TZS[cfg.tzIdx].posix); }

// the day the clock was last set, kept in flash: after a power cut "Set time and date" opens there and not at a fixed date
static void clockRememberDay() { uint32_t t = halEpoch(); halPrefPut("lastt", &t, sizeof(t)); }
static void clockSyncStart() {
#if FF_RF
  if (!cfg.ssid[0]) { snprintf(clkMsg, sizeof(clkMsg), "Set up Wi-Fi first"); return; }
  if (!halWifiUp && halFreeHeap() < RF_NEED_WIFI) { snprintf(clkMsg, sizeof(clkMsg), "Not enough memory for Wi-Fi"); return; }
  ntpConnect(cfg.ssid, cfg.pass);
  clkNtp = 1; clkNtpT = millis();
  snprintf(clkMsg, sizeof(clkMsg), "Joining %.20s", cfg.ssid);
#else
  snprintf(clkMsg, sizeof(clkMsg), "Built without Wi-Fi");
#endif
}
static void clockService() {
#if FF_RF
  if (!clkNtp) return;
  uint32_t el = millis() - clkNtpT;
  if (clkNtp == 1) {
    if (ntpLinked()) { ntpRequest(TZS[cfg.tzIdx].posix); clkNtp = 2; clkNtpT = millis(); snprintf(clkMsg, sizeof(clkMsg), "Asking for the time"); }
    else if (el > 15000u) { clkNtp = 0; ntpDisconnect((cfg.rfMode & 1) != 0); snprintf(clkMsg, sizeof(clkMsg), "Wi-Fi did not connect"); }
  } else {
    if (ntpDone()) {
      clkNtp = 0; clkState = TS_NTP; clkSyncEpoch = halEpoch();
      clockRememberDay();
      ntpDisconnect((cfg.rfMode & 1) != 0);
      snprintf(clkMsg, sizeof(clkMsg), "Time set from the network");
    } else if (el > 12000u) { clkNtp = 0; ntpDisconnect((cfg.rfMode & 1) != 0); snprintf(clkMsg, sizeof(clkMsg), "No answer from the time server"); }
  }
  uiInvalidateAll();
#endif
}
static uint32_t clkNoteT = 0;
static void clockKeepTick() {                       // once a second: note the time for a restart
  if ((uint32_t)(millis() - clkNoteT) < 1000u) return;
  clkNoteT = millis();
  halClockNote(clkState);
}
static void clockBegin() {
  clockApplyTz();
  clkState = TS_UNSET; clkNtp = 0;
  const uint8_t kept = halClockKept();
  if (kept == TS_MANUAL || kept == TS_NTP) { clkState = kept; clkSyncEpoch = halEpoch(); snprintf(clkMsg, sizeof(clkMsg), "Kept through the restart"); }
  if (cfg.ntpBoot && cfg.ssid[0]) clockSyncStart();
}

static const char* const DAY_NAMES[7] = { "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday" };
static const char* const MON_NAMES[12] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
static const uint16_t ACCENTS[8] = { 0xFFFF, RGB565(0x80, 0xF4, 0xDC), RGB565(0xFF, 0xC8, 0x40), RGB565(0xFF, 0x80, 0xC0), RGB565(0x60, 0xD8, 0xFF),
                                     RGB565(0xB0, 0xFF, 0x50), RGB565(0xFF, 0x70, 0x40), RGB565(0xC0, 0xA0, 0xFF) };
static const char* const ACCENT_NAMES[8] = { "White", "Mint", "Amber", "Pink", "Sky", "Lime", "Coral", "Violet" };
static const char* const POS_NAMES[9] = { "Top left", "Top", "Top right", "Left", "Centre", "Right", "Bottom left", "Bottom", "Bottom right" };

// ---------------------------------------------------------------- the face
static struct tm clkTm;
static uint32_t clkLastDay = 0, clkLastHour = 99, clkRotateT = 0;
static int clkRotateIdx = 0;
static int8_t clkShiftX = 0, clkShiftY = 0;
static uint32_t clkAwakeT = 0;

static void clockDateText(char* out, size_t cap) {
  const ClockCfg& c = cfg.clk;
  char d[28] = "";
  if (c.showDate) {
    if (c.dateFmt == 0) snprintf(d, sizeof(d), "%s %d, %d", MON_NAMES[clkTm.tm_mon % 12], clkTm.tm_mday, clkTm.tm_year + 1900);
    else if (c.dateFmt == 1) snprintf(d, sizeof(d), "%d %s %d", clkTm.tm_mday, MON_NAMES[clkTm.tm_mon % 12], clkTm.tm_year + 1900);
    else snprintf(d, sizeof(d), "%04d-%02d-%02d", clkTm.tm_year + 1900, clkTm.tm_mon + 1, clkTm.tm_mday);
  }
  if (c.showDay && c.showDate) snprintf(out, cap, "%.3s, %s", DAY_NAMES[clkTm.tm_wday % 7], d);
  else if (c.showDay) snprintf(out, cap, "%s", DAY_NAMES[clkTm.tm_wday % 7]);
  else snprintf(out, cap, "%s", d);
}
static void clockFaceDraw(Gfx& g) {
  const ClockCfg& c = cfg.clk;
  const bool valid = clockTimeValid();
  const uint16_t ac = ACCENTS[c.accent & 7];
  // numeral style: solid = accent colour with a dark edge, outline = dark with an accent edge, light = white with a dark edge
  const uint16_t nFill = c.numStyle == 1 ? C_BLACK : (c.numStyle == 2 ? C_WHITE : ac);
  const uint16_t nEdge = c.numStyle == 1 ? ac : C_BLACK;
  const uint16_t hFill = c.numStyle == 1 ? C_BLACK : C_WHITE, hEdge = c.numStyle == 1 ? ac : C_BLACK;
  int col = c.pos % 3, rowp = c.pos / 3;
  int ox = clkShiftX, oy = clkShiftY;
  if (c.face == 1) {                                     // analog
    float R = c.size == 0 ? 52.0f : (c.size == 1 ? 76.0f : 104.0f);
    float mx = (col == 0 ? R + 8.0f : (col == 2 ? SCREEN_W - R - 8.0f : 160.0f)) + (float)ox;
    float my = (rowp == 0 ? R + 8.0f : (rowp == 2 ? SCREEN_H - R - 8.0f : 120.0f)) + (float)oy;
    if (R > 104.0f) R = 104.0f;
    if (my - R < 4) my = R + 4; if (my + R > SCREEN_H - 4) my = SCREEN_H - 4 - R;
    if (my + R + 2 < g.cy || my - R - 2 >= g.cy + g.ch) return;
    if (c.backdrop) g.discA(mx, my, R, C_BLACK, 15);
    g.ring(mx, my, R, 3.0f, C_BLACK);
    g.ring(mx, my, R, 1.6f, ac);
    const int marks = c.dial == 0 ? 12 : (c.dial == 1 ? 4 : (c.dial == 2 ? 60 : 0));
    for (int i = 0; i < marks; i++) {
      const bool major = marks == 60 ? (i % 5 == 0) : (marks == 12 ? (i % 3 == 0) : true);
      float a = (float)i * (FF_TAU / (float)marks), s = fSin(a), co = fCos(a);
      float r0 = R - (major ? 11.0f : (marks == 60 ? 4.5f : 6.0f)), r1 = R - 3.0f;
      float y0 = my - co * r0, y1 = my - co * r1;
      if ((y0 < y1 ? y1 : y0) + 3.0f < (float)g.cy || (y0 < y1 ? y0 : y1) - 3.0f >= (float)(g.cy + g.ch)) continue;     // not in this strip
      g.capsule(mx + s * r0, y0, mx + s * r1, y1, major ? 2.2f : 1.3f, C_BLACK);
      g.capsule(mx + s * r0, y0, mx + s * r1, y1, major ? 1.4f : 0.7f, C_WHITE);
    }
    if (valid) {
      float hs = (float)(clkTm.tm_hour % 12) + (float)clkTm.tm_min / 60.0f, ms = (float)clkTm.tm_min + (float)clkTm.tm_sec / 60.0f;
      float ah = hs * (FF_TAU / 12.0f), am = ms * (FF_TAU / 60.0f), as = (float)clkTm.tm_sec * (FF_TAU / 60.0f);
      g.capsule(mx, my, mx + fSin(ah) * R * 0.52f, my - fCos(ah) * R * 0.52f, 4.4f, hEdge);
      g.capsule(mx, my, mx + fSin(ah) * R * 0.52f, my - fCos(ah) * R * 0.52f, 3.0f, hFill);
      g.capsule(mx, my, mx + fSin(am) * R * 0.80f, my - fCos(am) * R * 0.80f, 3.4f, hEdge);
      g.capsule(mx, my, mx + fSin(am) * R * 0.80f, my - fCos(am) * R * 0.80f, 2.0f, hFill);
      if (c.showSec) g.capsule(mx - fSin(as) * R * 0.15f, my + fCos(as) * R * 0.15f, mx + fSin(as) * R * 0.86f, my - fCos(as) * R * 0.86f, 0.9f, ac);
      g.disc(mx, my, 4.0f, ac);
      if (c.showDate || c.showDay) {
        char d[36]; clockDateText(d, sizeof(d));
        g.textOutline(FONT_S, (int)mx, (int)(my + R * 0.40f), d, C_TEXT, C_BLACK, AL_CENTER);
      }
    } else {
      g.textOutline(FONT_M, (int)mx, (int)my - 14, "Time not set", C_WARN, C_BLACK, AL_CENTER);
      g.textOutline(FONT_S, (int)mx, (int)my + 4, "Hold 5 s for settings", C_TEXT, C_BLACK, AL_CENTER);
    }
    return;
  }
  // digital
  const Font& tf = c.size == 0 ? FONT_L : (c.size == 1 ? FONT_D : FONT_X);
  const Font& sf = c.size == 0 ? FONT_M : FONT_L;
  const Font& df = (c.size == 2 && valid) ? FONT_L : FONT_M;
  char t[12], s2[8] = "", ap[4] = "", d[36] = "";
  if (valid) {
    int h = clkTm.tm_hour;
    if (!c.h24) { snprintf(ap, sizeof(ap), "%s", h >= 12 ? "PM" : "AM"); h = h % 12; if (h == 0) h = 12; }
    if (c.h24) snprintf(t, sizeof(t), "%02d:%02d", h, clkTm.tm_min); else snprintf(t, sizeof(t), "%d:%02d", h, clkTm.tm_min);
    if (c.showSec) snprintf(s2, sizeof(s2), ":%02d", clkTm.tm_sec);
    clockDateText(d, sizeof(d));
  } else { snprintf(t, sizeof(t), "--:--"); snprintf(d, sizeof(d), "Time not set: hold 5 s for settings"); }
  int tw = textW(tf, t), sw = s2[0] ? textW(sf, c.showSec ? ":00" : "") : 0, aw = ap[0] ? textW(sf, "PM") + 4 : 0;
  int side = sw > aw ? sw : aw;
  int bw = tw + (side ? side + 4 : 0), dw = d[0] ? textW(df, d) : 0;
  int w = (bw > dw ? bw : dw) + 20;
  const char* st = clkNtp ? "syncing" : (clkState == TS_NTP ? "network time" : (clkState == TS_MANUAL ? "set by hand" : ""));
  int h = tf.ascent + 10 + (d[0] ? df.height + 2 : 0) + 8 + ((st[0] && c.backdrop) ? 11 : 0);
  int x = (col == 0 ? 6 : (col == 2 ? SCREEN_W - w - 6 : (SCREEN_W - w) / 2)) + ox;
  int y = (rowp == 0 ? 6 : (rowp == 2 ? SCREEN_H - h - 6 : (SCREEN_H - h) / 2)) + oy;
  if (y + h < g.cy || y >= g.cy + g.ch) return;
  if (c.backdrop) { g.dimRect(x, y, w, h, 2); g.roundFrame(x, y, w, h, 7, ac); }
  int tx = x + (w - bw) / 2, ty = y + 7;
  g.textOutline(tf, tx, ty, t, valid ? nFill : C_WARN, valid ? nEdge : C_BLACK);
  if (s2[0]) g.textOutline(sf, tx + tw + 3, ty + tf.ascent - sf.ascent - (ap[0] ? 0 : 0), s2, C_TEXT, C_BLACK);
  if (ap[0]) g.textOutline(sf, tx + tw + 5, ty + (c.size == 0 ? -4 : 2), ap, C_TEXT, C_BLACK);
  if (d[0]) g.textOutline(df, x + w / 2, ty + tf.ascent + 7, d, C_TEXT, C_BLACK, AL_CENTER);
  // unobtrusive synchronisation status
  if (st[0] && c.backdrop) g.text(FONT_S, x + w / 2, y + h - 14, st, C_FAINT, AL_CENTER);
}

static void appOpenClockSettings();
static void clockCycle(int, int) {                 // a tap steps through the shown elements
  ClockCfg& c = cfg.clk;
  int st = (c.showSec ? 1 : 0) | (c.showDate ? 2 : 0) | (c.showDay ? 4 : 0);
  static const uint8_t seq[] = { 7, 6, 2, 3, 1, 0 };
  int k = 0;
  for (int i = 0; i < 6; i++) if (seq[i] == st) k = i;
  st = seq[(k + 1) % 6];
  c.showSec = st & 1; c.showDate = (st >> 1) & 1; c.showDay = (st >> 2) & 1;
  cfgDirty = true;
}
// favourites (or, when none is marked, every saved fractal) take turns behind the clock
static void clockRotateNext() {
  if (!galBuild(0)) return;
  int favs = 0, comps = 0;
  for (int i = 0; i < galCount; i++) if (gal[i].type == FT_COMP) { comps++; if (gal[i].flags & 1) favs++; }
  int pool = favs ? favs : comps;
  if (pool) {
    int want = clkRotateIdx % pool, n = 0;
    clkRotateIdx++;
    for (int i = 0; i < galCount; i++) {
      if (gal[i].type != FT_COMP || (favs && !(gal[i].flags & 1))) continue;
      if (n++ != want) continue;
      static Scene sc; FileHdr h; Loaded ld; char path[32];
      stPath(path, sizeof(path), gal[i].id);
      // read once without the strokes first: a file that cannot be read must not cost the drawing in use
      if (stLoad(gal[i].vol, path, h, &sc, nullptr, nullptr, nullptr, ld) == 0 && ld.scene) {
        engineHalt();
        drawClear(drawSrc);
        Loaded l2;
        if (!sc.hasSource || stLoad(gal[i].vol, path, h, &sc, &drawSrc, nullptr, nullptr, l2) != 0 || !l2.strokes) { drawClear(drawSrc); sc.hasSource = 0; }
        srcRefId = h.srcId;
        applyLoadedScene(sc, ld, false);
      }
      break;
    }
  }
  galFree();
}
static void clockEnter() {
  cvReset(CV_CLOCK);
  cvHoldAction = appOpenClockSettings; cvTapAction = clockCycle; cvBannerAction = nullptr;
  clkLastHour = 99; clkRotateT = millis(); clkAwakeT = millis();
}
static void clockLeave() {
  engSpeedScale = 1.0f; engPhaseLock = -1.0f; wave.on = 0;
  if (cfgDirty) { cfgSave(); cfgDirty = false; }
}
static void clockTick(uint32_t dt) {
  cvTick(dt);
  const ClockCfg& c = cfg.clk;
  uint32_t now = halEpoch();
  halLocal(now, clkTm);
  engSpeedScale = c.quiet ? 0.4f : 1.0f;
  engPhaseLock = -1.0f;
  if (clockTimeValid()) {
    float f = -1.0f;
    float sub = (float)(millis() % 1000u) * 0.001f;
    if (c.bandSync == 1) f = ((float)clkTm.tm_sec + sub) / 60.0f;
    else if (c.bandSync == 2) f = ((float)clkTm.tm_min + (float)clkTm.tm_sec / 60.0f) / 60.0f;
    else if (c.bandSync == 3) f = ((float)(clkTm.tm_hour % 12) + (float)clkTm.tm_min / 60.0f) / 12.0f;
    else if (c.bandSync == 4) f = ((float)clkTm.tm_hour + (float)clkTm.tm_min / 60.0f) / 24.0f;
    if (f >= 0.0f) engPhaseLock = f * 256.0f;
    // date-driven variation, each part with its own switch
    uint32_t day = (uint32_t)(clkTm.tm_year + 1900) * 10000u + (uint32_t)(clkTm.tm_mon + 1) * 100u + (uint32_t)clkTm.tm_mday;
    if (day != clkLastDay) {
      bool first = clkLastDay == 0;
      clkLastDay = day;
      if (c.dailySeed) { histPush(); sceneSurprise(S, day); enginePalChanged(); engineKick(KICK_FULL); }
      if (c.seasonPal) {
        static const uint8_t season[12] = { 11, 11, 8, 8, 7, 2, 14, 14, 3, 10, 10, 11 };     // palette for each month
        uint8_t b = S.pal[0].band; palFromDef(S.pal[0], season[clkTm.tm_mon % 12]); S.pal[0].band = b; enginePalChanged();
      }
      (void)first;
    }
    if (c.hourlyGeo && (uint32_t)clkTm.tm_hour != clkLastHour) {
      if (clkLastHour != 99) {
        uint8_t keep = S.locks; Pal p0 = S.pal[0], p1 = S.pal[1];
        histPush(); sceneSurprise(S, day * 24u + (uint32_t)clkTm.tm_hour);
        S.locks = keep; S.pal[0] = p0; S.pal[1] = p1;
        enginePalChanged(); engineKick(KICK_FULL);
      }
      clkLastHour = (uint32_t)clkTm.tm_hour;
    }
  }
  if (c.bgMode == 1 && (uint32_t)(millis() - clkRotateT) > (uint32_t)c.rotateMin * 60000u) { clkRotateT = millis(); clockRotateNext(); }
  // a slow shift of the stationary face
  if (c.shift) {
    uint32_t m = millis() / 60000u;
    static const int8_t sx[8] = { 0, 3, 4, 3, 0, -3, -4, -3 }, sy[8] = { -3, -2, 0, 2, 3, 2, 0, -2 };
    clkShiftX = sx[m & 7]; clkShiftY = sy[m & 7];
  } else clkShiftX = clkShiftY = 0;
}
static void clockDraw(Gfx& g) {
  fieldBlit(g);
  cvDrawOverlays(g);
  clockFaceDraw(g);
  cvDrawChrome(g);
}
static const Page PAGE_CLOCK = { clockEnter, clockTick, clockDraw, cvTouch, clockLeave, 1 };

// ---------------------------------------------------------------- clock settings
enum { K_FACE = 300, K_H24, K_SEC, K_DATE, K_DAY, K_DFMT, K_POS, K_SIZE, K_ACCENT, K_BACK, K_BAND, K_QUIET, K_LOCK, K_BG, K_ROT, K_DAILY, K_SEASON, K_HOURLY, K_SHIFT,
       K_NIGHT, K_NFROM, K_NTO, K_NLEVEL, K_TIMEOUT, K_TZ, K_SETTIME, K_WIFI, K_SYNC, K_NTPBOOT, K_STATUS, K_THEME, K_SHOW, K_NUM, K_DIAL };
static const Prop CLOCK_PROPS[] = {
  { "Show the clock", K_SHOW, PT_ACTION, 0, 0, 0 },
  { "Face", K_FACE, PT_ENUM, 0, 1, 1 }, { "Position", K_POS, PT_ENUM, 0, 8, 1 }, { "Size", K_SIZE, PT_ENUM, 0, 2, 1 },
  { "Accent colour", K_ACCENT, PT_ENUM, 0, 7, 1 }, { "Backdrop", K_BACK, PT_ENUM, 0, 1, 1 },
  { "Numeral style", K_NUM, PT_ENUM, 0, 2, 1 }, { "Dial marks", K_DIAL, PT_ENUM, 0, 3, 1 },
  { "24 hour", K_H24, PT_TOGGLE, 0, 1, 1 }, { "Seconds", K_SEC, PT_TOGGLE, 0, 1, 1 }, { "Date", K_DATE, PT_TOGGLE, 0, 1, 1 },
  { "Weekday", K_DAY, PT_TOGGLE, 0, 1, 1 }, { "Date format", K_DFMT, PT_ENUM, 0, 2, 1 },
  { "Background", 0, PT_HEAD, 0, 0, 0 },
  { "Shows", K_BG, PT_ENUM, 0, 1, 1 }, { "Change every", K_ROT, PT_INT, 1, 120, 1 }, { "Lock background", K_LOCK, PT_TOGGLE, 0, 1, 1 },
  { "Colour bands", K_BAND, PT_ENUM, 0, 4, 1 }, { "Quiet animation", K_QUIET, PT_TOGGLE, 0, 1, 1 },
  { "New pattern daily", K_DAILY, PT_TOGGLE, 0, 1, 1 }, { "Seasonal palette", K_SEASON, PT_TOGGLE, 0, 1, 1 }, { "Hourly geometry", K_HOURLY, PT_TOGGLE, 0, 1, 1 },
  { "Display", 0, PT_HEAD, 0, 0, 0 },
  { "Shift face slowly", K_SHIFT, PT_TOGGLE, 0, 1, 1 }, { "Night dimming", K_NIGHT, PT_TOGGLE, 0, 1, 1 }, { "Night from", K_NFROM, PT_INT, 0, 23, 1 },
  { "Night until", K_NTO, PT_INT, 0, 23, 1 }, { "Night level", K_NLEVEL, PT_INT, 5, 100, 5 }, { "Screen timeout", K_TIMEOUT, PT_INT, 0, 60, 1 },
  { "Time", 0, PT_HEAD, 0, 0, 0 },
  { "Status", K_STATUS, PT_INFO, 0, 0, 0 }, { "Time zone", K_TZ, PT_ENUM, 0, TZ_COUNT - 1, 1 }, { "Set time by hand", K_SETTIME, PT_ACTION, 0, 0, 0 },
  { "Wi-Fi setup", K_WIFI, PT_ACTION, 0, 0, 0 }, { "Sync now", K_SYNC, PT_ACTION, 0, 0, 0 }, { "Sync at power-up", K_NTPBOOT, PT_TOGGLE, 0, 1, 1 },
  { "Save as clock theme", K_THEME, PT_ACTION, 0, 0, 0 },
};
static int clkGet(uint16_t id) {
  const ClockCfg& c = cfg.clk;
  switch (id) {
    case K_FACE: return c.face; case K_H24: return c.h24; case K_SEC: return c.showSec; case K_DATE: return c.showDate; case K_DAY: return c.showDay;
    case K_DFMT: return c.dateFmt; case K_POS: return c.pos; case K_SIZE: return c.size; case K_ACCENT: return c.accent; case K_BACK: return c.backdrop;
    case K_BAND: return c.bandSync; case K_QUIET: return c.quiet; case K_LOCK: return c.lockBg; case K_BG: return c.bgMode; case K_ROT: return c.rotateMin;
    case K_DAILY: return c.dailySeed; case K_SEASON: return c.seasonPal; case K_HOURLY: return c.hourlyGeo; case K_SHIFT: return c.shift;
    case K_NUM: return c.numStyle; case K_DIAL: return c.dial;
    case K_NIGHT: return cfg.nightDim; case K_NFROM: return cfg.nightFrom; case K_NTO: return cfg.nightTo; case K_NLEVEL: return cfg.nightLevel;
    case K_TIMEOUT: return cfg.timeoutMin; case K_TZ: return cfg.tzIdx; case K_NTPBOOT: return cfg.ntpBoot;
    default: return 0;
  }
}
static void clkSet(uint16_t id, int v) {
  ClockCfg& c = cfg.clk;
  switch (id) {
    case K_FACE: c.face = (uint8_t)v; break; case K_H24: c.h24 = (uint8_t)v; break; case K_SEC: c.showSec = (uint8_t)v; break; case K_DATE: c.showDate = (uint8_t)v; break;
    case K_DAY: c.showDay = (uint8_t)v; break; case K_DFMT: c.dateFmt = (uint8_t)v; break; case K_POS: c.pos = (uint8_t)v; break; case K_SIZE: c.size = (uint8_t)v; break;
    case K_ACCENT: c.accent = (uint8_t)v; break; case K_BACK: c.backdrop = (uint8_t)v; break; case K_BAND: c.bandSync = (uint8_t)v; break; case K_QUIET: c.quiet = (uint8_t)v; break;
    case K_LOCK: c.lockBg = (uint8_t)v; break; case K_BG: c.bgMode = (uint8_t)v; break; case K_ROT: c.rotateMin = (uint8_t)v; break; case K_DAILY: c.dailySeed = (uint8_t)v; break;
    case K_SEASON: c.seasonPal = (uint8_t)v; break; case K_HOURLY: c.hourlyGeo = (uint8_t)v; break; case K_SHIFT: c.shift = (uint8_t)v; break;
    case K_NUM: c.numStyle = (uint8_t)v; break; case K_DIAL: c.dial = (uint8_t)v; break;
    case K_NIGHT: cfg.nightDim = (uint8_t)v; break; case K_NFROM: cfg.nightFrom = (uint8_t)v; break; case K_NTO: cfg.nightTo = (uint8_t)v; break; case K_NLEVEL: cfg.nightLevel = (uint8_t)v; break;
    case K_TIMEOUT: cfg.timeoutMin = (uint8_t)v; break; case K_TZ: cfg.tzIdx = (uint8_t)v; clockApplyTz(); break; case K_NTPBOOT: cfg.ntpBoot = (uint8_t)v; break;
    default: break;
  }
  cfgDirty = true;
  uiInvalidateAll();
}
static void clkText(uint16_t id, int v, char* out, int cap) {
  static const char* const faces[] = { "Digital", "Analog" }; static const char* const sizes[] = { "Small", "Medium", "Large" };
  static const char* const backs[] = { "Contour only", "Translucent" }; static const char* const bands[] = { "Free", "Seconds", "Minutes", "Hours", "Day" };
  static const char* const dfm[] = { "Dec 21, 2026", "21 Dec 2026", "2026-12-21" }; static const char* const bgs[] = { "This composition", "Favourites in turn" };
  static const char* const nums[] = { "Solid", "Outline", "Light" }; static const char* const dials[] = { "Hours", "Quarters", "Minutes", "None" };
  out[0] = 0;
  switch (id) {
    case K_NUM: snprintf(out, cap, "%s", nums[iclamp(v, 0, 2)]); break; case K_DIAL: snprintf(out, cap, "%s", dials[iclamp(v, 0, 3)]); break;
    case K_FACE: snprintf(out, cap, "%s", faces[v & 1]); break; case K_POS: snprintf(out, cap, "%s", POS_NAMES[iclamp(v, 0, 8)]); break;
    case K_SIZE: snprintf(out, cap, "%s", sizes[iclamp(v, 0, 2)]); break; case K_ACCENT: snprintf(out, cap, "%s", ACCENT_NAMES[v & 7]); break;
    case K_BACK: snprintf(out, cap, "%s", backs[v & 1]); break; case K_BAND: snprintf(out, cap, "%s", bands[iclamp(v, 0, 4)]); break;
    case K_DFMT: snprintf(out, cap, "%s", dfm[iclamp(v, 0, 2)]); break; case K_BG: snprintf(out, cap, "%s", bgs[v & 1]); break;
    case K_ROT: snprintf(out, cap, "%d min", v); break; case K_NFROM: case K_NTO: snprintf(out, cap, "%02d:00", v); break;
    case K_NLEVEL: snprintf(out, cap, "%d%%", v); break; case K_TIMEOUT: if (!v) snprintf(out, cap, "Never"); else snprintf(out, cap, "%d min", v); break;
    case K_TZ: snprintf(out, cap, "%s", TZS[iclamp(v, 0, TZ_COUNT - 1)].name); break;
    case K_STATUS:
      if (clkMsg[0] && (clkNtp || clkState == TS_UNSET)) snprintf(out, cap, "%s", clkMsg);
      else if (clkState == TS_NTP) { uint32_t ago = (halEpoch() - clkSyncEpoch) / 60u; if (ago < 120) snprintf(out, cap, "Network, %u min ago", (unsigned)ago); else snprintf(out, cap, "Network, %u h ago", (unsigned)(ago / 60u)); }
      else if (clkState == TS_MANUAL) snprintf(out, cap, "Set by hand");
      else snprintf(out, cap, "Not set");
      break;
    default: break;
  }
}
static Sheet clkSheet;
static void appOpenTimeSet(); static void appOpenWifi();
static void clkThemeNamed(bool ok, const char* name) {
  if (!ok || !name[0]) return;
  toast(compSaveNew(name, FT_CLOCK, &cfg.clk) ? "Clock theme saved" : stError);
}
static void tzPickText(int i, char* out, int cap) { snprintf(out, (size_t)cap, "%s", TZS[i].name); }
static void tzPickDone(int i) { clkSet(K_TZ, i); }
static void clkPick(uint16_t id) { if (id == K_TZ) pickOpen("TIME ZONE", TZ_COUNT, cfg.tzIdx, tzPickText, tzPickDone); }
static void clkAction(uint16_t id) {
  char nm[24];
  switch (id) {
    case K_SHOW: pageGo(&PAGE_CLOCK); break;
    case K_SETTIME: appOpenTimeSet(); break;
    case K_WIFI: appOpenWifi(); break;
    case K_SYNC: clockSyncStart(); uiInvalidateAll(); break;
    case K_THEME: defaultName(nm, sizeof(nm), "Clock"); kbOpen("Name of the clock theme", nm, 22, clkThemeNamed); break;
    default: break;
  }
}
static const Btn clkSetBtns[] = { { 196, 2, 58, 20, "Menu", 1, BF_SMALL }, { 258, 2, 58, 20, "Clock", 2, BF_SMALL | BF_ACCENT } };
static void clkSetEnter() {
  int keep = clkSheet.props == CLOCK_PROPS ? clkSheet.scroll : 0;
  sheetInit(clkSheet, CLOCK_PROPS, (int)(sizeof(CLOCK_PROPS) / sizeof(Prop)), 4, 28, 312, 210);
  clkSheet.get = clkGet; clkSheet.set = clkSet; clkSheet.text = clkText; clkSheet.action = clkAction; clkSheet.pick = clkPick;
  clkSheet.scroll = (int16_t)iclamp(keep, 0, sheetMaxScroll(clkSheet));
}
static void clkSetDraw(Gfx& g) { g.fill(C_BG); sheetDraw(g, clkSheet); uiTitle(g, "CLOCK SETTINGS"); uiBtns(g, clkSetBtns, 2); }
static void clkSetTouch(const TEvent& e) {
  int id = uiBtnTouch(clkSetBtns, 2, e);
  if (id == 1) { appOpenMenu(); return; }
  if (id == 2) { pageGo(&PAGE_CLOCK); return; }
  if (e.y >= 26 || clkSheet.mode != SM_NONE) { if (sheetTouch(clkSheet, e)) uiInvalidateAll(); }
}
static uint32_t clkSetRefresh = 0;
static void clkSetTick(uint32_t) {
  if (sheetTick(clkSheet)) uiInvalidateAll();
  if ((uint32_t)(millis() - clkSetRefresh) > 1000u) { clkSetRefresh = millis(); uiInvalidateAll(); }
}
static void clkSetLeave() { if (cfgDirty) { cfgSave(); cfgDirty = false; } }
static const Page PAGE_CLOCKSET = { clkSetEnter, clkSetTick, clkSetDraw, clkSetTouch, clkSetLeave, 0 };
static void appOpenClockSettings() { pageGo(&PAGE_CLOCKSET); }

// ---------------------------------------------------------------- time by hand
static int tsV[5];       // hour, minute, day, month, year
enum { T_HOUR = 340, T_MIN, T_DAY, T_MON, T_YEAR, T_APPLY };
static const Prop TS_PROPS[] = {
  { "Hour", T_HOUR, PT_INT, 0, 23, 1 }, { "Minute", T_MIN, PT_INT, 0, 59, 1 }, { "Day", T_DAY, PT_INT, 1, 31, 1 },
  { "Month", T_MON, PT_INT, 1, 12, 1 }, { "Year", T_YEAR, PT_INT, 2025, 2060, 1 }, { "Set the clock", T_APPLY, PT_ACTION, 0, 0, 0 },
};
static Sheet tsSheet;
static int tsGet(uint16_t id) { return tsV[id - T_HOUR]; }
static void tsSet(uint16_t id, int v) { tsV[id - T_HOUR] = v; uiInvalidateAll(); }
static void tsText(uint16_t id, int v, char* out, int cap) { if (id == T_MON) snprintf(out, (size_t)cap, "%s", MON_NAMES[iclamp(v - 1, 0, 11)]); else if (id == T_MIN) snprintf(out, (size_t)cap, "%02d", v); else out[0] = 0; }
static void tsAction(uint16_t) {
  struct tm t; memset(&t, 0, sizeof(t));
  t.tm_hour = tsV[0]; t.tm_min = tsV[1]; t.tm_mday = tsV[2]; t.tm_mon = tsV[3] - 1; t.tm_year = tsV[4] - 1900;
  clockApplyTz();
  halSetEpoch(halMkTime(t));
  clkState = TS_MANUAL; clkSyncEpoch = halEpoch(); clkLastDay = 0;
  clockRememberDay();
  halClockNote(clkState);
  snprintf(clkMsg, sizeof(clkMsg), "Set by hand");
  pagePop();
  toast("Clock set");
}
static const Btn tsBtns[] = { { 258, 2, 58, 20, "Back", 1, BF_SMALL } };
static void tsEnter() {
  struct tm t; halLocal(halEpoch(), t);
  if (!clockTimeValid()) {
    // not set: start at the day the clock was last set, so that after a power cut only the time of day is left to enter
    uint32_t last = 0;
    if (halPrefGet("lastt", &last, sizeof(last)) && last > 1735689600u) { halLocal(last, t); t.tm_hour = 12; t.tm_min = 0; }
    else { t.tm_year = 2026 - 1900; t.tm_mon = 11; t.tm_mday = 21; t.tm_hour = 12; t.tm_min = 0; }
  }
  tsV[0] = t.tm_hour; tsV[1] = t.tm_min; tsV[2] = t.tm_mday; tsV[3] = t.tm_mon + 1; tsV[4] = iclamp(t.tm_year + 1900, 2025, 2060);
  sheetInit(tsSheet, TS_PROPS, 6, 4, 30, 312, 206);
  tsSheet.get = tsGet; tsSheet.set = tsSet; tsSheet.text = tsText; tsSheet.action = tsAction;
}
static void tsDraw(Gfx& g) { g.fill(C_BG); sheetDraw(g, tsSheet); uiTitle(g, "SET TIME AND DATE", TZS[cfg.tzIdx].name); uiBtns(g, tsBtns, 1); toastDraw(g); }
static void tsTouch(const TEvent& e) { if (uiBtnTouch(tsBtns, 1, e) == 1) { pagePop(); return; } if (sheetTouch(tsSheet, e)) uiInvalidateAll(); }
static void tsTick(uint32_t) { if (sheetTick(tsSheet)) uiInvalidateAll(); }
static const Page PAGE_TIMESET = { tsEnter, tsTick, tsDraw, tsTouch, nullptr, 0 };
static void appOpenTimeSet() { pagePush(&PAGE_TIMESET); }

// ---------------------------------------------------------------- Wi-Fi setup (for network time only)
// The page has the radio to itself while it is open (rfHoldRadio): RF Studio starts no sweep and closes its
// Bluetooth window. A first look that finds nothing is followed by a slower one. A network can also be entered
// by name (a hidden one, or one the scan does not show).
#define WF_ROWS 6                // networks shown; the row after them is "Other network"
static uint8_t wfState;         // 0 looking, 1 list, 2 Wi-Fi did not start, 3 not enough memory
static uint8_t wfTry;           // 0 first look, 1 second, slower look
static bool wfKeep = false;     // coming back from the keyboard: show the list as it was
static int wfCount; static char wfNames[10][33]; static int wfRssi[10]; static int8_t wfPress;
static const Btn wfBtns[] = { { 130, 2, 60, 20, "Forget", 3, BF_SMALL }, { 194, 2, 60, 20, "Rescan", 2, BF_SMALL }, { 258, 2, 58, 20, "Back", 1, BF_SMALL } };
static void wfStart() {
  rfHoldRadio(true);
  wfTry = 0;
#if FF_RF
  if (!halWifiUp && halFreeHeap() < RF_NEED_WIFI) wfState = 3;
  else wfState = wifiListStart(false) ? 0 : 2;
#else
  wfState = 2;
#endif
  wfCount = 0; wfPress = -1;
  uiInvalidateAll();
}
static void wfEnter() {
  if (wfKeep) { wfKeep = false; rfHoldRadio(true); wfPress = -1; uiInvalidateAll(); return; }
  wfStart();
}
static void wfLeave() {
  rfHoldRadio(false);
#if FF_RF
  wifiListEnd();
  if (wfState == 0) wfState = 1;                      // a look cut short by leaving the page
  if (!(cfg.rfMode & 1) && !clkNtp) halWifiOff();
#endif
}
static void wfTick(uint32_t) {
#if FF_RF
  if (wfState != 0) return;
  int n = wifiListPoll();
  if (n == -1) return;
  if (n < 0) { wfState = 2; uiInvalidateAll(); return; }
  wfCount = 0;
  for (int i = 0; i < n && wfCount < 10; i++) {
    char nm[33]; int r;
    wifiListItem(i, nm, sizeof(nm), r);
    if (!nm[0]) continue;
    bool dup = false;
    for (int k = 0; k < wfCount; k++) if (!strcmp(wfNames[k], nm)) dup = true;
    if (dup) continue;
    snprintf(wfNames[wfCount], 33, "%s", nm); wfRssi[wfCount] = r; wfCount++;
  }
  wifiListEnd();
  if (!wfCount && wfTry == 0) {                       // nothing heard: look once more, slower
    wfTry = 1;
    if (wifiListStart(true)) { uiInvalidateAll(); return; }
  }
  wfState = 1;
  uiInvalidateAll();
#endif
}
static inline int wfShown() { return wfCount < WF_ROWS ? wfCount : WF_ROWS; }
static void wfDraw(Gfx& g) {
  g.fill(C_BG);
  uiTitle(g, "WI-FI SETUP");
  uiBtns(g, wfBtns, 3);
  char b[64];
  const unsigned kb = (unsigned)(halFreeHeap() >> 10);
  if (wfState == 0) g.text(FONT_M, 160, 110, wfTry ? "Looking again, slower..." : "Looking for networks...", C_DIM, AL_CENTER);
  else if (wfState == 2) {
    g.text(FONT_M, 160, 100, "Wi-Fi did not start", C_WARN, AL_CENTER);
    snprintf(b, sizeof(b), "Free memory %u KB. Try Rescan, or restart the board.", kb);
    g.text(FONT_S, 160, 122, b, C_DIM, AL_CENTER);
  } else if (wfState == 3) {
    g.text(FONT_M, 160, 92, "Not enough free memory for Wi-Fi", C_WARN, AL_CENTER);
    snprintf(b, sizeof(b), "%u KB free, %u KB needed.", kb, (unsigned)(RF_NEED_WIFI >> 10));
    g.text(FONT_S, 160, 114, b, C_DIM, AL_CENTER);
    g.text(FONT_S, 160, 130, "Settings: Artwork detail to Reduced, then Restart.", C_DIM, AL_CENTER);
  } else {
    const int shown = wfShown();
    for (int i = 0; i <= shown; i++) {
      int y = 30 + i * 26;
      if (i == shown) {                               // the last row: a name typed in
        uiKey(g, 6, y, 308, 24, "", 0, wfPress == i);
        g.text(FONT_M, 14, y + 5, "Other network: enter its name", C_MINT);
        break;
      }
      bool cur = !strcmp(wfNames[i], cfg.ssid);
      uiKey(g, 6, y, 308, 24, "", cur ? BF_ON : 0, wfPress == i);
      char nm[28]; snprintf(nm, sizeof(nm), "%.26s", wfNames[i]);
      g.text(FONT_M, 14, y + 5, nm, C_TEXT);
      char r[12]; snprintf(r, sizeof(r), "%d dBm", wfRssi[i]);
      g.text(FONT_S, 306, y + 7, r, C_DIM, AL_RIGHT);
    }
    if (!wfCount) {
      g.text(FONT_M, 160, 92, "No network found", C_WARN, AL_CENTER);
      g.text(FONT_S, 160, 114, "The board hears 2.4 GHz only, not 5 or 6 GHz.", C_DIM, AL_CENTER);
      snprintf(b, sizeof(b), "Two looks made. Free memory %u KB.", kb);
      g.text(FONT_S, 160, 130, b, C_DIM, AL_CENTER);
    }
  }
  g.text(FONT_S, 160, 222, "Used only to fetch the time. The password stays on this device.", C_FAINT, AL_CENTER);
  toastDraw(g);
}
static void wfPassDone(bool ok, const char* text) {
  if (!ok) return;
  snprintf(cfg.pass, sizeof(cfg.pass), "%s", text);
  cfgSave();
  wfKeep = false;
  pagePop();                                      // back to the clock settings
  clockSyncStart();
}
static void wfAskPass() { wfKeep = true; kbOpen("Password (empty if the network has none)", "", 63, wfPassDone, true); }
static void wfNameDone(bool ok, const char* text) {
  if (!ok || !text[0]) return;
  snprintf(cfg.ssid, sizeof(cfg.ssid), "%s", text);
  wfAskPass();
}
static void wfTouch(const TEvent& e) {
  int id = uiBtnTouch(wfBtns, 3, e);
  if (id == 1) { pagePop(); return; }
  if (id == 2) { wfStart(); return; }
  if (id == 3) { cfg.ssid[0] = 0; cfg.pass[0] = 0; cfgSave(); toast("Network forgotten"); uiInvalidateAll(); return; }
  const int shown = wfShown();
  int row = (e.y >= 30) ? (e.y - 30) / 26 : -1;
  if (wfState != 1 || row > shown || e.y < 30) row = -1;
  if (e.type == TE_DOWN) { wfPress = (int8_t)row; uiInvalidateAll(); }
  else if (e.type == TE_MOVE) { if (row != wfPress && wfPress >= 0) { wfPress = -1; uiInvalidateAll(); } }
  else {
    int was = wfPress; wfPress = -1; uiInvalidateAll();
    if (was >= 0 && was == row) {
      if (row == shown) { wfKeep = true; kbOpen("Name of the network", "", 32, wfNameDone); return; }
      snprintf(cfg.ssid, sizeof(cfg.ssid), "%s", wfNames[row]);
      wfAskPass();
    }
  }
}
static const Page PAGE_WIFI = { wfEnter, wfTick, wfDraw, wfTouch, wfLeave, 0 };
static void appOpenWifi() { pagePush(&PAGE_WIFI); }
