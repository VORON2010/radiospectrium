// Сайт в симуляторе не поднимаем, нужен только интерфейс.
#pragma once
#include "WiFi.h"
#include "LittleFS.h"
#include <functional>

enum { HTTP_ANY, HTTP_GET, HTTP_POST };
#define CONTENT_LENGTH_UNKNOWN ((size_t)-1)

class WebServer {
public:
  WebServer(int) {}
  void on(const char *, std::function<void()>) {}
  void on(const char *, int, std::function<void()>) {}
  void onNotFound(std::function<void()>) {}
  void begin() {}
  void handleClient() {}
  void send(int, const char *, const char *) {}
  void send_P(int, const char *, const char *) {}
  void sendHeader(const char *, const char *) {}
  void setContentLength(size_t) {}
  void sendContent(const char *, size_t) {}
  void sendContent(const char *) {}
  bool hasArg(const char *) { return false; }
  String arg(const char *) { return String(); }
  size_t streamFile(File &, const char *) { return 0; }
};
