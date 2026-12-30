#pragma once
// Time left keeping the water warm. The kettle starts it again every time it is lifted, so this keeps
// counting by itself until the kettle's own timer is running again. No ESPHome dependencies.

#include <cstdint>
#include <cstdio>
#include <string>

namespace esphome::stagg_ekg {

class HoldTimer {
 public:
  void reset() { this->running_ = false; }

  // Call for every countdown the kettle reports. It says 0 while heating, and jumps back to the
  // full time and stays there once the time is up.
  void report(int seconds, bool hold, uint32_t now) {
    if (seconds > 0 && seconds != (hold ? 3600 : 300)) {
      this->running_ = true;
      this->end_ = now + seconds * 1000u;
    }
  }

  // Seconds, 0 = not running
  int remaining(uint32_t now) {
    int32_t left = (int32_t) (this->end_ - now);
    if (!this->running_ || left <= 0) {
      this->running_ = false;
      return 0;
    }
    return (left + 999) / 1000;
  }

 protected:
  bool running_{false};
  uint32_t end_{0};
};

// 344 -> "5:44", 3600 -> "1:00:00", below 0 -> "Off"
inline std::string clock_text(int seconds) {
  if (seconds < 0)
    return "Off";
  char text[16];
  if (seconds < 3600) {
    snprintf(text, sizeof(text), "%d:%02d", seconds / 60, seconds % 60);
  } else {
    snprintf(text, sizeof(text), "%d:%02d:%02d", seconds / 3600, seconds / 60 % 60, seconds % 60);
  }
  return text;
}

}  // namespace esphome::stagg_ekg
