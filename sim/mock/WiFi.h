#pragma once
#include "sim_core.h"

enum {
  WIFI_AUTH_OPEN, WIFI_AUTH_WEP, WIFI_AUTH_WPA_PSK, WIFI_AUTH_WPA2_PSK, WIFI_AUTH_WPA_WPA2_PSK,
  WIFI_AUTH_WPA2_ENTERPRISE, WIFI_AUTH_WPA3_PSK, WIFI_AUTH_WPA2_WPA3_PSK
};
enum { WIFI_STA = 1, WIFI_AP = 2, WIFI_AP_STA = 3 };
enum { WL_IDLE_STATUS = 0, WL_CONNECTED = 3, WL_DISCONNECTED = 6 };
#define WIFI_SCAN_RUNNING (-1)
#define WIFI_SCAN_FAILED (-2)

struct SimNet { const char *ssid; uint8_t ch; int rssi; uint8_t enc; uint8_t bssid[6]; };
extern std::vector<SimNet> simNets;

struct IPAddress {
  uint8_t a[4];
  String toString() const { char b[20]; snprintf(b, sizeof(b), "%d.%d.%d.%d", a[0], a[1], a[2], a[3]); return String(b); }
};

class WiFiClass {
  bool scanning = false;
  uint32_t endAt = 0;
  std::vector<int> jitter;
public:
  bool ap = false;
  void mode(int) {}
  void disconnect() {}
  void begin(const char *, const char *) {}
  int status() { return WL_DISCONNECTED; }
  bool softAP(const char *, const char *, int) { ap = true; return true; }
  IPAddress softAPIP() { return {{192, 168, 4, 1}}; }
  IPAddress localIP() { return {{0, 0, 0, 0}}; }
  int channel() { return 1; }
  int scanNetworks(bool, bool, bool, int msPerCh) {
    scanning = true;
    endAt = millis() + msPerCh * 13;
    return WIFI_SCAN_RUNNING;
  }
  int scanComplete() {
    if (!scanning) return WIFI_SCAN_FAILED;
    if (millis() < endAt) return WIFI_SCAN_RUNNING;
    jitter.clear();
    for (size_t i = 0; i < simNets.size(); i++) jitter.push_back((int)(simRand() % 7) - 3);
    return (int)simNets.size();
  }
  void scanDelete() { scanning = false; }
  uint8_t *BSSID(int i) { return simNets[i].bssid; }
  int channel(int i) { return simNets[i].ch; }
  String SSID(int i) { return String(simNets[i].ssid); }
  int RSSI(int i) { return simNets[i].rssi + jitter[i]; }
  uint8_t encryptionType(int i) { return simNets[i].enc; }
};
inline WiFiClass WiFi;
