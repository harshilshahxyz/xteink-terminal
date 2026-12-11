#pragma once
#include <cstdint>
namespace BoardConfig {
struct Power { int8_t latch0 = 1; int8_t latch1 = -1; };
struct Display { int8_t rst = 14; };
struct Sd { int8_t powerEnable = 5; bool powerActiveHigh = false; };
struct Touch {
  int8_t irq = 10; int8_t reset = 4; int8_t powerEnable = 2; bool powerEnableActiveHigh = false;
  uint16_t rawMinX = 0, rawMaxX = 799, rawMinY = 0, rawMaxY = 479;  // panel pixels, as on the X4 Pro
};
struct Profile { Power power; Display display; Sd sd; Touch touch; };
inline const Profile ACTIVE{};
inline void holdPowerRails() {}
}
