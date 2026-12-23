# Driver for the PC simulator: taps the screen, reads the state, saves pictures.
import subprocess, json, os, shutil
from PIL import Image
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
class Sim:
    def __init__(self, simdir="/tmp/ffsim", fresh=True, args=(), exe=None):
        exe = exe or os.environ.get("FFSIM_EXE", "sim/ffsim")        # FFSIM_EXE=sim/ffsim_asan runs a test under AddressSanitizer
        self.dir = simdir; self.exe = os.path.join(ROOT, exe); self.args = list(args)
        if fresh and os.path.exists(simdir): shutil.rmtree(simdir)
        os.makedirs(simdir, exist_ok=True)
        self.start()
    def start(self, args=None):
        if args is not None: self.args = list(args)
        self.p = subprocess.Popen([self.exe, self.dir] + self.args, stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, bufsize=1)
    def cmd(self, s):
        self.p.stdin.write(s + "\n"); self.p.stdin.flush()
        out = []
        while True:
            line = self.p.stdout.readline()
            if line == "": raise RuntimeError("simulator stopped during: " + s)
            line = line.rstrip("\n")
            if line == "ok": return out
            out.append(line)
    def state(self): return json.loads(self.cmd("state")[0])
    def step(self, ms=100): self.cmd("step %d" % ms)
    def tap(self, x, y): self.cmd("tap %d %d" % (x, y))
    def drag(self, x0, y0, x1, y1, ms=400): self.cmd("drag %d %d %d %d %d" % (x0, y0, x1, y1, ms))
    def hold(self, x, y, ms): self.cmd("hold %d %d %d" % (x, y, ms))
    def sync(self): self.cmd("sync")
    def set(self, k, v): self.cmd("set %s %d" % (k, v))
    def shot(self, name):
        ppm = os.path.join(self.dir, "shot.ppm")
        self.cmd("shot " + ppm)
        path = name if os.path.isabs(name) else os.path.join(ROOT, "out", name)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        Image.open(ppm).save(path)
        return path
    def pixel(self, x, y):                 # colour on the screen, as 8 bit red, green, blue
        ppm = os.path.join(self.dir, "px.ppm"); self.cmd("shot " + ppm); self.state()
        return Image.open(ppm).convert("RGB").getpixel((x, y))
    def restart(self, args=None):          # power cycle: same flash and card, new run
        self.close(); self.start(args)
    def close(self):
        try: self.p.stdin.write("quit\n"); self.p.stdin.flush(); self.p.wait(timeout=10)
        except Exception: self.p.kill()
    def calibrate(self):
        for (x, y) in [(30, 30), (290, 120), (160, 210), (70, 190)]:
            self.cmd("down %d %d" % (x, y)); self.step(150); self.cmd("up"); self.step(150)
    def boot_to_menu(self):
        if self.state()["page"] == "calib": self.calibrate()
        self.step(300)
        if self.state()["page"] == "coltest": self.tap(287, 12)      # first start: the colour test follows the touch setup
        self.step(200)
        if self.state()["page"] == "splash": self.tap(160, 120)
        self.step(200)
def sheet(paths, out, cols=3, scale=1):
    ims = [Image.open(p) for p in paths]
    w, h = ims[0].size
    rows = (len(ims) + cols - 1) // cols
    s = Image.new("RGB", (cols * (w + 4) + 4, rows * (h + 4) + 4), (40, 40, 40))
    for i, im in enumerate(ims): s.paste(im, (4 + (i % cols) * (w + 4), 4 + (i // cols) * (h + 4)))
    if scale != 1: s = s.resize((int(s.width * scale), int(s.height * scale)), Image.LANCZOS)
    s.save(out if os.path.isabs(out) else os.path.join(ROOT, "out", out))
