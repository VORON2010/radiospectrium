// Разница между платами: библиотеки, блокировки, файловая система, кнопка на плате.
#pragma once

#include <SPI.h>
#include <RF24.h>
#include <TFT_eSPI.h>

#if HAS_WIFI
  #include <WiFi.h>
  #include <WebServer.h>
  #include <HTTPClient.h>
#endif
#if HAS_PROMISC
  #include <esp_wifi.h>
#endif
#if HAS_BLE
  #include <NimBLEDevice.h>
#endif
#if HAS_CC1101
  #include <RadioLib.h>
#endif
#include <LittleFS.h>

// Защита от старого User_Setup.h: на обычном ESP32 GPIO 6..11 заняты флешкой,
// с такими пинами экран остаётся белым, а плата часто уходит в перезагрузку.
#if defined(BOARD_ESP32) && !defined(BB_SIM) && defined(TFT_MOSI)
  #define BB_FLASHPIN(p) ((p) >= 6 && (p) <= 11)
  #if BB_FLASHPIN(TFT_MOSI) || BB_FLASHPIN(TFT_SCLK) || BB_FLASHPIN(TFT_CS) || BB_FLASHPIN(TFT_DC)
    #error "TFT_eSPI/User_Setup.h настроен под другую плату (GPIO 6-11 у ESP32 заняты флешкой). Собирай через tools/install.py или поправь User_Setup.h, см. docs/wiring.md"
  #endif
#endif

// ---------------------------------------------------------------- блокировка

#if defined(BOARD_ESPRESSIF) && !defined(BB_SIM)
  struct BBLock {
    portMUX_TYPE m = portMUX_INITIALIZER_UNLOCKED;
    void lock() { portENTER_CRITICAL(&m); }
    void unlock() { portEXIT_CRITICAL(&m); }
  };
#elif defined(BOARD_LINUX)
  #include <mutex>
  struct BBLock {
    std::mutex m;
    void lock() { m.lock(); }
    void unlock() { m.unlock(); }
  };
#else
  struct BBLock { void lock() {} void unlock() {} };
#endif

// ---------------------------------------------------------------- разное

inline uint32_t heapFree() {
#if defined(BOARD_RP2040)
  return rp2040.getFreeHeap();
#else
  return ESP.getFreeHeap();
#endif
}

inline bool boardButtonDown() {
#if defined(BOARD_RP2040)
  return BOOTSEL;
#else
  return PIN_BTN_BOARD >= 0 && digitalRead(PIN_BTN_BOARD) == LOW;
#endif
}

inline void boardButtonInit() {
#if !defined(BOARD_RP2040)
  if (PIN_BTN_BOARD >= 0) pinMode(PIN_BTN_BOARD, INPUT_PULLUP);
#endif
}

inline uint32_t chipId() {
#if defined(BOARD_ESPRESSIF) && !defined(BB_SIM)
  uint64_t m = ESP.getEfuseMac();
  return (uint32_t)(m >> 24) ^ (uint32_t)m;
#elif defined(BOARD_RP2040)
  const char *s = rp2040.getChipID();
  uint32_t h = 2166136261u;
  while (*s) h = (h ^ (uint8_t)*s++) * 16777619u;
  return h;
#else
  return 0x5EED1234;
#endif
}

inline void reboot() {
#if defined(BOARD_RP2040)
  rp2040.reboot();
#else
  ESP.restart();
#endif
}

// UART для GPS
#if defined(BOARD_ESP32) && !defined(BB_SIM)
  inline HardwareSerial GpsSerial(2);
  inline void gpsSerialBegin() { GpsSerial.begin(GPS_BAUD, SERIAL_8N1, PIN_GPS_RX, PIN_GPS_TX); }
#elif defined(BOARD_ESP32S3)
  inline HardwareSerial GpsSerial(1);
  inline void gpsSerialBegin() { GpsSerial.begin(GPS_BAUD, SERIAL_8N1, PIN_GPS_RX, PIN_GPS_TX); }
#elif defined(BOARD_RP2040)
  #define GpsSerial Serial1
  inline void gpsSerialBegin() { Serial1.setRX(PIN_GPS_RX); Serial1.setTX(PIN_GPS_TX); Serial1.begin(GPS_BAUD); }
#else
  // sim и linux дают свой GpsSerial
  inline void gpsSerialBegin() { GpsSerial.begin(GPS_BAUD); }
#endif

inline bool fsBegin() {
#if defined(BOARD_ESPRESSIF) && !defined(BB_SIM)
  return LittleFS.begin(true);
#else
  return LittleFS.begin();
#endif
}
