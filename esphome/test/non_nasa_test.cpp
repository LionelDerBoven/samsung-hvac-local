// Tests for components/hvac_local/non_nasa.h. Run: esphome/test/run.sh
#include "../../components/hvac_local/non_nasa.h"

#include <array>
#include <cstdio>
#include <cstdlib>

using hvac_local::NonNasaReader;
using Bytes = std::vector<uint8_t>;

static int failures = 0;

static void check(const char *what, bool ok) {
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
  if (!ok) failures++;
}

static bool near(float a, float b) { return std::fabs(a - b) < 0.05f; }

static Bytes frame(uint8_t src, uint8_t cmd, const std::array<uint8_t, 8> &data) {
  Bytes f{0x32, src, 0x01, cmd};
  f.insert(f.end(), data.begin(), data.end());
  uint8_t sum = 0;
  for (size_t i = 1; i < f.size(); i++) sum ^= f[i];
  f.push_back(sum);
  f.push_back(0x34);
  return f;
}

static Bytes operator+(Bytes a, const Bytes &b) {
  a.insert(a.end(), b.begin(), b.end());
  return a;
}

int main() {
  // 5.8 A at 318 V, as logged on an AJ080RCJ4EG with the compressor at 48 Hz. The DC link of a
  // running unit stands at 1.30 times the mains voltage: 244.6 V, so 1418.8 W
  const Bytes f3 = frame(0xC8, 0xF3, {90, 64, 0, 0, 58, 159, 0, 0});
  {
    NonNasaReader r;
    check("nothing seen yet", std::isnan(r.outdoor().power_w) && std::isnan(r.indoor(0, 0).room));
    check("power: whole message", r.feed(f3, 0) && near(r.outdoor().power_w, 1418.8f));
    check("current, voltage, capacity request", near(r.outdoor().current_a, 5.8f) && near(r.outdoor().voltage_v, 318) &&
                                                    near(r.outdoor().capacity_request_kw, 6.4f));
  }
  {
    NonNasaReader r;
    bool early = false;
    for (size_t i = 0; i + 1 < f3.size(); i++) early |= r.feed({f3[i]}, 0);
    check("byte by byte", !early && r.feed({f3.back()}, 0) && near(r.outdoor().power_w, 1418.8f));
  }
  {
    NonNasaReader r;
    check("other messages are not power",
          !r.feed(frame(0xC8, 0xF0, {}) + frame(0x01, 0xF3, {0, 0, 0, 0, 58, 159, 0, 0}), 0) &&
              std::isnan(r.outdoor().power_w));
    check("power among other messages", r.feed(frame(0x01, 0x20, {1, 2}) + f3 + frame(0xC8, 0xC0, {}), 0));
  }
  {
    NonNasaReader r;
    check("resyncs after noise with a false start", r.feed(Bytes{0x00, 0x32, 0x11} + f3, 0) || r.feed(f3, 0));
    Bytes bad = f3;
    bad[8] ^= 0xFF;
    NonNasaReader q;
    check("bad checksum rejected", !q.feed(bad, 0) && std::isnan(q.outdoor().power_w));
    check("recovers after a bad message", q.feed(f3, 0) || q.feed(f3, 0));
  }
  {
    NonNasaReader r;
    r.feed(f3, 0);
    check("compressor off", r.feed(frame(0xC8, 0xF3, {0, 0, 0, 0, 0, 160, 0, 0}), 0) && near(r.outdoor().power_w, 0));
  }
  {
    // Logged on a single split at 47 Hz: 2.0 A and no voltage
    NonNasaReader r;
    check("F3 without voltage is a power message", r.feed(frame(0xC8, 0xF3, {0x4C, 0x1E, 0x02, 0x31, 0x14, 0, 0, 0}), 0));
    // No voltage seen yet: 230 V, and the power factor of a unit at low load (0.72)
    check("F3 without voltage", near(r.outdoor().power_w, 331.2f) && near(r.outdoor().current_a, 2.0f) &&
                                    std::isnan(r.outdoor().voltage_v) && std::isnan(r.outdoor().mains_voltage_v));
    r.feed(frame(0xC8, 0xF4, {0x40, 0, 0x9D, 0x03, 0, 0, 0, 0}), 0);
    check("voltage from F4", near(r.outdoor().voltage_v, 314) && near(r.outdoor().mains_voltage_v, 241.5f) &&
                                 near(r.outdoor().power_w, 331.2f));
    r.feed(frame(0xC8, 0xF3, {0x4C, 0x1E, 0x02, 0x31, 0x14, 0, 0, 0}), 0);
    check("the next F3 uses the estimated mains voltage", near(r.outdoor().power_w, 347.8f));
  }
  {
    // A single split against a sub-meter, with the mains at 241 to 243 V. Stopped, the DC link read
    // 326 V. The meter showed 340 W at 1.9 A, 385 W at 2.1 A and 1039 W at 4.3 A, of which about
    // 13 W went to a second system at rest behind the same meter.
    NonNasaReader r;
    r.feed(frame(0xC8, 0xF4, {0x3D, 0, 0xA3, 0, 0, 0, 0, 0}), 1000);
    check("mains voltage of a stopped unit", near(r.outdoor().mains_voltage_v, 241.5f));
    r.feed(frame(0xC8, 0xF3, {0x64, 0x1E, 0x01, 0x30, 0x13, 0, 0, 0}), 2000);
    check("low load: power factor 0.72", near(r.outdoor().power_w, 330.35f));
    r.feed(frame(0xC8, 0xF3, {0x51, 0x1E, 0x02, 0x2F, 0x15, 0, 0, 0}), 3000);
    check("still low at 2.1 A", near(r.outdoor().power_w, 365.1f));
    r.feed(frame(0xC8, 0xF3, {0x51, 0x1E, 0x02, 0x3A, 0x1B, 0, 0, 0}), 3500);
    check("between: the factor rises with the current", near(r.outdoor().power_w, 621.57f));
    r.feed(frame(0xC8, 0xF3, {0x51, 0x1E, 0x02, 0x41, 0x2B, 0, 0, 0}), 4000);
    check("high load: power factor 1", near(r.outdoor().power_w, 1038.4f));
    // Running, the DC link sags to 1.30 times the mains voltage and single readings scatter:
    // each one moves the estimate by the share of five minutes that passed since the last
    r.feed(frame(0xC8, 0xF4, {0x41, 0, 0x98, 0x04, 0, 0, 0, 0}), 34000);  // 304 V: 233.8 V, 33 s later
    check("readings are averaged", near(r.outdoor().mains_voltage_v, 240.6f));
    r.feed(frame(0xC8, 0xF4, {0x41, 0, 0xA2, 0x04, 0, 0, 0, 0}), 400000);  // 324 V after a long gap
    check("a reading after a long gap replaces the estimate", near(r.outdoor().mains_voltage_v, 249.2f));
    r.feed(frame(0xC8, 0xF4, {0x41, 0, 0x20, 0x04, 0, 0, 0, 0}), 401000);  // 64 V: not a DC link voltage
    check("an impossible voltage is not used", near(r.outdoor().mains_voltage_v, 249.2f));
  }
  {
    // Logged at 41 Hz: A5 says 1510 W while F3 has 6.6 A at 306 V: 235.4 V mains, so 1553.5 W
    NonNasaReader r;
    const Bytes later_f3 = frame(0xC8, 0xF3, {0x38, 0x20, 0x04, 0x80, 0x42, 0x99, 0x0A, 0x00});
    r.feed(later_f3, 0);
    check("F3 alone", near(r.outdoor().power_w, 1553.5f) && std::isnan(r.outdoor().measured_power_w));
    check("A5 is a power message", r.feed(frame(0xC8, 0xA5, {0xFF, 0xFF, 0xFF, 0xFF, 0x05, 0xE6, 0, 0}), 0));
    r.feed(frame(0xC8, 0xF4, {0x40, 0, 0x50, 0, 0, 0, 0, 0}), 0);
    check("F4 does not replace the voltage of F3", near(r.outdoor().voltage_v, 306));
    check("A5 wins", near(r.outdoor().power_w, 1510) && near(r.outdoor().measured_power_w, 1510));
    r.feed(later_f3, 0);
    check("A5 keeps winning", near(r.outdoor().power_w, 1510) && near(r.outdoor().inverter_power_w, 1553.5f));
  }
  {
    // Logged from unit 00; message 20 showed 23, 30 and 31 °C at the same time. The checksum in
    // the log (d6) is over destination c8.
    const Bytes logged{0x32, 0x00, 0xC8, 0x2F, 0x00, 0xD2, 0x00, 0xE9, 0x01, 0x33, 0x01, 0x39, 0xD6, 0x34};
    NonNasaReader r;
    r.feed(logged + frame(0x03, 0x2F, {0x00, 0xDC, 0xFF, 0xF6, 0x01, 0x63, 0x01, 0x62}), 1000);
    auto u = r.indoor(0x00, 1000);
    check("indoor temperatures", near(u.room, 23.3f) && near(u.pipe_in, 30.7f) && near(u.pipe_out, 31.3f));
    check("indoor below zero", near(r.indoor(0x03, 1000).room, -1.0f));
    check("unknown indoor unit", std::isnan(r.indoor(0x01, 1000).room));
    check("old values expire", near(r.indoor(0x00, 121000).room, 23.3f) && std::isnan(r.indoor(0x00, 121001).room));
    NonNasaReader w;
    w.feed(logged, 0xFFFFFF00u);
    check("clock wraps around", near(w.indoor(0x00, 0x100).room, 23.3f));
    NonNasaReader z;
    z.feed(logged, 0);
    check("message at time zero", near(z.indoor(0x00, 5).room, 23.3f));
  }
  {
    // Logged from unit 01 while cooling: fan at 1030 rpm, then WindFree switched on with the remote
    NonNasaReader r;
    r.feed(frame(0x01, 0x23, {0x00, 0, 0, 0x67, 0, 0, 0, 0x03}), 1000);
    auto u = r.indoor(0x01, 1000);
    check("fan speed, WindFree off", near(u.fan_rpm, 1030) && near(u.wind_free, 0));
    check("fan message alone gives nothing else", std::isnan(u.room) && std::isnan(u.demand));
    r.feed(frame(0x01, 0x23, {0x10, 0, 0, 0x5F, 0, 0, 0, 0x03}), 2000);
    check("WindFree on", near(r.indoor(0x01, 2000).wind_free, 1) && near(r.indoor(0x01, 2000).fan_rpm, 950));
    check("Quiet off", near(r.indoor(0x01, 2000).quiet, 0));
    r.feed(frame(0x01, 0x23, {0x20, 0, 0, 0x5B, 0, 0, 0, 0x03}), 2000);  // Quiet set with the remote
    check("Quiet on", near(r.indoor(0x01, 2000).quiet, 1) && near(r.indoor(0x01, 2000).wind_free, 0));
    // Message 20 as logged: no demand (0x10), then demand (0x1C)
    r.feed(frame(0x01, 0x20, {0x47, 0x51, 0x53, 0xFD, 0x82, 0x10, 0x00, 0x55}), 3000);
    check("no demand, filter alarm", near(r.indoor(0x01, 3000).demand, 0) && near(r.indoor(0x01, 3000).filter_alarm, 1));
    r.feed(frame(0x01, 0x20, {0x47, 0x50, 0x51, 0xFD, 0x82, 0x1C, 0x00, 0x54}), 4000);
    check("demand", near(r.indoor(0x01, 4000).demand, 1));
    // After "filter reset" on the remote
    r.feed(frame(0x01, 0x20, {0x4A, 0x50, 0x51, 0xD0, 0x81, 0x00, 0x00, 0x54}), 4000);
    check("filter alarm reset", near(r.indoor(0x01, 4000).filter_alarm, 0) && near(r.indoor(0x01, 4000).demand, 0));
    r.feed(frame(0x01, 0x20, {0x47, 0x50, 0x51, 0xFD, 0x82, 0x1C, 0x00, 0x54}), 4000);
    check("groups expire separately",
          std::isnan(r.indoor(0x01, 123000).fan_rpm) && near(r.indoor(0x01, 123000).demand, 1));
    r.feed(frame(0x01, 0x24, {0, 0, 0, 0, 0, 0x2B, 0, 0}), 4000);
    check("humidity", near(r.indoor(0x01, 4000).humidity, 43) && std::isnan(r.indoor(0x00, 4000).humidity));
    r.feed(frame(0xC8, 0xF0, {0, 20, 20, 20, 0x41, 0x40, 0, 0}), 0);
    check("outdoor fan speed", near(r.outdoor().fan_rpm, 650));
  }
  {
    // Message 40 as logged from unit 01: heating before the compressor ran, with full capacity,
    // near its target, and cooling
    NonNasaReader r;
    check("no capacity request yet", std::isnan(r.indoor(0x01, 0).capacity_request_kw));
    r.feed(frame(0x01, 0x40, {0x20, 0, 0, 0, 0x60, 0x1B, 0x00, 0x40}), 1000);
    check("asks nothing", near(r.indoor(0x01, 1000).capacity_request_kw, 0));
    r.feed(frame(0x01, 0x40, {0x20, 0, 0, 0, 0x60, 0x1B, 0x00, 0x47}), 2000);
    check("full heating capacity 3.2 kW", near(r.indoor(0x01, 2000).capacity_request_kw, 3.21f));
    r.feed(frame(0x01, 0x40, {0x20, 0, 0, 0, 0x60, 0x1B, 0x00, 0x45}), 2000);
    check("11/16 up to 1.5 K above the target: 2.2 kW", near(r.indoor(0x01, 2000).capacity_request_kw, 2.20f));
    r.feed(frame(0x01, 0x40, {0x20, 0, 0, 0, 0x60, 0x1B, 0x00, 0x44}), 3000);
    check("reduced near the target: 1.8 kW", near(r.indoor(0x01, 3000).capacity_request_kw, 1.80f));
    r.feed(frame(0x01, 0x40, {0x20, 0, 0, 0, 0x60, 0x15, 0x00, 0x43}), 4000);
    check("cooling capacity 2.5 kW", near(r.indoor(0x01, 4000).capacity_request_kw, 2.49f));
    check("capacity request expires", std::isnan(r.indoor(0x01, 125000).capacity_request_kw));

    // Message 1C page 2 as logged: counter full (10000) on unit 00, 5 on unit 01 after a filter reset
    r.feed(frame(0x00, 0x1C, {0x02, 0x6E, 0x5A, 0xF9, 0x00, 0x27, 0x10, 0x00}), 5000);
    r.feed(frame(0x01, 0x1C, {0x02, 0x6E, 0x5C, 0x5B, 0x00, 0x00, 0x05, 0x00}), 5000);
    check("filter due", near(r.indoor(0x00, 5000).filter_use, 100));
    check("filter just reset", near(r.indoor(0x01, 5000).filter_use, 0.05f));
    r.feed(frame(0x01, 0x1C, {0x05, 0x03, 0xE4, 0, 0, 0, 0, 0}), 6000);  // page 5: the fan speed
    check("other pages are not the counter", near(r.indoor(0x01, 6000).filter_use, 0.05f));
    check("filter counter outlives the two minutes between its messages", near(r.indoor(0x01, 300000).filter_use, 0.05f));
    check("filter counter expires", std::isnan(r.indoor(0x01, 700000).filter_use));
  }
  {
    // Messages 16 to 18 of the second board and 1C pages 7 and 8, as logged
    NonNasaReader r;
    check("no port temperatures yet", std::isnan(r.outdoor().port_gas[0]) && std::isnan(r.outdoor().port_liquid[0]));
    r.feed(frame(0xCC, 0x16, {0x00, 0x83, 0x00, 0xD7, 0x00, 0xF2, 0x00, 0xAA}), 0);
    r.feed(frame(0xCC, 0x17, {0xFE, 0x0C, 0x00, 0xE0, 0x00, 0xED, 0x00, 0xD4}), 0);
    r.feed(frame(0xCC, 0x18, {0x00, 0xEB, 0xFE, 0x0C, 0, 0, 0, 0}), 0);
    const float *g = r.outdoor().port_gas, *l = r.outdoor().port_liquid;
    check("gas pipes A to D", near(g[0], 17.0f) && near(g[1], 24.2f) && near(g[2], 21.5f) && near(g[3], 13.1f));
    check("liquid pipes A to D", near(l[0], 23.5f) && near(l[1], 21.2f) && near(l[2], 23.7f) && near(l[3], 22.4f));
    r.feed(frame(0xCC, 0x18, {0xFE, 0x0C, 0xFE, 0x0C, 0, 0, 0, 0}), 0);
    check("no sensor", std::isnan(r.outdoor().port_liquid[0]));

    check("no error history yet", r.error_history(0x01).empty());
    r.feed(frame(0x01, 0x1C, {0x07, 0x01, 0x61, 0x01, 0x61, 0x05, 0x59, 0x00}), 0);
    check("one page is not enough", r.error_history(0x01).empty());
    r.feed(frame(0x01, 0x1C, {0x08, 0x05, 0x59, 0x00, 0x00, 0x00, 0x01, 0x61}), 0);
    check("error history", r.error_history(0x01) == "E161, E161, E559, E559, E161");
    r.feed(frame(0x02, 0x1C, {0x07, 0, 0, 0, 0, 0, 0, 0}), 0);
    r.feed(frame(0x02, 0x1C, {0x08, 0, 0, 0, 0, 0, 0, 0}), 0);
    check("empty error history", r.error_history(0x02) == "none" && r.error_history(0x03).empty());
  }
  {
    NonNasaReader r;
    r.feed(frame(0xC8, 0xC0, {0x8A, 0, 0x84, 0, 59, 0, 88, 53}), 0);
    check("heating: valve on, discharge 33, condenser -2",
          near(r.outdoor().four_way_valve, 1) && near(r.outdoor().discharge, 33) && near(r.outdoor().condenser, -2));
    r.feed(frame(0xC8, 0xC0, {0x8A, 0, 0x04, 0, 59, 0, 200, 53}), 0);
    check("valve off, hot discharge", near(r.outdoor().four_way_valve, 0) && near(r.outdoor().discharge, 145));
    r.feed(frame(0xC8, 0xC1, {0, 0, 0, 0, 102, 0, 0, 0}), 0);
    check("sump temperature", near(r.outdoor().sump, 47));
    r.feed(frame(0xC8, 0xC1, {0, 0xAE, 0x60, 0, 0xFF, 0, 0, 0xFF}), 0);
    check("no sump sensor", std::isnan(r.outdoor().sump));
    r.feed(frame(0xC8, 0xF1, {0, 80, 0, 170, 0, 80, 1, 0xE0}), 0);
    const float *v = r.outdoor().expansion_valve;
    check("expansion valves", near(v[0], 80) && near(v[1], 170) && near(v[2], 80) && near(v[3], 480));
  }
  std::printf(failures ? "%d FAILED\n" : "all passed\n", failures);
  {
    // The energy counter of a single split: 4.5 kWh, as shown by the remote's Usage with the byte at 45
    NonNasaReader r;
    check("energy counter: none yet", std::isnan(r.outdoor().energy_counter_kwh));
    check("energy counter", !r.feed(frame(0xC8, 0xC5, {0, 0, 45}), 0) && near(r.outdoor().energy_counter_kwh, 4.5f));
  }
  return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
