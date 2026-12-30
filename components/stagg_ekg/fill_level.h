#pragma once
// Estimates how much water is in the kettle from how fast it heats: twice the water, half the speed.
// Calibrated on a 120 V kettle with 300 g and 900 g of water, then checked with 500 g.
//
// It would rather say "unknown" than guess. An estimate needs a steady stretch of heating, and it is
// dropped when the kettle is lifted, when the temperature falls suddenly (water was added), or once the
// water has cooled so far that adding more wouldn't show. No ESPHome dependencies.

#include <cmath>
#include <cstdint>

namespace esphome::stagg_ekg {

class FillLevel {
 public:
  static constexpr float CAPACITY = 900.0f;  // g

  // grams = heat / (F per second) + offset
  void set_calibration(float heat, float offset) {
    this->heat_ = heat;
    this->offset_ = offset;
  }

  bool known() const { return this->grams_ > 0; }
  float grams() const { return this->grams_; }
  float percent() const { return std::fmin(100.0f, std::round(this->grams_ / CAPACITY * 100.0f)); }

  void reset() {
    this->grams_ = 0;
    this->restart_();
  }

  // Call for every temperature the kettle reports, about once a second. All temperatures in F.
  void add(float water, float target, bool power, bool on_base, uint32_t now) {
    if (!on_base) {
      this->reset();
      return;
    }
    if (this->recent_count_ > 0 && now - this->last_ > MAX_GAP)
      this->reset();
    this->last_ = now;

    if (this->fell_(water)) {
      this->reset();
      this->remember_(water);
    }
    if (!power) {
      this->stop_();
      if (water < TOO_COOL)
        this->grams_ = 0;
      return;
    }
    if (!this->heating_) {
      this->heating_ = true;
      this->start_ = water;
    }
    // The reading lags the heater by about 20 s, and the kettle eases off just before its target
    if (water > target - EASE_OFF)
      this->finished_ = true;  // keep the estimate: staying hot or cooling slowly says nothing new
    if (this->finished_ || water < this->start_ + SETTLE)
      return;
    this->fit_(water, now);
  }

 protected:
  static constexpr uint32_t MAX_GAP = 5000;
  static constexpr float TOO_COOL = 100.0f;
  static constexpr float SETTLE = 25.0f;
  static constexpr float EASE_OFF = 12.0f;
  static constexpr float MIN_SPAN = 25.0f;
  static constexpr float MAX_SCATTER = 2.5f;  // F off a straight line. Steady heating stays under 1.5
  static constexpr float SUDDEN_DROP = 4.0f;  // F in 15 s. Cooling by itself takes 40 s or more
  static constexpr int RECENT = 15;

  void stop_() {
    this->heating_ = false;
    this->finished_ = false;
    this->n_ = 0;
  }
  void restart_() {
    this->stop_();
    this->recent_count_ = this->recent_next_ = 0;
  }

  void remember_(float water) {
    this->recent_[this->recent_next_] = water;
    this->recent_next_ = (this->recent_next_ + 1) % RECENT;
    if (this->recent_count_ < RECENT)
      this->recent_count_++;
  }
  bool fell_(float water) {
    this->remember_(water);
    for (int i = 0; i < this->recent_count_; i++) {
      if (this->recent_[i] - water >= SUDDEN_DROP)
        return true;
    }
    return false;
  }

  // Least squares line through time and temperature, kept as running means
  void fit_(float water, uint32_t now) {
    if (this->n_ == 0) {
      this->first_ = now;
      this->low_ = water;
      this->mean_t_ = this->mean_w_ = this->tt_ = this->tw_ = this->ww_ = 0;
    }
    float t = (now - this->first_) / 1000.0f;
    this->n_++;
    float dt = t - this->mean_t_, dw = water - this->mean_w_;
    this->mean_t_ += dt / this->n_;
    this->mean_w_ += dw / this->n_;
    this->tt_ += dt * (t - this->mean_t_);
    this->tw_ += dt * (water - this->mean_w_);
    this->ww_ += dw * (water - this->mean_w_);
    if (water - this->low_ < MIN_SPAN || this->tt_ <= 0 || this->tw_ <= 0)
      return;

    float rate = this->tw_ / this->tt_;
    float scatter = std::sqrt(std::fmax(0.0f, (this->ww_ - rate * this->tw_) / this->n_));
    float grams = std::round((this->heat_ / rate + this->offset_) / 10.0f) * 10.0f;
    bool plausible = scatter <= MAX_SCATTER && grams >= 50.0f && grams <= CAPACITY * 1.2f;
    this->grams_ = plausible ? std::fmin(grams, CAPACITY) : 0;
  }

  float heat_{470.0f};
  float offset_{6.0f};
  float grams_{0};  // 0 = unknown

  float recent_[RECENT];
  int recent_count_{0};
  int recent_next_{0};
  uint32_t last_{0};

  bool heating_{false};
  bool finished_{false};
  float start_{0};
  float low_{0};
  uint32_t first_{0};
  int n_{0};
  float mean_t_{0}, mean_w_{0}, tt_{0}, tw_{0}, ww_{0};
};

}  // namespace esphome::stagg_ekg
