#pragma once
#include "Arduino.h"
#include <map>
class Preferences {
 public:
  static std::map<std::string, std::string>& store() { static std::map<std::string, std::string> m; return m; }
  bool begin(const char*, bool) { return true; } void end() {}
  uint8_t getUChar(const char* k, uint8_t d) { auto& m = store(); return m.count(k) ? (uint8_t)std::stoi(m[k]) : d; }
  void putUChar(const char* k, uint8_t v) { store()[k] = std::to_string(v); }
  bool getBool(const char* k, bool d) { auto& m = store(); return m.count(k) ? m[k] == "1" : d; }
  void putBool(const char* k, bool v) { store()[k] = v ? "1" : "0"; }
  int16_t getShort(const char* k, int16_t d) { auto& m = store(); return m.count(k) ? (int16_t)std::stoi(m[k]) : d; }
  void putShort(const char* k, int16_t v) { store()[k] = std::to_string(v); }
  uint16_t getUShort(const char* k, uint16_t d) { auto& m = store(); return m.count(k) ? (uint16_t)std::stoi(m[k]) : d; }
  void putUShort(const char* k, uint16_t v) { store()[k] = std::to_string(v); }
  String getString(const char* k, const char* d) { auto& m = store(); return m.count(k) ? String(m[k]) : String(d); }
  void putString(const char* k, const String& v) { store()[k] = v.s; }
};
