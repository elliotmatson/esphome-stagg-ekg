#include "stagg_water_heater.h"

#include "esphome/core/log.h"

#include <cmath>

namespace esphome::stagg_ekg {

static const char *const TAG = "stagg_ekg.water_heater";

static bool same(float a, float b) { return a == b || (std::isnan(a) && std::isnan(b)); }

void StaggWaterHeater::setup() {
  this->parent_->add_on_update_callback([this]() { this->update_(); });
}

water_heater::WaterHeaterTraits StaggWaterHeater::traits() {
  water_heater::WaterHeaterTraits traits;
  traits.set_supports_current_temperature(true);
  traits.add_feature_flags(water_heater::WATER_HEATER_SUPPORTS_TARGET_TEMPERATURE |
                           water_heater::WATER_HEATER_SUPPORTS_ON_OFF);
  traits.set_temperature_unit(this->unit_);
  traits.set_min_temperature(this->from_f_(MIN_TARGET_F));
  traits.set_max_temperature(this->from_f_(MAX_TARGET_F));
  traits.set_target_temperature_step(1.0f);
  return traits;
}

void StaggWaterHeater::control(const water_heater::WaterHeaterCall &call) {
  float target = call.get_target_temperature();
  if (!std::isnan(target))
    this->parent_->request_target_f(this->fahrenheit_() ? target : c_to_f(target));

  optional<bool> on = call.get_on();
  if (on.has_value()) {
    this->parent_->request_power(*on);
  } else if (call.get_mode().has_value()) {
    this->parent_->request_power(*call.get_mode() != water_heater::WATER_HEATER_MODE_OFF);
  }
}

void StaggWaterHeater::update_() {
  const KettleLink &link = this->parent_->get_link();
  float water = link.water_known() ? this->from_f_(link.water_f()) : NAN;
  float target = link.target_known() ? this->from_f_(link.target_f()) : NAN;
  // Home Assistant shows the mode as the entity's state, so a plain on/off flag isn't enough
  auto mode = link.on() ? water_heater::WATER_HEATER_MODE_ELECTRIC : water_heater::WATER_HEATER_MODE_OFF;

  if (this->has_state() && same(water, this->current_temperature_) && same(target, this->target_temperature_) &&
      mode == this->mode_)
    return;
  this->current_temperature_ = water;
  this->target_temperature_ = target;
  this->mode_ = mode;
  this->set_state_flag_(water_heater::WATER_HEATER_STATE_ON, link.on());
  this->publish_state();
}

void StaggWaterHeater::dump_config() { LOG_WATER_HEATER("", "Stagg EKG Water Heater", this); }

}  // namespace esphome::stagg_ekg
