#pragma once

#include "ble_protocol.h"

#include "esphome/components/esp32_ble_server/ble_characteristic.h"
#include "esphome/components/esp32_ble_server/ble_server.h"
#include "esphome/components/esp32_ble_server/ble_service.h"
#include "esphome/components/stagg_ekg/stagg_ekg.h"
#include "esphome/components/switch/switch.h"
#include "esphome/core/component.h"
#include "esphome/core/helpers.h"

#include <span>

#ifdef USE_ESP32

namespace esphome::stagg_ekg_plus {

// Makes the kettle look like a Bluetooth EKG+. The switch turns it on and off; while it is off
// nothing is advertised, clients are disconnected and every write is ignored.
class StaggEKGPlus : public switch_::Switch, public Component, public Parented<stagg_ekg::StaggEKG> {
 public:
  void setup() override;
  void loop() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::AFTER_BLUETOOTH; }

 protected:
  void write_state(bool state) override;
  void on_write_(std::span<const uint8_t> data, uint16_t conn_id);
  void on_kettle_message_(const stagg_ekg::Message &message);
  void set_advertising_(bool advertise);

  esp32_ble_server::BLECharacteristic *characteristic_{nullptr};
  static constexpr int32_t NOBODY = -1;
  int32_t greeted_{NOBODY};  // connection that has sent the hello message
  bool enabled_{false};
  bool advertising_{false};
};

}  // namespace esphome::stagg_ekg_plus

#endif
