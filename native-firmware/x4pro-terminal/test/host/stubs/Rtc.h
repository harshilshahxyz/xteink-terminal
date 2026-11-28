#pragma once
#include <cstdint>
namespace freeink {
class Rtc {
 public:
  struct DateTime { uint16_t year = 2000; uint8_t month = 1, day = 1, hour = 0, minute = 0, second = 0, weekday = 0; };
  bool begin() { return true; } bool present() const { return true; }
  bool now(DateTime& o) { o = last; return last.year > 2000; }
  bool set(const DateTime& d) { last = d; return true; }
  DateTime last;
};
}
using Rtc = freeink::Rtc;
