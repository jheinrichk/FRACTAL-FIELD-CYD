from testlib import *
t = T("RF Studio and clock")
D = "/tmp/ffsim_rf"
s = Sim(D); s.boot_to_menu()
menu(s, "rf"); st = s.state(); t.check(st["page"] == "rf" and st["rfMode"] == 0 and st["wifiUp"] == 0, "RF Studio opens with the radios off")
s.shot("rf_off.png")
s.tap(WIDE["plus"], row_y(96, 0)); s.step(200); st = s.state(); t.check(st["rfMode"] == 1, "Radios: Wi-Fi")
t.check(st["rfOn"] == 1, "switching the radios on also switches RF response on for this composition")
s.tap(WIDE["bar"], row_y(96, 1)); s.step(200); t.check(s.state()["rfOn"] == 0, "RF response can be switched off")
s.step(2500); st = s.state(); t.check(st["wifiUp"] == 1 and st["nets"] > 3, "a passive Wi-Fi sweep delivers counts", str(st["nets"]))
t.check(st["rfActive"] == 0 and abs(st["modSpeed"] - 1) < 1e-6, "measurements alone do not touch the artwork (response is off)"); s.shot("rf_response_off.png")
s.tap(WIDE["bar"], row_y(96, 1)); s.step(200); t.check(s.state()["rfOn"] == 1, "RF response on")
s.step(6000); st = s.state(); t.check(st["rfInfl"] > 0.5 and st["rfActive"] == 1, "influence fades in", str(st["rfInfl"])); s.shot("rf_wifi.png")
t.check(st["hist"][5] >= 1, "channel histogram shows the busy channel", str(st["hist"]))
# more networks than the baseline: density (default target of the beacon count) follows, in bounded steps
s.set("wifiNets", 30); s.step(12000); a = s.state()
t.check(a["sig"][1] > 0.8, "beacon signal rises with more networks", str(a["sig"]))
s.set("wifiNets", 2); s.step(40000); b = s.state(); t.check(b["sig"][1] < 0.35, "and falls with fewer", str(b["sig"]))
# calibrate: the present level becomes the neutral point
for k in range(5): scroll_sheet(s, 60, 220, 110)
s.shot("rf_scrolled.png")
s.tap(160, row_y(96, 17, s.state()["scrollRf"])); s.step(300); c = s.state()
t.check(c["toast"].startswith("Baseline"), "Calibrate baseline", c["toast"]); t.check(abs(c["sig"][1] - 0.5) < 0.12, "after calibration the signal is neutral", str(c["sig"]))
# signals disappear: the animation keeps running and the influence fades out
s.set("wifiFail", 1); p0 = s.state()["phase"]; s.step(40000); d = s.state()
t.check(d["rfInfl"] < 0.05 and d["rfActive"] == 0, "influence fades out when the radio falls silent", str(d["rfInfl"]))
t.check(d["phase"] != p0, "the colour animation keeps running")
s.set("wifiFail", 0)
# Bluetooth needs a restart
for k in range(5): scroll_sheet(s, 60, 110, 230)
s.tap(WIDE["plus"], row_y(96, 0)); s.step(200); s.tap(WIDE["plus"], row_y(96, 0)); s.step(600); e = s.state()
t.check(e["rfMode"] == 3 and e["btKept"] == 0 and e["bleScan"] == 0, "Both selected: Bluetooth waits for a restart", e["rfStatus"]); s.shot("rf_restart_needed.png")
for k in range(5): scroll_sheet(s, 60, 220, 110)
s.tap(160, row_y(96, 18, s.state()["scrollRf"])); s.step(300); t.check(s.state()["restart"] == 1, "Restart to apply radios asks the board to restart")
s.restart(); s.boot_to_menu(); f = s.state()
t.check(f["btKept"] == 1 and f["fw"] == 240 and f["fh"] == 180, "after the restart Bluetooth memory is kept and the field is 240 x 180", "%d %dx%d" % (f["btKept"], f["fw"], f["fh"]))
menu(s, "rf"); s.step(9000); g = s.state()
t.check(g["bleScan"] == 1 and g["bleRate"] > 20, "Bluetooth adverts are counted between Wi-Fi sweeps", "%s %s" % (g["bleScan"], g["bleRate"])); s.shot("rf_both.png")
t.check(g["nets"] > 1, "Wi-Fi sweeps go on as well")
# BLE rate drives the phase speed (default mapping)
s.tap(WIDE["bar"], row_y(96, 1)); s.step(200)
if s.state()["rfOn"] == 0: s.tap(WIDE["bar"], row_y(96, 1)); s.step(200)
s.set("bleRate", 240); s.step(15000); h = s.state(); s.set("bleRate", 4); s.step(20000); i = s.state()
t.check(h["modSpeed"] > i["modSpeed"] + 0.3, "more adverts, faster colour; fewer, slower", "%g %g" % (h["modSpeed"], i["modSpeed"]))
t.check(0.2 < i["modSpeed"] < 3.0 and 0.2 < h["modSpeed"] < 3.0, "the modulation stays inside its bounds")
# Freeze holds the modulation
s.tap(*BACK); s.step(200); menu(s, "resume"); s.sync(); dock(s, "freeze"); m0 = s.state()["modSpeed"]; s.set("bleRate", 200); s.step(8000)
t.check(abs(s.state()["modSpeed"] - m0) < 1e-6, "Freeze suspends the visible RF modulation")
shot = s.shot("rf_art_reduced.png")
dock(s, "freeze"); to_menu(s)
# memory short: the page says so and nothing crashes
menu(s, "rf"); s.tap(WIDE["minus"], row_y(96, 0)); s.step(200); s.tap(WIDE["minus"], row_y(96, 0)); s.step(200); s.tap(WIDE["minus"], row_y(96, 0)); s.step(500)
t.check(s.state()["rfMode"] == 0 and s.state()["bleScan"] == 0, "Radios off stops the scanning")
# settings lost while the Bluetooth choice is still stored (new firmware): corrected by the next start
s.tap(WIDE["plus"], row_y(96, 0)); s.step(200); s.tap(WIDE["plus"], row_y(96, 0)); s.step(200); s.tap(WIDE["plus"], row_y(96, 0)); s.step(300)
t.check(s.state()["rfMode"] == 3, "Both chosen again")
s.restart(["dropcfg"]); s.boot_to_menu(); q = s.state(); t.check(q["rfMode"] == 0 and q["btKept"] == 1, "settings reset: this start still holds the Bluetooth memory", "%d %d" % (q["rfMode"], q["btKept"]))
s.restart([]); s.boot_to_menu(); q = s.state(); t.check(q["rfMode"] == 0 and q["btKept"] == 0 and q["fw"] == 320, "the next start gives the memory back to the artwork", "%d %d %d" % (q["rfMode"], q["btKept"], q["fw"]))
menu(s, "rf"); s.step(300)
s.tap(*BACK); s.step(200)

# ---------------------------------------------------------------- clock
menu(s, "clock"); s.step(500); c0 = s.state(); t.check(c0["page"] == "clock" and c0["clk"] == 0, "clock opens; time is not set after power-up"); s.shot("clock_unset.png")
s.hold(160, 60, 5300); s.step(250); t.check(s.state()["page"] == "clockset", "5 s hold opens the clock settings")
def clk_row(i): return row_y(28, i, s.state()["scrollClk"])
s_scroll = [0]
def scroll_to(px):
    while s_scroll[0] < px:
        d = min(100, px - s_scroll[0]); s.drag(60, 200, 60, 200 - d, 400); s.step(120); s_scroll[0] += d
# rows: 0 show, 1 face .. 12 date format, 13 head, 14..21, 22 head, 23..28, 29 head, 30 status, 31 tz, 32 set time, 33 wifi, 34 sync, 35 ntp boot, 36 theme
scroll_to(37 * 28 - 210)
s.shot("clockset_bottom.png")
s.tap(160, clk_row(32)); s.step(300); t.check(s.state()["page"] == "timeset", "Set time by hand opens", s.state()["page"]); s.shot("timeset.png")
s.tap(WIDE["plus"], row_y(30, 0)); s.step(150); s.tap(160, row_y(30, 5)); s.step(300); st = s.state()
t.check(st["page"] == "clockset" and st["clk"] == 1, "time set by hand is accepted", st["page"])
# a restart made by the program keeps the time; only a power cut or the reset key loses it
ep = st["epoch"]; s.tap(225, 12); s.step(300); menu(s, "settings"); s.tap(160, show_row(s, "scrollSet", 28)); s.step(300)
t.check(s.state()["restart"] == 1, "Restart asked from Settings")
s.restart(); s.boot_to_menu(); st = s.state()
t.check(st["clk"] == 1 and 0 <= st["epoch"] - ep < 20, "the time set by hand is kept through a restart by the program", "%s %s %s" % (st["clk"], ep, st["epoch"]))
menu(s, "clock"); s.step(500); s.shot("clock_kept.png"); s.hold(160, 60, 5300); s.step(250); s_scroll[0] = 0; scroll_to(37 * 28 - 210)
# the Wi-Fi setup has the radio to itself; a first look that finds nothing is followed by a slower one
s.set("listSecond", 1); n0 = s.state()["listStarts"]
s.tap(160, clk_row(33)); s.step(1700); st = s.state()
t.check(st["page"] == "wifi" and st["held"] == 1 and st["wf"] == 0 and st["wfTry"] == 1, "nothing found at once: the page looks again, slower", "%s %s %s" % (st["held"], st["wf"], st["wfTry"])); s.shot("wifi_second_look.png")
s.step(3000); st = s.state(); t.check(st["wf"] == 1 and st["wfCount"] == 4 and st["listStarts"] == n0 + 2, "the second look finds the networks", "%s %s" % (st["wf"], st["wfCount"]))
s.set("listSecond", 0); s.tap(290, 12); s.step(300); t.check(s.state()["held"] == 0 and s.state()["page"] == "clockset", "leaving the page gives the radio back")
# no network at all: the page says so and a name can be entered by hand
s.set("listNets", 0); s.tap(160, clk_row(33)); s.step(5000); st = s.state()
t.check(st["wf"] == 1 and st["wfCount"] == 0, "no network found after two looks", "%s %s" % (st["wf"], st["wfCount"])); s.shot("wifi_none.png")
s.tap(100, 42); s.step(300); t.check(s.state()["page"] == "kb", "Other network asks for the name")
s.cmd("kbtype HomeNet"); s.tap(290, 216); s.step(400); t.check(s.state()["page"] == "kb", "then for the password"); s.shot("wifi_password.png")
s.cmd("kbtype secret12"); s.tap(290, 216); s.step(4000); st = s.state()
t.check(st["page"] == "clockset" and st["clk"] == 2, "a network entered by name brings the network time", "%s %s" % (st["page"], st["clk"]))
s.set("listNets", 4); s.set("clkState", 1)
# too little free memory for Wi-Fi: said in plain words, nothing is started
s.set("heap", 40000); s.tap(160, clk_row(33)); s.step(600); st = s.state()
t.check(st["page"] == "wifi" and st["wf"] == 3 and st["wifiUp"] == 0, "memory short: the page says so and Wi-Fi stays off", "%s %s" % (st["wf"], st["wifiUp"])); s.shot("wifi_memory.png")
s.set("heap", 96000); s.tap(290, 12); s.step(300)
# network time: Wi-Fi setup, wrong password, right password
s.tap(160, clk_row(33)); s.step(1600); t.check(s.state()["page"] == "wifi", "Wi-Fi setup opens"); s.shot("wifi_list.png")
s.tap(100, 42); s.step(300); t.check(s.state()["page"] == "kb", "choosing a network asks for the password")
s.cmd("kbtype wrongpass"); s.tap(290, 216); s.step(600); st = s.state(); t.check(st["page"] == "clockset" and st["ntp"] == 1, "joining starts", st["clkMsg"])
s.step(17000); st = s.state(); t.check(st["ntp"] == 0 and st["clk"] == 1 and "did not connect" in st["clkMsg"], "a wrong password ends with a clear message", st["clkMsg"])
s.tap(160, clk_row(33)); s.step(1600); s.tap(100, 42); s.step(300); s.cmd("kbtype secret12"); s.tap(290, 216); s.step(4000); st = s.state()
t.check(st["clk"] == 2 and abs(st["epoch"] - 1798000000) < 30, "the right password brings the network time", "%s %s" % (st["clk"], st["epoch"]))
t.check(st["wifiUp"] == 0, "Wi-Fi is switched off again after the sync (radios are off)")
s.shot("clockset_synced.png")
# time zone changes the shown hour, not the epoch
s.restart(); s.boot_to_menu(); menu(s, "clock"); t.check(s.state()["clk"] == 0, "after a power cycle the time is not set again")
# the page for setting the time opens at the day the clock was last set
s.hold(160, 60, 5300); s.step(250); s_scroll[0] = 0; scroll_to(37 * 28 - 210); s.tap(160, clk_row(32)); s.step(300); st = s.state()
import time as _t
lt = _t.gmtime(1798000000 - 8 * 3600)
t.check(st["page"] == "timeset" and (st["tsY"], st["tsM"], st["tsD"]) == (lt.tm_year, lt.tm_mon, lt.tm_mday) and st["tsH"] == 12, "Set time opens at the day the clock was last set", "%s-%s-%s %s" % (st["tsY"], st["tsM"], st["tsD"], st["tsH"]))
s.tap(290, 12); s.step(300); s.tap(290, 12); s.step(300); menu(s, "clock")
s.set("epoch", 1798000000); s.set("clkState", 2); s.step(1200); s.shot("clock_pacific.png")
t.check(s.state()["pushBad"] == 0, "no pixel outside the screen")
s.close()
sys.exit(t.done())
