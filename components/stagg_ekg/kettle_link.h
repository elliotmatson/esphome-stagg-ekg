#pragma once
// Everything the component knows about the kettle: waking the link, tracking what it reports,
// sending commands until they are confirmed, and the low water shutoff.
// No ESPHome dependencies. tests/test_kettle_link.cpp runs it against a simulated kettle.

#include "fill_level.h"
#include "hold_timer.h"
#include "protocol.h"

#include <functional>

namespace esphome::stagg_ekg {

enum class Refusal : uint8_t { NONE, LINK_DOWN, OFF_BASE, LOW_WATER, OUT_OF_RANGE };

inline const char *refusal_text(Refusal refusal) {
  switch (refusal) {
    case Refusal::LINK_DOWN:
      return "the kettle isn't answering";
    case Refusal::OFF_BASE:
      return "the kettle is off its base";
    case Refusal::LOW_WATER:
      return "the low water shutoff tripped; lift the kettle to clear it";
    case Refusal::OUT_OF_RANGE:
      return "the temperature is out of range";
    default:
      return "";
  }
}

class KettleLink {
 public:
  enum class Event : uint8_t {
    LINK_UP,
    LINK_DOWN,
    COMMAND_FAILED,
    LOW_WATER,
    TARGET_RESTORED,
    TARGET_CHANGED,  // worth remembering, see saved_target()
  };

  std::function<void(const Frame &)> on_send;
  std::function<void(const Message &)> on_message;
  std::function<void(Event)> on_event;

  // --- settings
  void set_restore_target(bool restore) { this->restore_target_ = restore; }
  void set_saved_target(int fahrenheit) { this->saved_target_ = fahrenheit; }
  int saved_target() const { return this->saved_target_; }
  void set_shutoff(bool enabled) { this->shutoff_ = enabled; }
  bool shutoff() const { return this->shutoff_; }
  void set_fill_calibration(float heat, float offset) { this->fill_.set_calibration(heat, offset); }
  void set_rise_limit(float f_per_second) { this->rise_limit_ = f_per_second; }

  // --- driving it
  void receive(uint8_t byte, uint32_t now) {
    this->parser_.add(byte);
    this->last_byte_ = now;
    this->drain_(false, now);
  }

  void tick(uint32_t now) {
    if (now - this->last_byte_ >= 30)
      this->drain_(true, now);
    if (this->up_ && now - this->last_message_ > LINK_TIMEOUT)
      this->link_down_();
    this->tick_commands_(now);
  }

  // --- commands. NONE means accepted; the result shows up in the state once the kettle confirms.
  Refusal request_power(bool on) {
    if (!this->up_)
      return Refusal::LINK_DOWN;
    if (on) {
      if (this->low_water_)
        return Refusal::LOW_WATER;
      if (!this->flag(MSG_ON_BASE))
        return Refusal::OFF_BASE;
    }
    // Turning on from Home Assistant must not cancel a shutoff that is still being sent
    this->want_power_ = on;
    this->power_tries_ = on ? COMMAND_TRIES : OFF_TRIES;
    this->power_due_ = true;
    return Refusal::NONE;
  }

  Refusal request_target_f(float fahrenheit) {
    if (!this->up_)
      return Refusal::LINK_DOWN;
    if (!(fahrenheit >= MIN_TARGET_F - 0.5f && fahrenheit <= MAX_TARGET_F + 0.5f))  // false for NAN too
      return Refusal::OUT_OF_RANGE;
    this->restoring_ = false;  // a new target beats the remembered one
    this->want_target_ = (int) (fahrenheit + 0.5f);
    this->target_tries_ = COMMAND_TRIES;
    this->target_due_ = true;
    return Refusal::NONE;
  }

  // --- state
  bool up() const { return this->up_; }
  bool known(uint8_t type) const { return type < MSG_COUNT && this->values_[type] >= 0; }
  int value(uint8_t type) const { return type < MSG_COUNT ? this->values_[type] : -1; }
  bool flag(uint8_t type) const { return this->value(type) == 1; }
  bool low_water() const { return this->low_water_; }
  int hold_remaining(uint32_t now) { return this->hold_.remaining(now); }  // seconds, 0 = not running
  const FillLevel &fill() const { return this->fill_; }
  float rise_rate() const { return this->rise_.rate(); }
  bool rise_known() const { return this->heating_() && this->rise_.ready(); }
  bool shows_fahrenheit() const { return is_fahrenheit(this->values_[MSG_TARGET]); }

  // What to show: a command that is still being sent counts as done, so the UI doesn't jump back.
  bool on() const { return this->want_power_ >= 0 ? this->want_power_ == 1 : this->flag(MSG_POWER); }
  bool target_known() const { return this->want_target_ >= 0 || this->known(MSG_TARGET); }
  float target_f() const {
    return this->want_target_ >= 0 ? this->want_target_ : to_fahrenheit(this->values_[MSG_TARGET]);
  }
  bool water_known() const { return this->known(MSG_WATER) && this->flag(MSG_ON_BASE); }
  float water_f() const { return to_fahrenheit(this->values_[MSG_WATER]); }

 protected:
  static constexpr uint32_t LINK_TIMEOUT = 10000;
  static constexpr uint32_t COMMAND_SPACING = 1500;  // the kettle reports about once a second
  static constexpr int COMMAND_TRIES = 3;
  static constexpr int OFF_TRIES = 20;

  void event_(Event event) {
    if (this->on_event)
      this->on_event(event);
  }
  void send_(const Frame &frame) {
    if (this->on_send)
      this->on_send(frame);
  }
  bool heating_() const { return this->flag(MSG_POWER) && this->flag(MSG_ON_BASE); }

  void drain_(bool complete, uint32_t now) {
    Message message;
    while (this->parser_.next(message, complete))
      this->handle_(message, now);
  }

  void handle_(const Message &message, uint32_t now) {
    if (message.type == MSG_ASLEEP) {
      if (this->up_)
        this->link_down_();
      this->was_asleep_ = true;
      this->send_(wake_frame());
      return;
    }
    if (message.type >= MSG_COUNT)
      return;

    this->last_message_ = now;
    if (!this->up_) {
      this->up_ = true;
      // It falls asleep when it loses power, and that is also when it forgets its target
      this->restoring_ = this->was_asleep_ && this->restore_target_ && this->saved_target_ > 0;
      this->was_asleep_ = false;
      this->event_(Event::LINK_UP);
    }
    this->values_[message.type] = message.value();

    switch (message.type) {
      case MSG_POWER:
        if (this->want_power_ >= 0 && this->want_power_ == message.value())
          this->want_power_ = -1;
        if (!this->flag(MSG_POWER)) {
          this->rise_.reset();
          this->hold_.reset();
        } else if (this->low_water_ && this->shutoff_ && this->want_power_ < 0) {
          // Still on after every retry, or turned back on at the kettle without lifting it
          this->shut_off_();
        }
        break;
      case MSG_ON_BASE:
        if (!this->flag(MSG_ON_BASE)) {
          this->rise_.reset();
          this->fill_.reset();
          this->low_water_ = false;  // lifted: assume it gets refilled
        }
        break;
      case MSG_TARGET:
        this->handle_target_();
        break;
      case MSG_WATER:
        this->check_low_water_(now);
        if (this->known(MSG_TARGET)) {
          this->fill_.add(to_fahrenheit(message.value()), to_fahrenheit(this->values_[MSG_TARGET]), this->flag(MSG_POWER),
                          this->flag(MSG_ON_BASE), now);
        }
        break;
      case MSG_HOLD_COUNTDOWN:
        if (this->flag(MSG_POWER))
          this->hold_.report(message.value(), this->flag(MSG_HOLD), now);
        break;
      default:
        break;
    }
    if (this->on_message)
      this->on_message(message);
  }

  void handle_target_() {
    float reported = to_fahrenheit(this->values_[MSG_TARGET]);
    if (this->restoring_) {
      this->restoring_ = false;
      this->want_target_ = this->saved_target_;
      this->target_tries_ = COMMAND_TRIES;
      this->target_due_ = true;
      this->event_(Event::TARGET_RESTORED);
    }
    if (this->want_target_ >= 0) {
      float off_by = reported - this->want_target_;
      if (off_by > -1.0f && off_by < 1.0f)  // 1 C steps are 1.8 F apart
        this->want_target_ = -1;
    }
    if (this->want_target_ < 0) {
      int rounded = (int) (reported + 0.5f);
      if (rounded != this->saved_target_) {
        this->saved_target_ = rounded;
        this->event_(Event::TARGET_CHANGED);
      }
    }
  }

  void check_low_water_(uint32_t now) {
    if (!this->heating_())
      return;
    this->rise_.add(to_fahrenheit(this->values_[MSG_WATER]), now);
    if (!this->shutoff_ || this->low_water_ || !this->rise_.ready() || this->rise_.rate() < this->rise_limit_)
      return;
    this->low_water_ = true;
    this->want_target_ = -1;
    this->shut_off_();
    this->event_(Event::LOW_WATER);
  }

  void shut_off_() {
    this->want_power_ = 0;
    this->power_tries_ = OFF_TRIES;
    this->power_due_ = true;
  }

  void link_down_() {
    this->up_ = false;
    this->values_.fill(-1);
    this->want_power_ = this->want_target_ = -1;
    this->restoring_ = false;
    this->low_water_ = false;
    this->rise_.reset();
    this->fill_.reset();
    this->hold_.reset();
    this->event_(Event::LINK_DOWN);
  }

  void tick_commands_(uint32_t now) {
    if (!this->up_)
      return;
    // The target goes first, so a kettle that is about to be turned on heats to the right one
    if (this->want_target_ >= 0 && (this->target_due_ || now - this->target_sent_ >= COMMAND_SPACING)) {
      if (this->target_tries_-- <= 0) {
        this->want_target_ = -1;
        this->event_(Event::COMMAND_FAILED);
      } else if (this->known(MSG_TARGET)) {
        bool fahrenheit = this->shows_fahrenheit();
        float degrees = fahrenheit ? this->want_target_ : f_to_c(this->want_target_);
        this->send_(target_frame((uint8_t) (degrees + 0.5f), fahrenheit));
      }
      this->target_due_ = false;
      this->target_sent_ = now;
    }
    if (this->want_power_ >= 0 && (this->power_due_ || now - this->power_sent_ >= COMMAND_SPACING)) {
      bool blocked = this->want_power_ == 1 && (!this->flag(MSG_ON_BASE) || this->low_water_);
      if (blocked || this->power_tries_-- <= 0) {
        this->want_power_ = -1;
        this->event_(Event::COMMAND_FAILED);
      } else {
        this->send_(power_frame(this->want_power_ == 1));
      }
      this->power_due_ = false;
      this->power_sent_ = now;
    }
  }

  Parser parser_;
  RiseRate rise_;
  FillLevel fill_;
  HoldTimer hold_;
  std::array<int, MSG_COUNT> values_ = [] {
    std::array<int, MSG_COUNT> values;
    values.fill(-1);
    return values;
  }();

  uint32_t last_byte_{0};
  uint32_t last_message_{0};
  uint32_t target_sent_{0};
  uint32_t power_sent_{0};
  float rise_limit_{3.0f};
  int want_target_{-1};   // F, -1 = nothing pending
  int want_power_{-1};    // -1 = nothing pending
  int saved_target_{-1};  // F, the last target the kettle confirmed
  int target_tries_{0};
  int power_tries_{0};
  bool target_due_{false};
  bool power_due_{false};
  bool up_{false};
  bool was_asleep_{false};
  bool restore_target_{true};
  bool restoring_{false};
  bool shutoff_{false};
  bool low_water_{false};
};

}  // namespace esphome::stagg_ekg
