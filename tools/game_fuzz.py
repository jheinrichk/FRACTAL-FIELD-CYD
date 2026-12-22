# Random abuse of Recursive Drift under the sanitizers: python3 tools/game_fuzz.py <seed> <detail 0|2|3> <actions>. Needs tools/build_sim.sh asan.
import sys, os, random, subprocess; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from testlib import *
seed = int(sys.argv[1]); det = int(sys.argv[2]); n = int(sys.argv[3])
os.environ["ASAN_OPTIONS"] = "detect_leaks=0:abort_on_error=1"; os.environ["UBSAN_OPTIONS"] = "print_stacktrace=1:halt_on_error=1"
ERR = "/tmp/gfuzz%d_%d.err" % (seed, det)
class M(Sim):
    def start(self, args=None):
        if args is not None: self.args = list(args)
        self.err = open(ERR, "a")
        self.p = subprocess.Popen([self.exe, self.dir] + self.args, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=self.err, text=True, bufsize=1)
if os.path.exists(ERR): os.remove(ERR)
r = random.Random(seed)
s = M("/tmp/ffsim_gfuzz%d_%d" % (seed, det), exe="sim/ffsim_asan"); s.boot_to_menu()
if det: s.cmd("set detail %d" % det); s.restart(); s.boot_to_menu()
last = []; pages = {}
def act():
    st = s.state(); pg = st["page"]; pages[pg] = pages.get(pg, 0) + 1
    if pg == "menu": s.tap(237, 196); s.step(r.choice([100, 600, 3000])); return "enter game"
    if pg not in ("game", "gamemenu"):
        if pg == "art": s.hold(160, 100, 5400); s.step(250); return "art->menu"
        if pg == "pick": s.tap(r.choice([160, 286]), r.choice([12, 50, 80])); s.step(300); return "pick"
        if pg == "splash": s.tap(160, 120); return "splash"
        if pg == "calib": s.calibrate(); return "calib"
        s.tap(286, 12); s.step(200); return "back from " + pg
    x = r.random()
    if pg == "game" and st["gState"] in (4, 5) and x < 0.5:
        s.cmd("gm auto -1"); s.cmd("up"); k = r.choice([(98, 135), (222, 135), (160, 165)]); s.tap(*k); s.step(r.choice([200, 2500])); return "panel key %s" % (k,)
    if pg == "game" and x < 0.40: s.cmd("gm auto -1"); s.cmd("up")
    if pg == "gamemenu":
        i = r.randrange(11); y = show_row(s, "scrollGm", i); s.tap(r.choice([160, 211, 127, 295]), y); s.step(r.choice([100, 400])); return "menu row %d" % i
    if x < 0.22: a = (r.randint(0, 319), r.randint(0, 239), r.randint(0, 319), r.randint(0, 239), r.choice([100, 300, 800])); s.drag(*a); return "drag %s" % (a,)
    if x < 0.30: s.tap(24, 215); return "nova key"
    if x < 0.34: s.tap(305, 12); s.step(200); return "pause"
    if x < 0.40: xx, yy = r.randint(0, 319), r.randint(0, 239); s.tap(xx, yy); return "tap %d %d" % (xx, yy)
    if x < 0.60: c = "gm add %d %.2f %.2f" % (r.randint(1, 11), r.uniform(-3.2, 3.2), r.uniform(-0.2, 2.6)); s.cmd(c); return c
    if x < 0.66: c = "gm gate %.2f %.2f %.2f %d" % (r.uniform(-3.2, 3.2), r.uniform(0.05, 3.0), r.uniform(-0.1, 1.5), r.randint(1, 3)); s.cmd(c); return c
    if x < 0.70: c = "gm st %.1f" % r.uniform(0, 80); s.cmd(c); return c
    if x < 0.74: c = r.choice(["gm nova1 100", "gm hyper 3", "gm nitro 3", "gm shield 1", "gm shield 5", "gm weapon 3", "gm nova", "gm flash", "gm mood 1", "gm mood 0", "gm clear", "gm inv 0"]); s.cmd(c); return c
    if x < 0.78: c = "gm stage %d" % r.choice([1, 2, 3, 5, 9, 20, 60, 99, 200]); s.cmd(c); return c
    if x < 0.82: c = "gm place %d" % r.randint(0, 40); s.cmd(c); return c
    if x < 0.88: c = "gm micro %d" % r.randint(0, 11); s.cmd(c); return c
    if x < 0.90: c = "gm bolt %.2f %.2f" % (r.uniform(-3, 3), r.uniform(0.0, 1.3)); s.cmd(c); return c
    if x < 0.93: c = "gm %s %.2f" % (r.choice(["twist", "swirl", "rot", "sway", "seg", "rib", "roll"]), r.choice([-50, -3, 0, 1, 2, 3, 7, 16, 255, 1000])); s.cmd(c); return c
    if x < 0.95: s.hold(r.randint(0, 319), r.randint(0, 28), 5400); return "top hold"
    if x < 0.97: s.cmd("gm auto %d" % r.choice([-1, 0, 1, 2])); return "auto"
    ms = r.choice([40, 200, 1000, 4000, 12000]); s.step(ms); return "step %d" % ms
bad = 0
try:
    for i in range(n):
        w = act(); last.append(w); last[:] = last[-10:]
        if s.state()["pushBad"]: bad += 1; print("pixel outside the screen after", w); break
    s.close()
except Exception as e:
    bad += 1; print("STOPPED:", e); print("last:", last)
err = open(ERR).read()
if "ERROR" in err or "runtime error" in err: bad += 1; print(err[:5000])
print("game fuzz seed %d detail %d: %d actions, pages %s, %s" % (seed, det, n, pages, "FAILED" if bad else "no fault"))
