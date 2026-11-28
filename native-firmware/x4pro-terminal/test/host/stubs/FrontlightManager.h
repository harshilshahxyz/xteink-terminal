#pragma once
#include <cstdint>
// Host stub: records what the firmware asked the LEDs to do.
class FrontlightManager {
 public:
  static inline bool isPresent = true;
  static inline int duty = -1, warm = -1, parked = 0;
  void begin() {}
  bool present() const { return isPresent; }
  void setBrightness(uint8_t p) { duty = p; }
  void setColorTemperature(uint8_t w) { warm = w; }
  void prepareForDeepSleep() { parked++; duty = 0; }
};
