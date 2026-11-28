// CC1101 в симуляторе: уровень на частоте выдумывает sim.cpp.
#pragma once
#include "sim_core.h"

#define RADIOLIB_NC (-1)
#define RADIOLIB_ERR_NONE 0
float simSubRssi(float mhz);
extern bool simCcPresent;

struct Module { Module(int, int, int, int) {} };

class CC1101 {
  float f = 433.92f;
public:
  explicit CC1101(Module *) {}
  int begin(float freq, float, float, float, int, int) { f = freq; return simCcPresent ? 0 : -2; }
  int setOOK(bool) { return 0; }
  int receiveDirectAsync() { return 0; }
  int setFrequency(float mhz) { f = mhz; return 0; }
  float getRSSI() { return simSubRssi(f); }
  float freq() const { return f; }
};
