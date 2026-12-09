// Host test for core/Battery.cpp: feeds the estimator a simulated LiPo (discharge with load
// steps and ADC noise, plug in, charge, full, unplug, no battery) and checks what it reports.
// From repo root: make -C simulator/bess test
#include "Battery.h"
#include "Config.h"
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

namespace {
int g_failures = 0;
#define CHECK(cond, ...)                                       \
  do {                                                         \
    if (!(cond)) {                                             \
      ++g_failures;                                            \
      printf("FAIL %s:%d: %s: ", __FILE__, __LINE__, #cond);   \
      printf(__VA_ARGS__);                                     \
      printf("\n");                                            \
    }                                                          \
  } while (0)

// Resting voltage for a state of charge (the same curve the estimator inverts)
float restingVolts(float soc) {
  static const float V[] = {START_MIN_VOLTS, 3.45f, 3.68f, 3.74f, 3.77f, 3.79f, 3.82f, 3.87f, 3.92f, 3.98f, 4.06f, 4.20f};
  static const float P[] = {0, 5, 10, 20, 30, 40, 50, 60, 70, 80, 90, 100};
  if (soc <= 0) return V[0];
  for (int i = 1; i < 12; ++i)
    if (soc <= P[i]) return V[i - 1] + (soc - P[i - 1]) / (P[i] - P[i - 1]) * (V[i] - V[i - 1]);
  return V[11];
}

float noise() { return (float(rand() % 2001) / 1000.f - 1.f) * 0.012f; }   // +-12 mV of ADC noise

struct Cell {
  float    soc = 85;            // percent
  uint32_t t = 0;               // ms
  float    loadA = 0.45f;       // ~1.7 W at 3.8 V
  float    ir = 0.15f;          // ohms
  bool     plugged = false;
  float    chargeA = 1.0f;
  float volts() const {
    if (plugged) {
      const float v = restingVolts(soc) + chargeA * ir;
      return v > 4.2f ? 4.2f : v;
    }
    return restingVolts(soc) - loadA * ir;
  }
  void advance(uint32_t ms) {   // 2500 mAh
    t += ms;
    const float hours = ms / 3600000.f;
    if (plugged) soc += (soc < 95 ? chargeA : chargeA * (100 - soc) / 5) * hours / 2.5f * 100;
    else soc -= loadA * hours / 2.5f * 100;
    soc = soc < 0 ? 0 : soc > 100 ? 100 : soc;
  }
};

struct Run {
  BatteryMemory    mem;
  BatteryEstimator est{mem};
  Cell             cell;
  bool             lowPower = false, lowPowerAuto = false;
  bool             backlightSteps = true;
  int              autoOn = 0, autoOff = 0;
  // Runs for `ms`, calling check(status) after every sample
  template <class F>
  void run(uint32_t ms, F check) {
    for (uint32_t end = cell.t + ms; cell.t < end;) {
      cell.advance(PowerHw::POLL_MS);
      // backlight dims and brightens every 90 s: +-25 mV steps that must not look like charging
      const float step = backlightSteps && (cell.t / 90000) % 2 ? 0.025f : 0.f;
      est.update(cell.t, cell.plugged ? cell.volts() + noise() : cell.volts() + step + noise(), lowPower);
      const int a = est.autoLowPower(lowPower, lowPowerAuto);
      if (a > 0) { lowPower = lowPowerAuto = true; ++autoOn; }
      if (a < 0) { lowPower = lowPowerAuto = false; ++autoOff; }
      check(est.status(lowPower));
    }
  }
};
}  // namespace

int main() {
  srand(7);
  Run r;

  // 1) Boot on battery at 85%: Unknown, then on battery; never "charging" from load steps
  int prev = 101, charged = 0;
  r.run(3 * 60 * 1000, [&](const BatteryStatus& s) { if (s.state == ChargeState::Charging) ++charged; });
  BatteryStatus s = r.est.status(false);
  CHECK(s.state == ChargeState::Discharging, "state %d", int(s.state));
  CHECK(charged == 0, "looked like charging %d times", charged);
  CHECK(abs(s.percent - int(r.cell.soc)) <= 6, "percent %d vs soc %.1f", s.percent, r.cell.soc);
  printf("boot: %d%% %.3f V (cell %.1f%%), %s\n", s.percent, s.volts, r.cell.soc, Power::stateText(s.state));

  // 2) Two hours on battery: percent only falls, cycles and lifetime add up, time left learned
  const float socStart = r.cell.soc;
  int rises = 0;
  prev = s.percent;
  r.run(2 * 3600 * 1000, [&](const BatteryStatus& st) {
    if (st.percent > prev) ++rises;
    prev = st.percent;
    if (st.state != ChargeState::Discharging) ++charged;
  });
  s = r.est.status(false);
  const float used = socStart - r.cell.soc;
  CHECK(rises == 0, "percent went up %d times on battery", rises);
  CHECK(charged == 0, "left Discharging %d times", charged);
  CHECK(fabsf(s.cycles * 100 - used) <= 8, "counted %.1f%% used, cell used %.1f%%", s.cycles * 100, used);
  CHECK(s.hoursOnBattery == 2, "hours %lu", (unsigned long)s.hoursOnBattery);
  const float realMinLeft = r.cell.soc / (0.45f / 2.5f * 100) * 60;   // at this draw
  CHECK(s.minutesLeft != UINT32_MAX && fabsf(float(s.minutesLeft) - realMinLeft) < realMinLeft * 0.35f,
        "time left %lu min, real %.0f", (unsigned long)s.minutesLeft, realMinLeft);
  printf("2 h later: %d%% (cell %.1f%%), %.2f cycles, health %d%%, %lu min left (real %.0f), learned %.2f min/%%\n",
         s.percent, r.cell.soc, s.cycles, s.healthPercent, (unsigned long)s.minutesLeft, realMinLeft, r.mem.minPerPercent[0]);

  // 3) Down to the Low Power Mode threshold: it turns on once
  r.run(uint32_t((r.cell.soc - 15) / (0.45f / 2.5f * 100) * 3600 * 1000), [](const BatteryStatus&) {});
  CHECK(r.autoOn == 1 && r.lowPower, "auto on %d, lowPower %d", r.autoOn, r.lowPower);
  printf("at %d%%: Low Power Mode %s (automatic)\n", r.est.status(true).percent, r.lowPower ? "on" : "off");
  // someone turns it off: it must not come straight back
  r.lowPower = r.lowPowerAuto = false;
  r.est.userSetLowPower(false);
  r.run(10 * 60 * 1000, [](const BatteryStatus&) {});
  CHECK(r.autoOn == 1 && !r.lowPower, "came back on after being turned off");
  // ...turn it back on by hand (not automatic) for the charge
  r.lowPower = true;

  // 4) Plug in: Charging within a minute, then Full; percent only rises
  r.cell.plugged = true;
  uint32_t plugAt = r.cell.t, chargingAt = 0, fullAt = 0;
  prev = -1;
  int falls = 0;
  uint32_t estimateEarly = 0, estimateAt = 0, estimate = 0;
  r.run(4 * 3600 * 1000, [&](const BatteryStatus& st) {
    if (!chargingAt && st.state == ChargeState::Charging) chargingAt = r.cell.t;
    if (!fullAt && st.state == ChargeState::Full) fullAt = r.cell.t;
    if (st.state == ChargeState::Charging && prev >= 0 && st.percent < prev) ++falls;
    if (st.state == ChargeState::Charging) prev = st.percent;
    // time to full: nothing for the first minutes, then a number; 0 once full
    if (chargingAt && r.cell.t - chargingAt < 60000 && st.minutesToFull != UINT32_MAX) estimateEarly = st.minutesToFull;
    if (getenv("TRACE") && chargingAt && (r.cell.t - chargingAt) % 300000 < 2000)
      printf("  t+%3lu min soc %.0f shown %d learned %.2f est %ld %s\n", (unsigned long)((r.cell.t - chargingAt) / 60000), r.cell.soc,
             st.percent, r.mem.chargeMinPerPercent, st.minutesToFull == UINT32_MAX ? -1L : long(st.minutesToFull), Power::stateText(st.state));
    if (chargingAt && !estimateAt && r.cell.t - chargingAt >= 40 * 60000 && st.state == ChargeState::Charging) {
      estimateAt = r.cell.t;
      estimate = st.minutesToFull;
    }
  });
  CHECK(chargingAt && chargingAt - plugAt <= 6000, "charging seen after %lu ms", (unsigned long)(chargingAt - plugAt));
  CHECK(fullAt != 0, "never Full");
  CHECK(falls == 0, "percent fell %d times while charging", falls);
  CHECK(r.lowPower && r.autoOff == 0, "manual Low Power Mode must stay on through a charge");
  CHECK(estimateEarly == 0, "no time-to-full right after plugging in (%lu)", (unsigned long)estimateEarly);
  {
    const float realMin = (fullAt - estimateAt) / 60000.f;
    CHECK(estimate != UINT32_MAX && estimate > realMin * 0.5f && estimate < realMin * 2.f,
          "time to full %lu min, real %.0f", (unsigned long)estimate, realMin);
    printf("charging: said %lu min to full, took %.0f\n", (unsigned long)estimate, realMin);
  }
  s = r.est.status(true);
  CHECK(s.percent == 100 && s.minutesLeft == UINT32_MAX && s.minutesToFull == 0, "full: %d%%, %lu", s.percent,
        (unsigned long)s.minutesLeft);
  printf("plugged in: charging after %lu s, full after %.1f h\n", (unsigned long)((chargingAt - plugAt) / 1000),
         (fullAt - plugAt) / 3600000.f);

  // 5) Automatic Low Power Mode turns off again at 80% on charge
  {
    Run a;
    a.cell.soc = 30;
    a.run(10 * 60 * 1000, [](const BatteryStatus&) {});
    a.run(uint32_t(12.f / (0.45f / 2.5f * 100) * 3600 * 1000), [](const BatteryStatus&) {});
    CHECK(a.lowPower && a.lowPowerAuto, "auto on at %d%%", a.est.status(false).percent);
    a.cell.plugged = true;
    a.run(3 * 3600 * 1000, [](const BatteryStatus&) {});
    CHECK(!a.lowPower && a.autoOff == 1, "auto off on charge: lowPower %d, autoOff %d", a.lowPower, a.autoOff);
  }

  // 6) Unplug: back on battery within a minute
  r.cell.plugged = false;
  uint32_t unplugAt = r.cell.t, offAt = 0;
  r.run(5 * 60 * 1000, [&](const BatteryStatus& st) { if (!offAt && st.state == ChargeState::Discharging) offAt = r.cell.t; });
  CHECK(offAt && offAt - unplugAt <= 6000, "unplug seen after %lu ms", (unsigned long)(offAt - unplugAt));
  CHECK(r.est.status(true).minutesToFull == UINT32_MAX, "no time to full once unplugged");
  printf("unplugged: on battery after %lu s at %d%%\n", (unsigned long)((offAt - unplugAt) / 1000), r.est.status(true).percent);

  // 7) No battery on the socket
  r.est.update(r.cell.t + 2000, 0.2f, false);
  s = r.est.status(false);
  CHECK(s.state == ChargeState::NoBattery && s.percent == -1 && s.minutesLeft == UINT32_MAX, "no battery: %d %d", int(s.state), s.percent);

  // 8) Health from cycles
  BatteryMemory worn;
  worn.drainedPercent = BATTERY_RATED_CYCLES * 100.f;
  BatteryEstimator we(worn);
  CHECK(we.status(false).healthPercent == 80, "health at rated cycles %d", we.status(false).healthPercent);

  // 9) Restart on battery (a power-key press): straight back to "On battery" at the same percent
  {
    Run a;
    a.cell.soc = 60;
    a.run(5 * 60 * 1000, [](const BatteryStatus&) {});
    const int before = a.est.status(false).percent;
    BatteryMemory saved = a.mem;
    BatteryEstimator again(saved);
    again.resume(a.cell.t + 1000, a.cell.volts(), false);
    const BatteryStatus st = again.status(false);
    CHECK(st.state == ChargeState::Discharging && abs(st.percent - before) <= 3, "restart on battery: %s %d%% (was %d%%)",
          Power::stateText(st.state), st.percent, before);
    printf("restart on battery: %s %d%% at once (was %d%%)\n", Power::stateText(st.state), st.percent, before);
  }

  // 10) Plugging in restarts this board: it comes back "Charging" at once, from the same percent,
  //     and the percent never drops; also after unplugging while it was off
  {
    Run a;
    a.cell.soc = 40;
    a.run(5 * 60 * 1000, [](const BatteryStatus&) {});
    const int before = a.est.status(false).percent;
    a.cell.plugged = true;                     // the restart: the new run starts on the charger
    Run b;
    b.mem = a.mem;
    b.cell = a.cell;
    b.est.resume(b.cell.t, b.cell.volts(), false);
    BatteryStatus st = b.est.status(false);
    CHECK(st.state == ChargeState::Charging && st.percent == before, "after the plug-in restart: %s %d%% (was %d%%)",
          Power::stateText(st.state), st.percent, before);
    int drops = 0, prevPct = st.percent;
    b.run(20 * 60 * 1000, [&](const BatteryStatus& x) {
      if (x.percent < prevPct) ++drops;
      prevPct = x.percent;
      if (x.state != ChargeState::Charging) ++drops;
    });
    CHECK(drops == 0, "after resuming the charge: %d drops or state changes", drops);
    printf("plug-in restart: %s %d%% at once (was %d%%), %d%% after 20 min\n", Power::stateText(st.state), st.percent,
           before, b.est.status(false).percent);

    // unplugged while it was off: resting higher than last time, but no charger's push
    b.cell.plugged = false;
    Run c;
    c.mem = b.mem;
    c.cell = b.cell;
    c.est.resume(c.cell.t + 60000, c.cell.volts(), false);
    st = c.est.status(false);
    CHECK(st.state != ChargeState::Charging, "unplugged while off came back as %s", Power::stateText(st.state));
  }

  // 11) Run down to empty: 0% and empty() at the bottom, not before; then a charge clears it
  {
    Run a;
    a.cell.soc = 12;
    uint32_t emptyAt = 0;
    for (int i = 0; i < 3 * 3600 / 2 && !emptyAt; ++i) {   // until it says empty: then it shuts down
      a.run(2000, [](const BatteryStatus&) {});
      if (a.est.empty()) emptyAt = a.cell.t;
    }
    const bool early = a.cell.soc > 3;
    CHECK(emptyAt && !early, "empty at soc %.1f (seen %d)", a.cell.soc, emptyAt != 0);
    CHECK(a.est.status(false).percent == 0, "0%% when empty: %d", a.est.status(false).percent);
    a.mem.emptyShutdown = 1;                   // what Power saves as it shuts down
    const float off = a.cell.volts() + 0.08f;  // load gone: it recovers a little, still no start
    CHECK(!BatteryEstimator::canStartAfterEmpty(a.mem, off), "starts again empty: %.3f V, last %.3f V, cell %.1f%%", off,
          a.mem.lastRestVolts, a.cell.soc);
    a.cell.plugged = true;
    CHECK(BatteryEstimator::canStartAfterEmpty(a.mem, a.cell.volts()), "won't start on a charger (%.2f V, last %.2f V)",
          a.cell.volts(), a.mem.lastRestVolts);
    Run b;
    b.mem = a.mem;
    b.cell = a.cell;
    b.est.resume(b.cell.t, b.cell.volts(), false);
    b.run(60 * 1000, [](const BatteryStatus&) {});
    CHECK(b.mem.emptyShutdown == 0 && b.est.status(false).state == ChargeState::Charging, "charging after empty: flag %d",
          b.mem.emptyShutdown);
    printf("empty: shut down at cell %.1f%%; on a charger it starts and charges\n", a.cell.soc);
  }

  // 13) Started while already on a slow charger (a computer's USB port): no plug-in to see,
  //     the cell creeps up a few mV a minute. Charging within 20 minutes.
  {
    Run a;
    a.cell.soc = 12;
    a.cell.plugged = true;
    a.cell.chargeA = 0.3f;
    uint32_t seenAt = 0;
    a.run(30 * 60 * 1000, [&](const BatteryStatus& x) { if (!seenAt && x.state == ChargeState::Charging) seenAt = a.cell.t; });
    CHECK(seenAt && seenAt <= 20 * 60 * 1000, "slow charger seen after %lu s", (unsigned long)(seenAt / 1000));
    printf("started on a slow charger: charging seen after %lu min\n", (unsigned long)(seenAt / 60000));
  }
  // ...and on battery, the screen going off (the load drops, the cell recovers) is not a charger
  {
    Run a;
    a.cell.soc = 50;
    a.run(10 * 60 * 1000, [](const BatteryStatus&) {});
    a.backlightSteps = false;                    // just this one drop
    a.cell.loadA = 0.3f;                         // less load: +22 mV at once, then it keeps falling slowly
    int wrong = 0;
    a.run(40 * 60 * 1000, [&](const BatteryStatus& x) {
      if (x.state == ChargeState::Charging && !wrong && getenv("TRACE2")) printf("  wrong at t+%lu s: %s soc %.2f\n", (unsigned long)(a.cell.t / 1000), Power::stateText(x.state), a.cell.soc);
      if (x.state == ChargeState::Charging) ++wrong;
    });
    CHECK(wrong == 0, "load drop looked like charging %d times", wrong);
  }

  // 12) The older battery file (v3) is still read by Power: its layout must not have moved
  CHECK(offsetof(BatteryMemory, lastRestVolts) == BATTERY_MEMORY_V3_SIZE, "v3 prefix is %zu bytes",
        offsetof(BatteryMemory, lastRestVolts));

  printf(g_failures ? "%d FAILED\n" : "battery_test: all passed\n", g_failures);
  return g_failures ? 1 : 0;
}

// The test links only the estimator; Power::stateText lives in core/Power.cpp.
const char* Power::stateText(ChargeState s) {
  static const char* names[] = {"Measuring", "No battery", "On battery", "Charging", "Charged"};
  return names[int(s)];
}
