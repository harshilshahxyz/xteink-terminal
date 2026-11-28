#pragma once
// Minimal host-side Arduino shim: just enough to compile and render main.cpp.
#include <cstdint>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdarg>
#include <cctype>
#include <cmath>
#define radians(d) ((d)*0.017453292519943295)
#include <string>
#include <algorithm>
#include <functional>
#include <chrono>
#include <thread>
using std::min; using std::max;
typedef bool boolean; typedef uint8_t byte;
#define PROGMEM
#define F(x) x
#define HIGH 1
#define LOW 0
#define INPUT 0
#define OUTPUT 1
#define INPUT_PULLUP 2
#ifndef constrain
#define constrain(amt,low,high) ((amt)<(low)?(low):((amt)>(high)?(high):(amt)))
#endif
class __FlashStringHelper;
unsigned long millis();
inline void delay(unsigned long) {}
inline void pinMode(int, int) {}
int digitalRead(int pin);
inline void digitalWrite(int, int) {}
class String {
 public:
  std::string s;
  String() {}
  String(const char* c) : s(c ? c : "") {}
  String(const std::string& x) : s(x) {}
  String(char c) : s(1, c) {}
  String(int v) : s(std::to_string(v)) {}
  String(unsigned v) : s(std::to_string(v)) {}
  String(long v) : s(std::to_string(v)) {}
  String(unsigned long v) : s(std::to_string(v)) {}
  String(unsigned char v) : s(std::to_string((int)v)) {}
  const char* c_str() const { return s.c_str(); }
  unsigned length() const { return s.size(); }
  void reserve(size_t n) { s.reserve(n); }
  char operator[](unsigned i) const { return i < s.size() ? s[i] : 0; }
  char& operator[](unsigned i) { return s[i]; }
  String& operator+=(const String& o) { s += o.s; return *this; }
  String& operator+=(const char* o) { s += o; return *this; }
  String& operator+=(char c) { s += c; return *this; }
  bool concat(const char* o) { s += o; return true; }
  bool concat(const char* o, size_t n) { s.append(o, n); return true; }
  bool concat(char c) { s += c; return true; }
  bool operator==(const String& o) const { return s == o.s; }
  bool operator!=(const String& o) const { return s != o.s; }
  bool operator==(const char* o) const { return s == o; }
  bool operator!=(const char* o) const { return s != o; }
  bool operator<(const String& o) const { return s < o.s; }
  String substring(unsigned a) const { return a >= s.size() ? String() : String(s.substr(a)); }
  String substring(unsigned a, unsigned b) const { if (a > b) std::swap(a, b); if (a >= s.size()) return String(); return String(s.substr(a, b - a)); }
  int indexOf(char c, unsigned from = 0) const { auto p = s.find(c, from); return p == std::string::npos ? -1 : (int)p; }
  int indexOf(const String& t, unsigned from = 0) const { auto p = s.find(t.s, from); return p == std::string::npos ? -1 : (int)p; }
  int lastIndexOf(char c) const { auto p = s.rfind(c); return p == std::string::npos ? -1 : (int)p; }
  int lastIndexOf(char c, unsigned from) const { auto p = s.rfind(c, from); return p == std::string::npos ? -1 : (int)p; }
  void replace(const String& a, const String& b) { if (a.s.empty()) return; size_t p = 0; while ((p = s.find(a.s, p)) != std::string::npos) { s.replace(p, a.s.size(), b.s); p += b.s.size(); } }
  void trim() { size_t b = 0, e = s.size(); while (b < e && isspace((unsigned char)s[b])) b++; while (e > b && isspace((unsigned char)s[e - 1])) e--; s = s.substr(b, e - b); }
  bool startsWith(const String& p) const { return s.rfind(p.s, 0) == 0; }
  bool endsWith(const String& p) const { return s.size() >= p.s.size() && s.compare(s.size() - p.s.size(), p.s.size(), p.s) == 0; }
  bool equalsIgnoreCase(const String& o) const { if (s.size() != o.s.size()) return false; for (size_t i = 0; i < s.size(); i++) if (tolower(s[i]) != tolower(o.s[i])) return false; return true; }
  int toInt() const { return atoi(s.c_str()); }
};
inline String operator+(const String& a, const String& b) { String r(a); r += b; return r; }
inline String operator+(const String& a, const char* b) { String r(a); r += b; return r; }
inline String operator+(const char* a, const String& b) { String r(a); r += b; return r; }
inline String operator+(const String& a, char b) { String r(a); r += b; return r; }
#include "Print.h"
struct SerialStub : public Print {
  void begin(unsigned long) {}
  size_t write(uint8_t c) override { return fputc(c, stderr) == EOF ? 0 : 1; }
  int printf(const char* f, ...) { va_list a; va_start(a, f); int n = vfprintf(stderr, f, a); va_end(a); return n; }
};
extern SerialStub Serial;
struct EspStub { [[noreturn]] void restart() { fprintf(stderr, "ESP.restart()\n"); exit(3); } };
extern EspStub ESP;
