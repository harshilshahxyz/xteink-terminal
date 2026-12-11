#pragma once
// Host stub: tests inject one touch event, then call loop()/handleTouch().
// A tap also reports its touch-down in the same update, as the real controller
// does for a quick tap between two polls. For Draw, tests set `snap` (contacts
// in panel pixels) and bump `frame` for each new controller frame.
#include <cstdint>
#include <initializer_list>
#include <utility>
class InputManager {
 public:
  struct TouchPoint {
    bool valid;
    uint16_t x;
    uint16_t y;
    unsigned long timestamp;
  };
  static constexpr uint8_t MAX_TOUCH_CONTACTS = 4;
  struct MultiTouchPoint {
    uint8_t id;
    TouchPoint point;
  };
  struct TouchSnapshot {
    uint8_t count;
    uint8_t reportedCount;
    bool idsStable;
    MultiTouchPoint points[MAX_TOUCH_CONTACTS];
  };

  static inline bool present = true;
  static inline bool tap = false, swipe = false, home = false, homeLong = false, pressed = false;
  static inline float tx = 0, ty = 0, sx = 0, sy = 0, ex = 0, ey = 0;
  static inline TouchSnapshot snap{};
  static inline unsigned long frame = 0;  // bump for every new frame in `snap`

  // Sets the contacts of the next controller frame (panel pixels).
  static void contacts(std::initializer_list<std::pair<int, int>> pts) {
    snap = TouchSnapshot{};
    frame++;
    for (const auto& p : pts) {
      if (snap.count == MAX_TOUCH_CONTACTS) break;
      MultiTouchPoint& m = snap.points[snap.count++];
      m.point = {true, (uint16_t)p.first, (uint16_t)p.second, frame};
    }
    snap.reportedCount = snap.count;
  }

  void begin() {}
  void update() {}
  bool hasTouch() const { return present; }
  bool isTouchPressed() const { return pressed || snap.count > 0; }
  void suppressTouchContact() {}
  TouchSnapshot getTouchSnapshot() const { return snap; }
  bool wasHomeKeyTapped() { bool r = home; home = false; return r; }
  bool wasHomeKeyLongPressed() { bool r = homeLong; homeLong = false; return r; }
  bool wasTouchPressedAt(float& x, float& y) const {
    if (tap) { x = tx; y = ty; return true; }
    if (swipe) { x = sx; y = sy; return true; }
    return false;
  }
  bool wasSwipe(float& a, float& b, float& c, float& d) {
    if (!swipe) return false;
    swipe = false; a = sx; b = sy; c = ex; d = ey; return true;
  }
  bool wasTouchTap(float& x, float& y) {
    if (!tap) return false;
    tap = false; x = tx; y = ty; return true;
  }
};
