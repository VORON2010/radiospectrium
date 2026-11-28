// Сайт на самом устройстве (управление + всё, что видно на экране) и отправка журнала на свой сервер.
#pragma once

#include <stdarg.h>
#include "web_page.h"

bool webOn = false, apOn = false;
uint32_t staTryAt = 0, upAt = 0, liveAt = 0, upBackoff = 15000;
int upStatus = 0;                        // последний HTTP-код, <0 ошибка соединения
uint32_t upOk = 0, upFail = 0, upBytes = 0;
char apName[24] = "";

bool staConnected() {
#if HAS_WIFI
  return cfg.web == WEB_STA && WiFi.status() == WL_CONNECTED;
#else
  return false;
#endif
}

bool webActive() { return webOn; }

int webChannel() {
#if HAS_WIFI
  if (webOn && (apOn || staConnected())) return WiFi.channel();
#endif
  return 0;
}

// ---------------------------------------------------------------- JSON кусками

#if HAS_WIFI
WebServer server(80);
#endif

struct JOut {
  char buf[1024];
  int n = 0;
  bool web = false;
  char *mem = nullptr;
  size_t cap = 0, len = 0;
  bool first = true;                     // для запятых в массивах

  void flush() {
    if (!n) return;
#if HAS_WIFI
    if (web) server.sendContent(buf, n);
#endif
    if (mem && len + n < cap) { memcpy(mem + len, buf, n); len += n; mem[len] = 0; }
    n = 0;
  }
  void raw(const char *s, int l) {
    while (l > 0) {
      int k = min(l, (int)sizeof(buf) - n);
      memcpy(buf + n, s, k);
      n += k; s += k; l -= k;
      if (n == (int)sizeof(buf)) flush();
    }
  }
  void p(const char *fmt, ...) {
    char t[256];
    va_list a;
    va_start(a, fmt);
    int l = vsnprintf(t, sizeof(t), fmt, a);
    va_end(a);
    raw(t, min(l, (int)sizeof(t) - 1));
  }
  void str(const char *s) { char t[80]; jsonStr(t, sizeof(t), s); raw(t, strlen(t)); }
  void hex(const uint8_t *v, int n) { for (int i = 0; i < n; i++) p("%02x", v[i]); }
  void sep() { if (!first) raw(",", 1); first = false; }
};

void jsonSpectrum(JOut &o) {
  uint8_t b[CH_N];
  o.raw("\"spec\":\"", 8);
  for (int i = 0; i < CH_N; i++) b[i] = (uint8_t)min(255, (int)(level[i] * 255));
  o.hex(b, CH_N);
  o.raw("\",\"peak\":\"", 10);
  for (int i = 0; i < CH_N; i++) b[i] = (uint8_t)min(255, (int)(peak[i] * 255));
  o.hex(b, CH_N);
  o.raw("\",\"avg\":\"", 9);
  for (int i = 0; i < CH_N; i++) b[i] = (uint8_t)min(255, (int)(slowAvg[i] * 255));
  o.hex(b, CH_N);
  o.raw("\"", 1);
}

void jsonSub(JOut &o, bool full) {
  o.p("\"sub\":{\"on\":%s", ccOk ? "true" : "false");
#if HAS_CC1101
  if (ccOk) {
    const SubBand &bd = SUB_BANDS[cfg.subBand];
    o.p(",\"band\":\"%s\",\"from\":%.2f,\"to\":%.2f,\"listen\":%s,\"f\":%.3f,\"rssi\":%.0f,\"lvl\":\"",
        bd.name, bd.from, bd.to, subListen ? "true" : "false", subFreq, subRssi);
    uint8_t b[SUB_N];
    for (int i = 0; i < SUB_N; i++) b[i] = constrain((int)(subLevel[i] + 130), 0, 255);
    o.hex(b, SUB_N);
    o.raw("\"", 1);
    if (full) {
      o.p(",\"total\":%lu,\"bursts\":[", (unsigned long)burstTotal);
      o.first = true;
      for (int i = 0; i < burstCount; i++) {
        const Burst &bu = bursts[(burstHead - 1 - i + BURSTS * 2) % BURSTS];
        o.sep();
        o.p("{\"age\":%lu,\"f\":%.3f,\"r\":%d,\"ms\":%u,\"n\":%u,\"g\":\"%s\",\"p\":[", (unsigned long)((millis() - bu.at) / 1000), bu.mhz, bu.rssi, bu.ms, bu.n, bu.guess);
        for (int k = 0; k < min((int)bu.n, 64); k++) o.p(k ? ",%u" : "%u", bu.p[k]);
        o.raw("]}", 2);
      }
      o.raw("]", 1);
    }
  }
#endif
  o.raw("}", 1);
}

void writeState(JOut &o, bool full) {
  uint32_t now = millis();
  o.p("{\"fw\":\"%s\",\"board\":\"%s\",\"name\":", FW_VERSION, BOARD_NAME);
  o.str(cfg.name);
  o.p(",\"up\":%lu,\"page\":%d,\"paused\":%s,\"fps\":%.1f,\"nrf\":%s,",
      (unsigned long)(now / 1000), page, paused ? "true" : "false", fps, nrfOk ? "true" : "false");
  jsonSpectrum(o);
  o.p(",\"alert\":");
  if (alertNow.count && now < alertNow.until + 25000) { o.str(alertNow.text); o.p(",\"alertAge\":%lu", (unsigned long)((now - alertNow.until + 5000) / 1000)); }
  else o.raw("null", 4);
  o.p(",\"alerts\":%lu,", (unsigned long)alertNow.count);
  jsonSub(o, full);
  if (!full) { o.raw("}", 1); return; }

  o.raw(",\"pages\":[", 10);
  o.first = true;
  for (int p = 0; p < P_COUNT; p++) if (pageOn(p)) { o.sep(); o.p("%d", p); }
  o.p("],\"heap\":%lu,\"mods\":{\"nrf\":%s,\"cc\":%s,\"gps\":%s,\"ble\":%s,\"pkt\":%s,\"wifi\":%s},",
      (unsigned long)heapFree(), nrfOk ? "true" : "false", ccOk ? "true" : "false", cfg.useGps ? "true" : "false",
      HAS_BLE ? "true" : "false", HAS_PROMISC ? "true" : "false", HAS_WIFI ? "true" : "false");

  o.raw("\"sigs\":[", 8);
  o.first = true;
  for (int i = 0; i < sigN; i++) {
    char nm[28];
    sigName(sigs[i], nm, sizeof(nm));
    o.sep();
    o.p("{\"t\":\"%s\",\"name\":\"%s\",\"lo\":%d,\"hi\":%d,\"lvl\":%.2f}", SG_KEYS[sigs[i].type], nm, sigs[i].lo, sigs[i].hi, sigs[i].lvl);
  }
  o.p("],\"hop\":%.0f,", hopRate);

  static float duty[CH_N];
  dutyOf(duty);
  float score[3];
  int best = bestWifiChannel(duty, score);
  uint8_t db[CH_N];
  for (int i = 0; i < CH_N; i++) db[i] = (uint8_t)min(255, (int)(duty[i] * 255));
  o.raw("\"stats\":{\"duty\":\"", 17);
  o.hex(db, CH_N);
  o.p("\",\"since\":%lu,\"sweeps\":%lu,\"best\":%d,\"score\":[%.3f,%.3f,%.3f],\"clean\":%d,\"zigbee\":%d},",
      (unsigned long)((now - statsFrom) / 1000), (unsigned long)sweepCount, best, score[0], score[1], score[2],
      2400 + cleanestChannel(duty), bestZigbee(duty));

  WifiSummary ws = wifiSummary();
  o.p("\"wsum\":{\"open\":%d,\"hidden\":%d,\"wpa3\":%d,\"twins\":%d,\"weak\":%d,\"ever\":%lu},\"wifi\":[",
      ws.open, ws.hidden, ws.wpa3, ws.twins, ws.weak, (unsigned long)netsEver);
  o.first = true;
  for (int i = 0; i < netCount; i++) {
    const Net &n = nets[i];
    char mac[18];
    macStr(mac, n.bssid);
    o.sep();
    o.p("{\"b\":\"%s\",\"s\":", mac);
    o.str(n.ssid);
    o.p(",\"ch\":%d,\"r\":%d,\"min\":%d,\"max\":%d,\"sec\":\"%s\",\"tw\":%d,\"v\":\"%s\",\"age\":%lu",
        n.ch, n.rssi, n.rssiMin, n.rssiMax, SEC_NAMES[n.sec], (n.flags & NF_TWIN) ? 1 : 0, ouiName(n.bssid), (unsigned long)((now - n.first) / 1000));
    if (n.bestRssi > -127) o.p(",\"lat\":%.6f,\"lon\":%.6f", n.lat, n.lon);
    o.raw("}", 1);
  }
  o.raw("],", 2);

  static BleDev snap[MAX_BLE];
  int act;
  int bn = bleSnapshot(snap, act);
  o.p("\"bsum\":{\"now\":%d,\"ever\":%lu,\"trackers\":%d,\"newRate\":%.1f},\"ble\":[", act, (unsigned long)bleEverSeen, bleTrackers(), bleNewRate);
  o.first = true;
  for (int i = 0; i < bn; i++) {
    const BleDev &d = snap[i];
    char mac[18];
    macStr(mac, d.addr);
    o.sep();
    o.p("{\"a\":\"%s\",\"n\":", mac);
    o.str(d.name);
    o.p(",\"v\":\"%s\",\"k\":\"%s\",\"r\":%d,\"age\":%lu,\"for\":%lu}", vendorName(d.company, d.appleType), BK_NAMES[d.kind], d.rssi,
        (unsigned long)((now - d.last) / 1000), (unsigned long)((d.last - d.first) / 1000));
  }
  o.raw("],", 2);

  o.p("\"pkt\":{\"on\":%s,\"ch\":%d,\"lock\":%s,\"tx\":%u,\"probers\":%u,\"tot\":[", pktOn ? "true" : "false", pktChan, pktLock ? "true" : "false", uniqTxN, uniqProbeN);
  for (int k = 0; k < PK_COUNT; k++) o.p(k ? ",%lu" : "%lu", (unsigned long)pktTotal[k]);
  o.raw("],\"perch\":[", 11);
  for (int c = 0; c < 13; c++) {
    o.p(c ? ",[" : "[");
    for (int k = 0; k < PK_COUNT; k++) o.p(k ? ",%lu" : "%lu", (unsigned long)pktCh[c].n[k]);
    o.raw("]", 1);
  }
  o.raw("],\"hist\":[", 10);
  for (int s = 0; s < 3; s++) {
    o.p(s ? ",[" : "[");
    for (int i = 0; i < 60; i++) o.p(i ? ",%u" : "%u", pktHist[s][(pktHistHead + 1 + i) % 60]);
    o.raw("]", 1);
  }
  o.raw("]},", 3);

  o.p("\"gps\":{\"on\":%s,\"seen\":%s,\"fix\":%s,\"lat\":%.6f,\"lon\":%.6f,\"alt\":%.1f,\"sats\":%d,\"view\":%d,\"hdop\":%.1f,\"kmh\":%.1f,\"utc\":%lu},",
      cfg.useGps ? "true" : "false", gpsSeen ? "true" : "false", gpsHasFix() ? "true" : "false", gps.lat, gps.lon, gps.alt,
      gps.sats, gps.inView, gps.hdop, gps.kmh, (unsigned long)gpsUtc());

  o.p("\"log\":{\"size\":%lu,\"sent\":%lu,\"total\":%lu,\"up\":%d,\"ok\":%lu,\"fail\":%lu,\"rows\":[",
      (unsigned long)logSize, (unsigned long)logSent, (unsigned long)logTotal, upStatus, (unsigned long)upOk, (unsigned long)upFail);
  o.first = true;
  for (int i = 0; i < min(logCount, 20); i++) {
    const LogRow *r = logRow(i);
    o.sep();
    o.p("{\"age\":%lu,\"k\":\"%s\",\"t\":", (unsigned long)((now - r->ms) / 1000), LT_KEYS[r->type]);
    o.str(r->text);
    o.raw("}", 1);
  }
  o.raw("]}}", 3);
}

// ---------------------------------------------------------------- настройки через сайт

void writeSettings(JOut &o) {
  o.p("{\"control\":%d,\"theme\":%d,\"nrf\":%d,\"cc\":%d,\"gps\":%d,\"display\":%d,\"flip\":%d,\"web\":%d,\"upload\":%d,\"logging\":%d,\"spec\":%d,\"band\":%d,\"pet\":%d,",
      cfg.control, cfg.theme, cfg.useNrf, cfg.useCc, cfg.useGps, cfg.display, cfg.flip, cfg.web, cfg.upload, cfg.logging, cfg.logSpectrum, cfg.subBand, cfg.pet);
  o.raw("\"ssid\":", 7); o.str(cfg.staSsid);
  o.raw(",\"server\":", 10); o.str(cfg.server);
  o.raw(",\"name\":", 8); o.str(cfg.name);
  o.p(",\"hasPass\":%s,\"hasToken\":%s,\"themes\":[", cfg.staPass[0] ? "true" : "false", cfg.token[0] ? "true" : "false");
  for (int i = 0; i < THEME_COUNT; i++) { o.p(i ? "," : ""); o.str(THEMES[i].name); }
  o.p("],\"hasCc\":%s,\"hasBle\":%s}", HAS_CC1101 ? "true" : "false", HAS_BLE ? "true" : "false");
}

void enterPage(int p);
void redrawAll();
void reinitModules();

#if HAS_WIFI
void sendJson(bool full, bool settings = false) {
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", "");
  static JOut o;
  o.n = 0; o.web = true; o.mem = nullptr; o.first = true;
  if (settings) writeSettings(o); else writeState(o, full);
  o.flush();
  server.sendContent("");
}

void copyArg(const char *name, char *dst, size_t n) {
  if (!server.hasArg(name)) return;
  String v = server.arg(name);
  strncpy(dst, v.c_str(), n - 1);
  dst[n - 1] = 0;
}

int intArg(const char *name, int def) { return server.hasArg(name) ? atoi(server.arg(name).c_str()) : def; }

void webSettingsPost() {
  Settings old = cfg;
  cfg.control = constrain(intArg("control", cfg.control), 0, CTRL_COUNT - 1);
  cfg.theme = constrain(intArg("theme", cfg.theme), 0, THEME_COUNT - 1);
  cfg.useNrf = intArg("nrf", cfg.useNrf) != 0;
  cfg.useCc = intArg("cc", cfg.useCc) != 0;
  cfg.useGps = intArg("gps", cfg.useGps) != 0;
  cfg.pet = intArg("pet", cfg.pet) != 0;
  cfg.display = intArg("display", cfg.display) != 0;
  cfg.flip = intArg("flip", cfg.flip) != 0;
  cfg.web = constrain(intArg("web", cfg.web), 0, WEB_COUNT - 1);
  cfg.upload = intArg("upload", cfg.upload) != 0;
  cfg.logging = intArg("logging", cfg.logging) != 0;
  cfg.logSpectrum = intArg("spec", cfg.logSpectrum) != 0;
  cfg.subBand = constrain(intArg("band", cfg.subBand), 0, SUB_COUNT - 1);
  copyArg("ssid", cfg.staSsid, sizeof(cfg.staSsid));
  if (server.hasArg("pass") && server.arg("pass").length()) copyArg("pass", cfg.staPass, sizeof(cfg.staPass));
  if (server.hasArg("appass") && server.arg("appass").length() >= 8) copyArg("appass", cfg.apPass, sizeof(cfg.apPass));
  copyArg("server", cfg.server, sizeof(cfg.server));
  if (server.hasArg("token")) copyArg("token", cfg.token, sizeof(cfg.token));
  copyArg("name", cfg.name, sizeof(cfg.name));
  if (cfg.control == CTRL_WEB && cfg.web == WEB_OFF) cfg.web = WEB_AP;
  cfg.wizardDone = 1;
  settingsSave();
  bool reboot = old.web != cfg.web || strcmp(old.staSsid, cfg.staSsid) || strcmp(old.staPass, cfg.staPass) ||
                strcmp(old.apPass, cfg.apPass) || old.control != cfg.control || old.flip != cfg.flip || old.display != cfg.display;
  if (old.theme != cfg.theme) { applyTheme(cfg.theme); redrawAll(); }
  if (old.useNrf != cfg.useNrf || old.useCc != cfg.useCc || old.useGps != cfg.useGps || old.subBand != cfg.subBand || old.pet != cfg.pet) reinitModules();
  server.send(200, "application/json", reboot ? "{\"ok\":true,\"reboot\":true}" : "{\"ok\":true}");
}

void webCmd() {
  String c = server.arg("c");
  if (c == "next") pushEv(EV_NEXT);
  else if (c == "prev") pushEv(EV_PREV);
  else if (c == "ok") pushEv(EV_OK);
  else if (c == "back") pushEv(EV_BACK);
  else if (c == "up") pushEv(EV_UP);
  else if (c == "down") pushEv(EV_DOWN);
  else if (c == "pause") pushEv(EV_PAUSE);
  else if (c == "reset") { resetStats(); pktReset(); flash("RESET"); }
  else if (c == "page") { int p = intArg("p", 0); if (p >= 0 && p < P_COUNT && pageOn(p)) pushEv(EV_PAGE + p); }
  else if (c == "csv") streamCsv = !streamCsv;
  else if (c == "upload") upAt = 0;
  else { server.send(400, "text/plain", "unknown"); return; }
  server.send(200, "application/json", "{\"ok\":true}");
}

void webStreamFile(const char *path) {
  File f = LittleFS.open(path, "r");
  if (!f) { server.send(404, "text/plain", "no log yet"); return; }
  server.sendHeader("Content-Disposition", "attachment; filename=\"blackbox-log.jsonl\"");
  server.streamFile(f, "application/x-ndjson");
  f.close();
}

// WiGLE CSV из сетей в памяти (у каждой — место, где сигнал был сильнее всего)
void webWigle() {
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.sendHeader("Content-Disposition", "attachment; filename=\"blackbox-wigle.csv\"");
  server.send(200, "text/csv", "");
  static JOut o;
  o.n = 0; o.web = true; o.mem = nullptr;
  o.p("WigleWifi-1.4,appRelease=%s,model=%s,release=%s,device=%s,display=,board=%s,brand=BLACKBOX\n", FW_VERSION, BOARD_NAME, FW_VERSION, cfg.name, BOARD_NAME);
  o.p("MAC,SSID,AuthMode,FirstSeen,Channel,RSSI,CurrentLatitude,CurrentLongitude,AltitudeMeters,AccuracyMeters,Type\n");
  uint32_t utc = gpsUtc();
  for (int i = 0; i < netCount; i++) {
    const Net &n = nets[i];
    if (n.bestRssi <= -127) continue;
    char mac[18], ts[24] = "";
    macStr(mac, n.bssid);
    if (utc) {
      uint32_t t = utc - (millis() - n.first) / 1000;
      uint32_t days = t / 86400, sec = t % 86400;
      // дата из дней с 1970 (civil_from_days)
      int z = days + 719468, era = z / 146097, doe = z - era * 146097;
      int yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
      int y = yoe + era * 400, doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
      int d = doy - (153 * mp + 2) / 5 + 1, m = mp + (mp < 10 ? 3 : -9);
      snprintf(ts, sizeof(ts), "%04d-%02d-%02d %02lu:%02lu:%02lu", y + (m <= 2), m, d, (unsigned long)(sec / 3600), (unsigned long)(sec / 60 % 60), (unsigned long)(sec % 60));
    }
    char ssid[40];
    int k = 0;
    for (const char *s = n.ssid; *s && k < 38; s++) if (*s != ',' && *s != '"') ssid[k++] = *s;
    ssid[k] = 0;
    const char *auth = n.sec == SEC_OPEN ? "[ESS]" : n.sec == SEC_WEP ? "[WEP][ESS]" : n.sec == SEC_WPA ? "[WPA-PSK-TKIP][ESS]" :
                       n.sec == SEC_WPA3 ? "[WPA3-SAE-CCMP][ESS]" : n.sec == SEC_ENT ? "[WPA2-EAP-CCMP][ESS]" : "[WPA2-PSK-CCMP][ESS]";
    o.p("%s,%s,%s,%s,%d,%d,%.6f,%.6f,0,10,WIFI\n", mac, ssid, auth, ts, n.ch, n.bestRssi, n.lat, n.lon);
  }
  o.flush();
  server.sendContent("");
}

void webInit() {
  server.on("/", []() {
    server.sendHeader("Cache-Control", "max-age=60");
    server.send_P(200, "text/html; charset=utf-8", WEB_PAGE);
  });
  server.on("/api/state", []() { sendJson(!server.hasArg("lite")); });
  server.on("/api/settings", HTTP_GET, []() { sendJson(false, true); });
  server.on("/api/settings", HTTP_POST, webSettingsPost);
  server.on("/api/cmd", webCmd);
  server.on("/api/log", []() { webStreamFile(LOG_FILE); });
  server.on("/api/log.old", []() { webStreamFile(LOG_OLD); });
  server.on("/api/wigle.csv", webWigle);
  server.on("/api/clearlog", HTTP_POST, []() { logClear(); server.send(200, "application/json", "{\"ok\":true}"); });
  server.on("/api/reboot", HTTP_POST, []() { server.send(200, "application/json", "{\"ok\":true}"); delay(300); reboot(); });
  server.onNotFound([]() { server.send(404, "text/plain", "not found"); });
  server.begin();
}

void startAp() {
  snprintf(apName, sizeof(apName), "BLACKBOX-%04X", (unsigned)(chipId() & 0xFFFF));
#if defined(BOARD_PICOW)
  WiFi.mode(WIFI_AP);
#else
  WiFi.mode(WIFI_AP_STA);
#endif
  WiFi.softAP(apName, strlen(cfg.apPass) >= 8 ? cfg.apPass : nullptr, 1);
  apOn = true;
}

void netInit() {
  if (cfg.control == CTRL_WEB && cfg.web == WEB_OFF) cfg.web = WEB_AP;
  if (cfg.web == WEB_OFF) {
#if !defined(BOARD_PICOW)
    WiFi.mode(WIFI_STA);
    WiFi.disconnect();
#else
    WiFi.mode(WIFI_STA);
#endif
    return;
  }
  if (cfg.web == WEB_AP || !cfg.staSsid[0]) startAp();
  else {
    WiFi.mode(WIFI_STA);
    WiFi.begin(cfg.staSsid, cfg.staPass);
    staTryAt = millis();
  }
  webInit();
  webOn = true;
}

// загрузка куска журнала на сервер: POST /api/upload, строки JSON
bool uploadChunk() {
  if (!fsOk || logSent >= logSize) return true;
  File f = LittleFS.open(LOG_FILE, "r");
  if (!f) return false;
  const size_t CH = 6144;
  char *b = (char *)malloc(CH + 1);
  if (!b) { f.close(); return false; }
  f.seek(logSent);
  int n = f.read((uint8_t *)b, CH);
  f.close();
  while (n > 0 && b[n - 1] != '\n') n--;     // только целые строки
  if (n <= 0) { free(b); return true; }
  HTTPClient http;
  char url[128];
  snprintf(url, sizeof(url), "%s/api/upload", cfg.server);
  http.setTimeout(2500);
  bool ok = false;
  if (http.begin(url)) {
    http.addHeader("Content-Type", "application/x-ndjson");
    http.addHeader("X-Device", cfg.name);
    http.addHeader("X-Board", BOARD_NAME);
    if (cfg.token[0]) http.addHeader("X-Token", cfg.token);
    upStatus = http.POST((uint8_t *)b, n);
    ok = upStatus == 200;
    http.end();
  } else upStatus = -1;
  free(b);
  if (ok) { logSent += n; upBytes += n; logSaveOffset(); }
  return ok;
}

// живое состояние, чтобы с телефона было видно, что творится прямо сейчас
bool uploadLive() {
  const size_t CAP = 24000;
  char *mem = (char *)malloc(CAP);
  if (!mem) return false;
  static JOut o;
  o.n = 0; o.web = false; o.mem = mem; o.cap = CAP; o.len = 0; mem[0] = 0;
  writeState(o, true);
  o.flush();
  HTTPClient http;
  char url[128];
  snprintf(url, sizeof(url), "%s/api/live", cfg.server);
  http.setTimeout(2500);
  bool ok = false;
  if (http.begin(url)) {
    http.addHeader("Content-Type", "application/json");
    http.addHeader("X-Device", cfg.name);
    if (cfg.token[0]) http.addHeader("X-Token", cfg.token);
    upStatus = http.POST((uint8_t *)mem, o.len);
    ok = upStatus == 200;
    http.end();
  }
  free(mem);
  return ok;
}

void serviceNet() {
  if (!webOn) return;
  server.handleClient();
  uint32_t now = millis();
  // домашняя сеть не нашлась — поднимаем свою точку, чтобы сайт был доступен
  if (cfg.web == WEB_STA && !apOn && WiFi.status() != WL_CONNECTED && now - staTryAt > 20000) startAp();

  if (!cfg.upload || !cfg.server[0] || !staConnected() || pktOn) return;
  if (now - upAt >= upBackoff) {
    upAt = now;
    bool ok = uploadChunk();
    if (ok) { upOk++; upBackoff = logSent < logSize ? 1500 : 15000; }
    else { upFail++; upBackoff = min(upBackoff * 2, (uint32_t)120000); }
  }
  if (now - liveAt >= 5000 && upStatus == 200) {
    liveAt = now;
    uploadLive();
  }
}
#else
void netInit() {}
void serviceNet() {}
#endif
