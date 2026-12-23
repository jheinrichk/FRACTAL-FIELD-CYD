// PC simulator for FRACTAL//FIELD. Runs the unchanged sketch headers; commands arrive on stdin.
#include "config.h"
#include "hal.h"
#include "gfx.h"
#include "render.h"
#include "app.h"
#include <iostream>
#include <sstream>
static bool renderIdleFwd() { return renderIdle(); }
static const char* pageName() {
  struct { const Page* p; const char* n; } t[] = { { &PAGE_SPLASH, "splash" }, { &PAGE_MENU, "menu" }, { &PAGE_CONSOLE, "console" }, { &PAGE_ART, "art" }, { &PAGE_STOPS, "stops" },
    { &PAGE_MORE, "more" }, { &PAGE_SAVE, "save" }, { &PAGE_GALLERY, "gallery" }, { &PAGE_PREVIEW, "preview" }, { &PAGE_RF, "rf" }, { &PAGE_SETTINGS, "settings" }, { &PAGE_HELP, "help" },
    { &PAGE_CALIB, "calib" }, { &PAGE_COLTEST, "coltest" }, { &PAGE_CLOCK, "clock" }, { &PAGE_CLOCKSET, "clockset" }, { &PAGE_TIMESET, "timeset" }, { &PAGE_WIFI, "wifi" }, { &PAGE_PAD, "pad" }, { &PAGE_FRACT, "fract" },
    { &PAGE_GAME, "game" }, { &PAGE_GAMEMENU, "gamemenu" }, { &PAGE_PICK, "pick" }, { &PAGE_KB, "kb" }, { &PAGE_CONFIRM, "confirm" } };
  for (auto& e : t) if (e.p == pageCur) return e.n;
  return "?";
}
// An automatic player for the game tests. It only does what a stylus can do: put it down, drag it left or
// right, lift it. It looks at lanes, not at the picture: a lane is bad when something that cannot be shot in
// time will arrive in it, good when there is something to shoot or to collect in it.
// skill 0 never turns. skill 1 decides four times a second and turns slowly, like a person. skill 2 decides
// every frame and turns fast.
static int autoSkill = -1, autoLift = 0, autoTick = 0;
static float autoWant = 0.0f;
static float laneScore(float a) {
  float sc = 0.0f;
  for (int i = 0; i < GT_MAX_ENT; i++) {
    const Ent& e = gm.e[i];
    if (!e.type || (e.flag & 1) || e.z > 1.2f) continue;
    const GtKind& K = GT_KIND[e.type];
    const float da = fabsq(gtAd(e.ang, a));
    if (K.pick) { if (da < K.rad * 0.6f && e.z < 0.9f) sc += 0.8f / (0.3f + e.z); continue; }
    if (e.type == ET_WARDEN) { if (da < 0.2f) sc += 1.5f; continue; }
    if (da > K.rad + 0.09f) { continue; }
    const float tArr = e.z / (gm.speed + K.crawl + 0.01f);
    if (e.type == ET_THORN) { if (e.z < 0.75f) sc -= 6.0f / (0.1f + e.z); }
    else if (tArr < (float)e.hp * 0.17f + 0.12f) sc -= 5.0f / (0.1f + e.z);     // too near to be shot in time
    else if (da < 0.1f) sc += 1.0f / (0.3f + e.z);                              // something to shoot
  }
  for (int i = 0; i < GT_MAX_SHOT; i++) {
    const Shot& b = gm.s[i];
    if (b.live && b.foe && b.z < 0.5f && fabsq(gtAd(b.ta, a)) < 0.2f) sc -= (fabsq(gtAd(b.ta, a)) < 0.06f && b.z > 0.2f ? 0.5f : 4.0f) / (0.1f + b.z);      // one straight ahead can still be shot
  }
  const Gate& G = gm.gate;
  if (G.live && !G.passed && G.z < 0.95f) {
    bool in = false;
    const float t = G.z / (gm.speed + 0.01f);
    for (int k = 0; k < G.gaps; k++) if (fabsq(gtAd(a, G.ang + G.spin * t + (float)k * FF_TAU / (float)G.gaps)) < G.half - 0.14f) in = true;
    if (!in) sc -= 8.0f / (0.1f + G.z);
  }
  return sc;
}
static void autoPilot() {
  if (autoSkill < 0 || pageCur != &PAGE_GAME || !gtm) return;
  if (gm.state != GS_PLAY) { simTouchDown = false; autoLift = 3; return; }
  if (autoLift > 0) { autoLift--; simTouchDown = false; return; }
  if (!simTouchDown) { simTx = 160; simTy = 120; simTouchDown = true; return; }
  if (autoSkill >= 1 && (autoSkill >= 2 || (autoTick++ % 6) == 0)) {
    float best = laneScore(gm.rot) + 0.35f, bestA = gm.rot;                    // staying where it is counts for something
    for (int k = 1; k < 64; k++) {
      const float d = gtAd((float)k * (FF_TAU / 64.0f), 0.0f), a = gm.rot + d;
      const float sc = laneScore(a) - 0.3f * fabsq(d);
      if (sc > best) { best = sc; bestA = a; }
    }
    autoWant = bestA;
    if (gm.nova >= 100.0f && gm.nOrder > 7) gtNova();
  }
  if (autoSkill == 0) autoWant = gm.rot;
  const int lim = autoSkill >= 2 ? 16 : 8;
  int dx = (int)(-gtAd(autoWant, gm.rot) / GT_TURN);
  if (dx > lim) dx = lim; else if (dx < -lim) dx = -lim;
  const int nx = simTx + dx;
  if (nx < 24 || nx > 296) { simTouchDown = false; autoLift = 3; return; }      // out of room: lift, and put it down in the middle again
  simTx = nx;
}
static void run(int ms) { uint64_t end = simMs + (uint64_t)ms; while (simMs < end && !simRestart) { autoPilot(); appLoop(); } }
static void shot(const std::string& path) {
  FILE* f = fopen(path.c_str(), "wb");
  if (!f) return;
  fprintf(f, "P6\n%d %d\n255\n", SCREEN_W, SCREEN_H);
  for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
    uint16_t c = simFb[i];
    if (simInverted) c = (uint16_t)~c;
    uint8_t rgb[3] = { (uint8_t)((c >> 11) << 3), (uint8_t)(((c >> 5) & 63) << 2), (uint8_t)((c & 31) << 3) };
    if (simBacklight == 0) rgb[0] = rgb[1] = rgb[2] = 0;
    fwrite(rgb, 1, 3, f);
  }
  fclose(f);
}
static uint32_t sceneHash() {
  static uint8_t buf[900]; Wr w(buf, sizeof(buf));
  float p0 = anim.phase[0], p1 = anim.phase[1], mt = anim.morphT; uint8_t fz = anim.frozen;
  anim.phase[0] = anim.phase[1] = anim.morphT = 0; anim.frozen = 0;
  serScene(w, S);
  anim.phase[0] = p0; anim.phase[1] = p1; anim.morphT = mt; anim.frozen = fz;
  return fnv1a(buf, w.n);
}
static void state() {
  uint32_t fh = fnv1a(fld, (size_t)FW * FH);
  int nEnt = 0, nFoe = 0, nShot = 0, nBolt = 0;
  for (int i = 0; gtm && i < GT_MAX_ENT; i++) if (gm.e[i].type) { nEnt++; if (!GT_KIND[gm.e[i].type].pick) nFoe++; }
  for (int i = 0; gtm && i < GT_MAX_SHOT; i++) if (gm.s[i].live) { if (gm.s[i].foe) nBolt++; else nShot++; }
  printf("{\"gEnts\":%d,\"gFoes\":%d,\"gShots\":%d,\"gBolts\":%d,\"gShield\":%d,\"gWeapon\":%d,\"gMult\":%d,\"gNova\":%.1f,\"gRot\":%.4f,\"gSt\":%.2f,\"gHyper\":%.2f,\"gNitro\":%.2f,"
         "\"gGate\":%d,\"gGateZ\":%.3f,\"gGateN\":%d,\"gBoss\":%d,\"gBossHp\":%d,\"gPlace\":%d,\"gSeg\":%d,\"gSpeed\":%.3f,\"gBeat\":%d,\"gOn\":%d,\"gHalf\":%d,\"gCx\":%d,\"gCy\":%d,\"gFlash\":%.3f,"
         "\"gBanner\":\"%s\",\"gRoll\":%d,\"gInv\":%.2f,\"gTwist\":%.3f,\"gFlow\":%d,\"gRib\":%d,",
         nEnt, nFoe, nShot, nBolt, gm.shield, gm.weapon, gm.mult, gm.nova, gm.rot, gm.st, gm.hyper, gm.nitro, gm.gate.live, gm.gate.z, gm.gateN, gm.boss, (gtm && gm.boss >= 0) ? gm.e[gm.boss].hp : 0,
         gm.place, tb.seg, gm.speed, gm.beat, gtOn ? 1 : 0, gtHalf, gm.cxS, gm.cyS, gm.flash, gm.bannerT > 0 ? gm.banner : "", tb.rollMode, gm.inv, tb.twist, S.flowStyle, tb.rib);
  printf("\"sceneHash\":%u,\"hist\":[", sceneHash());
  for (int c = 1; c <= 13; c++) printf("%s%d", c > 1 ? "," : "", rf.hist[c]);
  printf("],\"sig\":[%.3f,%.3f,%.3f,%.3f,%.3f],", rf.sig[0], rf.sig[1], rf.sig[2], rf.sig[3], rf.sig[4]);
  printf("\"scrollRf\":%d,\"scrollClk\":%d,\"scrollSet\":%d,\"scrollCon\":%d,\"scrollGm\":%d,\"helpScroll\":%d,", rfSheet.scroll, clkSheet.scroll, setSheet.scroll, conSheet.scroll, gmSheet.scroll, helpScroll);
  int zero = 0; for (int i = 0; i < FW * FH; i++) zero += fld[i] == 0;
  printf("\"page\":\"%s\",\"ms\":%llu,\"fw\":%d,\"fh\":%d,\"presetA\":%d,\"famA\":%d,\"subA\":%d,\"famB\":%d,\"mix\":%d,\"mixAmt\":%d,\"profile\":%d,\"hyb\":%d,\"phaseOn\":%d,"
         "\"speedA\":%d,\"speedB\":%d,\"dirA\":%d,\"dirB\":%d,\"palA\":%d,\"palB\":%d,\"frozen\":%d,\"dock\":%d,\"scale\":%.6g,\"cx\":%.6g,\"cy\":%.6g,\"ca\":%.6g,\"cb\":%.6g,\"rot\":%.6g,"
         "\"phase\":%.3f,\"idle\":%d,\"step\":%d,\"fieldHash\":%u,\"interior\":%d,\"two\":%d,\"toast\":\"%s\",\"toastOn\":%d,\"gal\":%d,\"glN\":%d,\"glSel\":%d,\"curFile\":%d,\"curName\":\"%s\",\"dirty\":%d,"
         "\"undo\":%d,\"redo\":%d,\"overlay\":%d,\"gesture\":%d,\"folds\":%d,\"density\":%d,\"iters\":%d,\"hasSource\":%d,\"srcStrokes\":%d,\"padStrokes\":%d,\"padPts\":%d,\"padId\":%d,"
         "\"clk\":%d,\"ntp\":%d,\"epoch\":%u,\"clkMsg\":\"%s\",\"rfMode\":%d,\"btKept\":%d,\"rfInfl\":%.3f,\"rfActive\":%d,\"nets\":%.1f,\"bleRate\":%.1f,\"rfStatus\":\"%s\",\"wifiUp\":%d,\"bleScan\":%d,"
         "\"modSpeed\":%.3f,\"modFolds\":%d,\"modBright\":%.3f,\"modFam\":%d,\"rfOn\":%d,"
         "\"gState\":%d,\"gStage\":%d,\"gScore\":%u,\"gActive\":%d,\"gHigh\":%u,\"gBest\":%d,\"unlocked\":%d,\"relaxed\":%d,\"gameRf\":%d,"
         "\"bl\":%d,\"asleep\":%d,\"inv\":%d,\"flip\":%d,\"pushBad\":%ld,\"calValid\":%d,\"kb\":\"%s\",\"pkCount\":%d,\"tab\":%d,\"slot\":%d,\"restart\":%d,\"heap\":%u,\"sd\":%d,\"lockPhase\":%.2f,\"speedScale\":%.2f,\"tz\":%d,"
         "\"band\":%d,\"ofs\":%d,\"stops\":%d,\"morph\":%d,\"warpKick\":%.1f,\"wave\":%d,\"focX\":%.3f,\"focY\":%.3f,\"fzMethod\":%d,\"detail\":%d,\"seq\":%u,\"clkFace\":%d,\"clkNum\":%d,\"clkDial\":%d,\"clkBand\":%d,"
         "\"fine\":%d,\"rate\":%.3f,\"mstep\":%d,\"motion\":%d,\"wf\":%d,\"wfTry\":%d,\"wfCount\":%d,\"listStarts\":%d,\"held\":%d,\"ring\":%d,\"seed\":%u,\"changed\":%d,\"morphT\":%.3f,\"swapRB\":%d,\"tsD\":%d,\"tsM\":%d,\"tsY\":%d,\"tsH\":%d}\n",
         pageName(), (unsigned long long)simMs.load(), FW, FH, S.L[0].preset, S.L[0].family, S.L[0].sub, S.L[1].family, S.mix, S.mixAmt, S.profile, S.hybridVar, S.phaseOn,
         S.speed[0], S.speed[1], S.dir[0], S.dir[1], S.pal[0].id, S.pal[1].id, anim.frozen, cv.dock ? 1 : 0, S.L[0].scale, S.L[0].cx, S.L[0].cy, S.L[0].ca, S.L[0].cb, S.L[0].rot,
         anim.phase[0], renderIdle() ? 1 : 0, (int)rjDoneStep, fh, zero * 100 / (FW * FH), (int)fldTwo, toastMsg, toastShown ? 1 : 0, galCount, glN, glSel, curFileId, curFileName, sceneDirty ? 1 : 0,
         histUndoN, histRedoN, S.overlay, S.gesture, S.L[0].folds, S.L[0].density, S.L[0].iters, S.hasSource, drawSrc.nStrokes, drawPad.nStrokes, drawPad.nPts, drawPadId,
         clkState, clkNtp, halEpoch(), clkMsg, cfg.rfMode, halBtKept ? 1 : 0, rf.influence, rfMod.active, rf.nets, rf.bleRate, rf.status, halWifiUp ? 1 : 0, bleScanning ? 1 : 0,
         rfMod.speedMul, rfMod.folds, rfMod.bright, rfMod.family, S.rf.on,
         gm.state, gm.stage, gm.score, gm.active ? 1 : 0, cfg.gameHigh, cfg.gameBest, cfg.unlocked, cfg.gameRelaxed, cfg.gameRf,
         simBacklight, appAsleep ? 1 : 0, simInverted ? 1 : 0, simFlipped ? 1 : 0, simPushBad, cal.valid, kbText, pkCount, conTab, propSlot, simRestart ? 1 : 0, simHeap, halVolOk[1] ? 1 : 0, engPhaseLock, engSpeedScale, cfg.tzIdx,
         S.pal[0].band, S.pal[0].ofs, S.pal[0].n, S.morph, anim.kickWarp, wave.on, S.focX, S.focY, fzMethod, cfg.detail, stSeq, cfg.clk.face, cfg.clk.numStyle, cfg.clk.dial, cfg.clk.bandSync,
         engFine, engRate, engMorphStep, cfg.motion, wfState, wfTry, wfCount, simListStarts, rfRadioHeld, sceneRingLike(S) ? 1 : 0, surpriseSeed, (int)rjChanged, anim.morphT, cfg.swapRB, tsV[2], tsV[3], tsV[4], tsV[0]);
  fflush(stdout);
}
int main(int argc, char** argv) {
  if (argc > 1) simDir = argv[1];
  setvbuf(stdout, nullptr, _IOLBF, 0);
  // settings that must be in place before the sketch starts
  for (int i = 2; i < argc; i++) {
    std::string a = argv[i];
    if (a == "nosd") simSdPresent = false; else if (a == "boot") simBoot = true; else if (a == "dropcfg") simDropCfg = true; else if (a == "oldcfg") simOldCfgLen = offsetof(Settings, motion); else if (a == "swap") simTouchSwap = 1; else if (a == "log") simLog = true;
    else if (a.rfind("epoch=", 0) == 0) simEpochOfs = atoll(a.c_str() + 6);
  }
  appBegin();
  std::string line;
  while (std::getline(std::cin, line)) {
    std::istringstream in(line);
    std::string cmd; in >> cmd;
    if (cmd == "step") { int ms = 100; in >> ms; run(ms); }
    else if (cmd == "down") { in >> simTx >> simTy; simTouchDown = true; run(70); }
    else if (cmd == "move") { in >> simTx >> simTy; run(40); }
    else if (cmd == "up") { simTouchDown = false; run(90); }
    else if (cmd == "tap") { in >> simTx >> simTy; simTouchDown = true; run(110); simTouchDown = false; run(110); }
    else if (cmd == "drag") {
      int x0, y0, x1, y1, ms = 400; in >> x0 >> y0 >> x1 >> y1 >> ms;
      simTx = x0; simTy = y0; simTouchDown = true; run(80);
      int n = ms / 35; if (n < 2) n = 2;
      for (int i = 1; i <= n; i++) { simTx = x0 + (x1 - x0) * i / n; simTy = y0 + (y1 - y0) * i / n; run(35); }
      run(60); simTouchDown = false; run(110);
    }
    else if (cmd == "hold") { int ms = 1000; in >> simTx >> simTy >> ms; simTouchDown = true; run(ms); simTouchDown = false; run(110); }
    else if (cmd == "shot") { std::string p; in >> p; shot(p); }
    else if (cmd == "sync") { for (int i = 0; i < 400; i++) { appLoop(); if (renderIdle() && rjDoneStep == 1 && i > 2) break; } }
    else if (cmd == "state") state();
    else if (cmd == "surprise") { doSurprise(); uiInvalidateAll(); }
    else if (cmd == "kbtype") { std::string t; std::getline(in, t); if (!t.empty() && t[0] == ' ') t.erase(0, 1); snprintf(kbText, sizeof(kbText), "%s", t.c_str()); uiInvalidateAll(); }
    else if (cmd == "set") {
      std::string k; long v = 0; in >> k >> v;
      if (k == "wifiNets") simWifiNets = (int)v; else if (k == "wifiChan") simWifiChan = (int)v; else if (k == "wifiRssi") simWifiRssi = (int)v; else if (k == "wifiFail") simWifiFail = v != 0;
      else if (k == "bleRate") simBleRate = (int)v; else if (k == "bleDevs") simBleDevs = (int)v; else if (k == "bleRssi") simBleRssi = (int)v; else if (k == "bleFail") simBleFail = v != 0;
      else if (k == "sd") { simSdPresent = v != 0; } else if (k == "failWrites") simFailWrites = (int)v; else if (k == "heap") simHeap = (uint32_t)v;
      else if (k == "epoch") halSetEpoch((uint32_t)v); else if (k == "boot") simBoot = v != 0; else if (k == "sync") simSyncRender = v != 0; else if (k == "frame") simFrameMs = (int)v;
      else if (k == "cap0") simVolCap[0] = (uint64_t)v; else if (k == "ntpEpoch") simNtpEpoch = (uint32_t)v; else if (k == "rand") simRandState = (uint32_t)v;
      else if (k == "clkState") clkState = (uint8_t)v;
      else if (k == "morph") S.morph = (uint8_t)v; else if (k == "spin") S.spin = (int8_t)v; else if (k == "motion") { cfg.motion = (uint8_t)v; cfgApply(); }
      else if (k == "listNets") simListNets = (int)v; else if (k == "listSecond") simListSecond = (int)v; else if (k == "slow") simSlow = (int)v;
      else if (k == "detail") { cfg.detail = (uint8_t)v; cfgSave(); }
      else if (k == "pkScroll") { pkScroll = (int)v; uiInvalidateAll(); }
    }
    else if (cmd == "gm") {                 // game test controls
      std::string k; in >> k;
      if (!gtOn || !gtm) { printf("no game\n"); }
      else if (k == "auto") { in >> autoSkill; if (autoSkill < 0) simTouchDown = false; }
      else if (k == "add") { int type = 1; float a = 0, z = 1; in >> type >> a >> z; Ent* e = gtAdd((uint8_t)type, gm.rot + a, z); if (e && type == ET_SPITTER) { e->a0 = 0; e->va = 0.6f; } }
      else if (k == "gate") { float a = 0, half = 0.5f, z = 1; int gaps = 1; in >> a >> half >> z >> gaps; gm.gate.live = 1; gm.gate.passed = 0; gm.gate.gaps = (uint8_t)gaps; gm.gate.ang = gm.rot + a; gm.gate.half = half; gm.gate.z = z; gm.gate.spin = 0; }
      else if (k == "bolt") { float a = 0, z = 0.5f; in >> a >> z; gtBolt(gm.rot + a, z, gm.rot + a); }
      else if (k == "clear") { memset(gm.e, 0, sizeof(Ent) * GT_MAX_ENT); memset(gm.s, 0, sizeof(Shot) * GT_MAX_SHOT); gm.gate.live = 0; gm.boss = -1; }
      else if (k == "quiet") { float t = 1e9f; in >> t; gm.spawnAt = gm.pickAt = gm.prismAt = t; gm.gateN = 5; }      // nothing arrives by itself before stage time t
      else if (k == "place") { int i = 0; in >> i; gtPlace(i); }
      else if (k == "micro") { int i = 0; in >> i; gtMicro(i); }
      else if (k == "mood") { int full = 1; in >> full; gtMood(full != 0); }
      else if (k == "nova") gtNova();
      else if (k == "flash") gtFlash(1.0f);
      else if (k == "stage") { int n = 1; in >> n; gmStartStage(n); }
      else if (k == "hurt") { for (int i = 0; i < ET_COUNT + 2; i++) printf("%d ", gm.hurtBy[i]); printf("\n"); }
      else if (k == "ents") { for (int i = 0; i < GT_MAX_ENT; i++) if (gm.e[i].type) printf("%d %d %.3f %.3f %d\n", i, gm.e[i].type, gtAd(gm.e[i].ang, gm.rot), gm.e[i].z, gm.e[i].hp); }
      else {
        float v = 0; in >> v;
        if (k == "st") gm.st = v; else if (k == "shield") gm.shield = (uint8_t)v; else if (k == "weapon") gm.weapon = (uint8_t)v; else if (k == "nova1") gm.nova = v;
        else if (k == "hyper") gm.hyper = v; else if (k == "nitro") gm.nitro = v; else if (k == "rot") gm.rot = v; else if (k == "seg") tb.segNext = (uint8_t)v;
        else if (k == "twist") tb.twistT = tb.twist = v; else if (k == "swirl") tb.swirlT = tb.swirl = v; else if (k == "rib") tb.rib = (uint8_t)v; else if (k == "inv") gm.inv = v;
        else if (k == "roll") tb.rollMode = (int8_t)v; else if (k == "beatstop") gm.beatT = -v; else if (k == "sway") tb.swayA = v; else if (k == "score") gm.score = (uint32_t)v;
        else if (k == "tier") { }
      }
    }
    else if (cmd == "quit") break;
    printf("ok\n");
    fflush(stdout);
  }
  return 0;
}
