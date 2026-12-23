// hal.h - everything that touches the board's hardware: display transport, backlight, touch chip, storage,
// saved settings, clock, the geometry task and the two radios. The rest of the sketch calls only the
// functions declared here, so the same code also runs on the PC simulator (hal_sim.h, not part of the sketch).
#pragma once
#include <stdint.h>
#include <stddef.h>
#include "config.h"

struct RfWifiSnap { uint8_t count; uint8_t chan[15]; int32_t rssiSum; int8_t rssiMax; };
struct RfBleSnap  { uint32_t adv; int32_t rssiSum; int8_t rssiMax; uint16_t devEst; uint32_t gapSum; uint32_t gapSq; uint32_t classic; };

#ifdef FF_SIM
#include "hal_sim.h"
#else

#include <Arduino.h>

// Build checks. They turn a wrong Tools menu setting into one clear message.
#if defined(ARDUINO_ARCH_ESP32) && !defined(CONFIG_IDF_TARGET_ESP32)
#error "FRACTAL//FIELD is built for ESP32-WROOM display boards. Select Tools > Board > ESP32 Dev Module."
#endif
#if !defined(ESP_ARDUINO_VERSION_MAJOR) || (ESP_ARDUINO_VERSION_MAJOR < 3)
#error "FRACTAL//FIELD needs the esp32 Arduino core version 3.x or newer (Boards Manager: esp32 by Espressif Systems)."
#endif

#include <SPI.h>
#include <FS.h>
#include <LittleFS.h>
#include <SD.h>
#include <Preferences.h>
#include <TFT_eSPI.h>             // display settings: tft_setup.h in this folder
#include <esp_random.h>
#include <esp_heap_caps.h>
#include <esp_system.h>
#include <esp_attr.h>
#include <nvs.h>
#include <time.h>
#include <sys/time.h>
#if FF_RF
#include <WiFi.h>
#include <esp_sntp.h>
#include <esp_wifi.h>
#if FF_BLE
#include <esp32-hal-bt.h>
#include <esp_bt.h>
#endif
#endif

#if !defined(USE_HSPI_PORT) || (TFT_MOSI != 13) || (TFT_SCLK != 14) || (TFT_CS != 15) || (TFT_DC != 2)
#error "The display settings of this sketch are not active. Keep tft_setup.h in the sketch folder next to FractalField.ino."
#endif
#if FF_TOUCH_ON_TFT_BUS && !defined(TOUCH_CS)
#error "board.h asks for the touch chip on the display bus, but tft_setup.h did not pass that to TFT_eSPI. Keep board.h and tft_setup.h together in the sketch folder."
#endif

#define LOGF(...) Serial.printf(__VA_ARGS__)
#define FF_PREF_NS "fractalfld"

static TFT_eSPI tft;
static Preferences halPrefs;
static bool halFlipped = false;

// ------------------------------------------------------------------ display
static void halPush(int x, int y, int w, int h, const uint16_t* px) {
  tft.startWrite();
  tft.setAddrWindow(x, y, w, h);
  tft.pushPixels(px, (uint32_t)w * (uint32_t)h);     // byte order is swapped by the library (setSwapBytes)
  tft.endWrite();
}
static void halBacklight(int pct) {
  if (pct < 0) pct = 0;
  if (pct > 100) pct = 100;
  ledcWrite(PIN_TFT_BL, (uint32_t)(pct * 255 / 100));
}
// "Invert colours" in Settings is counted from the panel's normal state. An IPS ST7789 panel shows true
// colours only with its inversion ON, so on such a panel "not inverted" has to send the ON command.
// (Until r4 this always sent OFF for "not inverted", which gave a negative picture on board 1.)
#define FF_PANEL_INV_NORMAL (FF_PANEL_ST7789 && !FF_PANEL_INV_OFF)
static void halInvert(bool on) { tft.invertDisplay(on != (FF_PANEL_INV_NORMAL != 0)); }
static void halFlip(bool on) { halFlipped = on; tft.setRotation(on ? 3 : 1); }

// ------------------------------------------------------------------ touch chip (XPT2046)
static inline uint16_t tpBest2(uint16_t a, uint16_t b, uint16_t c) {   // average of the two closest readings
  int dab = abs((int)a - (int)b), dac = abs((int)a - (int)c), dbc = abs((int)b - (int)c);
  if (dab <= dac && dab <= dbc) return (uint16_t)((a + b) >> 1);
  if (dac <= dab && dac <= dbc) return (uint16_t)((a + c) >> 1);
  return (uint16_t)((b + c) >> 1);
}
#if FF_TOUCH_ON_TFT_BUS
// The touch chip is wired to the display's SPI bus. The TFT_eSPI library reads it: for each reading it
// takes the bus at the slow touch clock, selects the touch chip and gives the bus back, so display
// transfers are not disturbed. Called from the main loop only, never during a display transfer.
// The pressure value is the same one the bit-banged reader below works out (Z1 + 4095 - Z2).
// Raw reading. False when the panel is not pressed. rx, ry are the two ADC channels (0..4095).
static bool halTouchRaw(uint16_t& rx, uint16_t& ry, uint16_t& rz) {
  int z = (int)tft.getTouchRawZ();
  if (z < TOUCH_Z_MIN) return false;
  uint16_t x[3], y[3];
  for (int i = 0; i < 3; i++) tft.getTouchRaw(&x[i], &y[i]);
  rx = tpBest2(x[0], x[1], x[2]);
  ry = tpBest2(y[0], y[1], y[2]);
  rz = (uint16_t)(z > 4095 ? 4095 : z);
  return true;
}
#else
// Bit-banged on the touch chip's own pins.
static uint16_t tpXfer(uint8_t cmd) {
  for (int i = 7; i >= 0; i--) {
    digitalWrite(PIN_T_MOSI, (cmd >> i) & 1);
    digitalWrite(PIN_T_CLK, HIGH); delayMicroseconds(1);
    digitalWrite(PIN_T_CLK, LOW);  delayMicroseconds(1);
  }
  digitalWrite(PIN_T_MOSI, LOW);
  uint16_t v = 0;
  for (int i = 0; i < 16; i++) {
    digitalWrite(PIN_T_CLK, HIGH); delayMicroseconds(1);
    v = (uint16_t)((v << 1) | (digitalRead(PIN_T_MISO) ? 1 : 0));
    digitalWrite(PIN_T_CLK, LOW);  delayMicroseconds(1);
  }
  return (uint16_t)(v >> 3);        // 1 busy bit, 12 data bits, 3 trailing bits
}
// Raw reading. False when the panel is not pressed. rx, ry are the two ADC channels (0..4095).
static bool halTouchRaw(uint16_t& rx, uint16_t& ry, uint16_t& rz) {
  digitalWrite(PIN_T_CS, LOW);
  int z1 = tpXfer(0xB1);
  int z2 = tpXfer(0xC1);
  int z = z1 + 4095 - z2;
  bool hit = z >= TOUCH_Z_MIN;
  if (hit) {
    uint16_t x[3], y[3];
    tpXfer(0x91);                    // first reading after the pressure channels is noisy
    for (int i = 0; i < 3; i++) { x[i] = tpXfer(0x91); y[i] = tpXfer(0xD1); }
    rx = tpBest2(x[0], x[1], x[2]);
    ry = tpBest2(y[0], y[1], y[2]);
    rz = (uint16_t)(z > 4095 ? 4095 : z);
  }
  tpXfer(0xD0);                      // power down between readings
  digitalWrite(PIN_T_CS, HIGH);
  return hit;
}
#endif
static bool halBootHeld() { return digitalRead(PIN_BOOT) == LOW; }

// ------------------------------------------------------------------ system
static uint32_t halRand() { return esp_random(); }
static uint32_t halEntropy() { return esp_random(); }      // differs at every power-up
static uint32_t halFreeHeap() { return (uint32_t)heap_caps_get_free_size(MALLOC_CAP_8BIT | MALLOC_CAP_INTERNAL); }
static void halRestart() { delay(50); ESP.restart(); }
static void halFrameEnd() {}
static inline void halIdle(uint32_t ms) { delay(ms); }

// The geometry task runs on core 0 with a low priority; the main loop (touch, colour animation,
// display) stays on core 1. The task gives up the processor regularly so the system watchdog is fed.
static TaskHandle_t halWorkerHandle = nullptr;
static uint32_t halWorkerLastYield = 0;
static void halWorkerStart(void (*fn)(void*)) {
  xTaskCreatePinnedToCore(fn, "ffgeom", WORKER_STACK, nullptr, 1, &halWorkerHandle, 0);
}
static portMUX_TYPE halMux = portMUX_INITIALIZER_UNLOCKED;
static inline void halLock() { portENTER_CRITICAL(&halMux); }
static inline void halUnlock() { portEXIT_CRITICAL(&halMux); }
static void halWorkerWake() { if (halWorkerHandle) xTaskNotifyGive(halWorkerHandle); }
static void halWorkerWait(uint32_t ms) { ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(ms)); halWorkerLastYield = millis(); }
static inline void halWorkerBreath() {
  uint32_t now = millis();
  if ((uint32_t)(now - halWorkerLastYield) >= 14) { vTaskDelay(1); halWorkerLastYield = millis(); }
}

// ------------------------------------------------------------------ saved settings (NVS)
static bool halPrefGet(const char* key, void* buf, size_t len) {
  if (halPrefs.getBytesLength(key) != len) return false;
  return halPrefs.getBytes(key, buf, len) == len;
}
// a stored block that may be shorter than the buffer (settings of an earlier version); returns its length, 0 = none
static size_t halPrefGetUpTo(const char* key, void* buf, size_t cap) {
  const size_t n = halPrefs.getBytesLength(key);
  if (!n || n > cap) return 0;
  return halPrefs.getBytes(key, buf, n) == n ? n : 0;
}
static bool halPrefPut(const char* key, const void* buf, size_t len) { return halPrefs.putBytes(key, buf, len) == len; }
static void halPrefPutU8(const char* key, uint8_t v) { halPrefs.putUChar(key, v); }

// ------------------------------------------------------------------ storage: volume 0 = internal flash, 1 = microSD
static bool halVolOk[2] = { false, false };
#if FF_SD
static SPIClass halSdSpi(VSPI);
#endif
static fs::FS& halFs(int v) {
#if FF_SD
  if (v == 1) return SD;
#endif
  (void)v;
  return LittleFS;
}
static bool stMountSd() {
#if FF_SD
  if (halVolOk[1]) { SD.end(); halVolOk[1] = false; }
  halSdSpi.begin(PIN_SD_SCK, PIN_SD_MISO, PIN_SD_MOSI, PIN_SD_CS);
  halVolOk[1] = SD.begin(PIN_SD_CS, halSdSpi, 20000000) && SD.cardType() != CARD_NONE;
  if (halVolOk[1]) { if (!SD.exists(FF_DIR)) SD.mkdir(FF_DIR); if (!SD.exists(FF_IMG_DIR)) SD.mkdir(FF_IMG_DIR); }
  return halVolOk[1];
#else
  return false;
#endif
}
static void stBegin() {
  halVolOk[0] = LittleFS.begin(true);
  if (halVolOk[0]) { if (!LittleFS.exists(FF_DIR)) LittleFS.mkdir(FF_DIR); if (!LittleFS.exists(FF_IMG_DIR)) LittleFS.mkdir(FF_IMG_DIR); }
  stMountSd();
}
static bool stOk(int v) { return v >= 0 && v < 2 && halVolOk[v]; }
static uint64_t stTotal(int v) {
  if (!stOk(v)) return 0;
#if FF_SD
  if (v == 1) return SD.totalBytes();
#endif
  return LittleFS.totalBytes();
}
static uint64_t stUsed(int v) {
  if (!stOk(v)) return 0;
#if FF_SD
  if (v == 1) return SD.usedBytes();
#endif
  return LittleFS.usedBytes();
}
static bool stExists(int v, const char* path) { return stOk(v) && halFs(v).exists(path); }
static bool stRemove(int v, const char* path) { return stOk(v) && halFs(v).remove(path); }
static bool stRename(int v, const char* from, const char* to) { return stOk(v) && halFs(v).rename(from, to); }
static bool stRead(int v, const char* path, uint8_t* buf, size_t cap, size_t& len) {
  len = 0;
  if (!stOk(v)) return false;
  File f = halFs(v).open(path, "r");
  if (!f) return false;
  if (f.isDirectory()) { f.close(); return false; }
  size_t n = f.size();
  if (n > cap) { f.close(); return false; }
  len = f.read(buf, n);
  f.close();
  return len == n;
}
// reads at most cap bytes from the start of a file (headers for the Gallery list)
static bool stReadHead(int v, const char* path, uint8_t* buf, size_t cap, size_t& len) {
  len = 0;
  if (!stOk(v)) return false;
  File f = halFs(v).open(path, "r");
  if (!f) return false;
  if (f.isDirectory()) { f.close(); return false; }
  len = f.read(buf, cap);
  f.close();
  return len > 0;
}
static bool stWrite(int v, const char* path, const uint8_t* buf, size_t len) {
  if (!stOk(v)) return false;
  File f = halFs(v).open(path, "w");
  if (!f) return false;
  size_t n = f.write(buf, len);
  f.close();
  return n == len;
}
// streamed writing (PNG export)
static File halStream;
static bool stStreamOpen(int v, const char* path) {
  if (!stOk(v)) return false;
  halStream = halFs(v).open(path, "w");
  return (bool)halStream;
}
static bool stStreamWrite(const uint8_t* buf, size_t len) { return halStream && halStream.write(buf, len) == len; }
static void stStreamClose() { if (halStream) halStream.close(); }
typedef void (*StListFn)(const char* name, uint32_t size, void* user);
static int stList(int v, const char* dir, StListFn fn, void* user) {
  if (!stOk(v)) return 0;
  File d = halFs(v).open(dir);
  if (!d) return 0;
  if (!d.isDirectory()) { d.close(); return 0; }
  int n = 0;
  for (File f = d.openNextFile(); f; f = d.openNextFile()) {
    if (!f.isDirectory()) { fn(f.name(), (uint32_t)f.size(), user); n++; }
    f.close();
  }
  d.close();
  return n;
}

// ------------------------------------------------------------------ clock
static uint32_t halEpoch() { return (uint32_t)time(nullptr); }
static void halSetEpoch(uint32_t t) { struct timeval tv = { (time_t)t, 0 }; settimeofday(&tv, nullptr); }
static void halSetTz(const char* tz) { setenv("TZ", tz, 1); tzset(); }
static void halLocal(uint32_t t, struct tm& out) { time_t tt = (time_t)t; localtime_r(&tt, &out); }
static uint32_t halMkTime(struct tm& v) { v.tm_isdst = -1; return (uint32_t)mktime(&v); }
// The clock through a restart. The board has no battery clock: the time is lost when the power goes or the reset
// key is pressed (an upload ends with such a reset). A restart made by the program itself (Restart in Settings and
// RF Studio, or a fault) keeps the memory of the low-power domain, so the time and how it was set are noted there
// once a second and taken back after such a restart.
#define HAL_KEEP_MAGIC 0xFC10C000u
static RTC_NOINIT_ATTR uint32_t halKeepTag;
static RTC_NOINIT_ATTR uint32_t halKeepEpoch;
static void halClockNote(uint8_t state) { halKeepEpoch = (uint32_t)time(nullptr); halKeepTag = HAL_KEEP_MAGIC | (uint32_t)state; }
// 0 = nothing kept, else the state noted before the restart. Puts the system time back if it started again.
static uint8_t halClockKept() {
  const esp_reset_reason_t why = esp_reset_reason();
  const bool soft = why == ESP_RST_SW || why == ESP_RST_PANIC || why == ESP_RST_INT_WDT || why == ESP_RST_TASK_WDT || why == ESP_RST_WDT || why == ESP_RST_BROWNOUT;
  const uint32_t tag = halKeepTag, was = halKeepEpoch;
  halKeepTag = 0;
  if (!soft || (tag & 0xFFFFFF00u) != HAL_KEEP_MAGIC || !(tag & 0xFFu) || was < 1735689600u) return 0;     // 1735689600 = 1 Jan 2025
  if ((uint32_t)time(nullptr) < was) halSetEpoch(was + 2u);        // the system clock began again: a restart takes about two seconds
  return (uint8_t)(tag & 0xFFu);
}

// ------------------------------------------------------------------ radios
#if FF_RF
static bool halWifiUp = false;
static bool halWifiOn() {
  if (halWifiUp) return true;
  halWifiUp = WiFi.mode(WIFI_STA);
  if (halWifiUp) WiFi.setSleep(true);
  return halWifiUp;
}
static void halWifiOff() {
  if (!halWifiUp) return;
  WiFi.disconnect(true, false);
  WiFi.mode(WIFI_OFF);
  halWifiUp = false;
}
// RF Studio: passive scan. Only the channel and the signal strength of each beacon are read.
static bool rfWifiScanStart() {
  if (!halWifiOn()) return false;
  WiFi.scanDelete();
  return WiFi.scanNetworks(true, true, true, 110) != WIFI_SCAN_FAILED;
}
static int rfWifiScanPoll(RfWifiSnap& s) {        // -1 still running, -2 failed, 0 done
  int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_RUNNING) return -1;
  if (n < 0) return -2;
  memset(&s, 0, sizeof(s));
  s.rssiMax = -127;
  for (int i = 0; i < n && i < 250; i++) {
    int ch = WiFi.channel(i), r = WiFi.RSSI(i);
    if (ch >= 1 && ch <= 14) s.chan[ch]++;
    s.rssiSum += r;
    if (r > s.rssiMax) s.rssiMax = (int8_t)r;
    s.count++;
  }
  WiFi.scanDelete();
  return 0;
}
// Wi-Fi setup page of the clock: here the network names are needed so the user can pick their own.
// passive = the slower second look: the board only listens, 320 ms on every channel.
// A sweep of RF Studio may still be under way when the page opens. The driver runs one scan at a time, so the list
// scan starts when that sweep has ended (until r4 the two could take each other's result).
static bool wifiListForeign = false, wifiListPassive = false;
static bool wifiListScan() { WiFi.scanDelete(); return WiFi.scanNetworks(true, false, wifiListPassive, wifiListPassive ? 320 : 220) != WIFI_SCAN_FAILED; }
static bool wifiListStart(bool passive) {
  if (!halWifiOn()) return false;
  wifiListPassive = passive;
  wifiListForeign = WiFi.scanComplete() == WIFI_SCAN_RUNNING;
  return wifiListForeign ? true : wifiListScan();
}
static int wifiListPoll() {                         // -1 still looking, -2 failed, else the number of entries
  int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_RUNNING) return -1;
  if (wifiListForeign) { wifiListForeign = false; return wifiListScan() ? -1 : -2; }
  return n < 0 ? -2 : n;
}
static void wifiListItem(int i, char* ssid, int cap, int& rssi) { strlcpy(ssid, WiFi.SSID(i).c_str(), cap); rssi = WiFi.RSSI(i); }
static void wifiListEnd() { WiFi.scanDelete(); }

// network time
static volatile bool halNtpGot = false;
static void halNtpCb(struct timeval*) { halNtpGot = true; }
static void ntpConnect(const char* ssid, const char* pass) {
  halWifiOn();
  halNtpGot = false;
  if (WiFi.scanComplete() == WIFI_SCAN_RUNNING) { esp_wifi_scan_stop(); delay(30); }     // a sweep under way would block the join
  WiFi.scanDelete();
  WiFi.begin(ssid, pass);
}
static bool ntpLinked() { return WiFi.status() == WL_CONNECTED; }
static void ntpRequest(const char* tz) {
  halNtpGot = false;
  sntp_set_time_sync_notification_cb(halNtpCb);
  configTzTime(tz, "pool.ntp.org", "time.nist.gov", "time.google.com");
}
static bool ntpDone() { return halNtpGot; }
static void ntpDisconnect(bool keepWifi) {
  WiFi.disconnect(false, false);
  if (!keepWifi) halWifiOff();
}

// Bluetooth LE: the controller is driven with raw HCI commands. No host stack is loaded, which keeps
// about 90 KB of memory free for the artwork. Advertisements are only counted: no address, name or
// payload is stored. A 256 bit hash map that is cleared at every harvest gives the device estimate.
#if FF_BLE
static volatile uint32_t bleAdv = 0, bleGapSum = 0, bleGapSq = 0, bleClassic = 0;
static volatile int32_t  bleRssiSum = 0;
static volatile int8_t   bleRssiMax = -127;
static volatile uint32_t bleLastUs = 0;
static uint8_t           bleSeen[32];
static portMUX_TYPE      bleMux = portMUX_INITIALIZER_UNLOCKED;
static bool              bleUp = false, bleScanning = false;

static void bleSendAvail() {}
static int bleRecv(uint8_t* d, uint16_t len) {
  if (len < 4 || d[0] != 0x04) return 0;                         // HCI event packets only
  if (d[1] == 0x3E && len >= 14 && d[3] == 0x02) {               // LE Meta, Advertising Report
    int n = d[4], p = 5;
    for (int k = 0; k < n; k++) {
      if (p + 9 > len) break;
      const uint8_t* addr = d + p + 2;
      int dl = d[p + 8];
      if (p + 9 + dl + 1 > len) break;
      int8_t rssi = (int8_t)d[p + 9 + dl];
      uint32_t h = 2166136261u;
      for (int i = 0; i < 6; i++) { h ^= addr[i]; h *= 16777619u; }
      h ^= h >> 13;
      uint32_t now = (uint32_t)micros();
      portENTER_CRITICAL(&bleMux);
      bleAdv = bleAdv + 1;
      bleRssiSum = bleRssiSum + rssi;
      if (rssi > bleRssiMax) bleRssiMax = rssi;
      bleSeen[(h >> 3) & 31] |= (uint8_t)(1u << (h & 7));
      if (bleLastUs) { uint32_t g = (now - bleLastUs) / 1000u; if (g > 2000) g = 2000; bleGapSum = bleGapSum + g; bleGapSq = bleGapSq + g * g; }
      bleLastUs = now;
      portEXIT_CRITICAL(&bleMux);
      p += 9 + dl + 1;
    }
  }
#if FF_CLASSIC_BT
  else if (d[1] == 0x22 || d[1] == 0x02 || d[1] == 0x2F) {       // Classic inquiry results
    portENTER_CRITICAL(&bleMux);
    bleClassic = bleClassic + ((d[1] == 0x2F) ? 1u : (uint32_t)d[3]);
    portEXIT_CRITICAL(&bleMux);
  }
#endif
  return 0;
}
static const esp_vhci_host_callback_t bleVhci = { bleSendAvail, bleRecv };
static bool bleCmd(const uint8_t* pkt, uint16_t len) {
  for (int i = 0; i < 40 && !esp_vhci_host_check_send_available(); i++) delay(5);
  if (!esp_vhci_host_check_send_available()) return false;
  static uint8_t tmp[16];
  if (len > sizeof(tmp)) return false;
  memcpy(tmp, pkt, len);
  esp_vhci_host_send_packet(tmp, len);
  delay(15);
  return true;
}
static bool rfBleBegin() {
  if (bleUp) return true;
  if (!btStartMode(FF_CLASSIC_BT ? BT_MODE_BTDM : BT_MODE_BLE)) return false;
  if (esp_vhci_host_register_callback(&bleVhci) != ESP_OK) return false;
  static const uint8_t reset[] = { 0x01, 0x03, 0x0C, 0x00 };
  static const uint8_t mask[]  = { 0x01, 0x01, 0x0C, 0x08, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x20 };
  static const uint8_t lemask[] = { 0x01, 0x01, 0x20, 0x08, 0x1F, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 };
  static const uint8_t par[]   = { 0x01, 0x0B, 0x20, 0x07, 0x00, 0x50, 0x00, 0x30, 0x00, 0x00, 0x00 };   // passive, 50 ms interval, 30 ms window
  bool ok = bleCmd(reset, sizeof(reset));
  delay(60);
  ok = ok && bleCmd(mask, sizeof(mask)) && bleCmd(lemask, sizeof(lemask)) && bleCmd(par, sizeof(par));
#if FF_CLASSIC_BT
  static const uint8_t inqMode[] = { 0x01, 0x45, 0x0C, 0x01, 0x01 };
  ok = ok && bleCmd(inqMode, sizeof(inqMode));
#endif
  bleUp = ok;
  return ok;
}
static bool rfBleScan(bool on) {
  if (!bleUp && !(on && rfBleBegin())) return false;
  if (on == bleScanning) return true;
  static const uint8_t en[]  = { 0x01, 0x0C, 0x20, 0x02, 0x01, 0x00 };
  static const uint8_t dis[] = { 0x01, 0x0C, 0x20, 0x02, 0x00, 0x00 };
  if (!bleCmd(on ? en : dis, 6)) return false;
  bleScanning = on;
  return true;
}
static void rfClassicInquiry() {
#if FF_CLASSIC_BT
  static const uint8_t inq[] = { 0x01, 0x01, 0x04, 0x05, 0x33, 0x8B, 0x9E, 0x03, 0x00 };   // general inquiry, 3.84 s
  if (bleUp) bleCmd(inq, sizeof(inq));
#endif
}
static void rfBleHarvest(RfBleSnap& s) {
  uint8_t seen[32];
  portENTER_CRITICAL(&bleMux);
  s.adv = bleAdv; s.rssiSum = bleRssiSum; s.rssiMax = bleRssiMax; s.gapSum = bleGapSum; s.gapSq = bleGapSq; s.classic = bleClassic;
  memcpy(seen, bleSeen, 32);
  bleAdv = 0; bleRssiSum = 0; bleRssiMax = -127; bleGapSum = 0; bleGapSq = 0; bleClassic = 0;
  memset(bleSeen, 0, 32);
  portEXIT_CRITICAL(&bleMux);
  int bits = 0;
  for (int i = 0; i < 32; i++) bits += __builtin_popcount(seen[i]);
  // linear counting: corrects for two devices landing on the same bit
  s.devEst = bits >= 255 ? 999 : (uint16_t)(-256.0f * logf(1.0f - (float)bits / 256.0f) + 0.5f);
}
#else
static bool bleScanning = false, bleUp = false;
[[maybe_unused]] static bool rfBleBegin() { return false; }
static bool rfBleScan(bool) { return false; }
static void rfClassicInquiry() {}
static void rfBleHarvest(RfBleSnap& s) { memset(&s, 0, sizeof(s)); }
#endif   // FF_BLE
#endif   // FF_RF

// Bluetooth memory is handed back to the system at power-up unless Bluetooth scanning was switched on
// in RF Studio (stored as "btkeep"). The esp32 core asks these two functions before setup() runs.
static bool halBtKept = false;
extern "C" bool bleInUse(void) {
#if FF_RF && FF_BLE
  nvs_handle_t h;
  uint8_t v = 0;
  if (nvs_open(FF_PREF_NS, NVS_READONLY, &h) == ESP_OK) { nvs_get_u8(h, "btkeep", &v); nvs_close(h); }
  halBtKept = v != 0;
  return halBtKept;
#else
  return false;
#endif
}
extern "C" bool btClassicInUse(void) { return FF_RF && FF_BLE && FF_CLASSIC_BT && bleInUse(); }

// ------------------------------------------------------------------ start-up
static void halBegin() {
  Serial.begin(115200);
  pinMode(PIN_LED_R, OUTPUT); digitalWrite(PIN_LED_R, HIGH);
  pinMode(PIN_LED_G, OUTPUT); digitalWrite(PIN_LED_G, HIGH);
  pinMode(PIN_LED_B, OUTPUT); digitalWrite(PIN_LED_B, HIGH);
  pinMode(PIN_BOOT, INPUT_PULLUP);
#if PIN_AMP_EN >= 0
  pinMode(PIN_AMP_EN, OUTPUT); digitalWrite(PIN_AMP_EN, HIGH);      // audio amplifier off (enable is active LOW)
#endif
  pinMode(PIN_T_CS, OUTPUT);   digitalWrite(PIN_T_CS, HIGH);        // touch chip off the bus before the display starts
#if !FF_TOUCH_ON_TFT_BUS
  pinMode(PIN_T_CLK, OUTPUT);  digitalWrite(PIN_T_CLK, LOW);
  pinMode(PIN_T_MOSI, OUTPUT); digitalWrite(PIN_T_MOSI, LOW);
  pinMode(PIN_T_MISO, INPUT);
#endif
  halPrefs.begin(FF_PREF_NS, false);
  tft.init();
  tft.setRotation(1);
  tft.setSwapBytes(true);
  tft.fillScreen(0);
  ledcAttach(PIN_TFT_BL, 5000, 8);
  halBacklight(80);
}

#endif   // FF_SIM
