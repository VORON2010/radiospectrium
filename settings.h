// Настройки, которые выбираются при первом запуске и меняются в SETUP или с сайта.
// Лежат в LittleFS одним блоком: так одинаково на ESP32, Pico и Linux.
#pragma once

enum { CTRL_BOARD, CTRL_BUTTONS, CTRL_JOY, CTRL_WEB, CTRL_COUNT };
const char *const CTRL_NAMES[CTRL_COUNT] = { "Board button", "4 buttons", "Joystick", "Web page" };

enum { WEB_OFF, WEB_AP, WEB_STA, WEB_COUNT };
const char *const WEB_NAMES[WEB_COUNT] = { "Off", "Own hotspot", "Home Wi-Fi" };

enum { SUB_315, SUB_433, SUB_868, SUB_915, SUB_COUNT };

struct Settings {
  uint32_t magic;
  uint16_t ver;
  uint8_t  wizardDone;
  uint8_t  control;
  uint8_t  theme;
  uint8_t  useNrf, useCc, useGps;
  uint8_t  display;        // 1 рисовать, 0 без экрана (только сайт)
  uint8_t  flip;           // экран на 180
  uint8_t  web;
  uint8_t  upload;
  uint8_t  logging;
  uint8_t  subBand;
  uint8_t  touchOk;
  uint8_t  logSpectrum;    // снимок спектра в журнал раз в минуту
  uint8_t  pet;            // питомец включён
  uint16_t touchCal[5];
  char apPass[24];
  char staSsid[33];
  char staPass[65];
  char server[96];         // http://192.168.1.10:8080
  char token[24];
  char name[20];
  uint32_t presetId;       // какие настройки установщика уже применены
};

const uint32_t SET_MAGIC = 0xB1ACB0C5u;
const uint16_t SET_VER = 5;
const char *const SET_FILE = "/settings.bin";

Settings cfg;
bool fsOk = false;

void settingsDefaults() {
  memset(&cfg, 0, sizeof(cfg));
  cfg.magic = SET_MAGIC;
  cfg.ver = SET_VER;
  cfg.control = HAS_WIFI && BB_DISPLAY == 0 ? CTRL_WEB : CTRL_BOARD;
  cfg.useNrf = 1;
  cfg.useCc = 0;
  cfg.useGps = 0;
  cfg.display = BB_DISPLAY != 0;
  cfg.web = HAS_WIFI && BB_DISPLAY == 0 ? WEB_AP : WEB_OFF;
  cfg.logging = 1;
  cfg.pet = 1;
  cfg.subBand = SUB_433;
  strcpy(cfg.apPass, "blackbox");
  snprintf(cfg.name, sizeof(cfg.name), "bb-%04x", (unsigned)(chipId() & 0xFFFF));
}

bool settingsSave();

// tools/install.py может зашить выбор прямо в прошивку: тогда мастер на устройстве не нужен
void applyPreset() {
#ifdef BB_PRESET
  if (cfg.presetId == (uint32_t)BB_PRESET) return;
  cfg.presetId = BB_PRESET;
  cfg.control = PRESET_CONTROL;
  cfg.theme = PRESET_THEME;
  cfg.useNrf = PRESET_NRF;
  cfg.useCc = PRESET_CC;
  cfg.useGps = PRESET_GPS;
  cfg.web = PRESET_WEB;
  cfg.display = BB_DISPLAY != 0;
  cfg.wizardDone = 1;
  settingsSave();
#endif
}

bool settingsLoad() {
  settingsDefaults();
  if (!fsOk) return false;
  File f = LittleFS.open(SET_FILE, "r");
  if (!f) return false;
  Settings s;
  bool ok = f.read((uint8_t *)&s, sizeof(s)) == sizeof(s) && s.magic == SET_MAGIC && s.ver == SET_VER;
  f.close();
  if (!ok) return false;
  cfg = s;
  cfg.apPass[sizeof(cfg.apPass) - 1] = 0;
  cfg.staSsid[sizeof(cfg.staSsid) - 1] = 0;
  cfg.staPass[sizeof(cfg.staPass) - 1] = 0;
  cfg.server[sizeof(cfg.server) - 1] = 0;
  cfg.token[sizeof(cfg.token) - 1] = 0;
  cfg.name[sizeof(cfg.name) - 1] = 0;
  if (cfg.control >= CTRL_COUNT) cfg.control = CTRL_BOARD;
  if (cfg.web >= WEB_COUNT) cfg.web = WEB_OFF;
  if (cfg.subBand >= SUB_COUNT) cfg.subBand = SUB_433;
#if !HAS_WIFI
  cfg.web = WEB_OFF;
  if (cfg.control == CTRL_WEB) cfg.control = CTRL_BOARD;
#endif
  return true;
}

bool settingsSave() {
  if (!fsOk) return false;
  File f = LittleFS.open(SET_FILE, "w");
  if (!f) return false;
  bool ok = f.write((const uint8_t *)&cfg, sizeof(cfg)) == sizeof(cfg);
  f.close();
  return ok;
}
