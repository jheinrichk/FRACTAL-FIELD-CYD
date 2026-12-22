// fmath.h - small fast maths helpers. The ESP32 has a single precision FPU, so everything here is float.
#pragma once
#include <stdint.h>
#include <string.h>
#include <math.h>

#define FF_PI   3.14159265f
#define FF_TAU  6.28318531f

static inline int   imin(int a, int b) { return a < b ? a : b; }
static inline int   imax(int a, int b) { return a > b ? a : b; }
static inline int   iclamp(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
static inline float fclampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
static inline float fabsq(float v) { return v < 0 ? -v : v; }
static inline float flerp(float a, float b, float t) { return a + (b - a) * t; }
static inline int   ifloor(float v) { int i = (int)v; return (v < (float)i) ? i - 1 : i; }
static inline float ffract(float v) { return v - (float)ifloor(v); }

// ---- sine table ---------------------------------------------------------------------------
#define FSIN_N 256
static float fsinTab[FSIN_N + 1];
static void fmathBegin() {
  for (int i = 0; i <= FSIN_N; i++) fsinTab[i] = sinf((float)i * (FF_TAU / FSIN_N));
}
static inline float fSin(float x) {
  float t = x * (FSIN_N / FF_TAU);
  int i = ifloor(t);
  float f = t - (float)i;
  i &= (FSIN_N - 1);
  return fsinTab[i] + (fsinTab[i + 1] - fsinTab[i]) * f;
}
static inline float fCos(float x) { return fSin(x + 1.57079633f); }

// atan2 approximation, maximum error about 0.0002 rad
static inline float fAtan2(float y, float x) {
  float ax = fabsq(x), ay = fabsq(y);
  float mx = ax > ay ? ax : ay, mn = ax > ay ? ay : ax;
  if (mx < 1e-20f) return 0.0f;
  float a = mn / mx;
  float s = a * a;
  float r = ((-0.0464964749f * s + 0.15931422f) * s - 0.327622764f) * s * a + a;
  if (ay > ax) r = 1.57079637f - r;
  if (x < 0) r = FF_PI - r;
  return y < 0 ? -r : r;
}

// log2 approximation, continuous, maximum error about 0.01
static inline float fLog2(float v) {
  union { float f; uint32_t i; } u;
  u.f = v;
  int e = (int)((u.i >> 23) & 255) - 128;
  u.i = (u.i & 0x007FFFFFu) | 0x3F800000u;
  float m = u.f;
  return (float)e + ((-1.0f / 3.0f) * m + 2.0f) * m - (2.0f / 3.0f);
}

// reciprocal square root with one Newton step, error below 0.2 percent
static inline float fRsqrt(float v) {
  union { float f; uint32_t i; } u;
  u.f = v;
  u.i = 0x5F375A86u - (u.i >> 1);
  return u.f * (1.5f - 0.5f * v * u.f * u.f);
}
static inline float fSqrt(float v) { return v <= 1e-12f ? 0.0f : v * fRsqrt(v); }

// ---- hashing and random numbers --------------------------------------------------------------
static inline uint32_t hash32(uint32_t x) {
  x ^= x >> 16; x *= 0x7FEB352Du; x ^= x >> 15; x *= 0x846CA68Bu; x ^= x >> 16;
  return x;
}
struct Rng {
  uint32_t s;
  explicit Rng(uint32_t seed = 1) : s(seed ? seed : 0x9E3779B9u) {}
  inline uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
  inline float unit() { return (float)(next() >> 8) * (1.0f / 16777216.0f); }           // 0..1
  inline float range(float lo, float hi) { return lo + (hi - lo) * unit(); }
  inline int   pick(int n) { return n <= 0 ? 0 : (int)(next() % (uint32_t)n); }           // 0..n-1
};

static inline uint32_t fnv1a(const void* data, size_t len, uint32_t h = 2166136261u) {
  const uint8_t* p = (const uint8_t*)data;
  for (size_t i = 0; i < len; i++) { h ^= p[i]; h *= 16777619u; }
  return h;
}

// CRC-32 (PNG and file check), nibble table
static uint32_t crc32Update(uint32_t crc, const uint8_t* p, size_t n) {
  static const uint32_t T[16] = { 0x00000000u, 0x1DB71064u, 0x3B6E20C8u, 0x26D930ACu, 0x76DC4190u, 0x6B6B51F4u, 0x4DB26158u, 0x5005713Cu,
                                  0xEDB88320u, 0xF00F9344u, 0xD6D6A3E8u, 0xCB61B38Cu, 0x9B64C2B0u, 0x86D3D2D4u, 0xA00AE278u, 0xBDBDF21Cu };
  crc = ~crc;
  for (size_t i = 0; i < n; i++) {
    crc ^= p[i];
    crc = T[crc & 15] ^ (crc >> 4);
    crc = T[crc & 15] ^ (crc >> 4);
  }
  return ~crc;
}
