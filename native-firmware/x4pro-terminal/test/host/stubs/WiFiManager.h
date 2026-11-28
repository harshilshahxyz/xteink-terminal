#pragma once
#include "Arduino.h"
class WiFiManager {
 public:
  void setConfigPortalTimeout(int) {}
  void setAPCallback(std::function<void(WiFiManager*)>) {}
  bool autoConnect(const char*) { return true; }
  bool startConfigPortal(const char*) { return true; }
  void resetSettings() {}
};
