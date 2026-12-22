// renders every preset to a PPM strip for a contact sheet (development aid)
#include "config.h"
#include "hal.h"
#include "gfx.h"
#include "render.h"
static bool renderIdleFwd() { return renderIdle(); }
static void drawAll(Gfx& g) { fieldBlit(g); }
int main(int argc, char** argv) {
  const char* out = argc > 1 ? argv[1] : "out/presets.ppm";
  int tier = argc > 2 ? atoi(argv[2]) : 0;
  int secs = argc > 3 ? atoi(argv[3]) : 0;
  fmathBegin(); halBegin();
  if (!fieldBegin(tier)) return 1;
  engineBegin();
  FILE* f = fopen(out, "wb");
  fprintf(f, "P6\n%d %d\n255\n", SCREEN_W, SCREEN_H * PRESET_COUNT);
  for (int p = 0; p < PRESET_COUNT; p++) {
    sceneDefault(S);
    sceneApplyPreset(S, 0, p);
    enginePalChanged(); engineFreshNext(); engineKick(KICK_FULL);
    auto t0 = std::chrono::steady_clock::now();
    engineTick(40); halFrameEnd();
    for (int i = 0; i < secs * 25; i++) { engineTick(40); halFrameEnd(); }
    for (int i = 0; i < 50 && !(renderIdle() && rjDoneStep == 1); i++) { engineTick(40); halFrameEnd(); }
    double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    gfxPresentAll(drawAll);
    int zero = 0; for (int i = 0; i < FW * FH; i++) zero += fld[i] == 0;
    fprintf(stderr, "%2d %-18s %6.0f ms  interior %2d%%  step %d\n", p, PRESET_NAMES[p], ms, zero * 100 / (FW * FH), rjDoneStep);
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
      uint16_t c = simFb[i];
      uint8_t rgb[3] = { (uint8_t)((c >> 11) << 3), (uint8_t)(((c >> 5) & 63) << 2), (uint8_t)((c & 31) << 3) };
      fwrite(rgb, 1, 3, f);
    }
  }
  fclose(f);
  return 0;
}
