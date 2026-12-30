#pragma once

#include "kettle_link.h"

#include "esphome/components/uart/uart.h"
#include "esphome/core/component.h"
#include "esphome/core/helpers.h"
#include "esphome/core/preferences.h"

#ifdef USE_BINARY_SENSOR
#include "esphome/components/binary_sensor/binary_sensor.h"
#endif
#ifdef USE_SENSOR
#include "esphome/components/sensor/sensor.h"
#endif
#ifdef USE_TEXT_SENSOR
#include "esphome/components/text_sensor/text_sensor.h"
#endif

namespace esphome::stagg_ekg {

class StaggEKG : public Component, public uart::UARTDevice {
#ifdef USE_BINARY_SENSOR
  SUB_BINARY_SENSOR(power)
  SUB_BINARY_SENSOR(hold)
  SUB_BINARY_SENSOR(on_base)
  SUB_BINARY_SENSOR(target_reached)
  SUB_BINARY_SENSOR(low_water)
  SUB_BINARY_SENSOR(link)
#endif
#ifdef USE_SENSOR
  SUB_SENSOR(water_temperature)
  SUB_SENSOR(heating_rate)
  SUB_SENSOR(water_amount)
  SUB_SENSOR(fill_level)
  SUB_SENSOR(hold_remaining)
  SUB_SENSOR(stopwatch)
#endif
#ifdef USE_TEXT_SENSOR
  SUB_TEXT_SENSOR(hold_remaining)
  SUB_TEXT_SENSOR(stopwatch)
#endif

 public:
  void setup() override;
  void loop() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::DATA; }

  void set_restore_target(bool restore) { this->link_.set_restore_target(restore); }
  void set_low_water_shutoff(float f_per_second) {
    this->link_.set_rise_limit(f_per_second);
    this->link_.set_shutoff(true);
  }
  void set_fill_calibration(float heat, float offset) { this->link_.set_fill_calibration(heat, offset); }
  void set_heating_rate_in_celsius(bool celsius) { this->rate_in_celsius_ = celsius; }

  KettleLink &get_link() { return this->link_; }
  // Both log the reason when they refuse. Returns true if the command was accepted.
  bool request_power(bool on);
  bool request_target_f(float fahrenheit);

  // Called when the state may have changed, at most once per loop
  template<typename F> void add_on_update_callback(F &&callback) {
    this->update_callback_.add(std::forward<F>(callback));
  }

 protected:
  void on_event_(KettleLink::Event event);
  void publish_();

  KettleLink link_;
  ESPPreferenceObject pref_;
  CallbackManager<void()> update_callback_;
  bool changed_{true};
  bool rate_in_celsius_{true};
};

}  // namespace esphome::stagg_ekg
