// Файловая система в памяти.
#pragma once
#include "sim_core.h"

inline std::map<std::string, std::vector<uint8_t>> simFiles;

class File {
  std::string path;
  size_t pos = 0;
  bool ok = false;
public:
  File() {}
  File(const std::string &p, bool o) : path(p), ok(o) {}
  explicit operator bool() const { return ok; }
  size_t size() const { return ok ? simFiles[path].size() : 0; }
  bool seek(size_t p) { pos = p; return true; }
  int read(uint8_t *b, size_t n) {
    auto &f = simFiles[path];
    size_t k = pos < f.size() ? min(n, f.size() - pos) : 0;
    memcpy(b, f.data() + pos, k);
    pos += k;
    return (int)k;
  }
  size_t write(const uint8_t *b, size_t n) {
    auto &f = simFiles[path];
    if (pos > f.size()) pos = f.size();
    if (pos + n > f.size()) f.resize(pos + n);
    memcpy(f.data() + pos, b, n);
    pos += n;
    return n;
  }
  void close() { ok = false; }
};

struct SimFS {
  bool begin(bool = false) { return true; }
  File open(const char *p, const char *mode) {
    std::string m = mode;
    if (m == "r") return simFiles.count(p) ? File(p, true) : File();
    if (m == "w") simFiles[p].clear();
    File f(p, true);
    if (m == "a") f.seek(simFiles[p].size());
    return f;
  }
  bool remove(const char *p) { return simFiles.erase(p) > 0; }
  bool rename(const char *a, const char *b) {
    if (!simFiles.count(a)) return false;
    simFiles[b] = simFiles[a];
    simFiles.erase(a);
    return true;
  }
};
inline SimFS LittleFS;
