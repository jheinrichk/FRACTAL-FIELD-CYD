// renders a run of Surprise compositions to a PPM strip and prints what each one is (development aid)
#include "config.h"
#include "hal.h"
#include "gfx.h"
#include "render.h"
static bool renderIdleFwd() { return renderIdle(); }
static void drawAll(Gfx& g) { fieldBlit(g); }
int main(int argc, char** argv) {
  const char* out = argc > 1 ? argv[1] : "out/surprise.ppm";
  int n = argc > 2 ? atoi(argv[2]) : 60;
  fmathBegin(); halBegin();
  if (!fieldBegin(0)) return 1;
  engineBegin();
  FILE* f = fopen(out, "wb");
  fprintf(f, "P6\n%d %d\n255\n", SCREEN_W, SCREEN_H * n);
  uint32_t seed = 0x00F1E1D0u;
  sceneDefault(S);
  for (int p = 0; p < n; p++) {
    seed = hash32(seed + 0x9E3779B9u);
    sceneSurprise(S, seed);
    enginePalChanged(); engineFreshNext(); engineKick(KICK_FULL);
    engineTick(40); halFrameEnd();
    for (int i = 0; i < 80 && !(renderIdle() && rjDoneStep == 1); i++) { engineTick(40); halFrameEnd(); }
    gfxPresentAll(drawAll);
    int zero = 0; for (int i = 0; i < FW * FH; i++) zero += fld[i] == 0;
    const Layer& A = S.L[0]; const Layer& B = S.L[1];
    fprintf(stderr, "%2d A %-9s/%-10s B %-9s/%-10s mix %-12s phase %d fldA %-7s amt %2d fldB %-7s cmA %d folds %d mir %d tile %d ca %.3f cb %.3f sc %.2f dens %d interior %d%%\n", p,
            FAM_NAMES[A.family], famSubName(A.family, A.sub), FAM_NAMES[B.family], famSubName(B.family, B.sub), MIX_NAMES[S.mix], S.phaseOn, FLD_NAMES[A.field], A.fieldAmt, FLD_NAMES[B.field],
            A.colorMode, A.folds, A.mirror, A.tile, A.ca, A.cb, A.scale, A.density, zero * 100 / (FW * FH));
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
      uint16_t c = simFb[i];
      uint8_t rgb[3] = { (uint8_t)((c >> 11) << 3), (uint8_t)(((c >> 5) & 63) << 2), (uint8_t)((c & 31) << 3) };
      fwrite(rgb, 1, 3, f);
    }
  }
  fclose(f);
  return 0;
}
