#pragma once
#include <cstdint>
class BatteryMonitor {
 public:
  struct Status { bool supported = true, percentageKnown = true, millivoltsKnown = false, chargingKnown = true, externalPowerKnown = false; uint16_t percentage = 82, millivolts = 0; bool charging = false, externalPower = false; };
  static Status next;  // test harness sets this
  Status readStatus() const { return next; }
  static bool loadDesignCapacity() { return true; }
};
