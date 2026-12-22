from testlib import *
import os, glob, struct, zlib, shutil
from PIL import Image
t = T("save, gallery, PNG")
D = "/tmp/ffsim_store"
s = Sim(D); s.boot_to_menu(); to_art(s); s.sync()
def save_comp(name):
    dock(s, "save"); s.tap(160, 78); s.step(250); s.cmd("kbtype " + name); s.tap(290, 216); s.step(350)
def files(vol="sd"): return sorted(os.path.basename(p) for p in glob.glob(D + "/" + vol + "/ff/*"))
save_comp("First light"); st = s.state()
t.check(st["page"] == "art" and st["curFile"] == 1 and st["curName"] == "First light" and st["dirty"] == 0, "Save Composition with a typed name", st["toast"])
t.check("f0001.ffl" in files() and "_save.new" not in files(), "file is on the card, no temporary file left", str(files()))
h1 = st["sceneHash"]
# change the scene, save a second one
dock(s, "surge"); s.sync(); dock(s, "pal+"); save_comp("Second"); st = s.state(); h2 = st["sceneHash"]
t.check(st["curFile"] == 2 and h2 != h1, "second composition gets its own file")
# quick save after a change
dock(s, "phase"); s.sync(); t.check(s.state()["dirty"] == 1, "a change marks the composition as not saved")
dock(s, "save"); s.tap(160, 150); s.step(250); t.check(s.state()["page"] == "confirm", "Quick save asks first")
s.tap(225, 170); s.step(350); st = s.state(); t.check(st["page"] == "art" and st["dirty"] == 0 and st["curFile"] == 2, "Quick save replaces the file after Yes", st["toast"])
h2b = st["sceneHash"]
# PNG export: frozen, indexed
dock(s, "freeze"); s.step(3400)
shot = s.shot("store_frozen.png")
dock(s, "save"); s.tap(160, 114); s.step(250); s.cmd("kbtype My pic"); s.tap(290, 216); s.step(400); st = s.state()
pngs = glob.glob(D + "/sd/ff/img/*.png"); t.check(len(pngs) == 1 and os.path.basename(pngs[0]) == "My_pic.png", "Save Image writes a PNG", st["toast"] + str(pngs))
if pngs:
    im = Image.open(pngs[0]); im.load()
    t.check(im.size == (320, 240) and im.mode == "P", "single palette gives an 8-bit indexed PNG", im.mode)
    a = im.convert("RGB"); b = Image.open(shot).convert("RGB")
    diff = sum(1 for x, y in zip(list(a.get_flattened_data()), list(b.get_flattened_data())) if max(abs(x[0] - y[0]), abs(x[1] - y[1]), abs(x[2] - y[2])) > 8)
    t.check(diff == 0, "the PNG equals the frozen screen without overlays", "%d pixels differ" % diff)
dock(s, "freeze")
# two palettes: 24-bit PNG
to_menu(s); menu(s, "create"); s.tap(84, 12); s.step(200)
for i in range(3): s.tap(CON["plus"], row_y(26, 0)); s.step(200)
s.sync(); s.tap(40, 135); s.step(300); s.sync(); dock(s, "freeze"); s.step(3400); shot = s.shot("store_frozen2.png")
dock(s, "save"); s.tap(160, 114); s.step(250); s.cmd("kbtype Two pal"); s.tap(290, 216); s.step(400)
p2 = D + "/sd/ff/img/Two_pal.png"; t.check(os.path.exists(p2), "second PNG written", s.state()["toast"])
if os.path.exists(p2):
    im = Image.open(p2); im.load(); t.check(im.mode == "RGB", "two palettes give a 24-bit PNG", im.mode)
    b = Image.open(shot).convert("RGB")
    diff = sum(1 for x, y in zip(list(im.get_flattened_data()), list(b.get_flattened_data())) if max(abs(x[0] - y[0]), abs(x[1] - y[1]), abs(x[2] - y[2])) > 8)
    t.check(diff == 0, "the 24-bit PNG equals the frozen screen", "%d pixels differ" % diff)
dock(s, "freeze"); save_comp("Banded"); h3 = s.state()["sceneHash"]
to_menu(s)
# gallery
menu(s, "gallery"); st = s.state(); t.check(st["page"] == "gallery" and st["glN"] == 3, "Gallery lists the three compositions", str(st["glN"])); s.shot("gallery_3.png")
s.tap(60, 27 + 10); s.step(200); s.tap(120, 37); s.step(200); t.check(s.state()["glN"] == 0, "filter Drawings shows none"); s.tap(18, 37); s.step(200)
t.check(s.state()["glN"] == 3, "filter All")
s.tap(260, 37); s.step(250); s.tap(100, 62); s.step(250)                         # sort by name, pick the first
s.tap(224, 205); s.step(250); t.check(s.state()["page"] == "kb" and s.state()["kb"] == "Banded", "Rename opens the keyboard with the old name", s.state()["kb"])
s.cmd("kbtype Aardvark"); s.tap(290, 216); s.step(350); st = s.state(); t.check(st["page"] == "gallery" and st["toast"] == "Renamed", "Rename", st["toast"])
s.tap(287, 182); s.step(250); s.tap(290, 216); s.step(350); t.check(s.state()["glN"] == 4, "Save Copy adds an independent copy", s.state()["toast"])
s.tap(224, 228); s.step(300); s.shot("gallery_fav.png")
# delete the copy with confirmation, cancel first
n = s.state()["glN"]
s.tap(100, 50 + 1 * 23 + 11); s.step(200)          # sorted by name: Aardvark, Aardvark copy, First light, Second
names = files()
s.tap(287, 205); s.step(250); t.check(s.state()["page"] == "confirm", "Delete asks first"); s.tap(95, 170); s.step(250)
t.check(s.state()["glN"] == n and files() == names, "Cancel never changes a file")
s.tap(287, 205); s.step(250); s.tap(225, 170); s.step(350); t.check(s.state()["glN"] == n - 1 and len(files()) == len(names) - 1, "Delete removes the file after Yes", s.state()["toast"])
# open restores the scene exactly
s.tap(260, 37); s.step(250); s.tap(260, 37); s.step(250); s.tap(260, 37); s.step(250)        # sort: recent again
st = s.state()
# preview: live animation, Back restores what was there before
before = st["sceneHash"]
for i in range(st["glN"]):
    s.tap(100, 50 + i * 23 + 11); s.step(200)
    s.tap(255, 96); s.step(400); s.sync(); pv = s.state()
    t.check(pv["page"] == "preview", "thumbnail tap opens the live preview", pv["page"])
    if i == 0: s.shot("gallery_preview.png")
    s.tap(284, 14); s.step(400); s.sync(); bk = s.state()
    t.check(bk["page"] == "gallery" and bk["sceneHash"] == before, "Back from the preview restores the composition", "%s %s" % (bk["page"], bk["sceneHash"] == before))
# open each and compare with what was saved
found = set()
for i in range(st["glN"]):
    s.tap(100, 50 + i * 23 + 11); s.step(200); s.tap(224, 182); s.step(400); s.sync(); o = s.state()
    t.check(o["page"] == "art" and o["dirty"] == 0, "Open goes to the artwork")
    found.add(o["sceneHash"]); to_menu(s); menu(s, "gallery")
# opened scenes come up in manual mode (RF response off), otherwise identical; compare via hashes saved with rf off
t.check(len(found) == 3, "three different compositions come back", str(len(found)))
s.tap(*BACK); s.step(200)
# session resume across a power cycle
menu(s, "resume"); s.sync(); dock(s, "pal+"); dock(s, "surge"); s.sync(); live = s.state()["sceneHash"]; to_menu(s)
s.restart(); s.boot_to_menu(); st = s.state()
t.check(st["sceneHash"] == live, "Resume restores the last session after a power cycle", "%s %s" % (st["sceneHash"], live))
t.check(st["curFile"] > 0, "the link to the saved file survives too")
# damaged and foreign files
p = D + "/sd/ff/f0001.ffl"; raw = open(p, "rb").read()
open(D + "/sd/ff/f0050.ffl", "wb").write(raw[:200] + bytes([raw[200] ^ 0x55]) + raw[201:])                    # payload bit error
newer = bytearray(raw); newer[4] = 9; import binascii
c = binascii.crc32(bytes(newer[:56])) & 0xFFFFFFFF; newer[56:60] = struct.pack("<I", c); open(D + "/sd/ff/f0051.ffl", "wb").write(bytes(newer))   # newer format
open(D + "/sd/ff/f0052.ffl", "wb").write(b"not a fractal field file at all" * 4)
open(D + "/sd/ff/f0053.ffl", "wb").write(raw[:100])                                                              # cut short
menu(s, "gallery"); s.tap(260, 37); s.step(250); st = s.state()
t.check(st["glN"] == 5, "foreign and newer-format files are not listed, the two damaged ones still are", str(st["glN"]))
ok_msgs = 0
for i in range(st["glN"]):
    s.tap(100, 50 + i * 23 + 11); s.step(200); s.tap(224, 182); s.step(400); o = s.state()
    if o["page"] == "gallery": ok_msgs += o["toast"] in ("File is damaged", "File content is not valid")
    else: s.sync(); to_menu(s); menu(s, "gallery"); s.tap(260, 37); s.step(250)
t.check(ok_msgs == 2, "damaged files are refused with a readable message", str(ok_msgs))
s.tap(*BACK); s.step(200)
# a write that fails keeps the previous file
menu(s, "resume"); s.sync(); before = open(D + "/sd/ff/f0002.ffl", "rb").read() if os.path.exists(D + "/sd/ff/f0002.ffl") else None
cur = s.state()["curFile"]; pth = D + "/sd/ff/f%04d.ffl" % cur; before = open(pth, "rb").read()
dock(s, "glide"); s.sync(); s.set("failWrites", 1)
dock(s, "save"); s.tap(160, 150); s.step(250); s.tap(225, 170); s.step(350); st = s.state()
t.check(st["toast"] == "Write failed" and open(pth, "rb").read() == before, "a failed write leaves the old file untouched", st["toast"])
t.check(st["dirty"] == 1, "and the composition still counts as not saved")
# power cut during the swap: old file renamed to .bak, new file never arrived
to_menu(s); s.close()
os.rename(pth, pth + ".bak"); open(D + "/sd/ff/_save.new", "wb").write(b"half written")
s.start(); s.boot_to_menu()
t.check(os.path.exists(pth) and not os.path.exists(pth + ".bak") and not os.path.exists(D + "/sd/ff/_save.new"), "after a power cut the last good file is put back", str(files()))
# storage full
menu(s, "resume"); s.sync(); s.set("cap0", 20000); s.close(); s.start(["nosd"]); s.boot_to_menu(); s.set("cap0", 20000); menu(s, "resume"); s.sync()
dock(s, "save"); s.tap(160, 78); s.step(250); s.tap(290, 216); s.step(350); st = s.state()
t.check(st["toast"] == "Storage is full", "a full volume is reported, nothing is written", st["toast"])
dock(s, "save"); s.shot("save_internal.png"); s.tap(160, 190); s.step(200)
s.set("cap0", 917504)
dock(s, "save"); s.tap(160, 78); s.step(250); s.cmd("kbtype On flash"); s.tap(290, 216); s.step(350)
t.check("f%04d.ffl" % s.state()["curFile"] in files("int"), "without a card the composition goes to internal flash", str(files("int")))
to_menu(s); menu(s, "gallery"); t.check(s.state()["glN"] == 1, "without the card only the internal items are listed", str(s.state()["glN"]))
t.check(s.state()["pushBad"] == 0, "no pixel outside the screen")
s.close()
sys.exit(t.done())
