#pragma once
#include <cstdint>
namespace BoardConfig {
struct Power { int8_t latch0 = 1; int8_t latch1 = -1; };
struct Profile { Power power; };
inline const Profile ACTIVE{};
inline void holdPowerRails() {}
}
