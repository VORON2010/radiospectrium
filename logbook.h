// Журнал: всё найденное пишется строками JSON в /log.jsonl, последние записи держим в памяти для экрана.
// Отправка на сервер — в net.h, она читает файл с места, где остановилась в прошлый раз.
#pragma once

enum { LT_SYS, LT_WIFI, LT_BLE, LT_ALERT, LT_SIG, LT_SUB, LT_GPS, LT_SPEC, LT_PKT, LT_COUNT };
const char *const LT_KEYS[LT_COUNT] = { "sys", "wifi", "ble", "alert", "sig", "sub", "gps", "spec", "pkt" };

struct LogRow { uint32_t ms; uint8_t type; char text[46]; };
const int LOG_ROWS = 40;
LogRow logRows[LOG_ROWS];
int logHead = 0, logCount = 0;
uint32_t logTotal = 0;                   // записей за сессию
uint32_t logTypeCount[LT_COUNT];

const char *const LOG_FILE = "/log.jsonl";
const char *const LOG_OLD = "/log.old";
const char *const LOG_OFF = "/log.off";
const uint32_t LOG_MAX = 192 * 1024;     // потом файл уезжает в log.old
uint32_t logSize = 0, logSent = 0;       // байт в файле и сколько из них уже на сервере

// тревоги показываются плашкой в шапке
struct AlertState { char text[40]; uint32_t until; uint32_t count; } alertNow;

uint16_t logColor(uint8_t t) {
  switch (t) {
    case LT_WIFI: return C_WIFI;
    case LT_BLE: return C_BLE;
    case LT_ALERT: return C_WARN;
    case LT_SIG: return C_ACCENT;
    case LT_SUB: return C_SUB;
    case LT_GPS: return C_GPS;
    case LT_PKT: return C_PKT;
  }
  return C_DIM;
}

void logLoadOffset() {
  logSize = logSent = 0;
  if (!fsOk) return;
  File f = LittleFS.open(LOG_FILE, "r");
  if (f) { logSize = f.size(); f.close(); }
  File o = LittleFS.open(LOG_OFF, "r");
  if (o) { o.read((uint8_t *)&logSent, 4); o.close(); }
  if (logSent > logSize) logSent = 0;
}

void logSaveOffset() {
  if (!fsOk) return;
  File o = LittleFS.open(LOG_OFF, "w");
  if (o) { o.write((const uint8_t *)&logSent, 4); o.close(); }
}

void logRotate() {
  LittleFS.remove(LOG_OLD);
  LittleFS.rename(LOG_FILE, LOG_OLD);
  logSize = logSent = 0;
  logSaveOffset();
}

void logClear() {
  if (fsOk) {
    LittleFS.remove(LOG_FILE);
    LittleFS.remove(LOG_OLD);
  }
  logSize = logSent = 0;
  logSaveOffset();
  logCount = logHead = 0;
}

void petFeed(uint8_t type);

// data — тело объекта без скобок, например "\"ssid\":\"x\",\"ch\":6"
void logEvent(uint8_t type, const char *data, const char *text) {
  LogRow &r = logRows[logHead];
  r.ms = millis();
  r.type = type;
  strncpy(r.text, text, sizeof(r.text) - 1);
  r.text[sizeof(r.text) - 1] = 0;
  logHead = (logHead + 1) % LOG_ROWS;
  if (logCount < LOG_ROWS) logCount++;
  logTotal++;
  logTypeCount[type]++;
  if (cfg.pet) petFeed(type);

  if (!fsOk || !cfg.logging) return;
  static char line[640];
  int n = snprintf(line, sizeof(line), "{\"t\":%lu,\"ms\":%lu,\"k\":\"%s\"", (unsigned long)gpsUtc(), (unsigned long)millis(), LT_KEYS[type]);
  if (gpsHasFix()) n += snprintf(line + n, sizeof(line) - n, ",\"lat\":%.6f,\"lon\":%.6f", gps.lat, gps.lon);
  n += snprintf(line + n, sizeof(line) - n, ",\"d\":{%s}}\n", data ? data : "");
  if (n >= (int)sizeof(line)) return;    // не влезло — лучше пропустить, чем писать битый JSON
  if (logSize + n > LOG_MAX) logRotate();
  File f = LittleFS.open(LOG_FILE, "a");
  if (!f) return;
  f.write((const uint8_t *)line, n);
  f.close();
  logSize += n;
}

void alert(const char *key, const char *text) {
  strncpy(alertNow.text, text, sizeof(alertNow.text) - 1);
  alertNow.text[sizeof(alertNow.text) - 1] = 0;
  alertNow.until = millis() + 5000;
  alertNow.count++;
  char d[96], s[48];
  jsonStr(s, sizeof(s), text);
  snprintf(d, sizeof(d), "\"a\":\"%s\",\"text\":%s", key, s);
  logEvent(LT_ALERT, d, text);
}

const LogRow *logRow(int i) {           // 0 — самая свежая
  if (i >= logCount) return nullptr;
  return &logRows[(logHead - 1 - i + LOG_ROWS * 2) % LOG_ROWS];
}

void logInit() {
  logLoadOffset();
  char d[96];
  snprintf(d, sizeof(d), "\"fw\":\"%s\",\"board\":\"%s\",\"name\":\"%s\"", FW_VERSION, BOARD_NAME, cfg.name);
  logEvent(LT_SYS, d, "boot " FW_VERSION " on " BOARD_NAME);
}
