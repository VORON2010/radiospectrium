#pragma once
#include "sim_core.h"

enum { RF24_1MBPS, RF24_2MBPS, RF24_250KBPS };
enum { RF24_PA_MIN, RF24_PA_LOW, RF24_PA_HIGH, RF24_PA_MAX };

float simRfOccupancy(int mhz);   // доля времени, когда на канале больше -64 дБм
extern bool simNrfPresent;

class RF24 {
  int ch = 0;
public:
  RF24(int, int) {}
  bool begin() { return simNrfPresent; }
  bool isChipConnected() { return simNrfPresent; }
  bool isPVariant() { return true; }
  void setAutoAck(bool) {}
  void disableCRC() {}
  void setRetries(int, int) {}
  void setDataRate(int) {}
  void setPALevel(int) {}
  void startListening() {}
  void ce(bool) {}
  void setChannel(uint8_t c) { ch = c; }
  bool testRPD() { return simRandF() < simRfOccupancy(ch); }
};
