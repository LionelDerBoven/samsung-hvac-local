// Tests for components/hvac_local/energy_counter.h. Run: esphome/test/run.sh
#include "../../components/hvac_local/energy_counter.h"

#include <cstdio>

using hvac_local::CounterEnergy;

static int failures = 0;

static void check(const char *what, bool ok) {
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
  if (!ok) failures++;
}

static bool near(double a, double b) { return std::fabs(a - b) < 1e-6; }

int main() {
  {
    // A unit without the counter, and a multi split whose counter stays 0
    CounterEnergy e;
    check("first call adds nothing", near(e.advance(12.0, NAN), 0.0));
    check("no counter: integrated power", near(e.advance(12.5, NAN), 0.5) && !e.following());
    CounterEnergy zero;
    zero.advance(3.0, 0.0f);
    check("counter that never moves: integrated power", near(zero.advance(3.4, 0.0f), 0.4) && !zero.following());
  }
  {
    // The estimate runs 15 % high, as logged on a single split at 2.3 A: 0.115 kWh integrated per
    // 0.1 kWh counted
    CounterEnergy e;
    double total = 0.0, integrated = 100.0;
    total += e.advance(integrated, 0.8f);
    total += e.advance(integrated += 0.05, 0.8f);
    total += e.advance(integrated += 0.05, 0.9f);  // the first step seen
    check("until the first step: integrated power", near(total, 0.10) && e.following());
    for (int step = 0; step < 10; step++) {
      for (int minute = 0; minute < 5; minute++) total += e.advance(integrated += 0.023, 0.9f + 0.1f * step);
    }
    total += e.advance(integrated, 1.9f);
    check("ten steps of the counter: 1.0 kWh, not 1.15", near(total, 0.10 + 1.0));
    total += e.advance(integrated += 0.25, 1.9f);
    check("no further than one step past the counter", near(total, 0.10 + 1.0 + 0.1));
    total += e.advance(integrated += 0.01, 2.0f);
    check("a step that the total had reached adds nothing", near(total, 0.10 + 1.0 + 0.1));
  }
  {
    // The estimate runs low: the step brings the rest
    CounterEnergy e;
    e.advance(0.0, 0.1f);
    e.advance(0.0, 0.2f);
    double total = e.advance(0.06, 0.2f);
    total += e.advance(0.07, 0.3f);
    check("estimate too low: set to the counter at the step", near(total, 0.1));
  }
  {
    // Switched off and on: the counter falls to 0 and counts a whole step again
    CounterEnergy e;
    e.advance(0.0, 4.4f);
    e.advance(0.0, 4.5f);
    double total = e.advance(0.04, 4.5f);
    total += e.advance(0.04, 0.0f);
    check("a fall of the counter is not counted", near(total, 0.04) && e.following());
    total += e.advance(0.20, 0.0f);
    total += e.advance(0.21, 0.1f);
    check("a whole step after the fall", near(total, 0.04 + 0.1));
  }
  {
    CounterEnergy e;
    e.advance(0.0, 0.1f);
    e.advance(0.0, 0.2f);
    check("a jump of many steps is no energy counter", near(e.advance(0.01, 9.0f), 0.01) && !e.following());
    e.advance(0.02, 9.1f);
    check("counter gone: integrated power again", near(e.advance(0.5, NAN), 0.48) && !e.following());
  }
  return failures ? 1 : 0;
}
