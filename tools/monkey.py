# random play under AddressSanitizer: taps, drags, holds, power cycles, card removal, failed writes
import sys, os, random, subprocess, collections
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sim import Sim, ROOT
seed = int(sys.argv[1]) if len(sys.argv) > 1 else 1
count = int(sys.argv[2]) if len(sys.argv) > 2 else 3000
exe = sys.argv[3] if len(sys.argv) > 3 else "sim/ffsim_asan"
rnd = random.Random(seed)
D = "/tmp/ffsim_monkey%d" % seed
ERR = "/tmp/monkey%d.err" % seed
os.environ["ASAN_OPTIONS"] = "detect_leaks=0:abort_on_error=1"
os.environ["UBSAN_OPTIONS"] = "print_stacktrace=1"
class M(Sim):
    def start(self, args=None):
        if args is not None: self.args = list(args)
        self.err = open(ERR, "a")
        self.p = subprocess.Popen([self.exe, self.dir] + self.args, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=self.err, text=True, bufsize=1)
if os.path.exists(ERR): os.remove(ERR)
s = M(D, exe=exe); s.boot_to_menu()
pages = collections.Counter(); last = []
KEYS = [(45, 140), (120, 140), (237, 140), (83, 168), (237, 168), (83, 196), (237, 196), (83, 224), (237, 224), (226, 44), (226, 76), (226, 108),
        (286, 12), (225, 12), (160, 78), (160, 114), (160, 150), (95, 170), (225, 170), (290, 216), (40, 132), (52, 168), (224, 182), (287, 205), (203, 228), (287, 228)]
WORDS = ["a", "Reef 2", "x" * 30, "", "Ab/c:d*e", "  ", "Clock"]
def act():
    r = rnd.random()
    if r < 0.30: x, y = rnd.choice(KEYS); x += rnd.randint(-6, 6); y += rnd.randint(-4, 4); s.tap(x, y); return "tap %d %d" % (x, y)
    if r < 0.55: x, y = rnd.randint(0, 319), rnd.randint(0, 239); s.tap(x, y); return "tap %d %d" % (x, y)
    if r < 0.75:
        a = (rnd.randint(0, 319), rnd.randint(0, 239), rnd.randint(0, 319), rnd.randint(0, 239), rnd.choice([120, 300, 700])); s.drag(*a); return "drag %s" % (a,)
    if r < 0.80: x = rnd.randint(20, 300); s.drag(x, 238, x, rnd.randint(150, 200), 220); return "dock swipe"
    if r < 0.84: x, y = rnd.randint(0, 319), rnd.randint(0, 239); s.hold(x, y, rnd.choice([1200, 5400])); return "hold %d %d" % (x, y)
    if r < 0.87: x, y = rnd.randint(0, 319), rnd.randint(0, 239); s.tap(x, y); s.tap(x, y); return "double tap %d %d" % (x, y)
    if r < 0.90: w = rnd.choice(WORDS); s.cmd("kbtype " + w); return "kbtype " + w
    if r < 0.93: k, v = rnd.choice([("sd", rnd.randint(0, 1)), ("failWrites", rnd.randint(0, 2)), ("wifiNets", rnd.randint(0, 40)), ("bleRate", rnd.randint(0, 300)), ("wifiFail", rnd.randint(0, 1)),
                                    ("bleFail", rnd.randint(0, 1)), ("clkState", rnd.randint(0, 2)), ("epoch", rnd.randint(1, 2000000000)), ("heap", rnd.choice([20000, 45000, 93000, 150000]))]); s.set(k, v); return "set %s %d" % (k, v)
    if r < 0.97: ms = rnd.choice([50, 400, 3000, 9000, 70000]); s.step(ms); return "step %d" % ms
    if r < 0.985: s.sync(); return "sync"
    s.restart(rnd.choice([[], ["nosd"], ["boot"], []])); s.boot_to_menu(); return "power cycle"
bad = 0
try:
    for i in range(count):
        what = act(); last.append(what); last[:] = last[-12:]
        st = s.state(); pages[st["page"]] += 1
        if st["pushBad"]: bad += 1; print("pixel outside the screen after", what); break
        if st["restart"]: s.restart([]); s.boot_to_menu(); last.append("restart on request")
        elif st["page"] == "calib" and rnd.random() < 0.7: s.calibrate(); s.step(300)
        elif st["page"] == "splash": s.tap(160, 120)
    s.close()
except Exception as e:
    bad += 1; print("STOPPED:", e); print("last actions:", last)
err = open(ERR).read()
if "ERROR" in err or "runtime error" in err: bad += 1; print(err[:6000])
print("seed %d: %d actions, pages %s, %s" % (seed, count, dict(pages), "FAILED" if bad else "no fault"))
sys.exit(1 if bad else 0)
