// tz_posix.h - local time from a POSIX time zone text such as "PST8PDT,M3.2.0,M11.1.0".
// The browser build needs this because its C library has no time zone support. Not part of the sketch.
#pragma once
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

struct WebTz {
  int32_t stdOfs = 0, dstOfs = 0;        // seconds to add to UTC for local time
  bool hasDst = false;
  int sm = 0, sw = 0, sd = 0, st = 7200; // daylight time starts: month, week (5 = last), weekday (0 = Sunday), local time in s
  int em = 0, ew = 0, ed = 0, et = 7200; // daylight time ends
};
static WebTz webTz;

static const char* tzName(const char* p) {             // letters, or <...>
  if (*p == '<') { while (*p && *p != '>') p++; return *p ? p + 1 : p; }
  while ((*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z')) p++;
  return p;
}
static const char* tzHms(const char* p, int32_t& out, bool sign) {      // [+-]hh[:mm[:ss]] in seconds
  int neg = 0;
  if (sign && (*p == '+' || *p == '-')) { neg = *p == '-'; p++; }
  int32_t v[3] = { 0, 0, 0 };
  for (int i = 0; i < 3; i++) {
    while (*p >= '0' && *p <= '9') { v[i] = v[i] * 10 + (*p - '0'); p++; }
    if (*p != ':') break;
    p++;
  }
  out = v[0] * 3600 + v[1] * 60 + v[2];
  if (neg) out = -out;
  return p;
}
static const char* tzRule(const char* p, int& m, int& w, int& d, int& t) {   // ,Mm.w.d[/time]
  t = 7200;
  if (*p != ',' || p[1] != 'M') return p;
  p += 2;
  m = (int)strtol(p, (char**)&p, 10); if (*p == '.') p++;
  w = (int)strtol(p, (char**)&p, 10); if (*p == '.') p++;
  d = (int)strtol(p, (char**)&p, 10);
  if (*p == '/') { int32_t s; p = tzHms(p + 1, s, true); t = s; }
  return p;
}
static void tzParse(const char* s, WebTz& z) {
  z = WebTz();
  const char* p = tzName(s);
  int32_t o = 0;
  p = tzHms(p, o, true);
  z.stdOfs = -o; z.dstOfs = z.stdOfs + 3600;
  if (!*p) return;
  const char* q = tzName(p);
  if (q == p) return;
  p = q;
  if (*p && *p != ',') { p = tzHms(p, o, true); z.dstOfs = -o; }
  if (*p != ',') return;
  p = tzRule(p, z.sm, z.sw, z.sd, z.st);
  p = tzRule(p, z.em, z.ew, z.ed, z.et);
  z.hasDst = z.sm >= 1 && z.sm <= 12 && z.em >= 1 && z.em <= 12;
}
static int64_t tzDays(int y, int m, int d) {            // days since 1970-01-01 (proleptic Gregorian)
  y -= m <= 2;
  const int64_t era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = (unsigned)(y - era * 400);
  const unsigned doy = (153u * (unsigned)(m + (m > 2 ? -3 : 9)) + 2u) / 5u + (unsigned)d - 1u;
  const unsigned doe = yoe * 365u + yoe / 4u - yoe / 100u + doy;
  return era * 146097 + (int64_t)doe - 719468;
}
static int64_t tzRuleDay(int y, int m, int w, int d) {  // day number of "weekday d of week w in month m"
  static const int ml[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
  int len = ml[m - 1] + ((m == 2 && ((y % 4 == 0 && y % 100 != 0) || y % 400 == 0)) ? 1 : 0);
  int64_t first = tzDays(y, m, 1);
  int wd = (int)(((first % 7) + 11) % 7);               // 1970-01-01 was a Thursday (4)
  int dom = 1 + ((d - wd + 7) % 7) + 7 * (w - 1);
  while (dom > len) dom -= 7;
  return first + dom - 1;
}
static bool tzIsDst(const WebTz& z, int64_t utc) {
  if (!z.hasDst) return false;
  time_t ls = (time_t)(utc + z.stdOfs);
  struct tm g; gmtime_r(&ls, &g);
  int y = g.tm_year + 1900;
  int64_t s = tzRuleDay(y, z.sm, z.sw, z.sd) * 86400 + z.st - z.stdOfs;    // start, counted in standard time
  int64_t e = tzRuleDay(y, z.em, z.ew, z.ed) * 86400 + z.et - z.dstOfs;    // end, counted in daylight time
  return s < e ? (utc >= s && utc < e) : (utc >= s || utc < e);
}
static void tzLocal(const WebTz& z, uint32_t t, struct tm& out) {
  bool dst = tzIsDst(z, (int64_t)t);
  time_t lt = (time_t)((int64_t)t + (dst ? z.dstOfs : z.stdOfs));
  gmtime_r(&lt, &out);
  out.tm_isdst = dst ? 1 : 0;
}
static uint32_t tzMkTime(const WebTz& z, struct tm& v) {  // local calendar time to epoch seconds
  struct tm c = v; c.tm_isdst = 0;
  int64_t g = (int64_t)timegm(&c);
  int64_t a = g - z.stdOfs, b = g - z.dstOfs;
  int64_t r = (z.hasDst && tzIsDst(z, b)) ? b : a;
  struct tm chk; tzLocal(z, (uint32_t)r, chk); v = chk;
  return (uint32_t)r;
}
