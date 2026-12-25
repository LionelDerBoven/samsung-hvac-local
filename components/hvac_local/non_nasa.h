// Samsung HVAC Local: values of older, non-NASA systems that samsung_ac does not publish.
//
// The samsung_ac component decodes only part of the non-NASA messages, and publishes less than it
// decodes. This picks the rest out of the bytes received on the bus:
//   1C (indoor unit)  filter counter (page 2 of the message), error history (pages 7 and 8)
//   20 (indoor unit)  whether the unit asks the outdoor unit for heating or cooling, filter alarm
//   23 (indoor unit)  fan speed, WindFree and Quiet active
//   24 (indoor unit)  relative humidity at the unit
//   2F (indoor unit)  room and pipe temperatures in 0.1 °C; message 20 has the same values in
//                     whole degrees, rounded down
//   40 (indoor unit)  capacity the unit requests from the outdoor unit
//   C0 (outdoor unit) four-way valve, discharge and condenser temperature
//   C1 (outdoor unit) compressor sump temperature
//   A5 (outdoor unit) the unit's own power figure in W
//   F0 (outdoor unit) fan speed
//   F1 (outdoor unit) positions of the four expansion valves
//   16 to 18 (second board of the outdoor unit) gas and liquid pipe temperature of each port
//   F3 (outdoor unit) input current and DC link voltage, for units that never send the power message
//                     8D, and the capacity requested by all indoor units
//   F4 (outdoor unit) the DC link voltage, on a unit that leaves it out of F3
//   C5 (outdoor unit) the unit's own energy counter, on a single split (see energy_counter.h)
// The mains voltage is estimated from the DC link voltage, and the power of a unit without its own
// figure from the current, that voltage and a power factor (see estimated_power below).
// None of this is documented by Samsung: the layouts were worked out from logs of an AJ080RCJ4EG
// with four AR09RXWXCWKNEU, see docs/non-nasa-protocol.md. Used by esphome/units/*-non-nasa.yaml; tested by
// esphome/test/non_nasa_test.cpp.
#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

namespace hvac_local {

// Values of one indoor unit, NAN = not known (any more). Temperatures in °C.
struct NonNasaIndoor {
  float room = NAN;
  float pipe_in = NAN;
  float pipe_out = NAN;
  float fan_rpm = NAN;
  float wind_free = NAN;  // 0 or 1
  float quiet = NAN;      // 0 or 1; the remote's Comfort option sets it too
  float demand = NAN;     // 1 while the unit asks for heating or cooling, else 0
  float filter_alarm = NAN;  // 0 or 1
  float filter_use = NAN;    // % of the run time after which the unit raises the filter alarm
  float humidity = NAN;   // % at the unit's own sensor, see docs/non-nasa-protocol.md
  float capacity_request_kw = NAN;  // what the unit asks of the outdoor unit, 0 while it asks nothing
};

// Values of the outdoor unit, NAN = not received yet.
struct NonNasaOutdoor {
  float power_w = NAN;           // the best figure: measured_power_w when the unit sends it, else inverter_power_w
  float measured_power_w = NAN;  // message A5: the unit's own figure, renewed once a minute
  float inverter_power_w = NAN;  // an estimate from message F3: current x mains voltage x power factor
  float current_a = NAN;            // input current of the unit (true RMS, as far as a sub-meter test shows)
  float voltage_v = NAN;            // DC link of the inverter: message F3, or F4 on a unit whose F3 has 0
  float mains_voltage_v = NAN;      // estimated from the DC link voltage, averaged over about five minutes
  float capacity_request_kw = NAN;  // of all indoor units together
  float energy_counter_kwh = NAN;   // message C5: used since the unit was switched on, in steps of 0.1 kWh
  float discharge = NAN;
  float condenser = NAN;
  float sump = NAN;
  float four_way_valve = NAN;  // 0 or 1
  float fan_rpm = NAN;
  float expansion_valve[4] = {NAN, NAN, NAN, NAN};
  float port_gas[4] = {NAN, NAN, NAN, NAN};     // pipe temperatures at port A to D, NAN = no sensor
  float port_liquid[4] = {NAN, NAN, NAN, NAN};
};

class NonNasaReader {
 public:
  // Feeds received bytes, in chunks of any size. True when they completed at least one power (A5 or F3)
  // message.
  bool feed(const std::vector<uint8_t> &bytes, uint32_t now_ms) {
    bool power = false;
    for (uint8_t b : bytes) {
      buffer_.push_back(b);
      while (!buffer_.empty() && buffer_[0] != START) buffer_.erase(buffer_.begin());
      if (buffer_.size() < FRAME) continue;
      if (!valid()) {
        buffer_.erase(buffer_.begin());  // not a message start: look for the next one
        continue;
      }
      power |= read_message(now_ms);
      buffer_.clear();
    }
    return power;
  }

  const NonNasaOutdoor &outdoor() const { return outdoor_; }

  // Last values of an indoor unit. A value is NAN when its message did not arrive in the last
  // two minutes (they normally come every 15 s or faster). The filter counter comes every two
  // minutes and changes slowly: it is kept for ten.
  NonNasaIndoor indoor(uint8_t address, uint32_t now_ms) const {
    NonNasaIndoor u;
    auto it = indoor_.find(address);
    if (it == indoor_.end()) return u;
    const Received &r = it->second;
    if (fresh(r.temperatures_ms, now_ms)) {
      u.room = r.values.room;
      u.pipe_in = r.values.pipe_in;
      u.pipe_out = r.values.pipe_out;
    }
    if (fresh(r.fan_ms, now_ms)) {
      u.fan_rpm = r.values.fan_rpm;
      u.wind_free = r.values.wind_free;
      u.quiet = r.values.quiet;
    }
    if (fresh(r.demand_ms, now_ms)) {
      u.demand = r.values.demand;
      u.filter_alarm = r.values.filter_alarm;
    }
    if (fresh(r.humidity_ms, now_ms)) u.humidity = r.values.humidity;
    if (fresh(r.capacity_ms, now_ms)) u.capacity_request_kw = r.values.capacity_request_kw;
    if (fresh(r.filter_ms, now_ms, MAX_AGE_SLOW_MS)) u.filter_use = r.values.filter_use;
    return u;
  }

  // The error codes an indoor unit remembers (message 1C pages 7 and 8), in the order of the
  // message, e.g. "E161, E161, E559, E161, E161". "none" when every place is empty, "" until
  // both pages arrived.
  std::string error_history(uint8_t address) const {
    auto it = indoor_.find(address);
    if (it == indoor_.end() || !it->second.errors_page7 || !it->second.errors_page8) return "";
    std::string text;
    for (uint16_t code : it->second.errors) {
      if (code == 0) continue;
      char buf[8];
      snprintf(buf, sizeof(buf), "E%03X", code);  // the digits are stored one per four bits
      if (!text.empty()) text += ", ";
      text += buf;
    }
    return text.empty() ? "none" : text;
  }

 private:
  static constexpr size_t FRAME = 14;
  static constexpr uint8_t START = 0x32, END = 0x34, OUTDOOR = 0xC8, VALVE_BOARD = 0xCC, MAX_INDOOR = 0x0F;
  static constexpr uint32_t MAX_AGE_MS = 120000, MAX_AGE_SLOW_MS = 600000;
  static constexpr float FILTER_COUNTER_FULL = 10000.0f;
  static constexpr float MAINS_VOLTAGE = 230.0f;  // until the DC link voltage has been seen
  // Measured on two units against a sub-meter at 241 to 243 V: the DC link stood at 1.35 times the
  // mains voltage while the compressor was stopped and at 1.30 times while it ran. Single readings
  // under load are 3 % off either way (ripple), hence the average over about five minutes, which
  // kept the estimate within 0.5 % of the meter.
  static constexpr float DC_PER_MAINS_STOPPED = 1.35f, DC_PER_MAINS_RUNNING = 1.30f;
  static constexpr float RUNNING_ABOVE_A = 0.5f, MAINS_AVERAGE_MS = 300000.0f;
  static constexpr float DC_MIN_V = 200.0f, DC_MAX_V = 420.0f;
  // At low load the units do not correct their power factor. A single split that ran eleven hours
  // at 2.2 A counted 0.68 of current x voltage with its own energy counter (message C5); the
  // sub-meter, which also sees the indoor unit, showed 0.74 and 0.76 at 1.9 and 2.1 A, and with
  // 0.72 the estimate of that night came within 1 % of it. From 3.0 A up the meter showed 0.98 to
  // 1.02. Between, neither unit gave a steady reading; another user's single split, against a
  // whole-house meter, gave 0.80 at 2.3 A, so the straight line starts at 2.2 A and ends at 2.8 A
  // (0.77 at 2.3 A). On the multi split the change showed as the current falling from 2.7 to
  // 2.3 A while the compressor sped up.
  static constexpr float POWER_FACTOR_LOW = 0.72f, LOW_BELOW_A = 2.2f, FULL_ABOVE_A = 2.8f;

  // When each group of values arrived; 0 = never (a message at exactly 0 ms counts as 1 ms).
  struct Received {
    NonNasaIndoor values;
    uint32_t temperatures_ms = 0, fan_ms = 0, demand_ms = 0, humidity_ms = 0, capacity_ms = 0, filter_ms = 0;
    uint16_t errors[5] = {0, 0, 0, 0, 0};
    bool errors_page7 = false, errors_page8 = false;
  };

  static uint32_t stamp(uint32_t now_ms) { return now_ms ? now_ms : 1; }

  // Takes one reading of the DC link voltage into the estimate of the mains voltage
  void dc_link_reading(float dc_v, uint32_t now_ms) {
    outdoor_.voltage_v = dc_v;
    if (dc_v < DC_MIN_V || dc_v > DC_MAX_V) return;
    const bool running = outdoor_.current_a >= RUNNING_ABOVE_A;  // false while the current is unknown
    const float mains = dc_v / (running ? DC_PER_MAINS_RUNNING : DC_PER_MAINS_STOPPED);
    if (std::isnan(outdoor_.mains_voltage_v)) {
      outdoor_.mains_voltage_v = mains;
    } else {
      const float share = (now_ms - mains_ms_) / MAINS_AVERAGE_MS;
      outdoor_.mains_voltage_v += (share < 1.0f ? share : 1.0f) * (mains - outdoor_.mains_voltage_v);
    }
    mains_ms_ = now_ms;
  }

  // Input power of a unit that does not report it: current x mains voltage x power factor
  float estimated_power(float current_a) const {
    const float mains = std::isnan(outdoor_.mains_voltage_v) ? MAINS_VOLTAGE : outdoor_.mains_voltage_v;
    float factor = 1.0f;
    if (current_a <= LOW_BELOW_A) {
      factor = POWER_FACTOR_LOW;
    } else if (current_a < FULL_ABOVE_A) {
      factor = POWER_FACTOR_LOW + (1.0f - POWER_FACTOR_LOW) * (current_a - LOW_BELOW_A) / (FULL_ABOVE_A - LOW_BELOW_A);
    }
    return current_a * mains * factor;
  }
  static bool fresh(uint32_t received_ms, uint32_t now_ms, uint32_t max_age_ms = MAX_AGE_MS) {
    return received_ms != 0 && now_ms - received_ms <= max_age_ms;
  }

  bool valid() const {
    if (buffer_[FRAME - 1] != END) return false;
    uint8_t sum = 0;
    for (size_t i = 1; i < FRAME - 2; i++) sum ^= buffer_[i];
    return sum == buffer_[FRAME - 2];
  }

  uint16_t word(size_t i) const { return (buffer_[i] << 8) | buffer_[i + 1]; }
  float tenths(size_t i) const { return static_cast<int16_t>(word(i)) / 10.0f; }
  float degrees(size_t i) const { return buffer_[i] - 55.0f; }
  float port_temperature(size_t i) const { return word(i) == 0xFE0C ? NAN : tenths(i); }

  // Reads the complete message in the buffer. True for a power message.
  bool read_message(uint32_t now_ms) {
    const uint8_t src = buffer_[1], cmd = buffer_[3];
    if (src <= MAX_INDOOR) {
      if (cmd != 0x1C && cmd != 0x20 && cmd != 0x23 && cmd != 0x24 && cmd != 0x2F && cmd != 0x40) return false;
      Received &r = indoor_[src];
      if (cmd == 0x1C) {
        const uint8_t page = buffer_[4];  // one of 9 per message
        if (page == 2) {
          // Counts up while the unit runs and stops at 10000, where the filter alarm comes on
          r.values.filter_use = std::fmin(word(9), FILTER_COUNTER_FULL) * 100.0f / FILTER_COUNTER_FULL;
          r.filter_ms = stamp(now_ms);
        } else if (page == 7) {
          for (size_t i = 0; i < 3; i++) r.errors[i] = word(5 + 2 * i);
          r.errors_page7 = true;
        } else if (page == 8) {
          r.errors[3] = word(5);
          r.errors[4] = word(10);
          r.errors_page8 = true;
        }
      } else if (cmd == 0x40) {
        // Byte 9: capacity of the unit in its present mode, 27 heating and 21 cooling for a unit
        // of 3.2 and 2.5 kW, less with WindFree. Low bits of byte 11: 0 while the unit gets
        // nothing; in heating 7 below its target, 5 up to 1.5 K above it and 4 from there to
        // 1.8 K above it, for which the outdoor unit counts all, 11/16 and 9/16 of the capacity
        // (32, 22 and 18 in its total, message F3); 3 in cooling is the full capacity.
        const uint8_t level = buffer_[11] & 0x07;
        const float full_kw = buffer_[9] * 19.0f / 160.0f;
        const float share = level == 0 ? 0.0f : level == 4 ? 9.0f / 16.0f : level == 5 ? 11.0f / 16.0f : 1.0f;
        r.values.capacity_request_kw = full_kw * share;
        r.capacity_ms = stamp(now_ms);
      } else if (cmd == 0x20) {
        r.values.demand = (buffer_[9] & 0x0C) ? 1.0f : 0.0f;
        r.values.filter_alarm = (buffer_[9] & 0x10) ? 1.0f : 0.0f;
        r.demand_ms = stamp(now_ms);
      } else if (cmd == 0x23) {
        r.values.wind_free = (buffer_[4] & 0x10) ? 1.0f : 0.0f;
        r.values.quiet = (buffer_[4] & 0x20) ? 1.0f : 0.0f;
        r.values.fan_rpm = buffer_[7] * 10.0f;
        r.fan_ms = stamp(now_ms);
      } else if (cmd == 0x24) {
        r.values.humidity = buffer_[9];
        r.humidity_ms = stamp(now_ms);
      } else {
        // Bytes 4 and 5 hold the unit's own working target, some degrees above the set temperature
        r.values.room = tenths(6);
        r.values.pipe_in = tenths(8);
        r.values.pipe_out = tenths(10);
        r.temperatures_ms = stamp(now_ms);
      }
      return false;
    }
    if (src == VALVE_BOARD) {
      // Port A is last in message 16 and alone in 18; B, C and D follow backwards in 17
      if (cmd == 0x16) {
        for (size_t i = 0; i < 4; i++) outdoor_.port_gas[i] = port_temperature(10 - 2 * i);
      } else if (cmd == 0x17) {
        for (size_t i = 1; i < 4; i++) outdoor_.port_liquid[i] = port_temperature(12 - 2 * i);
      } else if (cmd == 0x18) {
        outdoor_.port_liquid[0] = port_temperature(4);
      }
      return false;
    }
    if (src != OUTDOOR) return false;
    switch (cmd) {
      case 0xA5:
        outdoor_.measured_power_w = outdoor_.power_w = word(8);
        return true;
      case 0xC0:
        outdoor_.four_way_valve = (buffer_[6] & 0x80) ? 1.0f : 0.0f;
        outdoor_.discharge = degrees(10);
        outdoor_.condenser = degrees(11);
        return false;
      case 0xC5:
        // A single split counts here; a multi split sends the message with a 0 that never moves
        outdoor_.energy_counter_kwh = buffer_[6] / 10.0f;
        return false;
      case 0xC1:
        // A unit without this sensor (seen on a single split) sends ff
        outdoor_.sump = buffer_[8] == 0xFF ? NAN : degrees(8);
        return false;
      case 0xF0:
        outdoor_.fan_rpm = buffer_[8] * 10.0f;
        return false;
      case 0xF1:
        for (size_t i = 0; i < 4; i++) outdoor_.expansion_valve[i] = word(4 + 2 * i);
        return false;
      case 0xF4:
        // Only seen on a single split, which sends no voltage in F3: DC link voltage in 2 V steps
        if (!f3_has_voltage_) dc_link_reading(buffer_[6] * 2.0f, now_ms);
        return false;
      case 0xF3:
        // Input current in 0.1 A and DC link voltage in 2 V steps. A unit that leaves the voltage at 0
        // (seen on a single split, also while its compressor runs) sends it in message F4.
        outdoor_.current_a = buffer_[8] / 10.0f;
        f3_has_voltage_ = buffer_[9] != 0;
        if (f3_has_voltage_) dc_link_reading(buffer_[9] * 2.0f, now_ms);
        outdoor_.inverter_power_w = estimated_power(outdoor_.current_a);
        if (std::isnan(outdoor_.measured_power_w)) outdoor_.power_w = outdoor_.inverter_power_w;
        outdoor_.capacity_request_kw = buffer_[5] / 10.0f;
        return true;
      default:
        return false;
    }
  }

  std::vector<uint8_t> buffer_;
  std::map<uint8_t, Received> indoor_;
  NonNasaOutdoor outdoor_;
  bool f3_has_voltage_ = false;
  uint32_t mains_ms_ = 0;
};

inline NonNasaReader &non_nasa() {
  static NonNasaReader reader;
  return reader;
}

}  // namespace hvac_local
