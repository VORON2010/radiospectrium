// Общее состояние и мелкие расчёты, нужные всем модулям.
#pragma once

enum { P_HOME, P_SPEC, P_HUNT, P_WIFI, P_PKT, P_BLE, P_SUB, P_GPS, P_STATS, P_PET, P_GAME, P_LOG, P_SET, P_COUNT };
const char *const PAGE_NAMES[P_COUNT] = { "MENU", "SPECTR", "HUNT", "WI-FI", "PACKETS", "BLE", "SUB-GHZ", "GPS", "STATS", "PET", "GAMES", "LOG", "SETUP" };
const char *const PAGE_TITLES[P_COUNT] = { "Menu", "Spectrum", "Hunt", "Wi-Fi", "Packets", "Bluetooth", "Sub-GHz", "GPS", "Stats", "Pet", "Games", "Log", "Setup" };
const char *const PAGE_SHORT[P_COUNT] = { "Menu", "Spectrum", "Hunt", "Wi-Fi", "Packets", "BLE", "Sub-GHz", "GPS", "Stats", "Pet", "Games", "Log", "Setup" };

int page = P_HOME;
bool paused = false;
uint32_t frames = 0, fpsFrames = 0, fpsAt = 0;
float fps = 0;
char flashMsg[24] = "";
uint32_t flashUntil = 0;
uint16_t flashCol = 0;
bool streamCsv = false;
uint32_t bootUtc = 0;                    // время из GPS, если было

void flash(const char *m, uint16_t col = 0) {
  strncpy(flashMsg, m, sizeof(flashMsg) - 1);
  flashMsg[sizeof(flashMsg) - 1] = 0;
  flashUntil = millis() + 1500;
  flashCol = col;
}

// ---------------------------------------------------------------- модули

bool nrfOk = false, nrfPlus = true;
bool ccOk = false;
bool gpsSeen = false;                    // с GPS пришла хоть одна строка NMEA

bool pageOn(int p) {
  switch (p) {
    case P_SPEC: return cfg.useNrf;
    case P_HUNT: return cfg.useNrf;
    case P_WIFI: return HAS_WIFI;
    case P_PKT:  return HAS_PROMISC;
    case P_BLE:  return HAS_BLE;
    case P_SUB:  return HAS_CC1101 && cfg.useCc;
    case P_GPS:  return cfg.useGps;
    case P_PET:  return cfg.pet;
    case P_GAME: return BB_DISPLAY != 0 && cfg.display;
  }
  return true;
}

int pageStep(int p, int dir) {
  for (int i = 0; i < P_COUNT; i++) {
    p = (p + dir + P_COUNT) % P_COUNT;
    if (pageOn(p)) return p;
  }
  return P_HOME;
}

// ---------------------------------------------------------------- 2.4 ГГц

const int CH_N = 126;                    // каналы nRF: 2400..2525 МГц, шаг 1 МГц

int wifiCenter(int c) { return c == 14 ? 84 : 12 + (c - 1) * 5; }   // МГц от 2400
int zigbeeCenter(int c) { return 5 + (c - 11) * 5; }                 // каналы 11..26

float meanOf(const float *a, int from, int to) {
  from = max(from, 0);
  to = min(to, CH_N - 1);
  if (to < from) return 0;
  float s = 0;
  for (int i = from; i <= to; i++) s += a[i];
  return s / (to - from + 1);
}

int nearestWifi(int off) {
  if (off < 1 || off > 95) return 0;
  if (off >= 79) return off >= 82 ? 14 : 13;
  int c = (off - 12 + 2) / 5 + 1;
  return constrain(c, 1, 13);
}

// ---------------------------------------------------------------- защита сетей

enum { SEC_OPEN, SEC_WEP, SEC_WPA, SEC_WPA2, SEC_WPA3, SEC_ENT, SEC_UNK };
const char *const SEC_NAMES[] = { "OPEN", "WEP", "WPA", "WPA2", "WPA3", "ENT", "?" };

// производитель по первым трём байтам MAC — только самые частые
struct Oui { uint32_t p; const char *n; };
const Oui OUIS[] = {
  {0x50FF20, "Keenetic"}, {0x98DAC4, "TP-Link"}, {0x50C7BF, "TP-Link"}, {0xC006C3, "TP-Link"}, {0x14EBB6, "TP-Link"},
  {0xE01954, "ZTE"}, {0x340A33, "D-Link"}, {0x1C7EE5, "D-Link"}, {0x64098C, "Xiaomi"}, {0x640980, "Xiaomi"},
  {0x04421A, "ASUS"}, {0x2C4D54, "ASUS"}, {0xC83A35, "Tenda"}, {0x702E22, "ZTE"}, {0x001E58, "D-Link"},
  {0xB0BE76, "TP-Link"}, {0x00259C, "Cisco"}, {0x001A2B, "Ayecom"}, {0xF4F26D, "TP-Link"}, {0x60A4B7, "TP-Link"},
  {0x3C846A, "TP-Link"}, {0xE4C32A, "TP-Link"}, {0xA0F3C1, "TP-Link"}, {0x48EE0C, "D-Link"}, {0x74DA88, "TP-Link"},
  {0xE894F6, "TP-Link"}, {0x9C5C8E, "ASUS"}, {0x88D7F6, "ASUS"}, {0x30B5C2, "TP-Link"}, {0xDC9FDB, "Ubiquiti"},
  {0x245A4C, "Ubiquiti"}, {0x74ACB9, "Ubiquiti"}, {0x44D9E7, "Ubiquiti"}, {0x001DAA, "DrayTek"}, {0x00146C, "Netgear"},
  {0xA040A0, "Netgear"}, {0x2CB05D, "Netgear"}, {0x08BD43, "Netgear"}, {0xB4750E, "Belkin"}, {0x001018, "Broadcom"},
  {0x240AC4, "Espressif"}, {0x246F28, "Espressif"}, {0x30AEA4, "Espressif"}, {0xA4CF12, "Espressif"}, {0x7CDFA1, "Espressif"},
  {0xB827EB, "RasPi"}, {0xDCA632, "RasPi"}, {0xE45F01, "RasPi"}, {0x2CF432, "Espressif"}, {0x3C7104, "Huawei"},
  {0x00E0FC, "Huawei"}, {0x48DB50, "Huawei"}, {0xE8CD2D, "Huawei"}, {0x18D6C7, "TP-Link"}, {0x9CA2F4, "TP-Link"},
};

const char *ouiName(const uint8_t *mac) {
  if (mac[0] & 0x02) return "random";    // локально назначенный: телефон в режиме модема и т.п.
  uint32_t p = ((uint32_t)mac[0] << 16) | (mac[1] << 8) | mac[2];
  for (const Oui &o : OUIS) if (o.p == p) return o.n;
  return "";
}

// ---------------------------------------------------------------- BLE

enum { BK_NONE, BK_FINDMY, BK_AIRTAG, BK_SMARTTAG, BK_TILE, BK_AUDIO, BK_PHONE, BK_FASTPAIR, BK_BEACON };
const char *const BK_NAMES[] = { "", "FindMy", "AirTag", "SmartTag", "Tile", "audio", "phone", "FastPair", "beacon" };

bool bleIsTracker(uint8_t k) { return k == BK_FINDMY || k == BK_AIRTAG || k == BK_SMARTTAG || k == BK_TILE; }

const char *vendorName(uint16_t c, uint8_t t) {
  switch (c) {
    case 0x004C:
      if (t == 0x07) return "AirPods";
      if (t == 0x12) return "FindMy";
      return "Apple";
    case 0x0006: return "Microsoft";
    case 0x0075: return "Samsung";
    case 0x00E0: return "Google";
    case 0x038F: return "Xiaomi";
    case 0x0157: return "Huami";
    case 0x027D: return "Huawei";
    case 0x0059: return "Nordic";
    case 0x02E5: return "Espressif";
    case 0x0087: return "Garmin";
    case 0x0171: return "Amazon";
    case 0x000F: return "Broadcom";
    case 0x0002: return "Intel";
    case 0x001D: return "Qualcomm";
    case 0x05A7: return "Sonos";
    case 0x0499: return "Ruuvi";
    case 0x0310: return "SGL Italia";
    case 0x0131: return "Cypress";
    case 0x0822: return "adidas";
    case 0x88EC: return "Govee";
    case 0xFFFF: return "";
  }
  static char b[8];
  snprintf(b, sizeof(b), "x%04X", c);
  return b;
}

uint16_t vendorColor(uint16_t c) {
  uint16_t v;
  switch (c) {
    case 0x004C: v = RGB(222, 224, 232); break;              // Apple
    case 0x0075: v = RGB(92, 144, 240); break;               // Samsung
    case 0x00E0: v = RGB(96, 204, 128); break;               // Google
    case 0x038F: case 0x0157: v = RGB(240, 152, 64); break;  // Xiaomi, Huami
    case 0x027D: v = RGB(232, 92, 84); break;                // Huawei
    case 0x0006: v = RGB(84, 184, 226); break;               // Microsoft
    case 0xFFFF: return C_BLE;
    default: v = RGB(204, 186, 104);
  }
  return theme->light ? mix(v, RGB(0, 0, 0), 140) : v;
}

// примерно, без учёта мощности передатчика
float bleDistance(int rssi) { return powf(10.0f, (-59.0f - rssi) / 25.0f); }

void fmtUptime(char *b, size_t n, uint32_t s) {
  snprintf(b, n, "%02lu:%02lu:%02lu", (unsigned long)(s / 3600), (unsigned long)(s / 60 % 60), (unsigned long)(s % 60));
}

// экранирование строки для JSON (имена сетей бывают любыми)
void jsonStr(char *out, size_t n, const char *s) {
  size_t k = 0;
  if (n < 3) { if (n) out[0] = 0; return; }
  out[k++] = '"';
  for (; *s && k + 7 < n; s++) {
    uint8_t c = *s;
    if (c == '"' || c == '\\') { out[k++] = '\\'; out[k++] = c; }
    else if (c < 0x20) k += snprintf(out + k, n - k, "\\u%04x", c);
    else out[k++] = c;
  }
  out[k++] = '"';
  out[k] = 0;
}

void macStr(char *b, const uint8_t *m) {
  snprintf(b, 18, "%02x:%02x:%02x:%02x:%02x:%02x", m[0], m[1], m[2], m[3], m[4], m[5]);
}
