// probe: render layers given as "key=value" groups separated by "/" into one PPM row (development aid)
#include "config.h"
#include "hal.h"
#include "gfx.h"
#include "render.h"
static bool renderIdleFwd() { return renderIdle(); }
static void drawAll(Gfx& g) { fieldBlit(g); }
int main(int argc, char** argv) {
  fmathBegin(); halBegin(); fieldBegin(0); engineBegin();
  std::vector<std::vector<uint8_t>> imgs;
  for (int a = 2; a < argc; a++) {
    sceneDefault(S);
    Layer& L = S.L[0];
    layerDefault(L); L.ca = 0; L.cb = 0; S.morph = 0; S.spin = 0; S.phaseOn = 0; S.flowStyle = 0;
    int pal = 0;
    char buf[400]; snprintf(buf, sizeof(buf), "%s", argv[a]);
    for (char* t = strtok(buf, ","); t; t = strtok(nullptr, ",")) {
      char* eq = strchr(t, '='); if (!eq) continue; *eq = 0; double v = atof(eq + 1);
      std::string k = t;
      if (k == "preset") { sceneApplyPreset(S, 0, (int)v); pal = S.pal[0].id; S.morph = 0; S.spin = 0; }
      else if (k == "fam") L.family = (uint8_t)v; else if (k == "sub") L.sub = (uint8_t)v; else if (k == "cx") L.cx = (float)v; else if (k == "cy") L.cy = (float)v;
      else if (k == "sc") L.scale = (float)v; else if (k == "ca") L.ca = (float)v; else if (k == "cb") L.cb = (float)v; else if (k == "it") L.iters = (uint8_t)v;
      else if (k == "den") L.density = (uint8_t)v; else if (k == "cm") L.colorMode = (uint8_t)v; else if (k == "pal") pal = (int)v; else if (k == "pow") L.power = (uint8_t)v;
      else if (k == "rot") L.rot = (float)v; else if (k == "p1") L.p1 = (float)v; else if (k == "p2") L.p2 = (float)v; else if (k == "folds") L.folds = (uint8_t)v;
      else if (k == "mir") L.mirror = (uint8_t)v; else if (k == "tile") L.tile = (uint8_t)v; else if (k == "tw") L.twist = (int8_t)v; else if (k == "rip") L.ripple = (uint8_t)v;
      else if (k == "fold") L.fold = (uint8_t)v; else if (k == "pol") L.polar = (uint8_t)v; else if (k == "ph") S.phaseOn = (uint8_t)v; else if (k == "fld") L.field = (uint8_t)v;
      else if (k == "fa") L.fieldAmt = (uint8_t)v; else if (k == "prof") S.profile = (uint8_t)v; else if (k == "seed") L.seed = (uint32_t)v; else if (k == "band") S.pal[0].band = (uint8_t)v;
      else if (k == "int") S.pal[0].interior = (uint8_t)v; else if (k == "style") S.flowStyle = (uint8_t)v; else if (k == "warp") L.warp = (uint8_t)v;
    }
    { uint8_t band = S.pal[0].band, in = S.pal[0].interior; palFromDef(S.pal[0], pal); S.pal[0].band = band ? band : 1; S.pal[0].interior = in; }
    enginePalChanged(); engineFreshNext(); engineKick(KICK_FULL);
    for (int i = 0; i < 60; i++) { engineTick(40); halFrameEnd(); if (i > 1 && renderIdle() && rjDoneStep == 1) break; }
    gfxPresentAll(drawAll);
    std::vector<uint8_t> im(SCREEN_W * SCREEN_H * 3);
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) { uint16_t c = simFb[i]; im[i * 3] = (uint8_t)((c >> 11) << 3); im[i * 3 + 1] = (uint8_t)(((c >> 5) & 63) << 2); im[i * 3 + 2] = (uint8_t)((c & 31) << 3); }
    imgs.push_back(im);
  }
  FILE* f = fopen(argv[1], "wb");
  fprintf(f, "P6\n%d %d\n255\n", SCREEN_W, SCREEN_H * (int)imgs.size());
  for (auto& im : imgs) fwrite(im.data(), 1, im.size(), f);
  fclose(f);
  return 0;
}
