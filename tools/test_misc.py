from testlib import *
import os, glob
t = T("settings, clock themes, help")
D = "/tmp/ffsim_misc"
s = Sim(D); s.boot_to_menu()
menu(s, "settings"); t.check(s.state()["page"] == "settings", "Settings open"); s.shot("settings_top.png")
# rows: 0 head, 1 backlight, 2 colour brightness, 3 safe limit, 4 invert, 5 flip, 6 detail, 7 fps, 8 head, 9 sens, 10 smooth, 11 double tap, 12 trail, 13 touch setup, 14 head, 15 save to, 16 autosave, 17 internal, 18 card, 19 rescan, 20 head, 21 field, 22 heap, 23 version, 24 defaults, 25 restart
def srow(i): return row_y(28, i, s.state()["scrollSet"])
b0 = s.state()["bl"]; s.tap(WIDE["minus"], srow(1)); s.step(200); t.check(s.state()["bl"] == b0 - 5, "backlight steps", "%d %d" % (b0, s.state()["bl"]))
s.tap(WIDE["bar"], srow(4)); s.step(200); t.check(s.state()["inv"] == 1, "Invert colours"); s.tap(WIDE["bar"], srow(4)); s.step(200)
s.tap(WIDE["bar"], srow(5)); s.step(300); st = s.state(); t.check(st["flip"] == 1, "Turn 180 degrees")
s.tap(*BACK); s.step(300); t.check(s.state()["page"] == "menu", "touch still lands on the keys when the screen is turned", s.state()["page"])
menu(s, "settings"); s.tap(WIDE["bar"], srow(5)); s.step(300); t.check(s.state()["flip"] == 0, "and turned back")
s.tap(WIDE["plus"], srow(6)); s.step(150); s.tap(WIDE["plus"], srow(6)); s.step(150); s.tap(WIDE["plus"], srow(6)); s.step(200); t.check(s.state()["detail"] == 3, "artwork detail: Low")
s.tap(160, show_row(s, "scrollSet", 13)); s.step(300); t.check(s.state()["page"] == "calib", "Touch setup can be repeated from Settings"); s.calibrate(); s.step(300)
t.check(s.state()["page"] == "settings" and s.state()["toast"] == "Touch setup saved", "and returns to Settings", s.state()["toast"])
y = show_row(s, "scrollSet", 25); s.shot("settings_bottom.png"); s.tap(160, y); s.step(300); t.check(s.state()["restart"] == 1, "Restart")
s.restart(); s.boot_to_menu(); st = s.state(); t.check(st["fw"] == 160 and st["fh"] == 120, "after the restart the field is 160 x 120", "%dx%d" % (st["fw"], st["fh"]))
menu(s, "resume"); s.sync(); s.shot("art_low_detail.png"); to_menu(s)
menu(s, "settings")
s.tap(160, show_row(s, "scrollSet", 24)); s.step(300); t.check(s.state()["detail"] == 0 and s.state()["toast"] == "Settings restored", "Restore default settings", s.state()["toast"])
s.tap(*BACK); s.step(200)
s.restart(); s.boot_to_menu(); t.check(s.state()["fw"] == 320, "default detail is back after a restart")
# help
menu(s, "help"); s.shot("help_1.png")
for k in range(12): s.drag(160, 220, 160, 60, 250)
s.shot("help_end.png"); t.check(s.state()["helpScroll"] > 500, "help text scrolls", str(s.state()["helpScroll"])); s.tap(*BACK); s.step(200)
# sleep and wake
menu(s, "resume"); s.sync(); dock(s, "more"); s.tap(277, 41); s.step(300); st = s.state(); t.check(st["asleep"] == 1 and st["bl"] == 0, "Sleep switches the backlight off")
s.tap(160, 120); s.step(200); st = s.state(); t.check(st["asleep"] == 0 and st["bl"] > 0 and st["page"] == "art", "the first touch only wakes the display", "%s %s" % (st["asleep"], st["page"]))
# auto variation
to_menu(s)
# clock: theme, faces, band sync, night dimming, timeout
menu(s, "clock"); s.set("epoch", 1798000000); s.set("clkState", 2); s.step(1300)
s.tap(160, 200); s.step(700); s.shot("clock_tap_cycle.png")
s.hold(160, 30, 5300); s.step(250)
def crow(i): return row_y(28, i, s.state()["scrollClk"])
s.tap(WIDE["plus"], crow(1)); s.step(150); s.tap(WIDE["plus"], crow(4)); s.step(150); s.tap(WIDE["plus"], crow(4)); s.step(150)       # analog, accent amber
s.tap(WIDE["plus"], show_row(s, "scrollClk", 6)); s.step(150)                                                                                              # numeral style: outline
y = show_row(s, "scrollClk", 7); s.tap(WIDE["plus"], y); s.step(150); s.tap(WIDE["plus"], y); s.step(150)                                                # dial marks: minutes
st = s.state(); t.check(st["clkFace"] == 1 and st["clkNum"] == 1 and st["clkDial"] == 2, "face, numeral style and dial marks can be chosen", "%d %d %d" % (st["clkFace"], st["clkNum"], st["clkDial"]))
s.shot("clockset_face.png")
s.tap(WIDE["plus"], show_row(s, "scrollClk", 17)); s.step(200)                                                                                             # colour bands: seconds
s.tap(160, show_row(s, "scrollClk", 36)); s.step(300); t.check(s.state()["page"] == "kb", "Save as clock theme asks for a name"); s.cmd("kbtype Amber dial"); s.tap(290, 216); s.step(400)
t.check(s.state()["toast"] == "Clock theme saved", "clock theme saved", s.state()["toast"])
s.tap(160, show_row(s, "scrollClk", 0)); s.step(1500); st = s.state(); t.check(st["page"] == "clock" and st["lockPhase"] >= 0, "colour bands follow the seconds", str(st["lockPhase"])); s.shot("clock_analog_amber.png")
p1 = s.state()["lockPhase"]; s.step(3000); p2 = s.state()["lockPhase"]; t.check(abs(((p2 - p1) % 256) - 12.8) < 2.0, "the band phase advances with the clock", "%g" % ((p2 - p1) % 256))
s.hold(160, 30, 5300); s.step(250); s.tap(WIDE["minus"], show_row(s, "scrollClk", 1)); s.step(150)                                                          # back to digital
s.tap(WIDE["minus"], show_row(s, "scrollClk", 6)); s.step(150); y = show_row(s, "scrollClk", 7); s.tap(WIDE["minus"], y); s.step(150); s.tap(WIDE["minus"], y); s.step(150)
s.tap(WIDE["minus"], show_row(s, "scrollClk", 17)); s.step(150)
s.tap(160, show_row(s, "scrollClk", 0)); s.step(900); s.shot("clock_digital_solid.png"); s.hold(160, 30, 5300); s.step(250)
st = s.state(); t.check(st["clkFace"] == 0 and st["clkNum"] == 0 and st["clkDial"] == 0 and st["clkBand"] == 0, "clock put back to the standard face", "%d %d %d %d" % (st["clkFace"], st["clkNum"], st["clkDial"], st["clkBand"]))
s.tap(225, 12); s.step(300)
menu(s, "gallery"); s.tap(174, 37); s.step(250); t.check(s.state()["glN"] == 1, "the theme is listed under Clocks"); s.shot("gallery_clock.png")
s.tap(224, 182); s.step(800); st = s.state(); t.check(st["page"] == "clock", "Open shows the clock with the theme", st["page"]); s.shot("clock_theme_opened.png")
t.check(st["clkFace"] == 1 and st["clkNum"] == 1 and st["clkDial"] == 2 and st["clkBand"] == 1, "the theme brings back face, numeral style, dial marks and band setting", "%d %d %d %d" % (st["clkFace"], st["clkNum"], st["clkDial"], st["clkBand"]))
s.hold(160, 30, 5300); s.step(250); s.tap(225, 12); s.step(300)
menu(s, "gallery"); s.tap(174, 37); s.step(250); s.tap(287, 228); s.step(600); s.sync(); t.check(s.state()["page"] == "art", "Pattern loads the theme's composition into the generator", s.state()["page"])
to_menu(s)
t.check(s.state()["pushBad"] == 0, "no pixel outside the screen")
s.close()
sys.exit(t.done())
