// Samsung HVAC Local: estimated power per indoor unit of a multi-split.
//
// The outdoor unit measures the power of the whole system. This splits it over the indoor
// units that are switched on, weighted by the capacity each one requests from the outdoor
// unit (NASA 0x4211). That request already follows the gap between set and room temperature,
// so it is not weighted again. Non-NASA units have no such request: the opening of each unit's
// expansion valve takes its place. When a running unit has reported neither,
// all running units are weighted by how far the room still is from
// its target instead: up to 5 K, and nothing for a room more than 1 K past its target.
// With every unit off, the standby power is split evenly.
//
// The shares of all units always add up to the measured power. Used by esphome/extras/energy-split.yaml;
// tested by esphome/test/energy_split_test.cpp.
#pragma once

#include <cmath>
#include <map>
#include <string>

namespace hvac_local {

struct UnitLoad {
  bool on = false;
  float demand = NAN;  // capacity request in kW (or expansion valve steps), NAN = unknown
  float delta = NAN;   // K still to heat or cool, negative = past the target, NAN = unknown
};

using UnitLoads = std::map<std::string, UnitLoad>;

inline float fallback_weight(const UnitLoad &u) {
  if (!std::isfinite(u.delta)) return 1.0f;
  return std::fmin(5.0f, std::fmax(0.0f, u.delta + 1.0f));
}

// Power in W attributed to `unit`, out of `total_w` measured by the outdoor unit.
inline float split_power(float total_w, const UnitLoads &units, const std::string &unit) {
  auto it = units.find(unit);
  if (!std::isfinite(total_w) || total_w <= 0.0f || it == units.end()) return 0.0f;

  int running = 0;
  bool demand_known = true;
  float demand_sum = 0.0f, fallback_sum = 0.0f;
  for (const auto &kv : units) {
    const UnitLoad &u = kv.second;
    if (!u.on) continue;
    running++;
    if (std::isfinite(u.demand) && u.demand >= 0.0f)
      demand_sum += u.demand;
    else
      demand_known = false;
    fallback_sum += fallback_weight(u);
  }

  if (running == 0) return total_w / units.size();  // standby, split evenly
  const UnitLoad &me = it->second;
  if (!me.on) return 0.0f;
  if (demand_known) {
    if (demand_sum > 0.0f) return total_w * me.demand / demand_sum;
    return total_w / running;  // all running units idle (thermo off): split evenly
  }
  if (fallback_sum <= 0.0f) return total_w / running;  // every room past its target
  return total_w * fallback_weight(me) / fallback_sum;
}

// Shared state of all indoor units on this bridge.
inline UnitLoads &registry() {
  static UnitLoads units;
  return units;
}

// Records the load of `unit` and returns its share of `total_w`.
inline float update_and_split(const std::string &unit, const UnitLoad &load, float total_w) {
  registry()[unit] = load;
  return split_power(total_w, registry(), unit);
}

}  // namespace hvac_local
