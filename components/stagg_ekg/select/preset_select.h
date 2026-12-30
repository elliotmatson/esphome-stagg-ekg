#pragma once

#include "../stagg_ekg.h"

#include "esphome/components/select/select.h"
#include "esphome/core/component.h"

#include <cmath>
#include <vector>

namespace esphome::stagg_ekg {

// Named target temperatures. Picking one only sets the target; it never turns the kettle on.
class PresetSelect : public select::Select, public Component, public Parented<StaggEKG> {
 public:
  void set_temperatures(std::vector<int> fahrenheit) { this->fahrenheit_ = std::move(fahrenheit); }

  void setup() override {
    this->parent_->add_on_update_callback([this]() { this->update_(); });
  }

 protected:
  void control(size_t index) override {
    if (index < this->fahrenheit_.size())
      this->parent_->request_target_f(this->fahrenheit_[index]);
    this->update_(true);  // "Custom" can't be chosen, and a refused target must jump back
  }

  void update_(bool force = false) {
    const KettleLink &link = this->parent_->get_link();
    if (!link.target_known())
      return;
    size_t index = this->fahrenheit_.size();  // the last option, "Custom"
    for (size_t i = 0; i < this->fahrenheit_.size(); i++) {
      if (std::fabs(link.target_f() - this->fahrenheit_[i]) < 1.0f) {
        index = i;
        break;
      }
    }
    if (force || !this->has_state() || this->active_index_ != index)
      this->publish_state(index);
  }

  std::vector<int> fahrenheit_;
};

}  // namespace esphome::stagg_ekg
