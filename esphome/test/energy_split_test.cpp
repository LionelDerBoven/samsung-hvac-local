// Tests for components/hvac_local/energy_split.h. Run: esphome/test/run.sh
#include "../../components/hvac_local/energy_split.h"

#include <cstdio>
#include <cstdlib>

using hvac_local::split_power;
using hvac_local::UnitLoad;
using hvac_local::UnitLoads;

static int failures = 0;

static void near(const char *what, float got, float want) {
  if (std::fabs(got - want) > 0.01f) {
    std::printf("FAIL %s: got %.3f, want %.3f\n", what, got, want);
    failures++;
  } else {
    std::printf("ok   %s\n", what);
  }
}

static float sum(float total, const UnitLoads &u) {
  float s = 0;
  for (const auto &kv : u) s += split_power(total, u, kv.first);
  return s;
}

static UnitLoad load(bool on, float demand = NAN, float delta = NAN) {
  UnitLoad l;
  l.on = on;
  l.demand = demand;
  l.delta = delta;
  return l;
}

int main() {
  // Single split: everything goes to the one unit.
  UnitLoads single{{"living", load(true, 2.0f)}};
  near("single split gets all", split_power(800, single, "living"), 800);

  // Proportional to the capacity request.
  UnitLoads two{{"living", load(true, 3.0f)}, {"bedroom", load(true, 1.0f)}};
  near("demand 3:1, living", split_power(1000, two, "living"), 750);
  near("demand 3:1, bedroom", split_power(1000, two, "bedroom"), 250);
  near("demand 3:1, sum", sum(1000, two), 1000);

  // A unit that is off gets nothing while another runs.
  UnitLoads one_off{{"living", load(true, 2.0f)}, {"bedroom", load(false, 0.0f)}};
  near("off unit gets 0", split_power(900, one_off, "bedroom"), 0);
  near("running unit gets all", split_power(900, one_off, "living"), 900);

  // All off: standby power split evenly.
  UnitLoads all_off{{"a", load(false)}, {"b", load(false)}, {"c", load(false)}};
  near("standby split evenly", split_power(30, all_off, "b"), 10);
  near("standby sum", sum(30, all_off), 30);

  // Running but all idle (request 0): evenly over running units.
  UnitLoads idle{{"a", load(true, 0.0f)}, {"b", load(true, 0.0f)}, {"c", load(false, 0.0f)}};
  near("idle running split evenly", split_power(100, idle, "a"), 50);
  near("idle off unit", split_power(100, idle, "c"), 0);

  // Capacity request unknown: fall back to the K still to go + 1, clamped to 0..5.
  UnitLoads fb{{"a", load(true, NAN, 2.0f)}, {"b", load(true, NAN, 0.0f)}};
  near("fallback delta 3:1", split_power(400, fb, "a"), 300);
  near("fallback sum", sum(400, fb), 400);
  UnitLoads clamp{{"a", load(true, NAN, 20.0f)}, {"b", load(true, NAN, 0.0f)}};
  near("fallback clamps 5:1", split_power(1200, clamp, "a"), 1000);
  UnitLoads warm{{"a", load(true, NAN, 5.0f)}, {"b", load(true, NAN, -5.0f)}};
  near("room past its target gets nothing", split_power(800, warm, "b"), 0);
  UnitLoads all_warm{{"a", load(true, NAN, -6.0f)}, {"b", load(true, NAN, -3.0f)}};
  near("all past the target split evenly", split_power(800, all_warm, "b"), 400);
  // One unit without a request switches everybody to the fallback, so shares still add up.
  UnitLoads mixed{{"a", load(true, 4.0f, 2.0f)}, {"b", load(true, NAN, 2.0f)}};
  near("mixed known/unknown split by delta", split_power(600, mixed, "a"), 300);
  near("mixed sum", sum(600, mixed), 600);
  // Nothing known at all: evenly.
  UnitLoads none{{"a", load(true)}, {"b", load(true)}};
  near("no data split evenly", split_power(200, none, "a"), 100);

  // Invalid totals and unknown units.
  near("NaN power", split_power(NAN, two, "living"), 0);
  near("negative power", split_power(-5, two, "living"), 0);
  near("unknown unit", split_power(1000, two, "kitchen"), 0);

  // Registry keeps the other units between updates.
  hvac_local::update_and_split("x", load(true, 1.0f), 100);
  near("registry", hvac_local::update_and_split("y", load(true, 3.0f), 100), 75);

  std::printf(failures ? "%d FAILED\n" : "all passed\n", failures);
  return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
