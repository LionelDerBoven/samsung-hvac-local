// Tests for components/hvac_local/non_nasa_power.h. Run: esphome/test/run.sh
#include "../../components/hvac_local/non_nasa_power.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

using hvac_local::NonNasaPower;
using Bytes = std::vector<uint8_t>;

static int failures = 0;

static void check(const char *what, bool ok) {
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
  if (!ok) failures++;
}

static bool near(float a, float b) { return std::fabs(a - b) < 0.1f; }

static Bytes frame(uint8_t src, uint8_t cmd, uint8_t current, uint8_t voltage) {
  Bytes f{0x32, src, 0x01, cmd, 90, 64, 0, 0, current, voltage, 0, 0, 0, 0x34};
  for (int i = 1; i < 12; i++) f[12] ^= f[i];
  return f;
}

static Bytes operator+(Bytes a, const Bytes &b) {
  a.insert(a.end(), b.begin(), b.end());
  return a;
}

int main() {
  // 5.8 A at 318 V, as logged on an AJ080RCJ4EG with the compressor at 48 Hz
  const Bytes f3 = frame(0xC8, 0xF3, 58, 159);
  {
    NonNasaPower p;
    check("nothing seen yet", !p.seen());
    check("whole message", p.feed(f3) && p.seen() && near(p.power_w(), 1844.4f));
  }
  {
    NonNasaPower p;
    bool early = false;
    for (size_t i = 0; i + 1 < f3.size(); i++) early |= p.feed({f3[i]});
    check("byte by byte", !early && p.feed({f3.back()}) && near(p.power_w(), 1844.4f));
  }
  {
    NonNasaPower p;
    check("other messages ignored", !p.feed(frame(0xC8, 0xF0, 58, 159) + frame(0x01, 0xF3, 58, 159)) && !p.seen());
    check("among other messages", p.feed(frame(0x01, 0x20, 1, 2) + f3 + frame(0xC8, 0xC0, 3, 4)));
  }
  {
    NonNasaPower p;
    check("resyncs after noise with a false start", p.feed(Bytes{0x00, 0x32, 0x11} + f3) || p.feed(f3));
    Bytes bad = f3;
    bad[8] ^= 0xFF;
    NonNasaPower q;
    check("bad checksum rejected", !q.feed(bad));
    check("recovers after a bad message", q.feed(f3) || q.feed(f3));
  }
  {
    NonNasaPower p;
    p.feed(f3);
    check("compressor off", p.feed(frame(0xC8, 0xF3, 0, 160)) && near(p.power_w(), 0));
  }
  std::printf(failures ? "%d FAILED\n" : "all passed\n", failures);
  return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
