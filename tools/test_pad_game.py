from testlib import *
import os, glob
from collections import deque
t = T("scratchpad and game")
D = "/tmp/ffsim_pad"
s = Sim(D); s.boot_to_menu()
PAD = {"pen": 0, "erase": 1, "thin": 2, "thick": 3, "ink": 4, "undo": 5, "redo": 6}
def pk(name): return (PAD[name] * 45 + 22, 14)
PAD2 = {"clear": (22, 43), "save": (68, 43), "fract": (135, 43), "soft": (203, 43), "menu": (248, 43), "hide": (293, 43)}
menu(s, "pad"); t.check(s.state()["page"] == "pad", "Scratchpad opens"); s.shot("pad_empty.png")
s.drag(60, 100, 200, 180, 500); s.drag(200, 100, 80, 200, 500); s.drag(120, 90, 260, 120, 400); st = s.state()
t.check(st["padStrokes"] == 3 and st["padPts"] > 30, "three strokes are stored as points", "%d %d" % (st["padStrokes"], st["padPts"]))
s.tap(*pk("ink")); s.tap(*pk("thick")); s.tap(*pk("thick")); s.drag(40, 220, 280, 215, 500)
s.tap(*pk("erase")); s.drag(150, 70, 150, 230, 400); s.shot("pad_drawn.png"); st = s.state(); t.check(st["padStrokes"] == 5, "pen colour, thickness and eraser strokes")
s.tap(*pk("undo")); t.check(s.state()["padStrokes"] == 4, "Undo removes the last stroke"); s.tap(*pk("undo")); s.tap(*pk("redo")); t.check(s.state()["padStrokes"] == 4, "Redo brings it back")
s.tap(*pk("redo")); t.check(s.state()["padStrokes"] == 5, "Redo twice")
# tool drawer can be put away and brought back
s.tap(*PAD2["hide"]); s.step(200); s.shot("pad_hidden.png"); s.drag(60, 20, 120, 40, 300); t.check(s.state()["padStrokes"] == 6, "with the drawer hidden the whole screen is paper")
s.tap(304, 12); s.step(200); s.tap(*pk("undo")); t.check(s.state()["padStrokes"] == 5, "Tools brings the drawer back")
# hold: back to the menu, the drawing is kept, no mark is left
n = s.state()["padStrokes"]; s.hold(250, 180, 5400); s.step(250); st = s.state()
t.check(st["page"] == "menu" and st["padStrokes"] == n, "5 s hold returns to the menu without leaving a mark", "%s %d" % (st["page"], st["padStrokes"]))
menu(s, "pad"); t.check(s.state()["padStrokes"] == n, "the drawing in progress is still there")
# save
s.tap(*PAD2["save"]); s.step(250); s.cmd("kbtype My sign"); s.tap(290, 216); s.step(350); st = s.state()
t.check(st["padId"] > 0 and st["toast"] == "Drawing saved", "Save Drawing", st["toast"])
# clear with confirmation
s.tap(*PAD2["clear"]); s.step(250); t.check(s.state()["page"] == "confirm", "Clear asks first"); s.tap(95, 170); s.step(250); t.check(s.state()["padStrokes"] == n, "Cancel keeps the drawing")
s.tap(*PAD2["clear"]); s.step(250); s.tap(225, 170); s.step(250); t.check(s.state()["padStrokes"] == 0, "Clear after Yes")
# open it again from the gallery: still editable
s.tap(*PAD2["menu"]); s.step(250); menu(s, "gallery"); s.tap(120, 37); s.step(250); t.check(s.state()["glN"] == 1, "the drawing is in the Gallery under Drawings"); s.shot("gallery_drawing.png")
s.tap(224, 182); s.step(350); st = s.state(); t.check(st["page"] == "pad" and st["padStrokes"] == n, "Open brings the strokes back for editing", "%s %d" % (st["page"], st["padStrokes"]))
s.tap(*pk("pen")); s.drag(30, 120, 60, 150, 300); t.check(s.state()["padStrokes"] == n + 1, "and more can be drawn")
s.tap(*pk("undo"))
# fractalize: every method gives a picture, the drawing stays as it was
pts = s.state()["padPts"]
s.tap(*PAD2["fract"]); s.step(500); s.sync(); st = s.state(); t.check(st["page"] == "fract" and st["hasSource"] == 1 and st["srcStrokes"] > 0, "Fractalize opens with the drawing embedded", st["page"])
shots = []; hashes = set()
for m in range(5):
    s.sync(); s.step(300); st = s.state(); hashes.add(st["fieldHash"]); t.check(st["fzMethod"] == (1 + m) % 5 and st["interior"] < 99, "method %d draws" % ((1 + m) % 5), "%d %d" % (st["fzMethod"], st["interior"]))
    shots.append(s.shot("fract_m%d.png" % st["fzMethod"]))
    s.tap(40, 132); s.step(400); s.sync(); s.step(300); shots.append(s.shot("fract_art%d.png" % st["fzMethod"])); to_menu(s)
    menu(s, "pad"); s.tap(*PAD2["fract"]); s.step(400)
    s.tap(308, row_y(26, 0)); s.step(250)              # the method chosen last is kept; step to the next one
sheet(shots, "fract_sheet.png", cols=4)
t.check(len(hashes) == 5, "the five methods give five different pictures", str(len(hashes)))
st = s.state(); t.check(st["padPts"] == pts, "the drawing itself is unchanged", "%d %d" % (st["padPts"], pts))
# back to drawing restores the composition that was there before
s.tap(52, 168); s.step(400); t.check(s.state()["page"] == "pad", "Back to drawing")
# create, save as composition, delete the drawing, open the composition: the embedded copy keeps it alive
s.tap(*PAD2["fract"]); s.step(500); s.sync(); s.tap(40, 132); s.step(400); s.sync()
dock(s, "save"); s.tap(160, 78); s.step(250); s.cmd("kbtype Sign fractal"); s.tap(290, 216); s.step(350); cf = s.state()["curFile"]; hsave = s.state()["fieldHash"]
t.check(cf > 0, "the fractalized composition is saved", s.state()["toast"])
to_menu(s); menu(s, "gallery"); s.tap(120, 37); s.step(250); s.tap(100, 61); s.step(200); s.tap(287, 205); s.step(250); s.tap(225, 170); s.step(350)
t.check(s.state()["glN"] == 0, "the source drawing is deleted")
s.tap(18, 37); s.step(250); s.tap(100, 61); s.step(200); s.tap(224, 182); s.step(500); s.sync(); st = s.state()
t.check(st["page"] == "art" and st["hasSource"] == 1 and st["srcStrokes"] > 0 and st["interior"] < 99, "the composition still works without its source drawing", "%s %d %d" % (st["page"], st["srcStrokes"], st["interior"]))
to_menu(s)
s.restart(); s.boot_to_menu(); st = s.state(); t.check(st["hasSource"] == 1 and st["srcStrokes"] > 0, "and it survives a power cycle through the session", str(st["srcStrokes"]))

# ---------------------------------------------------------------- game: Recursive Drift, the tube shooter
import math
NOVA = (24, 215); PAUSE = (305, 12)
def gs(): return s.state()
def angd(a, b): return (a - b + math.pi) % (2 * math.pi) - math.pi
def quiet(): s.cmd("gm clear"); s.cmd("gm quiet 1e9"); s.cmd("gm inv 0")
def fire(ms): s.hold(160, 120, ms)
def game_menu():
    s.tap(*PAUSE); s.step(250)
def menu_row(i):
    y = show_row(s, "scrollGm", i); s.tap(160, y); s.step(300)
before = s.state()["sceneHash"]; fw0 = s.state()["fw"]
menu(s, "game"); s.step(200); st = gs()
t.check(st["page"] == "game" and st["gOn"] == 1 and st["fw"] == 160 and st["fh"] == 120 and st["gHalf"] == 0, "the game takes the field: a 160 x 120 texture and a full map", "%s %s %s" % (st["page"], st["fw"], st["gHalf"]))
s.shot("game_intro.png")
s.step(2600); st = gs()
t.check(st["gState"] == 2 and st["gStage"] == 1 and st["gShield"] == 5 and st["gWeapon"] == 1, "stage 1 reaches play with five shield cells", "%s %s %s" % (st["gState"], st["gShield"], st["gWeapon"]))
quiet(); s.cmd("gm beatstop 1e6")                      # the look stands still for the exact tests
# steering: only the movement of a drag counts
r0 = gs()["gRot"]; s.drag(100, 150, 200, 150, 500); r1 = gs()["gRot"]
t.check(abs(angd(r0 - 100 * 0.018, r1)) < 0.12, "a drag of 100 pixels to the right moves the ship 1.8 rad to the right", "%.3f" % angd(r1, r0))
s.tap(40, 100); s.tap(280, 180); t.check(abs(angd(gs()["gRot"], r1)) < 0.02, "touching without moving does not turn the tube")
s.drag(250, 60, 150, 60, 500); r2 = gs()["gRot"]; t.check(abs(angd(r1 + 100 * 0.018, r2)) < 0.12, "a drag to the left moves it back, wherever the stylus is put down", "%.3f" % angd(r2, r1))
# firing
s.step(700); t.check(gs()["gShots"] == 0, "no shots while the stylus is up")
s.cmd("down 160 120"); s.step(400); n = gs()["gShots"]; s.cmd("up"); t.check(n >= 2, "the ship fires while the stylus is down", str(n))
s.step(900)
s.cmd("gm add 1 0 0.5"); sc = gs()["gScore"]; fire(600); st = gs()
t.check(st["gFoes"] == 0 and st["gScore"] == sc + 60, "a mite in the ship's lane is shot: 60 points", "%s %s" % (st["gFoes"], st["gScore"] - sc))
s.cmd("gm add 1 1.0 0.6"); fire(350); t.check(gs()["gFoes"] == 1, "a mite in another lane is not hit")
s.step(1600); st = gs(); t.check(st["gFoes"] == 0 and st["gShield"] == 5, "it passes beside the ship and does no harm", "%s %s" % (st["gFoes"], st["gShield"]))
# collision, and the time after a hit
s.cmd("gm add 1 0 0.2"); s.step(900); st = gs(); t.check(st["gShield"] == 4 and st["gInv"] > 0, "a mite that reaches the ship costs a shield cell", str(st["gShield"]))
s.cmd("gm add 1 0 0.1"); s.step(500); t.check(gs()["gShield"] == 4, "right after a hit the ship cannot be hit again")
s.step(1500)
s.cmd("gm add 5 0 0.5"); fire(300); t.check(gs()["gFoes"] == 1, "a thorn cannot be shot")
s.step(1500); t.check(gs()["gShield"] == 3, "and costs a cell when the ship does not turn away", str(gs()["gShield"]))
s.step(1500)
s.cmd("gm add 5 0 0.6"); s.drag(160, 120, 190, 120, 200); s.step(1600); t.check(gs()["gShield"] == 3, "turning away from a thorn avoids it")
s.cmd("gm add 3 0 0.9"); sc = gs()["gScore"]; s.cmd("down 160 120"); s.step(250); mid = gs()["gFoes"]; s.step(1300); s.cmd("up"); st = gs()
t.check(mid == 1 and st["gFoes"] == 0 and st["gScore"] == sc + 180, "a shell takes five hits: 180 points", "%s %s %s" % (mid, st["gFoes"], st["gScore"] - sc))
# a spitter fires at the ship; its bolt can be dodged
s.cmd("gm add 4 0.9 0.7"); s.step(1000); st = gs(); t.check(st["gBolts"] >= 1, "a spitter stops and fires", str(st["gBolts"])); s.shot("game_spitter.png")
s.drag(160, 120, 120, 120, 200); s.step(350); t.check(gs()["gShield"] == 3, "stepping out of its lane avoids the bolt", str(gs()["gShield"]))
s.cmd("gm clear"); s.cmd("gm bolt 0 0.4"); s.step(900); t.check(gs()["gShield"] == 2, "a bolt that arrives costs a cell", str(gs()["gShield"]))
s.step(1500); s.cmd("gm bolt 0 0.6"); sc = gs()["gScore"]; fire(500); st = gs(); t.check(st["gBolts"] == 0 and st["gShield"] == 2 and st["gScore"] == sc + 10, "a bolt can be shot down", "%s %s" % (st["gBolts"], st["gShield"]))
# what is collected
s.cmd("gm add 7 0 0.2"); s.step(700); t.check(gs()["gShield"] == 3, "a shield cell gives one cell back")
s.cmd("gm add 8 0 0.2"); s.step(700); st = gs(); t.check(st["gWeapon"] == 2, "a weapon pod: two shots side by side", str(st["gWeapon"]))
s.cmd("down 160 120"); s.step(60); n2 = gs()["gShots"]; s.cmd("up"); t.check(n2 == 2, "two shots leave together", str(n2)); s.step(600)
v0 = gs()["gSpeed"]; s.cmd("gm add 9 0 0.2"); s.step(1500); st = gs(); t.check(st["gNitro"] > 0 and st["gSpeed"] > v0 * 1.4, "nitro: faster flight", "%.2f %.2f" % (v0, st["gSpeed"]))
s.cmd("gm nitro 0"); s.step(1200)
sc = gs()["gScore"]
for i in range(10): s.cmd("gm add 6 0 %.3f" % (0.2 + i * 0.07))
s.step(2600); st = gs(); t.check(st["gScore"] == sc + 10 * 25 + 500, "ten lights in a row: 25 each and 500 for the full row", str(st["gScore"] - sc))
# hypernode
pal0 = gs()["palA"]; pl0 = gs()["gPlace"]
s.cmd("gm add 10 0 0.2"); s.step(700); st = gs(); t.check(st["gHyper"] > 14 and st["gPlace"] != pl0, "the prism starts the hypernode and a new pattern", "%.1f" % st["gHyper"]); s.shot("game_hyper.png")
sh = st["gShield"]; sc = st["gScore"]; s.cmd("gm add 1 0 0.15"); s.step(700); st = gs()
t.check(st["gShield"] == sh and st["gScore"] == sc + 180, "in the hypernode a touch destroys instead of harming, for triple points", "%s %s" % (st["gShield"], st["gScore"] - sc))
s.cmd("gm hyper 0.05"); s.step(300); t.check(gs()["gHyper"] == 0, "the hypernode ends")
# gates
quiet(); s.step(1300); sc = gs()["gScore"]; sh = gs()["gShield"]; pl0 = gs()["gPlace"]
s.cmd("gm gate 0 0.5 0.5 1"); s.step(300); s.shot("game_gate.png"); s.step(1200); st = gs()
t.check(st["gShield"] == sh and st["gScore"] == sc + 150 and st["gPlace"] != pl0, "through the gap of a gate: 150 points and the next pattern", "%s %s %s" % (st["gShield"], st["gScore"] - sc, st["gPlace"]))
s.step(1200); s.cmd("gm gate 3.14 0.5 0.5 1"); s.step(1500); t.check(gs()["gShield"] == sh - 1, "into the closed part of a gate: one cell", str(gs()["gShield"]))
s.step(1500)
# NOVA
quiet(); s.tap(*NOVA); s.step(100); 
for a in (-2.0, -1.0, 0.6, 1.5, 2.6): s.cmd("gm add 1 %.1f 0.6" % a)
s.cmd("gm add 5 0.8 0.5"); s.step(80)
s.tap(*NOVA); t.check(gs()["gFoes"] == 6, "NOVA does nothing until it is full", str(gs()["gFoes"]))
s.cmd("gm nova1 100"); s.step(80); s.shot("game_nova_ready.png"); s.tap(*NOVA); st = gs()
t.check(st["gFoes"] == 0 and st["gNova"] < 30, "a full NOVA clears the tube", "%s %.0f" % (st["gFoes"], st["gNova"]))
# pause key and game menu: time stands still
quiet(); s.cmd("gm add 1 2.0 1.2"); s.step(200)
z0 = s.cmd("gm ents")[0]; game_menu(); st = gs(); t.check(st["page"] == "gamemenu", "the pause key opens the game menu", st["page"]); s.shot("game_menu.png")
s.step(4000); menu_row(0); st = gs(); z1 = s.cmd("gm ents")
t.check(st["page"] == "game" and st["gState"] == 2 and len(z1) == 1 and abs(float(z1[0].split()[3]) - float(z0.split()[3])) < 0.5, "Resume: nothing moved while the menu was open", "%s | %s" % (z0, z1))
quiet()
s.hold(160, 12, 5500); s.step(250); t.check(gs()["page"] == "gamemenu", "a five second hold in the top band opens the game menu too", gs()["page"])
menu_row(0)
# the shield is lost
quiet(); s.step(1500); s.cmd("gm shield 1"); s.cmd("gm score 7777"); s.cmd("gm add 1 0 0.2"); s.step(1000); st = gs()
t.check(st["gState"] == 5 and st["gHigh"] == 7777, "the last cell lost ends the flight; the score is kept as high score", "%s %s" % (st["gState"], st["gHigh"])); s.shot("game_lost.png")
s.tap(98, 135); s.step(3200); st = gs(); t.check(st["gState"] == 2 and st["gStage"] == 1 and st["gShield"] == 5 and st["gSt"] < 2, "Try again starts the stage afresh", "%s %s %.1f" % (st["gState"], st["gShield"], st["gSt"]))
# the look keeps changing: every bar two things, every fourth bar the pattern
quiet(); s.cmd("gm beatstop 0"); looks = set(); places = set()
for i in range(24):
    s.step(450); st = gs(); looks.add((st["gPlace"], st["gSeg"], st["palA"], st["gFlow"], st["gRib"], round(st["gTwist"], 1), st["band"])); places.add(st["gPlace"])
t.check(len(looks) >= 6 and len(places) >= 2, "in eleven seconds the look changed many times and the pattern at least once", "%d looks, %d patterns" % (len(looks), len(places)))
# flashes: never more than three in a second
s.cmd("set frame 20"); edges = []; prev = 0.0
for i in range(200):
    s.cmd("gm flash"); s.step(20); f = gs()["gFlash"]
    if f > prev + 0.05: edges.append(i * 0.02)
    prev = f
s.cmd("set frame 40")
worst = max(sum(1 for e in edges if e0 <= e < e0 + 1.0) for e0 in edges) if edges else 0
t.check(2 <= len(edges) <= 9 and worst <= 3, "asked for a flash 200 times in 4 s: never more than three in any second", "%d flashes, worst second %d" % (len(edges), worst))
# the warden, the end of a stage, the reward
quiet(); s.cmd("gm shield 5"); s.cmd("gm st 74.8"); s.step(3600); st = gs()
t.check(st["gBoss"] >= 0 and st["gBossHp"] >= 30, "after the flight time the warden arrives", "%s %s" % (st["gBoss"], st["gBossHp"])); s.step(1500); s.shot("game_warden.png")
s.cmd("gm auto 2")
for i in range(120):
    s.step(500); st = gs()
    if st["gState"] != 2: break
s.cmd("gm auto -1"); s.cmd("up")
t.check(st["gState"] == 3, "the automatic player destroys the warden", "state %s hp %s shield %s" % (st["gState"], st["gBossHp"], st["gShield"])); s.shot("game_clear.png")
s.step(4600); st = gs(); t.check(st["gState"] == 4 and st["unlocked"] == 1 and st["gBest"] == 1 and st["gHigh"] >= st["gScore"] > 1000, "stage complete: high score, best stage, one reward unlocked", "%s %s %s" % (st["gState"], st["unlocked"], st["gHigh"])); s.shot("game_done.png")
s.tap(222, 135); s.step(400); t.check(s.state()["toast"].startswith("Pattern saved"), "the pattern of the stage can be saved to the Gallery", s.state()["toast"])
s.step(2400); s.tap(98, 135); s.step(3200); st = gs(); t.check(st["gStage"] == 2 and st["gState"] == 2, "Next stage", "%s %s" % (st["gStage"], st["gState"]))
# reward pattern: opened as ordinary artwork, the field is whole again
game_menu(); menu_row(6); st = gs(); t.check(st["page"] == "pick" and st["pkCount"] == 1, "the reward list holds the unlocked pattern", "%s %s" % (st["page"], st["pkCount"])); s.shot("game_rewards.png")
s.tap(160, 50); s.step(500); s.sync(); st = gs()
t.check(st["page"] == "art" and st["gActive"] == 0 and st["gOn"] == 0 and st["fw"] == fw0 and st["interior"] < 99, "a reward opens as artwork and the field is whole again", "%s %s %s" % (st["page"], st["fw"], st["interior"])); s.shot("game_reward_art.png")
to_menu(s)
# leaving gives the composition back
before = s.state()["sceneHash"]
menu(s, "game"); s.step(3000); t.check(gs()["gState"] == 2 and gs()["gStage"] == 1 and gs()["gScore"] == 0, "a new game starts at stage 1")
game_menu(); menu_row(10); st = gs()
t.check(st["page"] == "menu" and st["gActive"] == 0 and st["gOn"] == 0 and st["fw"] == fw0, "Leave the game", "%s %s" % (st["page"], st["fw"]))
s.sync(); st = gs(); t.check(st["sceneHash"] == before and st["interior"] < 99, "the composition from before the game is back and is drawn again", "%s %s" % (st["sceneHash"], before))
# a whole game by the automatic player, three stages
menu(s, "game"); s.step(3000); s.cmd("gm auto 2"); cleared = 0; lost = 0
for i in range(900):
    s.step(1000); st = gs()
    if st["gState"] == 4:
        cleared += 1
        if cleared == 3: break
        s.cmd("gm auto -1"); s.cmd("up"); s.tap(98, 135); s.step(2800); s.cmd("gm auto 2")
    elif st["gState"] == 5:
        lost += 1; s.cmd("gm auto -1"); s.cmd("up"); s.tap(98, 135); s.step(2800); s.cmd("gm auto 2")
        if lost > 6: break
st = gs(); print("    automatic player: %d stages cleared, %d flights lost, score %d, shield %d" % (cleared, lost, st["gScore"], st["gShield"]))
t.check(cleared == 3, "the automatic player clears three stages", "%d cleared, %d lost" % (cleared, lost))
s.cmd("gm auto -1"); s.cmd("up"); s.shot("game_stage3_done.png")
t.check(s.state()["pushBad"] == 0, "no pixel outside the screen")
s.tap(160, 165); s.step(300); menu_row(10)
# relaxed play: no shield cell is lost, and such a game sets no high score
menu(s, "game"); s.step(3000); quiet(); high = gs()["gHigh"]
game_menu(); s.tap(WIDE["bar"], row_y(28, 1)); s.step(200); t.check(gs()["relaxed"] == 1, "Relaxed play on"); menu_row(0)
sh = gs()["gShield"]; s.cmd("gm add 1 0 0.2"); s.step(900); t.check(gs()["gShield"] == sh and gs()["gInv"] > 0, "relaxed play: a hit costs no shield cell", str(gs()["gShield"])); s.shot("game_relaxed.png")
s.cmd("gm score %d" % (high + 5000000)); s.cmd("gm st 74.8"); s.step(4000); s.cmd("gm auto 2")
for i in range(160):
    s.step(500); st = gs()
    if st["gState"] != 2: break
s.cmd("gm auto -1"); s.cmd("up"); s.step(4600); st = gs()
t.check(st["gState"] == 4 and st["gScore"] > high and st["gHigh"] == high, "a relaxed game can be finished but sets no high score", "%s %s %s" % (st["gState"], st["gScore"], st["gHigh"]))
s.tap(160, 165); s.step(300); s.tap(WIDE["bar"], row_y(28, 1)); s.step(200); t.check(gs()["relaxed"] == 0, "Relaxed play off"); menu_row(10)
# smaller fields: the tube is drawn from a half map, and from a smaller texture
for det, fw, fh in ((2, 160, 120), (3, 96, 64)):
    s.cmd("set detail %d" % det); s.restart(); s.boot_to_menu(); full = s.state()["fw"]
    menu(s, "game"); s.step(3000); st = gs()
    t.check(st["gState"] == 2 and st["gHalf"] == 1 and st["fw"] == fw and st["fh"] == fh, "field %d wide: the game runs with a half map and a %d x %d texture" % (full, fw, fh), "%s %s %s" % (st["gHalf"], st["fw"], st["fh"]))
    s.cmd("gm auto 2"); s.step(20000); s.cmd("gm auto -1"); s.cmd("up"); s.shot("game_detail%d.png" % det)
    game_menu(); menu_row(10); s.sync(); st = gs(); t.check(st["page"] == "menu" and st["fw"] == full and st["interior"] < 99, "and the field of %d is whole again after it" % full, "%s %s" % (st["fw"], st["interior"]))
s.cmd("set detail 0")
s.close()
sys.exit(t.done())
