// Минимальная обвязка Arduino/ESP32 для прогона скетча на ПК.
#pragma once
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <cstdarg>
#include <cmath>
#include <string>
#include <vector>
#include <map>
#include <algorithm>
#include <initializer_list>

using std::min;
using std::max;
using std::abs;

#define PROGMEM
#define F(x) x
#define HIGH 1
#define LOW 0
#define INPUT 0
#define OUTPUT 1
#define INPUT_PULLUP 2
#define CHANGE 3
#define constrain(amt, low, high) ((amt) < (low) ? (low) : ((amt) > (high) ? (high) : (amt)))
#define pgm_read_byte(p) (*(const uint8_t *)(p))

inline uint64_t simUs = 0;
inline uint32_t millis() { return (uint32_t)(simUs / 1000); }
inline uint32_t micros() { return (uint32_t)simUs; }
void simOnDelay(uint32_t ms);
inline void delay(uint32_t ms) { simUs += (uint64_t)ms * 1000; simOnDelay(ms); }
inline void delayMicroseconds(uint32_t us) { simUs += us; }
inline void pinMode(int, int) {}
inline void digitalWrite(int, int) {}
inline int digitalRead(int) { return HIGH; }
inline int analogRead(int) { return 2048; }
inline int digitalPinToInterrupt(int p) { return p; }
inline void attachInterrupt(int, void (*)(), int) {}
inline void detachInterrupt(int) {}

inline uint32_t simRand() {
  static uint32_t s = 0x9E3779B9u;
  s ^= s << 13; s ^= s >> 17; s ^= s << 5;
  return s;
}
inline float simRandF() { return (simRand() & 0xFFFFFF) / 16777216.0f; }

struct String {
  std::string s;
  String() {}
  String(const char *c) : s(c ? c : "") {}
  String(const std::string &c) : s(c) {}
  const char *c_str() const { return s.c_str(); }
  size_t length() const { return s.size(); }
  bool operator==(const char *o) const { return s == o; }
};

struct SimSerial {
  void begin(int) {}
  void setTxBufferSize(int) {}
  int available() { return 0; }
  int read() { return -1; }
  void write(const uint8_t *, int) {}
  void println(const char *) {}
  void printf(const char *, ...) {}
};
inline SimSerial Serial;

// GPS: строки NMEA выдумывает sim.cpp
std::string simNmea();
struct SimGps {
  std::string buf;
  uint32_t nextAt = 0;
  bool on = false;
  void begin(int) { on = true; }
  int available() {
    if (on && millis() >= nextAt) { buf += simNmea(); nextAt = millis() + 1000; }
    return (int)buf.size();
  }
  int read() { if (buf.empty()) return -1; char c = buf[0]; buf.erase(0, 1); return (uint8_t)c; }
};
inline SimGps GpsSerial;

struct SimEsp {
  uint32_t getFreeHeap() { return 96 * 1024 + 312; }
  void restart() { printf("restart requested\n"); }
};
inline SimEsp ESP;
