#include "touch2o_valve.h"
#include "esphome/core/log.h"
#include "esphome/core/hal.h"
#include "esphome/core/helpers.h"
#include <cstring>

namespace esphome {
namespace touch2o_valve {

static const char *const TAG = "touch2o_valve";

// Packet bytes and handshake timing taken from the verified working
// Touch2O_Controller_HE_ESP32Mini.ino reference sketch.
static const uint8_t CMD_HEARTBEAT[10]   = {0xAA, 0x06, 0x09, 0x00, 0x00, 0x15, 0x00, 0x00, 0xFF, 0x67};
static const uint8_t CMD_VALVE_OPEN[10]  = {0xAA, 0x06, 0x82, 0x02, 0x00, 0x15, 0x00, 0x00, 0xFE, 0x34};
static const uint8_t CMD_VALVE_CLOSE[10] = {0xAA, 0x06, 0x82, 0x00, 0x00, 0x15, 0x00, 0x00, 0x7D, 0x70};
static const uint8_t STATUS_VALVE_OPENED[7] = {0xAA, 0x03, 0x82, 0x02, 0x00, 0x42, 0xD5};
static const uint8_t STATUS_VALVE_CLOSED[7] = {0xAA, 0x03, 0x82, 0x00, 0x00, 0x20, 0xB3};

static const uint32_t HEARTBEAT_INTERVAL_MS = 5000;

void Touch2OValve::setup() {
  this->handshake_pin_->pin_mode(gpio::FLAG_OUTPUT | gpio::FLAG_OPEN_DRAIN | gpio::FLAG_PULLUP);
  this->handshake_pin_->digital_write(true);
}

void Touch2OValve::loop() {
  uint8_t b;
  while (this->available() && this->read_byte(&b)) {
    ESP_LOGD(TAG, "RX byte: 0x%02X", b);
    this->handle_byte_(b);
  }

  uint32_t now = millis();
  if (this->has_pending_command_) {
    this->has_pending_command_ = false;
    this->send_command_(this->pending_open_ ? CMD_VALVE_OPEN : CMD_VALVE_CLOSE);
    this->last_heartbeat_ = now;
  } else if (now - this->last_heartbeat_ >= HEARTBEAT_INTERVAL_MS) {
    this->send_command_(CMD_HEARTBEAT);
    this->last_heartbeat_ = now;
  }
}

void Touch2OValve::write_state(bool state) {
  // Don't publish_state() here - wait for the faucet's own status packet so
  // the entity reflects ground truth, not just the commanded state.
  this->pending_open_ = state;
  this->has_pending_command_ = true;
}

void Touch2OValve::send_command_(const uint8_t *cmd) {
  ESP_LOGD(TAG, "TX packet: %s", format_hex_pretty(cmd, 10).c_str());
  this->handshake_pin_->digital_write(false);
  delayMicroseconds(500);
  this->handshake_pin_->digital_write(true);
  delayMicroseconds(200);
  this->write_array(cmd, 10);
}

void Touch2OValve::handle_byte_(uint8_t b) {
  if (this->rx_index_ == 0) {
    if (b == 0xAA) {
      this->rx_buffer_[0] = b;
      this->rx_index_ = 1;
    }
    return;
  }

  this->rx_buffer_[this->rx_index_] = b;

  if (this->rx_index_ == 1) {
    if (b == 0x03) {
      this->rx_length_ = 7;
    } else if (b == 0x06) {
      this->rx_length_ = 10;
    } else {
      this->rx_index_ = 0;
      return;
    }
  }

  this->rx_index_++;

  if (this->rx_index_ == this->rx_length_) {
    ESP_LOGD(TAG, "RX packet: %s", format_hex_pretty(this->rx_buffer_, this->rx_length_).c_str());
    if (this->rx_length_ == 7) {
      if (memcmp(this->rx_buffer_, STATUS_VALVE_OPENED, 7) == 0) {
        ESP_LOGD(TAG, "Faucet reports valve OPEN");
        this->publish_state(true);
      } else if (memcmp(this->rx_buffer_, STATUS_VALVE_CLOSED, 7) == 0) {
        ESP_LOGD(TAG, "Faucet reports valve CLOSED");
        this->publish_state(false);
      }
    }
    this->rx_index_ = 0;
  } else if (this->rx_index_ >= sizeof(this->rx_buffer_)) {
    this->rx_index_ = 0;
  }
}

}  // namespace touch2o_valve
}  // namespace esphome
