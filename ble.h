#include <TFT_eSPI.h>

// BLE через NimBLE: кто рядом, чьё, трекеры, которые ездят с тобой, и всплески спама.
#pragma once

struct BleDev {
  uint8_t addr[6];
  char name[20];
  int8_t rssi;
  uint16_t company;
  uint8_t appleType;
  uint8_t kind;
  uint8_t flags;
  uint16_t hits;
  uint32_t first, last;
};
enum { BF_LOGGED = 1, BF_TRACK_ALERT = 2 };

const int MAX_BLE = 48;
BleDev bles[MAX_BLE];
int bleN = 0;
uint32_t bleEverSeen = 0;
BBLock bleLock;
volatile bool bleDone = true;
bool bleByAge = false;
int bleCursor = -1;
bool bleActiveScan = false;

// всплеск «новых» устройств: так выглядит спам всплывающими окнами (много случайных адресов подряд)
uint16_t bleNewSec[10];
int bleNewHead = 0;
uint32_t bleNewAt = 0, bleSpamAlertAt = 0;
float bleNewRate = 0;
volatile uint16_t bleNewNow = 0;

int bleActiveCount() {
  int n = 0;
  bleLock.lock();
  uint32_t now = millis();
  for (int i = 0; i < bleN; i++) if (now - bles[i].last < 30000) n++;
  bleLock.unlock();
  return n;
}

uint8_t bleKind(uint16_t comp, uint8_t at, bool tile, bool smarttag, bool fastpair, bool beacon) {
  if (smarttag) return BK_SMARTTAG;
  if (tile) return BK_TILE;
  if (comp == 0x004C) {
    if (at == 0x12) return BK_FINDMY;   // сеть Локатора: AirTag, потерянные устройства Apple
    if (at == 0x07) return BK_AUDIO;
    if (at == 0x10 || at == 0x0C || at == 0x0F) return BK_PHONE;
    if (at == 0x02) return BK_BEACON;   // iBeacon
  }
  if (fastpair) return BK_FASTPAIR;
  if (beacon) return BK_BEACON;
  return BK_NONE;
}

void bleRecord(const uint8_t *a, const char *nm, int8_t rssi, uint16_t comp, uint8_t at, uint8_t kind) {
  uint32_t now = millis();
  bleLock.lock();
  int slot = -1;
  for (int i = 0; i < bleN; i++)
    if (memcmp(bles[i].addr, a, 6) == 0) { slot = i; break; }
  if (slot < 0) {
    if (bleN < MAX_BLE) slot = bleN++;
    else {
      slot = 0;
      for (int i = 1; i < bleN; i++) if (bles[i].last < bles[slot].last) slot = i;
    }
    BleDev &n = bles[slot];
    memset(&n, 0, sizeof(n));
    memcpy(n.addr, a, 6);
    n.company = 0xFFFF;
    n.first = now;
    n.rssi = rssi;
    bleEverSeen++;
    bleNewNow++;
  }
  BleDev &b = bles[slot];
  b.rssi = (b.rssi * 3 + rssi) / 4;
  if (nm && nm[0]) { strncpy(b.name, nm, sizeof(b.name) - 1); b.name[sizeof(b.name) - 1] = 0; }
  if (comp != 0xFFFF) { b.company = comp; b.appleType = at; }
  if (kind) b.kind = kind;
  b.last = now;
  if (b.hits < 65535) b.hits++;
  bleLock.unlock();
}

#if HAS_BLE
class BleCb : public NimBLEScanCallbacks {
  void onResult(const NimBLEAdvertisedDevice *d) override {
    uint8_t a[6];
    const uint8_t *v = d->getAddress().getVal();      // у NimBLE байты задом наперёд
    for (int i = 0; i < 6; i++) a[i] = v[5 - i];
    char nm[20] = {0};
    if (d->haveName()) {
      std::string s = d->getName();
      strncpy(nm, s.c_str(), sizeof(nm) - 1);
    }
    uint16_t comp = 0xFFFF;
    uint8_t at = 0;
    if (d->haveManufacturerData()) {
      std::string m = d->getManufacturerData();
      if (m.size() >= 2) comp = (uint8_t)m[0] | ((uint8_t)m[1] << 8);
      if (m.size() >= 3) at = (uint8_t)m[2];
    }
    bool tile = false, tag = false, fp = false, beacon = false;
    for (int i = 0; i < d->getServiceDataCount(); i++) {
      NimBLEUUID u = d->getServiceDataUUID(i);
      if (u == NimBLEUUID((uint16_t)0xFD5A)) tag = true;
      else if (u == NimBLEUUID((uint16_t)0xFEED) || u == NimBLEUUID((uint16_t)0xFEEC)) tile = true;
      else if (u == NimBLEUUID((uint16_t)0xFE2C)) fp = true;
      else if (u == NimBLEUUID((uint16_t)0xFEAA)) beacon = true;   // Eddystone
    }
    for (int i = 0; i < d->getServiceUUIDCount(); i++) {
      NimBLEUUID u = d->getServiceUUID(i);
      if (u == NimBLEUUID((uint16_t)0xFEED) || u == NimBLEUUID((uint16_t)0xFEEC)) tile = true;
    }
    bleRecord(a, nm, d->getRSSI(), comp, at, bleKind(comp, at, tile, tag, fp, beacon));
  }
  void onScanEnd(const NimBLEScanResults &, int) override { bleDone = true; }
};
BleCb bleCb;
NimBLEScan *bleScan = nullptr;

void bleInit() {
  NimBLEDevice::init("");
  bleScan = NimBLEDevice::getScan();
  bleScan->setScanCallbacks(&bleCb, true);
  bleScan->setInterval(100);
  bleScan->setWindow(50);
  bleScan->setMaxResults(0);             // результаты не копим, всё в своей таблице
}

void blePause() {
  if (bleScan && bleScan->isScanning()) bleScan->stop();
  bleDone = true;
}

void serviceBleScan() {
  if (!bleScan || !bleDone || wifiScanning) return;
  bleDone = false;
  // активный скан только на своём экране: запросы видны в спектре на 2402/2426/2480
  bleActiveScan = page == P_BLE;
  bleScan->setActiveScan(bleActiveScan);
  if (!bleScan->start(3000, false, true)) bleDone = true;
}
#else
void bleInit() {}
void blePause() {}
void serviceBleScan() {}
#endif

void logBle(const BleDev &d) {
  char d1[200], nm[44], mac[18];
  jsonStr(nm, sizeof(nm), d.name);
  macStr(mac, d.addr);
  snprintf(d1, sizeof(d1), "\"addr\":\"%s\",\"name\":%s,\"vendor\":\"%s\",\"kind\":\"%s\",\"rssi\":%d",
           mac, nm, vendorName(d.company, d.appleType), BK_NAMES[d.kind], d.rssi);
  char t[48];
  const char *v = vendorName(d.company, d.appleType);
  snprintf(t, sizeof(t), "%.18s %s %ddBm", d.name[0] ? d.name : (v[0] ? v : mac), BK_NAMES[d.kind], d.rssi);
  logEvent(LT_BLE, d1, t);
}

// раз в секунду: журнал, трекеры, спам
void analyzeBle() {
  uint32_t now = millis();
  if (now - bleNewAt >= 1000) {
    bleNewAt = now;
    bleNewHead = (bleNewHead + 1) % 10;
    bleNewSec[bleNewHead] = bleNewNow;
    bleNewNow = 0;
    uint32_t s = 0;
    for (int i = 0; i < 10; i++) s += bleNewSec[i];
    bleNewRate = s / 10.0f;
    if (bleNewRate > 6 && now > 20000 && now - bleSpamAlertAt > 60000) {
      bleSpamAlertAt = now;
      char t[40];
      snprintf(t, sizeof(t), "BLE spam? %.0f new/s", bleNewRate);
      alert("blespam", t);
    }
  }

  static BleDev tmp[10];
  int nLog = 0;
  bleLock.lock();
  for (int i = 0; i < bleN && nLog < 8; i++) {
    BleDev &b = bles[i];
    // писать в журнал, когда устройство продержалось 5 с: так меньше мусора от случайных адресов
    if (!(b.flags & BF_LOGGED) && b.hits >= 3 && now - b.first > 5000) { b.flags |= BF_LOGGED; tmp[nLog++] = b; }
    // трекер, который не отстаёт уже 10 минут
    if (bleIsTracker(b.kind) && !(b.flags & BF_TRACK_ALERT) && now - b.last < 15000 && b.last - b.first > 600000) {
      b.flags |= BF_TRACK_ALERT;
      tmp[nLog++] = b;
      tmp[nLog - 1].flags = 0xFF;        // пометка: это тревога
    }
  }
  bleLock.unlock();
  for (int i = 0; i < nLog; i++) {
    if (tmp[i].flags == 0xFF) {
      char t[40];
      snprintf(t, sizeof(t), "%s nearby 10+ min", BK_NAMES[tmp[i].kind]);
      alert("tracker", t);
    } else logBle(tmp[i]);
  }
}

int bleSnapshot(BleDev *out, int &active) {
  bleLock.lock();
  int n = bleN;
  memcpy(out, bles, sizeof(BleDev) * n);
  bleLock.unlock();
  uint32_t now = millis();
  int k = 0;
  for (int i = 0; i < n; i++) if (now - out[i].last < 30000) out[k++] = out[i];
  active = k;
  for (int i = 1; i < k; i++) {
    BleDev v = out[i];
    int j = i - 1;
    while (j >= 0 && (bleByAge ? out[j].first < v.first : out[j].rssi < v.rssi)) { out[j + 1] = out[j]; j--; }
    out[j + 1] = v;
  }
  return k;
}

int bleTrackers() {
  int n = 0;
  uint32_t now = millis();
  bleLock.lock();
  for (int i = 0; i < bleN; i++) if (bleIsTracker(bles[i].kind) && now - bles[i].last < 30000) n++;
  bleLock.unlock();
  return n;
}
