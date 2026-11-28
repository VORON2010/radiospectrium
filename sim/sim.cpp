// Прогон прошивки на ПК с выдуманным эфиром: снимает экраны в PPM (sim\shots.py делает PNG).
//   sim.exe <папка> [small]
#define BB_SIM 1
#include "mock/sim_core.h"
#include "mock/RF24.h"
#include "mock/WiFi.h"
#include "mock/NimBLEDevice.h"
#include "mock/esp_wifi.h"
#include "mock/RadioLib.h"

bool simNrfPresent = true;
bool simCcPresent = true;

// ---------------------------------------------------------------- 2.4 ГГц

static float bump(float mhz, float center, float half, float edge) {
  float d = fabsf(mhz - center);
  if (d <= half) return 1;
  if (d >= half + edge) return 0;
  return 1 - (d - half) / edge;
}

static uint32_t hash32(uint32_t x) {
  x ^= x >> 16; x *= 0x7feb352d; x ^= x >> 15; x *= 0x846ca68b; x ^= x >> 16;
  return x;
}

float simRfOccupancy(int mhz) {
  float t = simUs / 1e6f;
  float p = 0.006f;
  // точка доступа на 6: видео, нагрузка гуляет
  float l6 = 0.34f + 0.22f * sinf(t * 0.55f) + 0.12f * sinf(t * 2.3f + 1.f);
  p += max(0.f, l6) * bump(mhz, 37, 8, 3);
  // на 1: закачка пачками раз в 7 с
  float ph = fmodf(t, 7.f);
  float l1 = ph < 2.2f ? 0.62f : 0.1f;
  p += l1 * bump(mhz, 12, 8, 3);
  // на 11: ровный слабый фон и беконы
  p += (0.13f + 0.05f * sinf(t * 1.1f)) * bump(mhz, 62, 8, 3);
  // соседи на 3 и 13 — изредка
  if (hash32((uint32_t)(t * 4) * 31 + 3) % 5 == 0) p += 0.22f * bump(mhz, 22, 8, 3);
  if (hash32((uint32_t)(t * 3) * 17 + 13) % 7 == 0) p += 0.18f * bump(mhz, 72, 8, 3);
  // реклама BLE 37/38/39
  if (mhz == 2 || mhz == 26 || mhz == 80) p += 0.09f;
  // скачущий узкополосный передатчик (пульт, классический Bluetooth)
  uint32_t slot = (uint32_t)(t * 40);
  int hop = 2 + hash32(slot) % 78;
  if (abs(mhz - hop) <= 1 && hash32(slot * 7) % 3) p += 0.5f;
  // аналоговая камера на 2511 включается на время
  if (fmodf(t, 30.f) > 12.f) p += 0.55f * bump(mhz, 111, 3, 3);
  return min(p, 0.97f);
}

// ---------------------------------------------------------------- Wi-Fi

std::vector<SimNet> simNets = {
  {"Keenetic-4821",    6, -47, WIFI_AUTH_WPA2_PSK,      {0x50, 0xFF, 0x20, 0x4A, 0x48, 0x21}},
  {"TP-Link_5A2C",     1, -60, WIFI_AUTH_WPA2_PSK,      {0x98, 0xDA, 0xC4, 0x11, 0x5A, 0x2C}},
  {"Galaxy A54 8F2B", 11, -57, WIFI_AUTH_WPA3_PSK,      {0x2A, 0x10, 0x8F, 0x77, 0x8F, 0x2B}},
  {"MGTS_GPON_7731",   6, -69, WIFI_AUTH_WPA2_PSK,      {0xE0, 0x19, 0x54, 0x31, 0x77, 0x31}},
  {"DIRECT-8F-HP M28",11, -66, WIFI_AUTH_WPA2_PSK,      {0x9A, 0x8F, 0x01, 0x02, 0x03, 0x8F}},
  {"Beeline_2G_F1A0", 11, -74, WIFI_AUTH_WPA_WPA2_PSK,  {0x34, 0x0A, 0x33, 0x12, 0xF1, 0xA0}},
  {"",                 6, -78, WIFI_AUTH_WPA2_PSK,      {0x52, 0xFF, 0x20, 0x4A, 0x48, 0x22}},
  {"Xiaomi_9C3E",      3, -76, WIFI_AUTH_WPA2_PSK,      {0x64, 0x09, 0x80, 0x22, 0x9C, 0x3E}},
  {"ASUS_RT-AX55",     1, -82, WIFI_AUTH_WPA3_PSK,      {0x04, 0x42, 0x1A, 0x55, 0x00, 0x18}},
  {"RT-WiFi-0B12",     6, -84, WIFI_AUTH_WPA_WPA2_PSK,  {0x70, 0x2E, 0x22, 0x0B, 0x0B, 0x12}},
  {"dom_12",           9, -86, WIFI_AUTH_WPA2_PSK,      {0xC8, 0x3A, 0x35, 0x12, 0x00, 0x12}},
  {"Free_WiFi_Cafe",  13, -88, WIFI_AUTH_OPEN,          {0x00, 0x1E, 0x58, 0xCA, 0xFE, 0x01}},
  {"MGTS_GPON_7731",   4, -63, WIFI_AUTH_OPEN,          {0x9E, 0x41, 0x07, 0x33, 0x19, 0x02}},   // двойник
};

// ---------------------------------------------------------------- BLE

struct SimBle { const char *name; uint16_t comp; uint8_t type; int rssi; uint8_t addr[6]; float until; uint16_t svc; };
static SimBle simBles[] = {
  {"AirPods Pro",       0x004C, 0x07, -48, {0x5C, 0x52, 0x30, 0x11, 0xA0, 0x01}, 1e9f, 0},
  {"",                  0x004C, 0x10, -55, {0x71, 0x3E, 0x9A, 0x02, 0x44, 0x07}, 1e9f, 0},
  {"ESP32-sensor",      0x02E5, 0x00, -59, {0x24, 0x6F, 0x28, 0xB1, 0x0C, 0x33}, 1e9f, 0},
  {"Mi Smart Band 7",   0x038F, 0x00, -63, {0xD4, 0x1A, 0x6C, 0x8E, 0x21, 0x5B}, 1e9f, 0},
  {"Amazfit GTR 3",     0x0157, 0x00, -67, {0xC1, 0x0B, 0x77, 0x40, 0x92, 0x1D}, 1e9f, 0},
  {"Galaxy Buds2",      0x0075, 0x00, -69, {0x8C, 0x79, 0xF5, 0x13, 0x6E, 0x48}, 1e9f, 0},
  {"",                  0x004C, 0x12, -72, {0x6A, 0x01, 0xE2, 0x9D, 0x30, 0x7F}, 1e9f, 0},
  {"Govee_H5075_3A1C",  0x88EC, 0x00, -74, {0xA4, 0xC1, 0x38, 0x3A, 0x1C, 0x90}, 1e9f, 0},
  {"[TV] Samsung 7",    0x0075, 0x00, -77, {0x64, 0x1C, 0xAE, 0x55, 0x08, 0xC2}, 1e9f, 0},
  {"",                  0x00E0, 0x00, -79, {0x4E, 0x22, 0x0D, 0x81, 0xB6, 0x15}, 1e9f, 0xFE2C},
  {"LYWSD03MMC",        0xFFFF, 0x00, -81, {0xA4, 0xC1, 0x38, 0x7B, 0x29, 0x64}, 1e9f, 0},
  {"",                  0x0006, 0x00, -85, {0x33, 0x90, 0x12, 0x7C, 0xE4, 0x2A}, 1e9f, 0},
  {"HUAWEI Band 6",     0x027D, 0x00, -88, {0xE8, 0x4D, 0x37, 0x05, 0x6F, 0x81}, 1e9f, 0},
  {"Tile",              0xFFFF, 0x00, -83, {0xE6, 0x11, 0x5D, 0x02, 0x7A, 0x93}, 1e9f, 0xFEED},
  {"",                  0xFFFF, 0x00, -91, {0x11, 0x5D, 0x0A, 0x4F, 0x73, 0x99}, 1e9f, 0},
  {"",                  0x004C, 0x12, -84, {0x5F, 0x0C, 0x6E, 0x10, 0x2D, 0xB4}, 20.f, 0},
  {"Pixel Buds",        0x00E0, 0x00, -76, {0x2C, 0x8A, 0x72, 0x61, 0x4C, 0x0E}, 22.f, 0},
};

void simBleDeliver(NimBLEScanCallbacks *cb, bool active) {
  if (!cb) return;
  float t = simUs / 1e6f;
  for (auto &b : simBles) {
    if (t > b.until || simRandF() < 0.35f) continue;
    NimBLEAdvertisedDevice d;
    for (int i = 0; i < 6; i++) d.addr.a[i] = b.addr[5 - i];
    if (b.name[0] && (active || simRandF() < 0.5f)) d.name = b.name;
    if (b.comp != 0xFFFF) {
      d.manuf.push_back((char)(b.comp & 0xFF));
      d.manuf.push_back((char)(b.comp >> 8));
      d.manuf.push_back((char)b.type);
    }
    if (b.svc) d.svcData.push_back(b.svc);
    d.rssi = b.rssi + (int)(simRand() % 7) - 3;
    cb->onResult(&d);
  }
}

// ---------------------------------------------------------------- GPS

static std::string nmeaWrap(const std::string &body) {
  uint8_t cs = 0;
  for (char c : body) cs ^= (uint8_t)c;
  char t[8];
  snprintf(t, sizeof(t), "*%02X\r\n", cs);
  return "$" + body + t;
}

std::string simNmea() {
  float t = simUs / 1e6f;
  if (t < 3) return "";                  // модуль просыпается
  bool fix = t > 6;
  int s = (int)t + 11 * 3600 + 24 * 60;
  char tm[16], b[160];
  snprintf(tm, sizeof(tm), "%02d%02d%02d.00", s / 3600 % 24, s / 60 % 60, s % 60);
  // медленно едем на северо-восток
  float lat = 5545.3480f + t * 0.002f, lon = 3737.0380f + t * 0.003f;
  std::string out;
  snprintf(b, sizeof(b), "GPGGA,%s,%.4f,N,%09.4f,E,%d,%02d,0.9,152.4,M,14.5,M,,", tm, lat, lon, fix ? 1 : 0, fix ? 9 : 2);
  out += nmeaWrap(b);
  snprintf(b, sizeof(b), "GPRMC,%s,%c,%.4f,N,%09.4f,E,2.4,48.0,281126,,,A", tm, fix ? 'A' : 'V', lat, lon);
  out += nmeaWrap(b);
  struct { int prn, el, az, snr; } sats[11] = {
    {2, 64, 41, 42}, {5, 22, 300, 31}, {7, 48, 118, 38}, {9, 12, 205, 18}, {13, 35, 78, 35}, {15, 71, 252, 44},
    {18, 8, 160, 0}, {20, 28, 330, 27}, {24, 55, 190, 40}, {29, 17, 22, 22}, {30, 40, 270, 33},
  };
  int total = 3;
  for (int m = 0; m < total; m++) {
    std::string body = "GPGSV," + std::to_string(total) + "," + std::to_string(m + 1) + ",11";
    for (int k = m * 4; k < min(11, m * 4 + 4); k++) {
      snprintf(b, sizeof(b), ",%02d,%02d,%03d,", sats[k].prn, sats[k].el, sats[k].az);
      body += b;
      if (fix || sats[k].snr < 30) body += sats[k].snr ? std::to_string(sats[k].snr) : "";
    }
    out += nmeaWrap(body);
  }
  return out;
}

// ---------------------------------------------------------------- sub-GHz

// пульт на 433.92 раз в 5 с по 160 мс, датчик погоды на 433.42 раз в 11 с
static bool keyfobOn(float t) { return fmodf(t, 5.f) < 0.16f; }
static bool sensorOn(float t) { return fmodf(t + 3.f, 11.f) < 0.3f; }

float simSubRssi(float mhz) {
  float t = simUs / 1e6f;
  float r = -104 + simRandF() * 4;
  if (keyfobOn(t)) r = max(r, -46 - fabsf(mhz - 433.92f) * 220);
  if (sensorOn(t)) r = max(r, -68 - fabsf(mhz - 433.42f) * 260);
  r = max(r, -96 - fabsf(mhz - 434.2f) * 30 + 6 * sinf(t));    // далёкий шумный передатчик
  return r;
}

// ---------------------------------------------------------------- скетч

#include "../radiospectrium.ino"

// посылка в кольцо импульсов, как будто её поймал GDO0
static void simPushPwm(uint32_t code, int bits, int shortUs) {
  for (int i = bits - 1; i >= 0; i--) {
    bool one = (code >> i) & 1;
    uint16_t hi = one ? shortUs * 3 : shortUs, lo = one ? shortUs : shortUs * 3;
    pulses[pulseHead] = hi; pulseHead = (pulseHead + 1) % PULSE_N;
    pulses[pulseHead] = lo; pulseHead = (pulseHead + 1) % PULSE_N;
  }
  pulses[pulseHead] = shortUs; pulseHead = (pulseHead + 1) % PULSE_N;
  pulses[pulseHead] = shortUs * 31; pulseHead = (pulseHead + 1) % PULSE_N;
}

static void simSubTick() {
  if (!ccOk || !subListen) return;
  static int lastFob = -1, lastSensor = -1;
  float t = simUs / 1e6f;
  if (keyfobOn(t) && fabsf(subFreq - 433.92f) < 0.3f && (int)(t / 5) != lastFob) {
    lastFob = (int)(t / 5);
    for (int r = 0; r < 4; r++) simPushPwm(0xA5C3E1, 24, 340);
  }
  if (sensorOn(t) && fabsf(subFreq - 433.42f) < 0.3f && (int)((t + 3) / 11) != lastSensor) {
    lastSensor = (int)((t + 3) / 11);
    simPushPwm(0x5A3C9, 20, 480);
  }
}

// кадры 802.11 для режима монитора
static void simPktTick(float dt) {
  if (!simPromisc || !simPromiscCb) return;
  float t = simUs / 1e6f;
  static float acc[6];
  int ch = simPromiscCh;
  int aps = 0, strong = 0;
  for (auto &n : simNets) if (abs(n.ch - ch) <= 1) { aps++; if (n.rssi > -70) strong++; }
  float rate[6] = { aps * 10.f, 4.f + aps, aps * 2.f, strong * 60.f + aps * 5.f, 0, 3.f };
  if (ch == 6 && fmodf(t, 40.f) > 18.f && fmodf(t, 40.f) < 26.f) rate[PK_DEAUTH] = 45;   // кого-то выбивают
  for (int k = 0; k < 6; k++) {
    acc[k] += rate[k] * dt;
    while (acc[k] >= 1) {
      acc[k] -= 1;
      wifi_promiscuous_pkt_t p = {};
      int type = k == PK_DATA ? 2 : 0, sub = k == PK_BEACON ? 8 : k == PK_PROBE ? 4 : k == PK_RESP ? 5 : k == PK_DEAUTH ? 12 : k == PK_OTHER ? 11 : 0;
      p.payload[0] = (uint8_t)((sub << 4) | (type << 2));
      uint32_t h = hash32(simRand() % (k == PK_PROBE ? 9 : 24) + k * 100);
      for (int i = 0; i < 6; i++) p.payload[10 + i] = (uint8_t)(h >> (i * 5));
      p.rx_ctrl.channel = ch;
      p.rx_ctrl.rssi = -50 - (int)(simRand() % 35);
      p.rx_ctrl.sig_len = 60;
      simPromiscCb(&p, 0);
    }
  }
}

static std::string outDir = "shots";
static bool small = false;

static void savePpm(const char *name) {
  std::string path = outDir + "/" + (small ? "s_" : "") + name + ".ppm";
  FILE *f = fopen(path.c_str(), "wb");
  if (!f) { printf("cannot write %s\n", path.c_str()); return; }
  fprintf(f, "P6\n%d %d\n255\n", tft.W, tft.H);
  for (int i = 0; i < tft.W * tft.H; i++) {
    uint16_t c = tft.fb[i];
    uint8_t rgb[3] = { (uint8_t)((c >> 11) * 255 / 31), (uint8_t)(((c >> 5) & 63) * 255 / 63), (uint8_t)((c & 31) * 255 / 31) };
    fwrite(rgb, 1, 3, f);
  }
  fclose(f);
  printf("%s  t=%.1fs\n", path.c_str(), simUs / 1e6);
}

static void simTick(float dt) {
  NimBLEDevice::getScan()->tick();
  simSubTick();
  simPktTick(dt);
}

// мастер: шаги и снимки по сценарию, пока он крутит свой цикл
struct WzAct { int step; int ev; const char *shot; };
static const WzAct WZ_SCRIPT[] = {
  {WZ_HELLO, 0, "w0_hello"}, {WZ_HELLO, EV_OK, nullptr},
  {WZ_CONTROL, EV_DOWN, nullptr}, {WZ_CONTROL, 0, "w1_control"}, {WZ_CONTROL, EV_UP, nullptr}, {WZ_CONTROL, EV_OK, nullptr},
  {WZ_THEME, EV_DOWN, nullptr}, {WZ_THEME, EV_DOWN, nullptr}, {WZ_THEME, 0, "w2_theme"}, {WZ_THEME, EV_UP, nullptr}, {WZ_THEME, EV_UP, nullptr}, {WZ_THEME, EV_OK, nullptr},
  {WZ_MODULES, 0, "w3_modules"}, {WZ_MODULES, EV_UP, nullptr}, {WZ_MODULES, EV_OK, nullptr},
  {WZ_NET, EV_DOWN, nullptr}, {WZ_NET, 0, "w4_network"}, {WZ_NET, EV_OK, nullptr},
  {WZ_DONE, 0, "w5_done"}, {WZ_DONE, EV_OK, nullptr},
};
static size_t wzPos = 0;
static uint64_t wzNextAt = 0;

void simOnDelay(uint32_t ms) {
  simTick(ms / 1000.0f);
  if (ms == 700) savePpm("00_splash");   // заставка видна ровно эту паузу
  if (!inWizard || simUs < wzNextAt || wzPos >= sizeof(WZ_SCRIPT) / sizeof(WZ_SCRIPT[0])) return;
  const WzAct &a = WZ_SCRIPT[wzPos];
  if (a.step != wzStep) return;
  // на шаге модулей ждём, пока GPS заговорит
  if (a.shot && wzStep == WZ_MODULES && simUs < 9000000) return;
  if (a.shot) {
    wzDraw(false);
    if (!small || a.step == WZ_CONTROL || a.step == WZ_MODULES) savePpm(a.shot);
  }
  if (a.ev) pushEv(a.ev);
  wzPos++;
  wzNextAt = simUs + 150000;
}

static void runFor(float sec) {
  uint64_t end = simUs + (uint64_t)(sec * 1e6);
  while (simUs < end) {
    uint64_t t0 = simUs;
    loop();
    simUs += 9000;                        // примерно столько уходит на вывод кадра по SPI
    simTick((simUs - t0) / 1e6f);
  }
}

static void ev(int e) { pushEv(e); runFor(0.05f); }
static void go(int p) { pushEv(EV_PAGE + p); runFor(0.05f); }
static void setTheme(int id) { cfg.theme = id; applyTheme(id); redrawAll(); runFor(0.05f); }

int main(int argc, char **argv) {
  if (argc > 1) outDir = argv[1];
  if (argc > 2 && !strcmp(argv[2], "small")) { small = true; simW = 160; simH = 128; }
  setup();
  runFor(16.0f);
  savePpm("01_menu");
  go(P_SPEC); runFor(1.0f);
  savePpm("02_spectrum");
  runFor(20.0f);                          // камера на 2511 включается на 12-й секунде из 30
  go(P_HUNT); pushEv(EV_OK); runFor(6.0f);
  savePpm("21_hunt");
  go(P_WIFI); runFor(4.0f);
  savePpm("03_wifi");
  if (!small) {
    ev(EV_DOWN); ev(EV_DOWN); ev(EV_DOWN); ev(EV_OK); runFor(0.6f);
    savePpm("04_wifi_detail");
    ev(EV_BACK); ev(EV_BACK);
  }
  bool w = webOn;
  webOn = false;                          // без сайта PACKETS ходит по каналам
  go(P_PKT); runFor(22.0f);
  savePpm("05_packets");
  go(P_HOME);
  webOn = w;
  go(P_BLE); runFor(9.0f);
  savePpm("06_ble");
  go(P_SUB); runFor(3.0f);
  savePpm("07_subghz");
  ev(EV_OK); runFor(11.0f);
  savePpm("08_subghz_listen");
  go(P_GPS); runFor(2.0f);
  savePpm("09_gps");
  go(P_STATS); runFor(3.0f);
  savePpm("10_stats");
  go(P_PET); runFor(1.0f);
  savePpm("17_pet");
  go(P_GAME); runFor(0.3f);
  savePpm("18_games");
  ev(EV_OK); runFor(0.6f);
  for (int k = 0; k < 6; k++) { runFor(0.5f); ev(k % 2 ? EV_NEXT : EV_OK); }
  runFor(0.4f);
  savePpm("19_snake");
  ev(EV_BACK); ev(EV_NEXT); ev(EV_OK); runFor(2.5f);
  savePpm("20_pong");
  ev(EV_BACK); ev(EV_BACK);
  go(P_LOG); runFor(1.0f);
  savePpm("11_log");
  go(P_SET); ev(EV_DOWN); ev(EV_DOWN); runFor(0.6f);
  savePpm("12_setup");
  if (!small) {
    go(P_HOME); setTheme(1); runFor(1.0f);
    savePpm("13_menu_night");
    go(P_SPEC); setTheme(2); runFor(2.0f);
    savePpm("14_spectrum_phosphor");
    go(P_WIFI); setTheme(3); runFor(2.0f);
    savePpm("15_wifi_paper");
    go(P_SPEC); setTheme(0); runFor(40.0f);
    pushEv(EV_OK); runFor(0.2f); pushEv(EV_OK); runFor(0.2f); pushEv(EV_OK); runFor(30.0f);
    savePpm("16_spectrum_wf_x8");
  }
  printf("log: %lu records, %lu bytes in file\n", (unsigned long)logTotal, (unsigned long)logSize);
  // то же, что отдаёт /api/state и уходит на сервер в /api/live
  {
    static char mem[32000];
    static JOut o;
    o.mem = mem; o.cap = sizeof(mem); o.len = 0; o.web = false;
    writeState(o, true);
    o.flush();
    std::string sp = outDir + "/" + (small ? "s_" : "") + "state_sample.json";
    FILE *so = fopen(sp.c_str(), "wb");
    if (so) { fwrite(mem, 1, o.len, so); fclose(so); }
    printf("state json %zu bytes\n", o.len);
  }
  auto &f = simFiles[LOG_FILE];
  std::string path = outDir + "/" + (small ? "s_" : "") + "log_sample.jsonl";
  FILE *o = fopen(path.c_str(), "wb");
  if (o) { fwrite(f.data(), 1, f.size(), o); fclose(o); }
  return 0;
}
