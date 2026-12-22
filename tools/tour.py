# walks through every page and saves screenshots (out/tour_*.png)
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sim import Sim, sheet
s = Sim("/tmp/ffsim_tour", args=["epoch=1797880000"])
shots = []
def snap(name): shots.append(s.shot("tour/%s.png" % name)); return s.state()
s.boot_to_menu(); s.sync()
assert s.state()["page"] == "menu", s.state()["page"]
snap("01_menu")
s.tap(40, 140); s.step(200); snap("02_console_A")
s.tap(84, 12); s.step(200); snap("03_console_mix")
s.tap(134, 12); s.step(200); snap("04_console_colour")
s.tap(188, 12); s.step(200); snap("05_console_motion")
s.tap(242, 12); s.step(200); snap("06_console_shape")
s.tap(134, 12); s.step(150); s.tap(215, 96); s.step(250); snap("07_stops")   # edit colour stops
s.tap(286, 12); s.step(200)
s.tap(18, 12); s.step(150); s.tap(240, 40); s.step(250); snap("08_pick_preset")
s.tap(100, 150); s.step(300); s.sync(); snap("09_console_after_pick")
s.tap(50, 142); s.step(300); s.sync(); st = snap("10_art"); assert st["page"] == "art"
s.drag(160, 236, 160, 190, 250); s.step(200); snap("11_dock")
s.tap(290, 220); s.step(250); st = snap("12_more"); assert st["page"] == "more", st["page"]
s.tap(286, 12); s.step(200)
s.drag(160, 236, 160, 190, 250); s.step(100); s.tap(238, 220); s.step(250); st = snap("13_save"); assert st["page"] == "save", st["page"]
s.tap(160, 78); s.step(250); snap("14_keyboard")
s.cmd("kbtype First light"); s.tap(290, 216); s.step(300); st = snap("15_after_save"); print("saved:", st["curFile"], st["curName"], st["toast"])
s.hold(160, 100, 5400); s.step(200); st = s.state(); assert st["page"] == "menu", st["page"]
s.tap(80, 168); s.step(300); snap("16_gallery")
s.tap(286, 12); s.step(200)
s.tap(236, 140); s.step(400); snap("17_rf")
s.tap(286, 12); s.step(200)
s.tap(80, 224); s.step(300); snap("18_settings")
s.tap(286, 12); s.step(200)
s.tap(236, 224); s.step(300); snap("19_help")
s.tap(286, 12); s.step(200)
s.tap(236, 168); s.step(600); st = snap("20_clock_unset"); assert st["page"] == "clock", st["page"]
s.hold(160, 60, 5400); s.step(200); st = snap("21_clockset"); assert st["page"] == "clockset", st["page"]
s.cmd("set epoch 1797880000"); s.cmd("set clkState 1"); s.tap(160, 42); s.step(1200); snap("22_clock_digital")
s.hold(160, 60, 5400); s.step(200); s.tap(250, 70); s.step(200); s.tap(160, 42); s.step(1200); snap("23_clock_analog")
s.hold(160, 60, 5400); s.step(200); s.tap(225, 12); s.step(300); assert s.state()["page"] == "menu"
s.tap(80, 196); s.step(300); snap("24_pad")
s.drag(60, 100, 200, 180, 500); s.drag(200, 100, 80, 200, 500); s.drag(120, 80, 260, 120, 400); s.step(100); snap("25_pad_drawn")
s.tap(120, 44); s.step(500); s.sync(); st = snap("26_fractalize"); assert st["page"] == "fract", st["page"]
s.tap(50, 132); s.step(300); s.sync(); snap("27_fract_art")
s.hold(160, 100, 5400); s.step(200)
s.tap(236, 196); s.step(3200); s.cmd("gm auto 2"); s.step(9000); st = snap("28_game"); print("game", st["gState"], st["gStage"], st["gScore"], st["gShield"])
s.cmd("gm auto -1"); s.cmd("up"); s.tap(305, 12); s.step(300); st = snap("29_gamemenu"); print(st["page"])
print("pushBad", s.state()["pushBad"])
s.close()
sheet(shots[:15], "tour_a.png", cols=5); sheet(shots[15:], "tour_b.png", cols=5)
