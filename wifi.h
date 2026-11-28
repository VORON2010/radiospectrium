// Пассивный поиск сетей Wi-Fi + разбор: двойники, открытые сети, кто где сидит.
#pragma once

struct Net {
  uint8_t bssid[6];
  char ssid[33];
  int8_t rssi, rssiMin, rssiMax;
  uint8_t ch, sec, flags;
  uint32_t first, seen;
  float lat, lon;                        // где сигнал был сильнее всего (если есть GPS)
  int8_t bestRssi;
};
enum { NF_TWIN = 1, NF_LOGGED = 2 };

const int MAX_NETS = 40;
Net nets[MAX_NETS];
int netCount = 0;
uint32_t netsEver = 0;
bool wifiByChannel = false;
bool wifiScanning = false;
bool wifiHold = false;                   // занято приёмом кадров (PACKETS)
uint32_t wifiLastDone = 0;
uint32_t wifiScans = 0;
int wifiCursor = -1;                     // выбранная строка, -1 — нет
bool wifiDetail = false;

bool webActive();
void blePause();

uint8_t secOf(int raw) {
#if defined(BOARD_PICOW)
  switch (raw) {
    case ENC_TYPE_NONE: return SEC_OPEN;
    case ENC_TYPE_WEP: return SEC_WEP;
    case ENC_TYPE_TKIP: return SEC_WPA;
    case ENC_TYPE_CCMP: return SEC_WPA2;
    case ENC_TYPE_AUTO: return SEC_WPA2;
  }
  return SEC_UNK;
#elif HAS_WIFI
  switch (raw) {
    case WIFI_AUTH_OPEN: return SEC_OPEN;
    case WIFI_AUTH_WEP: return SEC_WEP;
    case WIFI_AUTH_WPA_PSK: return SEC_WPA;
    case WIFI_AUTH_WPA2_PSK: case WIFI_AUTH_WPA_WPA2_PSK: return SEC_WPA2;
    case WIFI_AUTH_WPA2_ENTERPRISE: return SEC_ENT;
    case WIFI_AUTH_WPA3_PSK: case WIFI_AUTH_WPA2_WPA3_PSK: return SEC_WPA3;
  }
  return SEC_UNK;
#else
  return raw ? SEC_UNK : SEC_OPEN;
#endif
}

uint16_t netColor(const Net &n) { return NET_COLS[(n.bssid[5] ^ (n.bssid[4] * 7)) & 7]; }

void logNet(const Net &nt) {
  char d[200], s[72], mac[18];
  jsonStr(s, sizeof(s), nt.ssid);
  macStr(mac, nt.bssid);
  snprintf(d, sizeof(d), "\"bssid\":\"%s\",\"ssid\":%s,\"ch\":%d,\"rssi\":%d,\"sec\":\"%s\",\"vendor\":\"%s\"",
           mac, s, nt.ch, nt.rssi, SEC_NAMES[nt.sec], ouiName(nt.bssid));
  char t[48];
  snprintf(t, sizeof(t), "%.20s ch%d %ddBm %s", nt.ssid[0] ? nt.ssid : "<hidden>", nt.ch, nt.rssi, SEC_NAMES[nt.sec]);
  logEvent(LT_WIFI, d, t);
}

// одинаковое имя, но разная защита: так выглядит поддельная точка рядом с настоящей
void findTwins() {
  for (int i = 0; i < netCount; i++) nets[i].flags &= ~NF_TWIN;
  for (int i = 0; i < netCount; i++) {
    if (!nets[i].ssid[0]) continue;
    for (int j = i + 1; j < netCount; j++) {
      if (strcmp(nets[i].ssid, nets[j].ssid)) continue;
      bool diff = (nets[i].sec == SEC_OPEN) != (nets[j].sec == SEC_OPEN) ||
                  (nets[i].sec == SEC_WEP) != (nets[j].sec == SEC_WEP);
      if (!diff) continue;
      bool fresh = !(nets[i].flags & NF_TWIN) && !(nets[j].flags & NF_TWIN);
      nets[i].flags |= NF_TWIN;
      nets[j].flags |= NF_TWIN;
      static char lastTwin[33] = "";
      if (fresh && strcmp(lastTwin, nets[i].ssid)) {
        strcpy(lastTwin, nets[i].ssid);
        char t[48];
        snprintf(t, sizeof(t), "twin AP \"%.18s\"", nets[i].ssid);
        alert("twin", t);
      }
    }
  }
}

#if HAS_WIFI
void mergeWifi(int n) {
  uint32_t now = millis();
  for (int i = 0; i < n; i++) {
    uint8_t b[6];
#if defined(BOARD_PICOW)
    WiFi.BSSID(i, b);
    const char *ssid = WiFi.SSID(i);
#else
    uint8_t *bp = WiFi.BSSID(i);
    if (!bp) continue;
    memcpy(b, bp, 6);
    String ss = WiFi.SSID(i);
    const char *ssid = ss.c_str();
#endif
    int ch = WiFi.channel(i);
    if (ch < 1 || ch > 14) continue;
    int slot = -1;
    for (int k = 0; k < netCount; k++)
      if (memcmp(nets[k].bssid, b, 6) == 0) { slot = k; break; }
    bool isNew = slot < 0;
    if (isNew) {
      if (netCount < MAX_NETS) slot = netCount++;
      else {
        slot = 0;  // места нет: вытесняем самую слабую
        for (int k = 1; k < netCount; k++) if (nets[k].rssi < nets[slot].rssi) slot = k;
      }
      memset(&nets[slot], 0, sizeof(Net));
      memcpy(nets[slot].bssid, b, 6);
      nets[slot].first = now;
      nets[slot].rssiMin = 0;
      nets[slot].rssiMax = -127;
      nets[slot].bestRssi = -127;
      netsEver++;
    }
    Net &nt = nets[slot];
    strncpy(nt.ssid, ssid, 32);
    nt.ssid[32] = 0;
    nt.rssi = WiFi.RSSI(i);
    nt.rssiMin = min(nt.rssiMin, nt.rssi);
    nt.rssiMax = max(nt.rssiMax, nt.rssi);
    nt.ch = ch;
    nt.sec = secOf(WiFi.encryptionType(i));
    nt.seen = now;
    if (gpsHasFix() && nt.rssi > nt.bestRssi) { nt.bestRssi = nt.rssi; nt.lat = gps.lat; nt.lon = gps.lon; }
    if (!(nt.flags & NF_LOGGED)) { nt.flags |= NF_LOGGED; logNet(nt); }
  }
  // кто пропал на 45 с — убираем
  for (int k = 0; k < netCount;) {
    if (now - nets[k].seen > 45000) nets[k] = nets[--netCount];
    else k++;
  }
  findTwins();
}

void serviceWifi() {
  if (wifiHold) return;
  if (wifiScanning) {
    int n = WiFi.scanComplete();
    if (n == -1) return;                 // ещё идёт (WIFI_SCAN_RUNNING у ESP32 и Pico W)
    if (n > 0) mergeWifi(n);
    WiFi.scanDelete();
    wifiScanning = false;
    wifiLastDone = millis();
    wifiScans++;
  }
  uint32_t gap = (page == P_WIFI || page == P_STATS) ? 300 : page == P_HOME ? 2000 : 15000;
  if (webActive()) gap = max(gap, (uint32_t)4000);     // каждый скан на секунду уводит точку доступа с канала
  if (!wifiScanning && (wifiScans == 0 || millis() - wifiLastDone >= gap)) {
#if defined(BOARD_PICOW)
    WiFi.scanNetworks(true);
    wifiScanning = true;
#else
    // пассивно: ESP сам ничего не передаёт и не светится в спектре.
    // Wi-Fi и BLE делят одно радио: пока ищем сети, BLE молчит, иначе пассивный скан почти ничего не слышит
    blePause();
    if (WiFi.scanNetworks(true, true, true, 160) == WIFI_SCAN_RUNNING) wifiScanning = true;
    else wifiLastDone = millis();
#endif
  }
}
#else
void serviceWifi() {}
#endif

int sortedNets(int *idx) {
  for (int i = 0; i < netCount; i++) idx[i] = i;
  for (int i = 1; i < netCount; i++) {
    int v = idx[i], j = i - 1;
    while (j >= 0) {
      const Net &a = nets[idx[j]], &b = nets[v];
      bool after = wifiByChannel ? (a.ch > b.ch || (a.ch == b.ch && a.rssi < b.rssi)) : a.rssi < b.rssi;
      if (!after) break;
      idx[j + 1] = idx[j];
      j--;
    }
    idx[j + 1] = v;
  }
  return netCount;
}

float wifiChannelScore(const float *duty, int c) {
  int m = wifiCenter(c);
  float sc = meanOf(duty, m - 10, m + 10);
  for (int k = 0; k < netCount; k++)
    if (abs(nets[k].ch - c) <= 4) sc += (constrain((int)nets[k].rssi, -100, -30) + 100) / 70.0f * 0.05f;
  return sc;
}

int bestWifiChannel(const float *duty, float *scoreOut = nullptr) {
  const int wc[3] = {1, 6, 11};
  int best = 0;
  float bs = 1e9;
  for (int i = 0; i < 3; i++) {
    float sc = wifiChannelScore(duty, wc[i]);
    if (scoreOut) scoreOut[i] = sc;
    if (sc < bs) { bs = sc; best = i; }
  }
  return wc[best];
}

struct WifiSummary { int open, hidden, wpa3, twins, weak; };
WifiSummary wifiSummary() {
  WifiSummary s = {0, 0, 0, 0, 0};
  for (int i = 0; i < netCount; i++) {
    const Net &n = nets[i];
    if (n.sec == SEC_OPEN) s.open++;
    if (n.sec == SEC_WEP || n.sec == SEC_WPA) s.weak++;
    if (!n.ssid[0]) s.hidden++;
    if (n.sec == SEC_WPA3) s.wpa3++;
    if (n.flags & NF_TWIN) s.twins++;
  }
  return s;
}
