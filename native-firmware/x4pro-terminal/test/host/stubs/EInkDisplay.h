#pragma once
#include <cstdint>
class EInkDisplay {
 public:
  enum RefreshMode { FULL_REFRESH, HALF_REFRESH, FAST_REFRESH };
  EInkDisplay(int, int, int, int, int, int) {}
  uint8_t fb[48000];
  int refreshes = 0, fullRefreshes = 0;
  void begin() {} bool framebufferReady() const { return true; }
  const char* getControllerName() const { return "SSD1677"; }
  bool supportsAsyncRefresh() const { return true; }
  uint8_t* getFrameBuffer() { return fb; } uint32_t getBufferSize() const { return 48000; }
  void displayBuffer(RefreshMode m) { refreshes++; if (m == FULL_REFRESH) fullRefreshes++; }
  void displayBufferAsync(RefreshMode m) { displayBuffer(m); }
  bool refreshBusy() const { return false; } void waitRefreshComplete() {} void deepSleep() {}
};
