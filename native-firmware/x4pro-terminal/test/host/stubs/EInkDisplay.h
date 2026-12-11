#pragma once
#include <cstdint>
class EInkDisplay {
 public:
  enum RefreshMode { FULL_REFRESH, HALF_REFRESH, FAST_REFRESH };
  EInkDisplay(int, int, int, int, int, int) {}
  uint8_t fb[48000];
  int refreshes = 0, fullRefreshes = 0;
  void begin() {} bool framebufferReady() const { return true; }
  static inline const char* controller = "SSD1677";  // tests set "UC8279" for windowed refreshes
  const char* getControllerName() const { return controller; }
  bool supportsAsyncRefresh() const { return true; }
  uint8_t* getFrameBuffer() { return fb; } uint32_t getBufferSize() const { return 48000; }
  void displayBuffer(RefreshMode m) { refreshes++; if (m == FULL_REFRESH) fullRefreshes++; }
  int windows = 0; uint16_t winX = 0, winY = 0, winW = 0, winH = 0;
  void displayWindow(uint16_t x, uint16_t y, uint16_t w, uint16_t h, bool = false) {
    refreshes++; windows++; winX = x; winY = y; winW = w; winH = h;
  }
  void displayBufferAsync(RefreshMode m) { displayBuffer(m); }
  bool refreshBusy() const { return false; } void waitRefreshComplete() {} void deepSleep() {}
};
