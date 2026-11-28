#pragma once
#include "sim_core.h"
class HTTPClient {
public:
  void setTimeout(int) {}
  bool begin(const char *) { return false; }
  void addHeader(const char *, const char *) {}
  int POST(uint8_t *, size_t) { return -1; }
  void end() {}
};
