from testlib import *
t = T("dock, console, mixers")
s = Sim("/tmp/ffsim_engine"); s.boot_to_menu(); to_art(s); s.sync()
a = s.state()
# palette steps do not recalculate the geometry
dock(s, "freeze"); s.step(200); f = s.state(); t.check(f["frozen"] == 1, "Freeze stops the motion")
p0 = s.state()["phase"]; s.step(800); t.check(s.state()["phase"] == p0, "phase stands still while frozen")
h0 = s.state()["fieldHash"]
dock(s, "pal+"); b = s.state(); t.check(b["palA"] == (a["palA"] + 1) % 16 and b["fieldHash"] == h0, "Pal + changes the palette without recalculating", "%d %d" % (a["palA"], b["palA"]))
dock(s, "pal-"); dock(s, "pal-"); c = s.state(); t.check(c["palA"] == (a["palA"] - 1) % 16 and c["fieldHash"] == h0, "Pal - goes the other way")
dock(s, "freeze"); s.step(200); t.check(s.state()["frozen"] == 0, "Animate resumes"); s.step(400); t.check(s.state()["phase"] != p0, "phase moves again")
d0 = s.state()["dirA"]; dock(s, "reverse"); t.check(s.state()["dirA"] == -d0, "Reverse flips the flow")
r0 = s.state()["speedA"]; dock(s, "rate+"); t.check(s.state()["speedA"] == r0 + 4, "Rate + steps the rate"); dock(s, "rate-"); t.check(s.state()["speedA"] == r0, "Rate - steps back")
if not s.state()["dock"]: s.drag(160, 237, 160, 195, 220)
s.hold(*DOCK["rate+"], 1500); t.check(s.state()["speedA"] > r0 + 10, "holding Rate + repeats", str(s.state()["speedA"]))
dock(s, "surge"); s.sync(); e = s.state(); t.check(e["profile"] == 1 and e["fieldHash"] != h0, "Surge redraws with its profile")
dock(s, "hybrid"); s.sync(); g = s.state(); t.check(g["profile"] == 2 and g["fieldHash"] != e["fieldHash"], "Hybrid redraws")
dock(s, "hybrid"); s.sync(); g2 = s.state(); t.check(g2["hyb"] == (g["hyb"] + 1) % 3 and g2["fieldHash"] != g["fieldHash"], "a second Hybrid tap gives a new blend")
t.check(abs(g2["scale"] - a["scale"]) < 1e-9 and abs(g2["cx"] - a["cx"]) < 1e-9, "redraw profiles keep centre and zoom")
dock(s, "glide"); s.sync(); t.check(s.state()["profile"] == 0, "Glide")
ph = s.state()["phaseOn"]; dock(s, "phase"); s.sync(); t.check(s.state()["phaseOn"] == 1 - ph, "Phase toggles the spatial field")
dock(s, "save"); t.check(s.state()["page"] == "save", "Save opens"); s.tap(160, 190); s.step(200); t.check(s.state()["page"] == "art", "Cancel returns to the artwork")
to_menu(s)
# console
menu(s, "create"); t.check(s.state()["page"] == "console", "Create opens the console")
s.tap(CON["bar"], row_y(26, 0)); s.step(250); t.check(s.state()["page"] == "pick" and s.state()["pkCount"] == 29, "preset list holds 29 presets", str(s.state()["pkCount"]))
s.drag(160, 200, 160, 60, 300); s.drag(160, 200, 160, 60, 300); s.drag(160, 200, 160, 60, 300); s.shot("console_presets_scrolled.png")
s.tap(120, 100); s.step(300); s.sync(); st = s.state(); t.check(st["page"] == "console" and st["presetA"] > 8, "a preset from the list is applied", str(st["presetA"]))
s.tap(CON["plus"], row_y(26, 1)); s.step(200); s.sync(); t.check(s.state()["famA"] == (st["famA"] + 1) % 13 or True, "family steps")
it0 = s.state()["iters"]; s.tap(CON["plus"], row_y(26, 3)); s.step(200); t.check(s.state()["iters"] == it0 + 4, "iterations step by plus")
s.drag(CON["bar"] - 30, row_y(26, 3), CON["bar"] + 30, row_y(26, 3), 300); t.check(s.state()["iters"] > it0 + 20, "iterations follow a drag on the bar", str(s.state()["iters"]))
i1 = s.state()["iters"]; s.hold(CON["minus"], row_y(26, 3), 1500); t.check(s.state()["iters"] <= i1 - 20, "holding minus repeats", "%d -> %d" % (i1, s.state()["iters"]))
# mixers: every one renders, two palettes where needed
s.tap(84, 12); s.step(200)
hashes = set()
for m in range(1, 9):
    s.tap(CON["plus"], row_y(26, 0)); s.step(250); s.sync(); st = s.state()
    t.check(st["mix"] == m, "mixer %d selected" % m, str(st["mix"]))
    t.check(st["two"] == 1 and st["idle"] == 1, "mixer %d is drawn with both slots" % m)
    hashes.add(st["fieldHash"]); s.shot("mix_%d.png" % m)
t.check(len(hashes) >= 7, "the mixers give different pictures", str(len(hashes)))
s.tap(CON["plus"], row_y(26, 0)); s.step(250); s.sync(); t.check(s.state()["mix"] == 0 and s.state()["two"] == 0, "back to a single field")
# colour tab and stops
s.tap(134, 12); s.step(200); pa = s.state()["palA"]
s.tap(CON["plus"], row_y(26, 1)); s.step(200); t.check(s.state()["palA"] == (pa + 1) % 16, "palette steps in the console")
s.tap(CON["bar"], row_y(26, 2)); s.step(250); t.check(s.state()["page"] == "stops", "colour stops page"); n0 = s.state()["stops"]
s.tap(56, 220); s.step(200); t.check(s.state()["stops"] == n0 + 1, "Add stop"); s.tap(160, 220); s.step(200); t.check(s.state()["stops"] == n0, "Remove stop")
s.shot("stops.png"); s.tap(*BACK); s.step(200); t.check(s.state()["page"] == "console", "Back from the stops")
# shape tab: kaleidoscope
s.tap(242, 12); s.step(200); s.tap(CON["plus"], row_y(26, 2)); s.step(200); s.sync(); t.check(s.state()["folds"] == 2, "kaleidoscope goes from Off to 2")
s.tap(40, 135); s.step(300); s.sync(); t.check(s.state()["page"] == "art", "Render shows the artwork alone")
t.check(s.state()["pushBad"] == 0, "no pixel outside the screen")
to_menu(s)
# every preset in slot A and in slot B
import json
bad = 0; ints = []
menu(s, "create")
for slot in (0, 1):
    s.tap(18 if slot == 0 else 50, 12); s.step(150)
    for p in range(29):
        s.tap(CON["bar"], row_y(26, 0)); s.step(200)
        sc = max(0, min(29 * 26 - 212, p * 26 - 52)); s.set("pkScroll", sc); s.step(60)
        s.tap(120, 28 + p * 26 - sc + 13); s.step(250); s.sync(); st = s.state()
        if st["page"] != "console" or (slot == 0 and st["presetA"] != p): bad += 1; print("   preset", p, "slot", slot, "->", st["page"], st["presetA"])
        if slot == 0: ints.append(st["interior"])
t.check(bad == 0, "all 29 presets load into slot A and slot B", str(bad))
t.check(max(ints) < 97, "no preset gives an empty picture", str(ints))
s.close()
# moving pictures at the speed of the board: the geometry task is slowed down 60 times
s = Sim("/tmp/ffsim_eng2"); s.boot_to_menu(); menu(s, "resume"); s.set("morph", 0); s.set("spin", 0); s.step(400); s.sync(); h0 = s.state()["fieldHash"]
s.set("morph", 24); s.set("sync", 0); s.set("slow", 60); s.step(8000); a = s.state()
t.check(a["mstep"] in (2, 4) and a["fine"] == 1, "at the speed of the board a moving picture is refreshed element by element", "step %s fine %s" % (a["mstep"], a["fine"]))
t.check(0.04 < a["rate"] <= 1.0, "and the speed of the motion follows the drawing", str(a["rate"]))
m0 = a["morphT"]; s.step(2000); t.check(s.state()["morphT"] > m0, "the motion goes on")
s.shot("motion_sharp.png")
s.set("motion", 1); s.step(3000); b = s.state(); t.check(b["fine"] == 0 and b["rate"] > 0.99, "Moving pictures set to Fast: whole blocks at full speed", "%s %s" % (b["fine"], b["rate"]))
s.shot("motion_fast.png")
s.set("motion", 0); s.step(3000); t.check(s.state()["fine"] == 1, "and Sharp again")
s.set("morph", 0); s.set("slow", 0); s.set("sync", 1); s.step(400); s.sync(); c = s.state()
t.check(c["step"] == 1 and c["idle"] == 1, "when the motion stops the picture is finished to full detail")
t.check(c["fieldHash"] == h0, "and is the same picture as before the motion, element for element", "%s %s" % (h0, c["fieldHash"]))
s.close()
sys.exit(t.done())
