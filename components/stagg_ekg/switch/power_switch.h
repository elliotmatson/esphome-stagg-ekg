#pragma once

#include "../stagg_ekg.h"

#include "esphome/components/switch/switch.h"
#include "esphome/core/component.h"

namespace esphome::stagg_ekg {

// The same control as the water heater's on/off, as a plain toggle.
class PowerSwitch : public switch_::Switch, public Component, public Parented<StaggEKG> {
 public:
  void setup() override {
    // On purpose no restore: a restart must never turn the kettle on or off
    this->parent_->add_on_update_callback([this]() { this->update_(); });
  }

 protected:
  void write_state(bool state) override {
    this->parent_->request_power(state);
    // A refused command has to flip the toggle back
    this->publish_state(this->parent_->get_link().on());
  }

  void update_() {
    const KettleLink &link = this->parent_->get_link();
    if (link.known(MSG_POWER))
      this->publish_state(link.on());  // drops repeats by itself
  }
};

}  // namespace esphome::stagg_ekg
