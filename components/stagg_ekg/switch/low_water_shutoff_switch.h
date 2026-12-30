#pragma once

#include "../stagg_ekg.h"

#include "esphome/components/switch/switch.h"
#include "esphome/core/component.h"

namespace esphome::stagg_ekg {

class LowWaterShutoffSwitch : public switch_::Switch, public Component, public Parented<StaggEKG> {
 public:
  void setup() override {
    // A restore mode of DISABLED leaves the shutoff on
    this->write_state(this->get_initial_state_with_restore_mode().value_or(true));
  }

 protected:
  void write_state(bool state) override {
    this->parent_->get_link().set_shutoff(state);
    this->publish_state(state);
  }
};

}  // namespace esphome::stagg_ekg
