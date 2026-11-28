#pragma once
#include "sim_core.h"

struct NimBLEUUID {
  uint16_t v = 0;
  NimBLEUUID() {}
  explicit NimBLEUUID(uint16_t x) : v(x) {}
  bool operator==(const NimBLEUUID &o) const { return v == o.v; }
};

struct NimBLEAddress {
  uint8_t a[6];                          // как у NimBLE: младший байт первым
  const uint8_t *getVal() const { return a; }
};

struct NimBLEAdvertisedDevice {
  NimBLEAddress addr;
  std::string name, manuf;
  std::vector<uint16_t> svcData, svc;
  int rssi;
  const NimBLEAddress &getAddress() const { return addr; }
  bool haveName() const { return !name.empty(); }
  std::string getName() const { return name; }
  bool haveManufacturerData() const { return !manuf.empty(); }
  std::string getManufacturerData() const { return manuf; }
  int8_t getRSSI() const { return (int8_t)rssi; }
  uint8_t getServiceDataCount() const { return (uint8_t)svcData.size(); }
  NimBLEUUID getServiceDataUUID(uint8_t i) const { return NimBLEUUID(svcData[i]); }
  uint8_t getServiceUUIDCount() const { return (uint8_t)svc.size(); }
  NimBLEUUID getServiceUUID(uint8_t i) const { return NimBLEUUID(svc[i]); }
};

struct NimBLEScanResults {};

class NimBLEScanCallbacks {
public:
  virtual ~NimBLEScanCallbacks() {}
  virtual void onResult(const NimBLEAdvertisedDevice *) {}
  virtual void onScanEnd(const NimBLEScanResults &, int) {}
};

void simBleDeliver(NimBLEScanCallbacks *cb, bool active);

class NimBLEScan {
public:
  NimBLEScanCallbacks *cb = nullptr;
  bool running = false, active = false;
  uint32_t endAt = 0, nextAdv = 0;
  void setScanCallbacks(NimBLEScanCallbacks *c, bool) { cb = c; }
  void setInterval(int) {}
  void setWindow(int) {}
  void setMaxResults(int) {}
  void setActiveScan(bool a) { active = a; }
  bool start(uint32_t ms, bool, bool) { running = true; endAt = millis() + ms; return true; }
  bool isScanning() { return running; }
  bool stop() { running = false; return true; }
  void tick() {
    if (!running) return;
    if (millis() >= nextAdv) { simBleDeliver(cb, active); nextAdv = millis() + 300; }
    if (millis() >= endAt) { running = false; if (cb) cb->onScanEnd(NimBLEScanResults(), 0); }
  }
};

struct NimBLEDevice {
  static NimBLEScan *getScan() { static NimBLEScan s; return &s; }
  static void init(const char *) {}
};
