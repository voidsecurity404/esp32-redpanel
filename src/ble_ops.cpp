#include "ble_ops.h"
#include "config.h"
#include <NimBLEDevice.h>      // NimBLE-Arduino 2.x (for Arduino-ESP32 core 3.x)
#include <ArduinoJson.h>
#include <vector>

static bool s_inited = false;

// ---- Scan ----
static bool     s_scanOn = false;
static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;
// Plain char buffers, not Arduino String: addDev runs in the NimBLE callback
// task under the portMUX spinlock, where heap allocation is unsafe.
struct BleDev { char name[32]; char mac[18]; int rssi; };
static BleDev s_devs[40];
static int    s_devN = 0;

static void addDev(const char* name, const char* mac, int rssi) {
  portENTER_CRITICAL(&s_mux);
  for (int i = 0; i < s_devN; i++) {
    if (strcmp(s_devs[i].mac, mac) == 0) { s_devs[i].rssi = rssi; portEXIT_CRITICAL(&s_mux); return; }
  }
  if (s_devN < 40) {
    BleDev& e = s_devs[s_devN];
    strncpy(e.name, name, sizeof(e.name) - 1); e.name[sizeof(e.name) - 1] = 0;
    strncpy(e.mac,  mac,  sizeof(e.mac)  - 1); e.mac[sizeof(e.mac)  - 1] = 0;
    e.rssi = rssi;
    s_devN++;
  }
  portEXIT_CRITICAL(&s_mux);
}

class ScanCB : public NimBLEScanCallbacks {
  void onResult(const NimBLEAdvertisedDevice* d) override {
    // c_str() temporaries live until the end of this full expression, i.e.
    // through the addDev() call, which copies them immediately.
    addDev(d->haveName() ? d->getName().c_str() : "",
           d->getAddress().toString().c_str(), d->getRSSI());
  }
  void onScanEnd(const NimBLEScanResults& results, int reason) override {
    s_scanOn = false;
  }
};
static ScanCB s_scanCb;

void bleScanStart(uint32_t secs) {
  if (!s_inited) return;
  portENTER_CRITICAL(&s_mux); s_devN = 0; portEXIT_CRITICAL(&s_mux);
  NimBLEScan* sc = NimBLEDevice::getScan();
  sc->setScanCallbacks(&s_scanCb, false);
  sc->setActiveScan(true);
  sc->setInterval(100);
  sc->setWindow(99);
  s_scanOn = true;
  sc->start((secs ? secs : 10) * 1000, false, true);   // duration in ms, non-blocking
}
void bleScanStop() {
  if (s_inited) NimBLEDevice::getScan()->stop();
  s_scanOn = false;
}
bool bleScanRunning() { return s_scanOn; }

String bleScanJson() {
  // Snapshot under the spinlock (no heap work), then build JSON outside it.
  static BleDev snap[40]; int n;
  portENTER_CRITICAL(&s_mux);
  n = s_devN;
  memcpy(snap, s_devs, sizeof(snap));
  portEXIT_CRITICAL(&s_mux);

  JsonDocument doc;
  doc["running"] = s_scanOn;
  JsonArray arr = doc["devices"].to<JsonArray>();
  for (int i = 0; i < n; i++) {
    JsonObject o = arr.add<JsonObject>();
    o["name"] = snap[i].name[0] ? (const char*)snap[i].name : "(no name)";
    o["mac"]  = (const char*)snap[i].mac;
    o["rssi"] = snap[i].rssi;
  }
  doc["count"] = n;
  String out; serializeJson(doc, out); return out;
}

// ---- Beacon spam ----
// Rapidly re-advertises with rotating random names/data: floods nearby
// scanners with many phantom BLE beacons.
static bool     s_spamOn = false;
static uint32_t s_spamUntil = 0;
static uint32_t s_spamSent = 0;
static uint32_t s_lastAdv = 0;

static void advertiseRandom() {
  NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
  adv->stop();
  char nm[12];
  snprintf(nm, sizeof(nm), "beacon-%04X", (unsigned)(esp_random() & 0xFFFF));
  NimBLEAdvertisementData ad;
  ad.setName(nm);
  std::vector<uint8_t> mfg = {0xFF, 0xFF};               // test manufacturer id
  for (int i = 0; i < 4; i++) mfg.push_back(esp_random() & 0xFF);
  ad.setManufacturerData(mfg);
  adv->setAdvertisementData(ad);
  adv->start();
  s_spamSent++;
}

void bleSpamStart(uint32_t secs) {
  if (!s_inited) return;
  s_spamOn = true;
  s_spamUntil = secs ? millis() + secs * 1000UL : 0;
}
void bleSpamStop() {
  s_spamOn = false;
  if (s_inited) NimBLEDevice::getAdvertising()->stop();
}
bool bleSpamRunning()  { return s_spamOn; }
uint32_t bleSpamSent() { return s_spamSent; }

// ---- lifecycle ----
void bleInit() {
  NimBLEDevice::init("");
  NimBLEDevice::setPower(ESP_PWR_LVL_P9);
  s_inited = true;
}

void bleTick() {
  uint32_t now = millis();
  if (s_spamOn && s_spamUntil && now > s_spamUntil) bleSpamStop();
  if (s_spamOn && now - s_lastAdv > 40) { advertiseRandom(); s_lastAdv = now; }
}
