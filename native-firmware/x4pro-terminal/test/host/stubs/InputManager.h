#pragma once
// Host stub: tests inject one touch event, then call loop()/handleTouch().
class InputManager {
 public:
  static inline bool present = true;
  static inline bool tap = false, swipe = false, home = false, homeLong = false, pressed = false;
  static inline float tx = 0, ty = 0, sx = 0, sy = 0, ex = 0, ey = 0;
  void begin() {}
  void update() {}
  bool hasTouch() const { return present; }
  bool isTouchPressed() const { return pressed; }
  void suppressTouchContact() {}
  bool wasHomeKeyTapped() { bool r = home; home = false; return r; }
  bool wasHomeKeyLongPressed() { bool r = homeLong; homeLong = false; return r; }
  bool wasSwipe(float& a, float& b, float& c, float& d) {
    if (!swipe) return false;
    swipe = false; a = sx; b = sy; c = ex; d = ey; return true;
  }
  bool wasTouchTap(float& x, float& y) {
    if (!tap) return false;
    tap = false; x = tx; y = ty; return true;
  }
};
