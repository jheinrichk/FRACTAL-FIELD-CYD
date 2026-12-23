# Plays the browser version (web/site) in headless Chrome: python3 tools/test_web.py [steps|one]
import sys, os, time, json, subprocess, socket
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from testlib import T, MENU, DOCK, BACK
from playwright.sync_api import sync_playwright
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "out", "web"); os.makedirs(OUT, exist_ok=True)
MODE = sys.argv[1] if len(sys.argv) > 1 else "steps"
def free_port():
    s = socket.socket(); s.bind(("127.0.0.1", 0)); p = s.getsockname()[1]; s.close(); return p
PORT = free_port()
srv = subprocess.Popen([sys.executable, "-m", "http.server", str(PORT), "--bind", "127.0.0.1"], cwd=os.path.join(ROOT, "web", "site"), stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
time.sleep(0.8)
t = T("browser version, " + ("stepwise geometry task" if MODE == "steps" else "one-step geometry task"))
logs = []; errors = []
class Dev:
    def __init__(self, page): self.p = page
    def box(self): return self.p.locator("#screen").bounding_box()
    def xy(self, x, y): b = self.box(); return b["x"] + (x + 0.5) * b["width"] / 320, b["y"] + (y + 0.5) * b["height"] / 240
    def state(self): return self.p.evaluate("window.__ff.state()")
    def wait(self, ms): self.p.wait_for_timeout(ms)
    def tap(self, x, y, hold=60): px, py = self.xy(x, y); self.p.mouse.move(px, py); self.p.mouse.down(); self.wait(hold); self.p.mouse.up(); self.wait(260)
    def drag(self, x0, y0, x1, y1, ms=300):
        a = self.xy(x0, y0); b = self.xy(x1, y1); self.p.mouse.move(*a); self.p.mouse.down(); n = max(4, ms // 20)
        for i in range(1, n + 1): self.p.mouse.move(a[0] + (b[0] - a[0]) * i / n, a[1] + (b[1] - a[1]) * i / n); self.wait(20)
        self.p.mouse.up(); self.wait(200)
    def hold(self, x, y, ms): px, py = self.xy(x, y); self.p.mouse.move(px, py); self.p.mouse.down(); self.wait(ms); self.p.mouse.up(); self.wait(300)
    def until(self, cond, ms=8000):
        end = time.time() + ms / 1000
        while time.time() < end:
            st = self.state()
            if st and cond(st): return st
            self.wait(60)
        return self.state()
    def idle(self, ms=15000): return self.until(lambda s: s["idle"] == 1, ms)
    def shot(self, name): self.p.locator("#board").screenshot(path=os.path.join(OUT, MODE + "_" + name)); return os.path.join(OUT, MODE + "_" + name)
with sync_playwright() as pw:
    br = pw.chromium.launch(executable_path="/usr/bin/google-chrome", args=["--no-sandbox"])
    cx = br.new_context(viewport={"width": 1240, "height": 900})
    if MODE == "one": cx.add_init_script("window.__ffNoPause = true;")
    page = cx.new_page()
    page.on("console", lambda m: logs.append(m.text)); page.on("pageerror", lambda e: errors.append(str(e)))
    page.goto("http://127.0.0.1:%d/index.html" % PORT)
    page.wait_for_function("window.__ff && window.__ff.alive()", timeout=20000)
    d = Dev(page)
    t.check(page.evaluate("window.__ff.mode()") == MODE, "geometry task mode", page.evaluate("window.__ff.mode()"))
    st = d.state(); t.check(st["page"] == "splash", "a new board opens with the title (touch setup stored ready-made)", st["page"])
    page.screenshot(path=os.path.join(OUT, MODE + "_page.png"), full_page=True)
    st = d.until(lambda s: s["page"] == "menu", 6000); t.check(st["page"] == "menu", "the menu follows the title", st["page"]); d.shot("menu.png")
    d.tap(*MENU["resume"]); st = d.until(lambda s: s["page"] == "art"); t.check(st["page"] == "art", "Resume opens the artwork", st["page"])
    st = d.idle(); t.check(st["idle"] == 1 and st["interior"] < 99 and st["step"] == 1, "the artwork is computed completely", "%s %s %s" % (st["idle"], st["interior"], st["step"])); d.shot("art.png")
    h0 = st["fieldHash"]; print("    first artwork field hash", h0)
    sc0 = st["scale"]; d.drag(8, 60, 8, 180, 400); st = d.idle(); t.check(st["scale"] != sc0, "left edge drag zooms", "%s %s" % (sc0, st["scale"]))
    d.tap(200, 100); d.wait(200); d.tap(200, 100, 50); d.wait(100)
    d.drag(160, 237, 160, 190, 220); st = d.until(lambda s: s["dock"] == 1, 1500); t.check(st["dock"] == 1, "bottom edge swipe opens Quick Controls", str(st["dock"])); d.shot("dock.png")
    p0 = st["palA"]; d.tap(*DOCK["pal+"]); st = d.state(); t.check(st["palA"] != p0, "Pal + changes the palette", "%s %s" % (p0, st["palA"]))
    d.tap(*DOCK["freeze"]); t.check(d.state()["frozen"] == 1, "Freeze"); d.tap(*DOCK["freeze"])
    # quick double click = double tap: zooms in
    d.wait(3300); st = d.idle(); sc1 = st["scale"]
    px, py = d.xy(160, 110); page.mouse.move(px, py); page.mouse.down(); page.mouse.up(); d.wait(90); page.mouse.down(); page.mouse.up(); d.wait(600)
    st = d.idle(); t.check(st["scale"] < sc1, "two quick clicks are a double tap (zoom in)", "%s %s" % (sc1, st["scale"]))
    # save, export a picture
    d.drag(160, 237, 160, 190, 220); d.wait(200); d.tap(*DOCK["save"]); st = d.until(lambda s: s["page"] == "save", 2000); t.check(st["page"] == "save", "Save page", st["page"]); d.shot("save.png")
    d.tap(160, 78); st = d.until(lambda s: s["page"] == "kb", 2000); t.check(st["page"] == "kb", "name entry opens", st["page"]); d.shot("kb.png")
    d.tap(290, 216); d.wait(500); st = d.state(); t.check(st["curFile"] > 0 and st["page"] == "art", "composition saved", "%s %s %s" % (st["curFile"], st["page"], st["toast"]))
    name = st["curName"]
    keys = page.evaluate("Object.keys(localStorage).filter(k => k.startsWith('fractalfield.v1/')).length")
    t.check(keys >= 3, "settings and the saved file are kept by the browser", str(keys))
    # hold opens the menu
    d.hold(160, 100, 5500); st = d.until(lambda s: s["page"] == "menu", 2000); t.check(st["page"] == "menu", "5 s hold opens the menu", st["page"])
    d.tap(*MENU["gallery"]); st = d.until(lambda s: s["page"] == "gallery", 2000); t.check(st["gal"] == 1, "Gallery lists the saved composition", str(st["gal"])); d.shot("gallery.png"); d.tap(*BACK)
    # reload the page: storage comes back, the session resumes
    page.reload(); page.wait_for_function("window.__ff && window.__ff.alive()", timeout=20000); d.until(lambda s: s["page"] == "menu", 6000)
    d.tap(*MENU["gallery"]); st = d.until(lambda s: s["page"] == "gallery", 2000); t.check(st["gal"] == 1, "after reloading the page the composition is still there", str(st["gal"])); d.tap(*BACK); d.wait(300)
    # RST and BOOT
    page.click("#rst"); page.wait_for_function("window.__ff && window.__ff.alive()", timeout=20000); st = d.until(lambda s: s["page"] == "splash", 3000); t.check(st["page"] == "splash", "RST restarts into the title", st["page"])
    page.click("#boot"); st = d.until(lambda s: s["page"] == "calib", 2500); t.check(st["page"] == "calib", "BOOT during the title opens the touch setup", st["page"]); d.shot("calib.png")
    page.click("#boot")
    for (x, y) in [(30, 30), (290, 120), (160, 210), (70, 190)]: d.tap(x, y, 220); d.wait(250)
    st = d.until(lambda s: s["page"] == "coltest", 4000); t.check(st["page"] == "coltest", "touch setup done by hand works and the colour test follows", st["page"]); d.shot("coltest.png")
    d.tap(287, 12)
    st = d.until(lambda s: s["page"] in ("splash", "menu"), 4000); t.check(st["page"] in ("splash", "menu"), "Done on the colour test leads on", st["page"])
    st = d.until(lambda s: s["page"] == "menu", 6000)
    page.click("#boot"); page.click("#rst"); page.wait_for_timeout(400)
    t.check(page.evaluate("window.__ff.alive()") is False and "Download mode" in page.inner_text("#status"), "RST with BOOT held: download mode, the sketch does not run", page.inner_text("#status"))
    page.click("#boot"); page.click("#rst"); page.wait_for_function("window.__ff && window.__ff.alive()", timeout=20000); d.until(lambda s: s["page"] == "menu", 7000)
    # clock: unset, Wi-Fi setup through the bench
    d.tap(*MENU["clock"]); st = d.until(lambda s: s["page"] == "clock", 2000); t.check(st["page"] == "clock" and st["clk"] == 0, "clock opens, time not set", "%s %s" % (st["page"], st["clk"])); d.shot("clock.png")
    d.hold(160, 30, 5500); st = d.until(lambda s: s["page"] == "clockset", 2000); t.check(st["page"] == "clockset", "hold opens the clock settings", st["page"])
    d.tap(225, 12); d.wait(300)
    # RF Studio with the bench sliders
    d.tap(*MENU["rf"]); st = d.until(lambda s: s["page"] == "rf", 2000); t.check(st["page"] == "rf", "RF Studio", st["page"])
    d.tap(295, 96 + 14); d.wait(300); t.check(d.state()["rfMode"] == 1, "radios: Wi-Fi", str(d.state()["rfMode"]))
    page.evaluate("document.getElementById('nets').value = 31; document.getElementById('nets').dispatchEvent(new Event('input', {bubbles: true}))")
    st = d.until(lambda s: s["nets"] > 20, 12000); t.check(st["nets"] > 20, "RF Studio counts the networks set on the bench", str(st["nets"])); d.shot("rf.png")
    d.tap(127, 96 + 14); d.wait(300); d.tap(*BACK); d.wait(300)
    # scratchpad and game open and run
    d.tap(*MENU["pad"]); st = d.until(lambda s: s["page"] == "pad", 2000); d.drag(60, 100, 220, 190, 400); d.drag(220, 100, 70, 200, 400); st = d.state(); t.check(st["padStrokes"] == 2, "two strokes drawn on the scratchpad", str(st["padStrokes"])); d.shot("pad.png")
    d.tap(248, 43); d.until(lambda s: s["page"] == "menu", 2000)
    d.tap(*MENU["game"]); st = d.until(lambda s: s["page"] == "game" and s["gState"] == 2, 12000); t.check(st["page"] == "game" and st["gState"] == 2 and st["gOn"] == 1 and st["fw"] == 160, "Recursive Drift reaches play; the wall texture is 160 wide", "%s %s %s" % (st["page"], st["gState"], st["fw"]))
    r0 = d.state()["gRot"]; d.drag(120, 150, 200, 150, 400); r1 = d.state()["gRot"]; dr = (r0 - r1 + 3.14159) % 6.28318 - 3.14159
    t.check(1.1 < dr < 1.8, "a drag of 80 pixels to the right turns the tube 1.44 rad", "%.2f" % dr)
    px, py = d.xy(160, 150); page.mouse.move(px, py); page.mouse.down(); d.wait(450); n = d.state()["gShots"]; d.shot("game.png"); page.mouse.up(); d.wait(200)
    t.check(n >= 1, "the ship fires while the stylus is down", str(n))
    d.wait(4000); st = d.state(); t.check(st["gState"] in (2, 5) and st["gFps"] >= 15, "the tube runs at 15 pictures a second or more", "%s fps" % st["gFps"])
    d.tap(305, 12); st = d.until(lambda s: s["page"] == "gamemenu", 2500); t.check(st["page"] == "gamemenu", "the pause key opens the game menu", st["page"])
    # export a picture: it appears on the page
    page.reload(); page.wait_for_function("window.__ff && window.__ff.alive()", timeout=20000); d.until(lambda s: s["page"] == "menu", 6000)
    d.tap(*MENU["resume"]); d.until(lambda s: s["page"] == "art"); d.idle()
    d.drag(160, 237, 160, 190, 220); d.wait(200); d.tap(*DOCK["save"]); d.until(lambda s: s["page"] == "save", 2000); d.tap(160, 114)
    d.until(lambda s: s["page"] == "kb", 2000); d.tap(290, 216); d.wait(1200)
    n = page.evaluate("document.querySelectorAll('#pics img').length")
    page.wait_for_function("(() => { const i = document.querySelector('#pics img'); return !i || i.complete; })()")
    wh = page.evaluate("(() => { const i = document.querySelector('#pics img'); return i ? [i.naturalWidth, i.naturalHeight] : null; })()")
    t.check(n == 1 and wh == [320, 240], "Save Image puts a 320 x 240 PNG on the page", "%s %s %s" % (n, wh, d.state()["toast"]))
    if MODE == "steps":
        # Slow: the picture builds up coarse to fine over a longer time. Motion frozen, then a full recomputation.
        d.until(lambda s: s["page"] == "art", 3000)
        d.drag(160, 237, 160, 190, 220); d.wait(200); d.tap(*DOCK["freeze"]); t.check(d.state()["frozen"] == 1, "motion frozen for the timing check")
        def full(key, want):
            # press the key (the dock closes by itself after 3 s, so make sure the press really changed the profile)
            for attempt in range(4):
                if not d.state()["dock"]: d.drag(160, 237, 160, 190, 220); d.wait(150)
                h = d.state()["fieldHash"]; px, py = d.xy(*DOCK[key]); page.mouse.move(px, py); page.mouse.down(); d.wait(80); page.mouse.up(); t0 = time.time()
                st = d.until(lambda s: s["profile"] == want, 1500)
                if st["profile"] == want: break
            seen = set(); gens = set()
            while time.time() - t0 < 90:
                st = d.state(); gens.add(st["req"])
                if st["idle"] == 0: seen.add(st["step"])
                if st["idle"] == 1 and st["fieldHash"] != h: break
                d.wait(25)
            if time.time() - t0 >= 90: print("    did not finish: profile %s, jobs asked for %s, last state idle %s step %s req %s done %s" % (st["profile"], sorted(gens)[-5:], st["idle"], st["step"], st["req"], st["done"]))
            return time.time() - t0, seen
        fast, _ = full("surge", 1)
        page.select_option("#timing", "slow"); d.wait(300)
        slowt, seen = full("glide", 0)
        print("    full recomputation: fast %.2f s, slow %.2f s, steps seen while drawing %s" % (fast, slowt, sorted(seen, reverse=True)))
        t.check(slowt > fast * 3 and slowt < 60 and len(seen) >= 2, "Slow: the picture builds up in steps over a longer time", "%.2f %.2f %s" % (fast, slowt, sorted(seen)))
        page.select_option("#timing", "fast"); d.wait(300); d.tap(*DOCK["freeze"]) if d.state()["dock"] else None
    # random play: the two programs (main and geometry task) keep exchanging the processor
    import random; rnd = random.Random(7); t0 = time.time(); n = 0
    while time.time() - t0 < 25:
        r = rnd.random(); x, y = rnd.randint(2, 317), rnd.randint(2, 237)
        if r < 0.55: d.tap(x, y, 50)
        elif r < 0.9: d.drag(x, y, rnd.randint(2, 317), rnd.randint(2, 237), 160)
        else: d.hold(x, y, 1200)
        n += 1
        if not page.evaluate("window.__ff.alive()"):
            if "Download" in page.inner_text("#status"): break
            page.wait_for_timeout(700)
            if not page.evaluate("window.__ff.alive()"): break
    alive = page.evaluate("window.__ff.alive()"); st = d.state() if alive else None
    t.check(alive and st["pushBad"] == 0, "random play for 25 s (%d actions): still running, nothing drawn outside the screen" % n, page.inner_text("#hint"))
    t.check(not errors, "no script error on the page", "; ".join(errors)[:300])
    bad = [l for l in logs if "error" in l.lower() or "unreachable" in l.lower()]
    t.check(not bad, "no error in the console", "; ".join(bad)[:300])
    print("    console:", [l for l in logs if "[board]" in l][:3])
    br.close()
srv.terminate()
sys.exit(t.done())
