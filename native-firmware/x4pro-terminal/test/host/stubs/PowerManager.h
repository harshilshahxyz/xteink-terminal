#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
namespace freeink {
struct PowerManager {
  static inline uint64_t armedMask = 0;
  static void powerDownRailsForSleep() {}
  static void waitForPowerButtonRelease() {}
  static void armWakeOnPins(uint64_t mask, bool) { armedMask = mask; }
  [[noreturn]] static void deepSleep() { fprintf(stderr, "deep sleep (mask %llx)\n", (unsigned long long)armedMask); throw 43; }
  [[noreturn]] static void deepSleepUntilPowerButton() { armedMask = 1ULL << 3; fprintf(stderr, "deep sleep\n"); throw 42; }
};
}
