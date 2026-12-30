#pragma once

#include "../stagg_ekg.h"

#include "esphome/components/water_heater/water_heater.h"
#include "esphome/core/component.h"

namespace esphome::stagg_ekg {

class StaggWaterHeater : public water_heater::WaterHeater, public Component, public Parented<StaggEKG> {
 public:
  void setup() override;
  void dump_config() override;
  void set_temperature_unit(TemperatureUnit unit) { this->unit_ = unit; }

  water_heater::WaterHeaterCallInternal make_call() override { return water_heater::WaterHeaterCallInternal(this); }
  void control(const water_heater::WaterHeaterCall &call) override;

 protected:
  water_heater::WaterHeaterTraits traits() override;
  void update_();
  bool fahrenheit_() const { return this->unit_ == TemperatureUnit::FAHRENHEIT; }
  float from_f_(float f) const { return this->fahrenheit_() ? f : f_to_c(f); }

  TemperatureUnit unit_{TemperatureUnit::CELSIUS};
};

}  // namespace esphome::stagg_ekg
