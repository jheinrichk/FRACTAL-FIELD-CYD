# shared helpers for the simulator tests
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sim import Sim, sheet
MENU = {"create": (45, 140), "resume": (120, 140), "rf": (237, 140), "gallery": (83, 168), "clock": (237, 168),
        "pad": (83, 196), "game": (237, 196), "settings": (83, 224), "help": (237, 224), "A": (226, 44), "B": (226, 76), "mix": (226, 108)}
DOCK = {n: (4 + (i % 6) * 52 + 25, 162 + (i // 6) * 38 + 17) for i, n in enumerate(
        ["pal-", "pal+", "freeze", "reverse", "rate-", "rate+", "glide", "surge", "hybrid", "phase", "save", "more"])}
BACK = (286, 12)
class T:
    def __init__(self, name): self.name = name; self.ok = 0; self.bad = 0
    def check(self, cond, what, extra=""):
        if cond: self.ok += 1
        else: self.bad += 1; print("   FAIL: %s %s" % (what, extra))
    def done(self):
        print("%-22s %3d checks, %d failed" % (self.name, self.ok + self.bad, self.bad)); return self.bad
def menu(s, key): s.tap(*MENU[key]); s.step(250)
def to_art(s): menu(s, "resume"); s.sync()
def to_menu(s):                       # from any full-screen artwork: five second hold
    s.hold(160, 100, 5300); s.step(250)
def dock(s, key):                     # open the dock with a swipe, then tap one key
    if not s.state()["dock"]: s.drag(160, 237, 160, 195, 220); s.step(150)
    s.tap(*DOCK[key]); s.step(150)
def row_y(top, i, scroll=0): return top + i * 28 - scroll + 14
# wide sheets (x 4, w 312): minus 127, bar 211, plus 295. console sheet (x 106, w 212): minus 193, bar 245, plus 297
WIDE = {"minus": 127, "bar": 211, "plus": 295}
CON = {"minus": 193, "bar": 245, "plus": 297}
def scroll_sheet(s, x, y_from, y_to): s.drag(x, y_from, x, y_to, 300); s.step(100)
def show_row(s, scroll_key, i, top=28, lo=50, hi=220):
    """scroll a sheet until row i is on screen; returns the y of its centre"""
    last = None
    for n in range(40):
        sc = s.state()[scroll_key]; y = row_y(top, i, sc)
        if lo <= y <= hi or sc == last: return y
        last = sc; d = max(-110, min(110, y - 135))
        s.drag(60, 135 + d // 2, 60, 135 - d // 2, 300); s.step(120)
    return row_y(top, i, s.state()[scroll_key])
