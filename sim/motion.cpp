// shows what a moving composition looks like at ESP32 speed: runs Surprise number N for some seconds with the
// geometry task slowed down, and writes the screen at the given moments (development aid)
#include "config.h"
#include "hal.h"
#include "gfx.h"
#include "render.h"
static bool renderIdleFwd() { return renderIdle(); }
static void drawAll(Gfx& g) { fieldBlit(g); }
int main(int argc, char** argv) {
  const char* out = argc > 1 ? argv[1] : "out/motion.ppm";
  int nth = argc > 2 ? atoi(argv[2]) : 2;          // which Surprise of the fixed run
  int slow = argc > 3 ? atoi(argv[3]) : 60;        // geometry task: times slower than the host
  int tier = argc > 4 ? atoi(argv[4]) : 0;
  int secs = argc > 5 ? atoi(argv[5]) : 8;
  int shots = argc > 6 ? atoi(argv[6]) : 3;
  int force = argc > 7 ? atoi(argv[7]) : -1;       // force morph (0..100), -1 = as generated
  int spin = argc > 8 ? atoi(argv[8]) : -99;
#ifndef R4
  engMotionSharp = (uint8_t)(argc > 9 ? atoi(argv[9]) : 1);
#endif
  fmathBegin(); halBegin();
  if (!fieldBegin(tier)) return 1;
  engineBegin();
  uint32_t seed = 0x00F1E1D0u;
  sceneDefault(S);
  for (int p = 0; p <= nth; p++) { seed = hash32(seed + 0x9E3779B9u); sceneSurprise(S, seed); }
  if (force >= 0) S.morph = (uint8_t)force;
  if (spin > -99) S.spin = (int8_t)spin;
  fprintf(stderr, "A %s/%s B %s mix %s morph %d spin %d phase %d\n", FAM_NAMES[S.L[0].family], famSubName(S.L[0].family, S.L[0].sub), FAM_NAMES[S.L[1].family], MIX_NAMES[S.mix], S.morph, S.spin, S.phaseOn);
  enginePalChanged(); engineFreshNext(); engineKick(KICK_FULL);
  simSyncRender = true;
  engineTick(40); halFrameEnd();
  for (int i = 0; i < 80 && !(renderIdle() && rjDoneStep == 1); i++) { engineTick(40); halFrameEnd(); }
  simSyncRender = false; simSlow = slow;
  FILE* f = fopen(out, "wb");
  fprintf(f, "P6\n%d %d\n255\n", SCREEN_W, SCREEN_H * shots);
  const int frames = secs * 25;
  long sumStep = 0, sumMs = 0, n = 0; int hist[9] = { 0 }, fine = 0;
#ifdef R4
  const uint8_t engFine = 0, rjChanged = 0; const float engRate = 1.0f;      // the r4 sources have none of these
#endif
  simFrameMs = 5;                                  // fine steps of the virtual clock, so pass times are not rounded to frames
  float rateSum = 0;
  for (int i = 1; i <= frames; i++) {
    for (int k = 0; k < 8; k++) {
      engineTick(5); halFrameEnd();
      std::this_thread::sleep_for(std::chrono::microseconds(5000 / (slow > 0 ? slow : 1) + 20));
    }
    rateSum += engRate;
    sumStep += engMorphStep; sumMs += rjPassMs; n++; hist[engMorphStep]++; fine += engFine;
    if (i % (frames / shots) == 0) {
      gfxPresentAll(drawAll);
      for (int k = 0; k < SCREEN_W * SCREEN_H; k++) {
        uint16_t c = simFb[k];
        uint8_t rgb[3] = { (uint8_t)((c >> 11) << 3), (uint8_t)(((c >> 5) & 63) << 2), (uint8_t)((c & 31) << 3) };
        fwrite(rgb, 1, 3, f);
      }
      fprintf(stderr, "  t %4.1f s  step %d  pass %d ms  fine %d  changed %d%%  rate %.2f\n", i * 0.04, engMorphStep, rjPassMs, engFine, rjChanged * 100 / 255, engRate);
    }
  }
  fclose(f);
  fprintf(stderr, "mean pass %ld ms; frames at step 1: %d  2: %d  4: %d  8: %d; fine %d%%\n", sumMs / n, hist[1], hist[2], hist[4], hist[8], (int)(fine * 100 / n)); fprintf(stderr, "mean rate %.2f\n", rateSum / frames);
  return 0;
}
