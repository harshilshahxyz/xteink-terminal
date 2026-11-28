#pragma once
#include "IPAddress_stub.h"
enum { WIFI_STA = 1, WIFI_OFF = 0 };
enum { WL_CONNECTED = 3 };
struct WiFiStub {
  void mode(int) {} void setHostname(const char*) {} void setSleep(bool) {}
  IPAddress localIP() { return {}; } int RSSI() { return -58; } int status() { return WL_CONNECTED; }
  void reconnect() {} void disconnect(bool) {}
};
extern WiFiStub WiFi;
