from testlib import *
import calendar
t = T("clock extras")
D = "/tmp/ffsim_clk2"
s = Sim(D); s.boot_to_menu()
def pst(y, mo, d, h, mi, sec): return calendar.timegm((y, mo, d, h, mi, sec)) + 8 * 3600      # Pacific standard time to UTC
def clock_at(epoch): s.set("epoch", epoch); s.set("clkState", 2); s.step(400)
def settings(): s.hold(160, 30, 5300); s.step(250); return s.state()["page"]
def show_clock(): s.tap(160, show_row(s, "scrollClk", 0)); s.step(600)
# two saved compositions
def save_comp(name):
    dock(s, "save"); s.tap(160, 78); s.step(250); s.cmd("kbtype " + name); s.tap(290, 216); s.step(350)
to_art(s); s.sync(); save_comp("One"); h1 = s.state()["sceneHash"]
dock(s, "surge"); s.sync(); dock(s, "pal+"); save_comp("Two"); st = s.state(); h2 = st["sceneHash"]
t.check(h1 != h2 and st["curFile"] == 2, "two different compositions saved", "%s %s %s" % (h1, h2, st["curFile"]))
to_menu(s)
# ---- night dimming
menu(s, "clock"); clock_at(pst(2026, 12, 22, 21, 59, 30))
t.check(settings() == "clockset", "hold opens the clock settings")
s.tap(WIDE["bar"], show_row(s, "scrollClk", 24)); s.step(200); show_clock()
b = s.state()["bl"]; t.check(b == 85, "before 22:00 the backlight is at its normal level", str(b))
s.step(40000); b = s.state()["bl"]; t.check(b == 21, "from 22:00 the backlight drops to the night level", str(b))
clock_at(pst(2026, 12, 23, 6, 59, 40)); t.check(s.state()["bl"] == 21, "still dimmed before 07:00"); s.step(30000); t.check(s.state()["bl"] == 85, "normal again at 07:00", str(s.state()["bl"]))
# ---- screen timeout
settings(); s.tap(WIDE["plus"], show_row(s, "scrollClk", 28)); s.step(200); show_clock()
s.step(58000); t.check(s.state()["asleep"] == 0, "display stays on within the timeout")
s.step(4000); st = s.state(); t.check(st["asleep"] == 1 and st["bl"] == 0, "display switches off after one minute without touch")
s.tap(160, 120); s.step(200); st = s.state(); t.check(st["asleep"] == 0 and st["page"] == "clock", "a touch wakes it and does nothing else", st["page"])
settings(); s.tap(WIDE["minus"], show_row(s, "scrollClk", 28)); s.step(200)
# ---- hourly geometry
s.tap(WIDE["bar"], show_row(s, "scrollClk", 21)); s.step(200); show_clock()
clock_at(pst(2026, 12, 23, 9, 59, 50)); s.sync(); h0 = s.state()["sceneHash"]; s.step(5000); t.check(s.state()["sceneHash"] == h0, "no change within the hour")
s.step(8000); s.sync(); ha = s.state()["sceneHash"]; t.check(ha != h0, "the geometry changes at the full hour"); s.shot("clock_hourly.png")
t.check(s.state()["interior"] < 99, "and the new background is not empty", str(s.state()["interior"]))
settings(); s.tap(WIDE["bar"], show_row(s, "scrollClk", 21)); s.step(200)
# ---- new pattern daily
s.tap(WIDE["bar"], show_row(s, "scrollClk", 19)); s.step(200); show_clock()
clock_at(pst(2026, 12, 23, 23, 59, 50)); s.sync(); h0 = s.state()["sceneHash"]; s.step(14000); s.sync(); t.check(s.state()["sceneHash"] != h0, "a new pattern at midnight")
settings(); s.tap(WIDE["bar"], show_row(s, "scrollClk", 19)); s.step(200)
# ---- saved compositions take turns
s.tap(WIDE["plus"], show_row(s, "scrollClk", 14)); s.step(200)                    # Shows: saved compositions
y = show_row(s, "scrollClk", 15)
for k in range(9): s.tap(WIDE["minus"], y); s.step(120)          # change every: 10 min down to 1 min
s.shot("clockset_background.png")
show_clock(); seen = set()
for k in range(3): s.step(61000); s.sync(); seen.add(s.state()["sceneHash"])
t.check(seen == {h1, h2}, "the saved compositions take turns behind the clock", "%s want %s %s" % (sorted(seen), h1, h2))
# favourite: only that one is shown
settings(); s.tap(225, 12); s.step(300); menu(s, "gallery"); s.tap(100, 61); s.step(200); s.tap(203, 228); s.step(300); s.tap(*BACK); s.step(200)
menu(s, "clock"); seen = set()
for k in range(3): s.step(61000); s.sync(); seen.add(s.state()["sceneHash"])
t.check(len(seen) == 1 and seen <= {h1, h2}, "with a favourite marked only the favourite is shown", str(sorted(seen)))
# quiet animation and position
t.check(abs(s.state()["speedScale"] - 0.4) < 0.01, "Quiet animation (on by default) slows the colours on the clock page", str(s.state()["speedScale"]))
settings(); s.tap(WIDE["bar"], show_row(s, "scrollClk", 18)); s.step(200); s.tap(WIDE["plus"], show_row(s, "scrollClk", 2)); s.step(200); s.tap(WIDE["plus"], show_row(s, "scrollClk", 3)); s.step(200); show_clock()
t.check(abs(s.state()["speedScale"] - 1.0) < 0.01, "with Quiet animation off the colours run at the normal rate", str(s.state()["speedScale"])); s.shot("clock_moved.png")
settings(); s.tap(WIDE["bar"], show_row(s, "scrollClk", 18)); s.step(200); s.tap(225, 12); s.step(300); t.check(abs(s.state()["speedScale"] - 1.0) < 0.01, "outside the clock the rate is always normal", str(s.state()["speedScale"]))
t.check(s.state()["pushBad"] == 0, "no pixel outside the screen")
s.close()
sys.exit(t.done())
