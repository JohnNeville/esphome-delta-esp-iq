#pragma once

#include "esphome/core/component.h"
#include "esphome/components/switch/switch.h"
#include "esphome/components/uart/uart.h"

namespace esphome {
namespace touch2o_valve {

class Touch2OValve : public switch_::Switch, public Component, public uart::UARTDevice {
 public:
  void set_handshake_pin(GPIOPin *pin) { this->handshake_pin_ = pin; }

  void setup() override;
  void loop() override;

 protected:
  void write_state(bool state) override;
  void send_command_(const uint8_t *cmd);
  void handle_byte_(uint8_t b);

  GPIOPin *handshake_pin_{nullptr};
  uint8_t rx_buffer_[10]{};
  uint8_t rx_index_{0};
  uint8_t rx_length_{0};
  uint32_t last_heartbeat_{0};
  bool has_pending_command_{false};
  bool pending_open_{false};
};

}  // namespace touch2o_valve
}  // namespace esphome
