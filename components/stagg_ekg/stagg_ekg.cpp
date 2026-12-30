#include "stagg_ekg.h"

#include "esphome/core/hal.h"
#include "esphome/core/log.h"

#include <cmath>

namespace esphome::stagg_ekg {

static const char *const TAG = "stagg_ekg";

void StaggEKG::setup() {
  this->pref_ = global_preferences->make_preference<int32_t>(fnv1_hash("stagg_ekg_target"), true);
  int32_t saved;
  if (this->pref_.load(&saved) && saved >= MIN_TARGET_F && saved <= MAX_TARGET_F)
    this->link_.set_saved_target(saved);

  this->link_.on_send = [this](const Frame &frame) { this->write_array(frame); };
  this->link_.on_message = [this](const Message &message) {
    ESP_LOGV(TAG, "Type %u: %d", message.type, message.value());
    this->changed_ = true;
  };
  this->link_.on_event = [this](KettleLink::Event event) { this->on_event_(event); };
}

void StaggEKG::loop() {
  uint32_t now = millis();
  uint8_t byte;
  while (this->available() && this->read_byte(&byte))
    this->link_.receive(byte, now);
  this->link_.tick(now);

  if (this->changed_) {
    this->changed_ = false;
    this->publish_();
    this->update_callback_.call();
  }
}

void StaggEKG::on_event_(KettleLink::Event event) {
  this->changed_ = true;
  switch (event) {
    case KettleLink::Event::LINK_UP:
      ESP_LOGI(TAG, "The kettle is talking");
      break;
    case KettleLink::Event::LINK_DOWN:
      ESP_LOGW(TAG, "Lost the kettle");
      break;
    case KettleLink::Event::COMMAND_FAILED:
      ESP_LOGW(TAG, "The kettle didn't confirm a command, giving up");
      break;
    case KettleLink::Event::LOW_WATER:
      ESP_LOGW(TAG, "Heating too fast, probably low on water: turning off. Lift the kettle to clear this");
      break;
    case KettleLink::Event::TARGET_RESTORED:
      ESP_LOGI(TAG, "Power was lost, restoring the target of %d F", this->link_.saved_target());
      break;
    case KettleLink::Event::TARGET_CHANGED: {
      int32_t target = this->link_.saved_target();
      this->pref_.save(&target);  // written to flash at the flash_write_interval, not every time
      break;
    }
  }
}

bool StaggEKG::request_power(bool on) {
  Refusal refusal = this->link_.request_power(on);
  if (refusal != Refusal::NONE)
    ESP_LOGW(TAG, "Not turning %s: %s", on ? "on" : "off", refusal_text(refusal));
  this->changed_ = true;
  return refusal == Refusal::NONE;
}

bool StaggEKG::request_target_f(float fahrenheit) {
  Refusal refusal = this->link_.request_target_f(fahrenheit);
  if (refusal != Refusal::NONE)
    ESP_LOGW(TAG, "Not setting %.0f F: %s", fahrenheit, refusal_text(refusal));
  this->changed_ = true;
  return refusal == Refusal::NONE;
}

#ifdef USE_BINARY_SENSOR
static void publish_flag(binary_sensor::BinarySensor *sensor, bool known, bool state) {
  if (sensor == nullptr)
    return;
  if (known) {
    sensor->publish_state(state);  // drops repeats by itself
  } else {
    sensor->invalidate_state();
  }
}
#endif

#ifdef USE_SENSOR
static void publish_value(sensor::Sensor *sensor, float value) {
  if (sensor == nullptr)
    return;
  float last = sensor->get_raw_state();
  if (sensor->has_state() && (value == last || (std::isnan(value) && std::isnan(last))))
    return;
  sensor->publish_state(value);
}
#endif

#ifdef USE_TEXT_SENSOR
static void publish_text(text_sensor::TextSensor *sensor, const std::string &value) {
  if (sensor != nullptr && (!sensor->has_state() || sensor->state != value))
    sensor->publish_state(value);
}
#endif

void StaggEKG::publish_() {
  const KettleLink &link = this->link_;
  [[maybe_unused]] int hold = this->link_.hold_remaining(millis());  // 0 = not running
  bool running = link.known(MSG_STOPWATCH) && link.value(MSG_STOPWATCH) != STOPWATCH_OFF;
  [[maybe_unused]] int stopwatch = running ? link.value(MSG_STOPWATCH) : -1;
#ifdef USE_BINARY_SENSOR
  publish_flag(this->power_binary_sensor_, link.known(MSG_POWER), link.flag(MSG_POWER));
  publish_flag(this->hold_binary_sensor_, link.known(MSG_HOLD), link.flag(MSG_HOLD));
  publish_flag(this->on_base_binary_sensor_, link.known(MSG_ON_BASE), link.flag(MSG_ON_BASE));
  publish_flag(this->target_reached_binary_sensor_, link.known(MSG_TARGET_REACHED), link.flag(MSG_TARGET_REACHED));
  publish_flag(this->low_water_binary_sensor_, link.up(), link.low_water());
  publish_flag(this->link_binary_sensor_, true, link.up());
#endif
#ifdef USE_SENSOR
  publish_value(this->water_temperature_sensor_, link.water_known() ? f_to_c(link.water_f()) : NAN);
  float rate = link.rise_known() ? link.rise_rate() : NAN;
  publish_value(this->heating_rate_sensor_, this->rate_in_celsius_ ? rate / 1.8f : rate);
  publish_value(this->water_amount_sensor_, link.fill().known() ? link.fill().grams() : NAN);
  publish_value(this->fill_level_sensor_, link.fill().known() ? link.fill().percent() : NAN);
  publish_value(this->hold_remaining_sensor_, hold > 0 ? hold : NAN);
  publish_value(this->stopwatch_sensor_, stopwatch >= 0 ? stopwatch : NAN);
#endif
#ifdef USE_TEXT_SENSOR
  publish_text(this->hold_remaining_text_sensor_, clock_text(hold > 0 ? hold : -1));
  publish_text(this->stopwatch_text_sensor_, clock_text(stopwatch));
#endif
}

void StaggEKG::dump_config() {
  ESP_LOGCONFIG(TAG, "Fellow Stagg EKG:");
  ESP_LOGCONFIG(TAG, "  Link: %s", this->link_.up() ? "up" : "waiting for the kettle");
  ESP_LOGCONFIG(TAG, "  Last target: %d F", this->link_.saved_target());
#ifdef USE_BINARY_SENSOR
  LOG_BINARY_SENSOR("  ", "Power", this->power_binary_sensor_);
  LOG_BINARY_SENSOR("  ", "On Base", this->on_base_binary_sensor_);
  LOG_BINARY_SENSOR("  ", "Low Water", this->low_water_binary_sensor_);
#endif
#ifdef USE_SENSOR
  LOG_SENSOR("  ", "Water Temperature", this->water_temperature_sensor_);
#endif
  this->check_uart_settings(9600);
}

}  // namespace esphome::stagg_ekg
