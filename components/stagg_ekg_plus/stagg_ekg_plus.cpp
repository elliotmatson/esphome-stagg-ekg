#include "stagg_ekg_plus.h"

#include "esphome/components/esp32_ble/ble.h"
#include "esphome/components/esp32_ble_server/ble_2902.h"
#include "esphome/core/log.h"

#ifdef USE_ESP32

#include <esp_gatts_api.h>

namespace esphome::stagg_ekg_plus {

using esp32_ble::ESPBTUUID;
using esp32_ble_server::BLECharacteristic;
using esp32_ble_server::global_ble_server;

static const char *const TAG = "stagg_ekg_plus";

void StaggEKGPlus::setup() {
  if (global_ble_server == nullptr) {
    this->mark_failed();
    return;
  }
  auto *service = global_ble_server->create_service(ESPBTUUID::from_uint16(SERVICE_UUID), true);
  if (service == nullptr) {
    this->mark_failed();
    return;
  }
  this->characteristic_ = service->create_characteristic(
      ESPBTUUID::from_uint16(CHARACTERISTIC_UUID), BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_WRITE |
                                                       BLECharacteristic::PROPERTY_WRITE_NR |
                                                       BLECharacteristic::PROPERTY_NOTIFY);
  this->characteristic_->add_descriptor(new esp32_ble_server::BLE2902());  // NOLINT
  this->characteristic_->on_write(
      [this](std::span<const uint8_t> data, uint16_t conn_id) { this->on_write_(data, conn_id); });
  global_ble_server->enqueue_start_service(service);
  global_ble_server->on_disconnect([this](uint16_t conn_id) {
    if (this->greeted_ == conn_id)
      this->greeted_ = NOBODY;
  });
  this->parent_->add_on_message_callback(
      [this](const stagg_ekg::Message &message) { this->on_kettle_message_(message); });

  this->write_state(this->get_initial_state_with_restore_mode().value_or(false));
}

void StaggEKGPlus::loop() {
  // Advertising can only be requested once the server is running
  this->set_advertising_(this->enabled_ && global_ble_server->is_running());
}

void StaggEKGPlus::set_advertising_(bool advertise) {
  if (advertise == this->advertising_)
    return;
  this->advertising_ = advertise;
  if (advertise) {
    esp32_ble::global_ble->advertising_start();
  } else {
    esp32_ble::global_ble->advertising_stop();
  }
}

void StaggEKGPlus::write_state(bool state) {
  this->enabled_ = state;
  if (!state) {
    this->greeted_ = NOBODY;
    const uint16_t *clients = global_ble_server->get_clients();
    for (uint8_t i = 0; i < global_ble_server->get_client_count(); i++)
      esp_ble_gatts_close(global_ble_server->get_gatts_if(), clients[i]);
  }
  this->publish_state(state);
}

void StaggEKGPlus::on_write_(std::span<const uint8_t> data, uint16_t conn_id) {
  if (!this->enabled_)
    return;
  Command command = parse_command(data.data(), data.size());
  if (command.type == Command::HELLO) {
    ESP_LOGI(TAG, "A Bluetooth client connected");
    this->greeted_ = conn_id;
    return;
  }
  if (command.type == Command::NONE || this->greeted_ != conn_id) {
    ESP_LOGW(TAG, "Ignoring a Bluetooth message (%u bytes)", (unsigned) data.size());
    return;
  }
  // Same checks as Home Assistant: never on while off the base, asleep, or after a low water trip
  if (command.type == Command::POWER) {
    ESP_LOGI(TAG, "Bluetooth: turn %s", command.value ? "on" : "off");
    this->parent_->request_power(command.value == 1);
  } else {
    // Clients send the number in the unit the kettle is showing
    const auto &link = this->parent_->get_link();
    if (!link.known(stagg_ekg::MSG_TARGET))
      return;
    float target = link.shows_fahrenheit() ? command.value : stagg_ekg::c_to_f(command.value);
    ESP_LOGI(TAG, "Bluetooth: set %u", command.value);
    this->parent_->request_target_f(target);
  }
}

void StaggEKGPlus::on_kettle_message_(const stagg_ekg::Message &message) {
  if (!this->enabled_ || this->greeted_ == NOBODY)
    return;
  this->characteristic_->set_value(state_header(message.type));
  this->characteristic_->notify();
  this->characteristic_->set_value(state_payload(message.payload, message.length));
  this->characteristic_->notify();
}

void StaggEKGPlus::dump_config() {
  LOG_SWITCH("", "Stagg EKG+ Bluetooth emulation", this);
  if (this->is_failed())
    ESP_LOGE(TAG, "  Could not create the Bluetooth service");
}

}  // namespace esphome::stagg_ekg_plus

#endif
