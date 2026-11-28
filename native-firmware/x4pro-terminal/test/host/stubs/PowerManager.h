#pragma once
#include <cstdio>
#include <cstdlib>
namespace freeink {
struct PowerManager {
  static void powerDownRailsForSleep() {}
  [[noreturn]] static void deepSleepUntilPowerButton() { fprintf(stderr, "deep sleep\n"); throw 42; }
};
}
