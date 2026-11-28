// BLACK BOX v4 — сканер эфира: 2.4 ГГц (nRF24), Wi-Fi, BLE, кадры 802.11, sub-GHz (CC1101), GPS.
// Платы: ESP32, ESP32-S3, Raspberry Pi Pico / Pico W, Raspberry Pi Zero 2W (папка linux/).
// Экран TFT 2.8" 320x240 или 1.8" 160x128, с тачем или без, или вовсе без экрана (тогда только сайт).
//
// Сборка и прошивка проще всего через tools/install.py: он спросит плату, экран и пины
// и передаст настройки TFT_eSPI флагами, User_Setup.h в библиотеке трогать не нужно.
// Из Arduino IDE: ESP32 Dev Module / ESP32S3 Dev Module, Partition Scheme: Huge APP;
// Pico: Flash Size с FS от 256 КБ. Подробно — README.md и docs/.
//
// Кнопка на плате (BOOT, на Pico — BOOTSEL):
//   клик          дальше
//   двойной клик  действие страницы
//   держать       пауза
//   держать 3 с   сброс статистики
// Мастер настройки — при первом запуске или если держать кнопку, пока на заставке горит подсказка.
//
// Serial 115200: n/p страницы, o ok, b назад, u/d вверх/вниз, s поток спектра в CSV, r сброс, ? помощь

#include "config.h"
#include "platform.h"
#include "settings.h"
#include "theme.h"
#include "input.h"
#include "core.h"
#include "gps.h"
#include "logbook.h"
#include "pet.h"
#include "nrf.h"
#include "wifi.h"
#include "pkt.h"
#include "ble.h"
#include "subghz.h"
#include "net.h"
#include "ui_common.h"
#include "ui_spec.h"
#include "ui_wifi.h"
#include "ui_ble.h"
#include "ui_sub.h"
#include "ui_menu.h"
#include "ui_small.h"
#include "hunt.h"
#include "ui_pet.h"
#include "wizard.h"
#include "games.h"
#include "ui_main.h"

// отметки запуска в порт: если плата падает, видно на каком шаге
#define BOOTSTEP(s) do { Serial.printf("[boot] %s, heap %u\n", s, (unsigned)heapFree()); Serial.flush(); } while (0)

// ================================================================= заставка

int splashRow = 0;

void splashLine(const char *what, bool ok, const char *note = "") {
  if (!dispOn) return;
  int y = big ? 112 + splashRow * 12 : 52 + splashRow * 10;
  int x = big ? 60 : 8;
  tft.fillRect(x, y + 1, 5, 5, ok ? C_ACCENT : C_WARN);
  txt(what, x + 12, y, C_TEXT);
  txt(ok ? "ok" : "--", x + (big ? 90 : 62), y, ok ? C_ACCENT : C_WARN);
  if (big) txt(note, x + 114, y, C_DIM);
  splashRow++;
}

void drawSplash() {
  if (!dispOn) return;
  tft.fillScreen(C_BG);
  splashRow = 0;
  // силуэт спектра: три канала Wi-Fi и пара всплесков
  const int bx = big ? 40 : 10, by = big ? 100 : 46, bw = big ? 240 : 140, bh = big ? 34 : 16;
  for (int x = 0; x < bw; x += 2) {
    float f = x / (float)bw * 100;
    float v = 0.05f;
    for (int c : {1, 6, 11}) {
      float d = (f - wifiCenter(c)) / 10.0f;
      if (fabsf(d) < 1) v = max(v, (c == 6 ? 0.85f : 0.55f) * (1 - d * d));
    }
    v += 0.06f * ((x * 37) % 11) / 10.0f;
    int h = (int)(min(v, 1.0f) * bh);
    for (int k = 0; k < h; k++) tft.drawFastHLine(bx + x, by - k, 2, k >= h - 1 ? heat[70 + k * 185 / bh] : mix(heat[70 + k * 185 / bh], C_BG, 90));
  }
  tft.drawFastHLine(bx, by + 1, bw, C_GRID);
  if (big) {
    txtC("BLACK BOX", 160, 14, C_WHITE, C_BG, 0, 4);
    txtC("RADIO SCANNER  v" FW_VERSION "  " BOARD_NAME, 160, 42, C_DIM);
    tft.fillRect(136, 56, 48, 2, C_ACCENT);
  } else {
    txtC("BLACK BOX", SW / 2, 6, C_WHITE, C_BG, 0, 2);
    txtC("v" FW_VERSION " " BOARD_NAME, SW / 2, 22, C_DIM);
  }
}

// кнопку держат на заставке — открыть мастер (при самом включении BOOT нельзя: ESP32 уйдёт в прошивку)
bool askWizard() {
  if (!dispOn) return false;
  const char *m = "hold the button for setup";
  int y = big ? 74 : 34;
  txtC(m, SW / 2, y, C_AMBER);
  uint32_t until = millis() + 1200;
  uint32_t held = 0;
  while (millis() < until) {
    if (boardButtonDown()) { if (!held) held = millis(); if (millis() - held > 600) return true; }
    else held = 0;
    delay(10);
  }
  tft.fillRect(0, y, SW, 9, C_BG);
  return false;
}

// ================================================================= setup / loop

void setup() {
#if defined(BOARD_ESPRESSIF)
  Serial.setTxBufferSize(1024);
#endif
  Serial.begin(115200);
  delay(50);
  BOOTSTEP("serial");

  fsOk = fsBegin();
  BOOTSTEP("fs");
  bool haveSettings = settingsLoad();
  applyPreset();
  applyTheme(cfg.theme);
  BOOTSTEP("settings");

#if defined(BOARD_RP2040)
  SPI.setRX(PIN_MISO);
  SPI.setSCK(PIN_SCK);
  SPI.setTX(PIN_MOSI);
  SPI.begin();
#endif
  // на ESP32 шину поднимает tft.init() теми же пинами; отдельный SPI.begin до него вешал плату

  BOOTSTEP("spi");
  dispOn = BB_DISPLAY != 0 && cfg.display;
  if (dispOn) {
    tft.init();
    BOOTSTEP("tft");
    tft.setRotation(cfg.flip ? 1 : 3);
    SW = tft.width();
    SHH = tft.height();
    big = SW >= 300;
    tft.setSwapBytes(true);
#if HAS_TOUCH
    if (cfg.touchOk) tft.setTouch(cfg.touchCal);
#endif
  }
  buildPalettes();
  inputInit();
  drawSplash();

  // спрайт берём до BLE, пока память не порезана
  if (dispOn) {
    chart.setColorDepth(16);
    chartOk = chart.createSprite(320, STRIP) != nullptr;
  }

  if ((!haveSettings || !cfg.wizardDone) && dispOn && !cfg.presetId) runWizard();
  else if (askWizard()) runWizard();
  if (dispOn) drawSplash();

  splashLine("display", dispOn, chartOk ? (big ? "320x240" : "160x128") : "no RAM for charts");
  splashLine("storage", fsOk, fsOk ? "LittleFS" : "no FS partition");

  BOOTSTEP("splash");
  nrfOk = nrfInit();
  BOOTSTEP("nrf");
  nrfRetryAt = millis() + 3000;
  if (cfg.useNrf) splashLine("nRF24", nrfOk, nrfOk ? (nrfPlus ? "L01+" : "L01") : "check wiring");
#if HAS_CC1101
  ccOk = ccInit();
  if (cfg.useCc) splashLine("CC1101", ccOk, ccOk ? SUB_BANDS[cfg.subBand].name : "check wiring");
#endif
  gpsInit();
  if (cfg.useGps) splashLine("GPS", true, "UART");

#if HAS_WIFI
  netInit();
  BOOTSTEP("wifi");
  splashLine("Wi-Fi", true, cfg.web == WEB_AP || apOn ? apName : cfg.web == WEB_STA ? cfg.staSsid : "passive");
#endif
#if HAS_BLE
  bleInit();
  BOOTSTEP("ble");
  splashLine("BLE", true, "NimBLE");
#endif

  petLoad();
  logInit();
  BOOTSTEP("log");
  resetStats();
  pktReset();
  pktStartedAt = 0;
  subSetListen(true, SUB_BANDS[cfg.subBand].listen);
  delay(dispOn ? 700 : 0);
  if (dispOn) tft.fillScreen(C_BG);
  page = P_HOME;
  enterPage(P_HOME);
  fpsAt = millis();
}

uint32_t nextAnalyze = 0, nextBleAn = 0, nextSnap = 60000;

void loop() {
  pollInput();
  handleEvents();
  serviceSerial();
  serviceWifi();
  servicePkt();
  serviceBleScan();
  serviceGps();
  serviceSub();
  serviceNet();

  if (cfg.useNrf && !nrfOk && millis() >= nrfRetryAt) {
    nrfOk = nrfInit();
    nrfRetryAt = millis() + 3000;
    if (nrfOk && page == P_SPEC) enterPage(P_SPEC);
  }

  bool fresh = false;
  static uint32_t huntFullAt = 0;
  if (!paused && nrfOk && page == P_HUNT && millis() - huntFullAt < 2000) {
    huntSweep();                         // на HUNT — часто и только вокруг цели, раз в 2 с полный проход
  } else if (!paused && nrfOk && !(page == P_SUB && ccOk) && page != P_GAME) {
    huntFullAt = millis();
    for (int s = 0; s < SWEEPS; s++) sweepOnce();
    processFrame();
    fpsFrames++;
    fresh = true;
  } else {
    delay(page == P_SUB || page == P_GAME ? 1 : 10);
  }

  uint32_t now = millis();
  if (now - fpsAt >= 1000) {
    fps = fpsFrames * 1000.0f / (now - fpsAt);
    fpsFrames = 0;
    fpsAt = now;
  }
  if (nrfOk && now >= nextAnalyze) { analyzeSpectrum(); huntTrackSteady(); nextAnalyze = now + 400; }
  if (HAS_BLE && now >= nextBleAn) { analyzeBle(); nextBleAn = now + 1000; }
  if (now >= nextSnap) { spectrumSnapshot(); nextSnap = now + 60000; }
  if (cfg.pet) petTick();

  drawTick(fresh, now);
}
