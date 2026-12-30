#pragma once
// Wire format of the CON4 "bluetooth" connector: 9600 baud, 8N1.
//
//   EF <type> <1 or 2 payload bytes> <even sum> <odd sum>
//
// The two sums add up alternate bytes of everything before them, EF included.
// See docs/PROTOCOL.md. No ESPHome dependencies, so tests/ can run it on a PC.

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace esphome::stagg_ekg {

enum MessageType : uint8_t {
  MSG_POWER = 0x00,           // 1 = on
  MSG_HOLD = 0x01,            // hold switch, 1 = on
  MSG_TARGET = 0x02,          // degrees, unit
  MSG_WATER = 0x03,           // degrees, unit. Frozen while the kettle is off its base
  MSG_HOLD_COUNTDOWN = 0x04,  // seconds, low byte first
  MSG_STOPWATCH = 0x05,       // seconds, low byte first. FFFF = not running
  MSG_TARGET_REACHED = 0x06,  // 1 once the water has reached the target
  MSG_UNKNOWN_07 = 0x07,
  MSG_ON_BASE = 0x08,  // 1 = on its base
  MSG_COUNT = 0x09,
  MSG_ASLEEP = 0x0A,  // sent every 3 s, instead of everything else, until something answers
};

static constexpr uint8_t FRAME_START = 0xEF;
static constexpr uint8_t UNIT_F = 0x01;
static constexpr uint8_t MIN_TARGET_F = 104;
static constexpr uint8_t MAX_TARGET_F = 212;
static constexpr int STOPWATCH_OFF = 0xFFFF;

using Frame = std::vector<uint8_t>;

inline void add_checksum(Frame &frame, size_t from = 0) {
  uint8_t even = 0, odd = 0;
  for (size_t i = from; i < frame.size(); i++)
    ((i - from) & 1 ? odd : even) += frame[i];
  frame.push_back(even);
  frame.push_back(odd);
}

inline Frame build_frame(uint8_t type, std::initializer_list<uint8_t> payload) {
  Frame frame{FRAME_START, type};
  frame.insert(frame.end(), payload.begin(), payload.end());
  add_checksum(frame);
  return frame;
}

inline Frame power_frame(bool on) { return build_frame(MSG_POWER, {(uint8_t) on}); }

// The kettle reads the number in whatever unit its C/F switch is set to and ignores the unit byte.
inline Frame target_frame(uint8_t degrees, bool fahrenheit) { return build_frame(0x01, {degrees, (uint8_t) fahrenheit}); }

struct Message {
  uint8_t type;
  uint8_t payload[2];
  uint8_t length;
  int value() const { return this->payload[0] | (this->length > 1 ? this->payload[1] << 8 : 0); }
};

inline uint8_t payload_length(uint8_t type) { return type >= MSG_TARGET && type <= MSG_STOPWATCH ? 2 : 1; }

// Temperature messages keep the unit in the high byte.
inline bool is_fahrenheit(int value) { return (value >> 8) == UNIT_F; }
inline float to_fahrenheit(int value) {
  float degrees = value & 0xFF;
  return is_fahrenheit(value) ? degrees : degrees * 1.8f + 32.0f;
}
inline float f_to_c(float f) { return (f - 32.0f) / 1.8f; }
inline float c_to_f(float c) { return c * 1.8f + 32.0f; }

// Finds valid messages in a byte stream that can start anywhere and arrive in pieces.
class Parser {
 public:
  void add(uint8_t byte) {
    if (this->size_ == this->buffer_.size())
      this->drop_(1);
    this->buffer_[this->size_++] = byte;
  }
  void clear() { this->size_ = 0; }

  // Gets the next message. With `complete` set, no more bytes are coming for now, so a
  // half-received message is thrown away instead of waited for.
  bool next(Message &message, bool complete) {
    while (this->size_ > 0) {
      if (this->buffer_[0] != FRAME_START) {
        this->drop_(1);
        continue;
      }
      if (this->size_ < 2) {
        if (complete)
          this->size_ = 0;
        return false;
      }
      size_t length = 2 + payload_length(this->buffer_[1]) + 2;
      if (this->size_ < length) {
        if (!complete)
          return false;
        this->drop_(1);
        continue;
      }
      uint8_t even = 0, odd = 0;
      for (size_t i = 0; i < length - 2; i++)
        (i & 1 ? odd : even) += this->buffer_[i];
      if (even != this->buffer_[length - 2] || odd != this->buffer_[length - 1]) {
        this->drop_(1);
        continue;
      }
      message.type = this->buffer_[1];
      message.length = length - 4;
      message.payload[0] = this->buffer_[2];
      message.payload[1] = message.length > 1 ? this->buffer_[3] : 0;
      this->drop_(length);
      return true;
    }
    return false;
  }

 protected:
  void drop_(size_t count) {
    for (size_t i = count; i < this->size_; i++)
      this->buffer_[i - count] = this->buffer_[i];
    this->size_ -= count;
  }
  std::array<uint8_t, 64> buffer_{};
  size_t size_{0};
};

// The kettle only starts talking once it has heard one of these: EF 08 DE .. EF 08 FF, then
// EF 09 00 .. EF 09 47. It has woken around EF 09 00 .. EF 09 11 every time, but which one does
// it hasn't been pinned down, so all of them are sent until it answers.
static constexpr int WAKE_FRAMES = 0x22 + 0x48;
inline Frame wake_frame(int index) {
  return index < 0x22 ? build_frame(0x08, {(uint8_t) (0xDE + index)}) : build_frame(0x09, {(uint8_t) (index - 0x22)});
}

// How fast the water is warming up, in F per second, over about 5 seconds.
class RiseRate {
 public:
  void reset() { this->count_ = 0; }
  void add(float fahrenheit, uint32_t now) {
    if (this->count_ > 0 && now - this->times_[this->count_ - 1] > 3000)
      this->count_ = 0;  // a gap: start over
    if (this->count_ == SAMPLES) {
      for (int i = 1; i < SAMPLES; i++) {
        this->temps_[i - 1] = this->temps_[i];
        this->times_[i - 1] = this->times_[i];
      }
      this->count_--;
    }
    this->temps_[this->count_] = fahrenheit;
    this->times_[this->count_++] = now;
  }
  bool ready() const { return this->count_ == SAMPLES && this->times_[SAMPLES - 1] - this->times_[0] >= 3000; }
  float rate() const {
    if (!this->ready())
      return 0.0f;
    return (this->temps_[SAMPLES - 1] - this->temps_[0]) * 1000.0f / (this->times_[SAMPLES - 1] - this->times_[0]);
  }

 protected:
  static constexpr int SAMPLES = 6;
  float temps_[SAMPLES];
  uint32_t times_[SAMPLES];
  int count_{0};
};

}  // namespace esphome::stagg_ekg
