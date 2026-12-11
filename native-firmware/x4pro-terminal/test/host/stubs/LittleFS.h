#pragma once
// In-memory stand-in for the reader's file storage (LittleFS).
#include "Arduino.h"
#include <map>
class File {
 public:
  File() {}
  File(std::string* target, bool writing) : target(target), writing(writing), ok(true) { if (writing) target->clear(); }
  explicit operator bool() const { return ok; }
  size_t readBytes(char* out, size_t n) {
    if (!ok || writing) return 0;
    n = std::min(n, target->size() - pos);
    memcpy(out, target->data() + pos, n);
    pos += n;
    return n;
  }
  size_t print(const String& s) { if (!ok || !writing) return 0; *target += s.s; return s.s.size(); }
  size_t write(const uint8_t* b, size_t n) { if (!ok || !writing) return 0; target->append((const char*)b, n); return n; }
  size_t read(uint8_t* out, size_t n) { return readBytes((char*)out, n); }
  size_t size() const { return ok ? target->size() : 0; }
  void close() { ok = false; }
 private:
  std::string* target = nullptr;
  bool writing = false, ok = false;
  size_t pos = 0;
};
class LittleFSStub {
 public:
  static std::map<std::string, std::string>& files() { static std::map<std::string, std::string> m; return m; }
  static bool& mounts() { static bool ok = true; return ok; }  // tests can make begin() fail
  bool begin(bool = false) { return mounts(); }
  File open(const String& path, const char* mode = "r") {
    auto& m = files();
    const bool writing = mode && mode[0] == 'w';
    if (!writing && !m.count(path.s)) return File();
    return File(&m[path.s], writing);
  }
  bool exists(const String& path) { return files().count(path.s) > 0; }
  bool remove(const String& path) { return files().erase(path.s) > 0; }
};
static LittleFSStub LittleFS;
