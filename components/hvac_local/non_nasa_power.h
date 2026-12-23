// Samsung HVAC Local: outdoor power of older, non-NASA systems.
//
// The samsung_ac component publishes power from the non-NASA message 8D only. Some outdoor units
// (seen on an AJ080RCJ4EG) never send it, but do report the inverter current and voltage in
// message F3, which the component decodes for its log and does not publish. This picks F3 out of
// the bytes received on the bus. Used by esphome/units/outdoor-non-nasa.yaml; tested by
// esphome/test/non_nasa_power_test.cpp.
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace hvac_local {

class NonNasaPower {
 public:
  // Feeds received bytes, in chunks of any size. True when they completed at least one F3 message.
  bool feed(const std::vector<uint8_t> &bytes) {
    bool found = false;
    for (uint8_t b : bytes) {
      buffer_.push_back(b);
      while (!buffer_.empty() && buffer_[0] != START) buffer_.erase(buffer_.begin());
      if (buffer_.size() < FRAME) continue;
      if (!valid()) {
        buffer_.erase(buffer_.begin());  // not a message start: look for the next one
        continue;
      }
      if (buffer_[1] == OUTDOOR && buffer_[3] == CMD_F3) {
        // Inverter current in 0.1 A and DC link voltage in 2 V steps
        power_w_ = (buffer_[8] * 0.1f) * (buffer_[9] * 2.0f);
        seen_ = found = true;
      }
      buffer_.clear();
    }
    return found;
  }

  // Inverter (compressor) power in W, from the last F3 message.
  float power_w() const { return power_w_; }
  bool seen() const { return seen_; }

 private:
  static constexpr size_t FRAME = 14;
  static constexpr uint8_t START = 0x32, END = 0x34, OUTDOOR = 0xC8, CMD_F3 = 0xF3;

  bool valid() const {
    if (buffer_[FRAME - 1] != END) return false;
    uint8_t sum = 0;
    for (size_t i = 1; i < FRAME - 2; i++) sum ^= buffer_[i];
    return sum == buffer_[FRAME - 2];
  }

  std::vector<uint8_t> buffer_;
  float power_w_ = 0.0f;
  bool seen_ = false;
};

inline NonNasaPower &non_nasa_power() {
  static NonNasaPower power;
  return power;
}

}  // namespace hvac_local
