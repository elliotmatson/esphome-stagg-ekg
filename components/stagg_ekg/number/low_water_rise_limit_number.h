#pragma once

#include "../stagg_ekg.h"

#include "esphome/components/number/number.h"
#include "esphome/core/component.h"
#include "esphome/core/preferences.h"

namespace esphome::stagg_ekg {

class LowWaterRiseLimitNumber : public number::Number, public Component, public Parented<StaggEKG> {
 public:
  void set_initial_value(float value) { this->initial_value_ = value; }
  void set_celsius(bool celsius) { this->celsius_ = celsius; }

  void setup() override {
    // Stored in F/s, so changing the unit in YAML doesn't change what the saved number means
    this->pref_ = global_preferences->make_preference<float>(fnv1_hash("stagg_ekg_rise_limit"), true);
    float limit_f = this->to_f_(this->initial_value_);
    float saved;
    if (this->pref_.load(&saved) && saved >= 1.0f && saved <= 7.0f)
      limit_f = saved;
    this->parent_->get_link().set_rise_limit(limit_f);
    this->publish_state(this->celsius_ ? limit_f / 1.8f : limit_f);
  }

 protected:
  void control(float value) override {
    float limit_f = this->to_f_(value);
    this->pref_.save(&limit_f);
    this->parent_->get_link().set_rise_limit(limit_f);
    this->publish_state(value);
  }
  float to_f_(float value) const { return this->celsius_ ? value * 1.8f : value; }

  ESPPreferenceObject pref_;
  float initial_value_{1.7f};
  bool celsius_{true};
};

}  // namespace esphome::stagg_ekg
