// Samsung HVAC Local: energy total of an outdoor unit that counts its own energy in coarse steps.
//
// A non-NASA single split reports the energy it has used since it was switched on in steps of
// 0.1 kWh (message C5, the figure behind the remote's Usage option). The bridge also integrates
// its own power figure, which for such a unit is an estimate from the current: on one unit it
// ran 15 % above the unit's counter through six hours at 2.3 A. This joins the two: between two
// steps of the counter the total follows the integrated power, but never further than one step,
// and at each step it is set to what the counter says. So the total is the counter's, and the
// integrated power only fills in between its steps.
//
// The counter is used once it has been seen to rise, so a unit that sends the message with a
// zero that never moves (a multi split does) keeps the integrated power alone. The counter
// starts again at 0 when the unit is switched off: a fall is not counted. After a restart of the
// bridge the integrated power is used until the next step.
//
// Used by esphome/units/outdoor-non-nasa.yaml; tested by esphome/test/energy_counter_test.cpp.
#pragma once

#include <cmath>

namespace hvac_local {

class CounterEnergy {
 public:
  // Takes the integrated energy so far and the unit's counter, both in kWh (counter NAN = the
  // unit sent none). Returns by how much the energy total grew since the previous call.
  double advance(double integrated_kwh, float counter_kwh) {
    double grown = 0.0;
    if (!std::isnan(last_integrated_) && integrated_kwh > last_integrated_) grown = integrated_kwh - last_integrated_;
    last_integrated_ = integrated_kwh;

    if (std::isnan(counter_kwh)) {
      last_steps_ = -1;
      following_ = false;
      return grown;
    }
    const long steps = std::lround(counter_kwh / STEP_KWH);
    const long risen = last_steps_ < 0 ? 0 : steps - last_steps_;
    last_steps_ = steps;
    if (risen > MAX_STEPS_PER_CALL) {  // not a counter of energy after all
      following_ = false;
      return grown;
    }
    if (risen > 0) {
      double out = grown;  // the first step seen: how far the counter was into it is not known
      if (following_) out = std::fmax(0.0, risen * STEP_KWH - since_step_kwh_);
      following_ = true;
      since_step_kwh_ = 0.0;
      return out;
    }
    if (risen < 0) since_step_kwh_ = 0.0;  // switched off: the counter starts a new step
    if (!following_) return grown;
    const double room = std::fmax(0.0, STEP_KWH - since_step_kwh_);
    const double out = std::fmin(grown, room);
    since_step_kwh_ += out;
    return out;
  }

  // True while the total follows the unit's counter
  bool following() const { return following_; }

 private:
  static constexpr double STEP_KWH = 0.1;
  // The call comes once a minute, and 0.1 kWh a minute would be 6 kW
  static constexpr long MAX_STEPS_PER_CALL = 3;

  double last_integrated_ = NAN;
  double since_step_kwh_ = 0.0;  // added to the total since the counter's last step
  long last_steps_ = -1;
  bool following_ = false;
};

}  // namespace hvac_local
