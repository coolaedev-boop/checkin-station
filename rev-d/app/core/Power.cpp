// Power: battery status and Low Power Mode, shared by the firmware and the simulator.
// The board side (ADC, backlight, the polling task) is PowerHw in Device.h.
#include "Battery.h"
#include "Config.h"
#include "Device.h"
#include "Platform.h"
#include <atomic>
#include <mutex>
#include <stdio.h>
#include <string>
#include <string.h>

namespace {
std::mutex        g_mutex;                       // the estimator and its memory
BatteryMemory     g_mem;
BatteryEstimator  g_est(g_mem);
std::atomic<bool> g_lowPower{false}, g_lowPowerAuto{false}, g_lastAuto{false};

std::string memoryPath() { return std::string(Platform::dataDir()) + "/battery.bin"; }

bool readMemory(BatteryMemory& out) {            // also takes the older, shorter file
  FILE* f = fopen(memoryPath().c_str(), "rb");
  if (!f) return false;
  BatteryMemory m;
  const size_t n = fread(&m, 1, sizeof(m), f);
  fclose(f);
  if (n == sizeof(m) && m.magic == BatteryMemory::MAGIC) {
    out = m;
    return true;
  }
  if (n == BATTERY_MEMORY_V3_SIZE && m.magic == BatteryMemory::MAGIC_V3) {
    BatteryMemory fresh;                         // the new fields start empty
    memcpy(static_cast<void*>(&fresh), &m, BATTERY_MEMORY_V3_SIZE);
    fresh.magic = BatteryMemory::MAGIC;
    out = fresh;
    return true;
  }
  return false;
}

void load() { readMemory(g_mem); }

void save(const BatteryMemory& m) {              // write then rename: a power cut keeps the old file
  const std::string path = memoryPath(), tmp = path + ".tmp";
  FILE* f = fopen(tmp.c_str(), "wb");
  if (!f) return;
  const bool ok = fwrite(&m, 1, sizeof(m), f) == sizeof(m);
  fclose(f);
  if (ok) rename(tmp.c_str(), path.c_str());
}

void setMode(bool on, bool automatic) {          // with g_mutex held
  g_lowPower = on;
  g_lowPowerAuto = on && automatic;
  g_mem.lowPower = on;
  g_mem.lowPowerAuto = on && automatic;
}

std::atomic<bool> g_shuttingDown{false};

void poll() {                                    // PowerHw calls this every POWER_POLL_MS
  if (g_shuttingDown) return;
  const float volts = PowerHw::cellVolts();
  BatteryMemory copy;
  bool dirty, empty;
  int  action;
  {
    std::lock_guard<std::mutex> lock(g_mutex);
    dirty  = g_est.update(Platform::millis(), volts, g_lowPower);
    empty  = g_est.empty();
    if (empty) {
      g_mem.emptyShutdown = 1;                   // starts again only once it has had some charge
      g_mem.lastPercent = 0;
      dirty = true;
    }
    action = g_est.autoLowPower(g_lowPower, g_lowPowerAuto);
    if (action) {
      setMode(action > 0, true);
      g_lastAuto = true;
      dirty = true;
    }
    copy = g_mem;
  }
  if (action) BESS_LOG("power", "Low Power Mode %s automatically", action > 0 ? "on" : "off");
  {
    static ChargeState logged = ChargeState::Unknown;   // only this task writes it
    const BatteryStatus b = Power::battery();
    if (b.state != logged) {
      logged = b.state;
      BESS_LOG("power", "%s, %d%% (%.3f V)", Power::stateText(b.state), b.percent, volts);
    }
  }
  if (dirty) save(copy);
  if (empty) {                                   // like a phone at 0%: everything is saved, turn off
    g_shuttingDown = true;
    BESS_LOG("power", "battery empty (%.2f V): shutting down", volts);
    PowerHw::shutDownEmpty(volts);
  }
}
}  // namespace

void Power::begin() {
  {
    std::lock_guard<std::mutex> lock(g_mutex);
    load();
    g_lowPower = g_mem.lowPower;
    g_lowPowerAuto = g_mem.lowPower && g_mem.lowPowerAuto;
    g_lastAuto = g_lowPowerAuto.load();
    BESS_LOG("power", "battery memory: %.1f cycles, %lu h on battery, Low Power Mode %s", g_mem.drainedPercent / 100.f,
             static_cast<unsigned long>(g_mem.secondsOnBattery / 3600), g_lowPower ? "on" : "off");
    // Pick up where it was: straight back to "Charging" after the restart that plugging in causes
    const float volts = PowerHw::cellVolts();
    g_est.resume(Platform::millis(), volts, g_lowPower);
    const BatteryStatus b = g_est.status(g_lowPower);
    BESS_LOG("power", "battery %.2f V, last %d%% at %.2f V: %s %d%%", volts, g_mem.lastPercent, g_mem.lastRestVolts,
             Power::stateText(b.state), b.percent);
  }
  PowerHw::begin(poll);
}

bool Power::mustStayOff(float volts) {
  BatteryMemory m;
  return readMemory(m) && m.emptyShutdown && !BatteryEstimator::canStartAfterEmpty(m, volts);
}

BatteryStatus Power::battery() {
  std::lock_guard<std::mutex> lock(g_mutex);
  return g_est.status(g_lowPower);
}

int Power::batteryPercent() { return battery().percent; }

const char* Power::stateText(ChargeState s) {
  switch (s) {
    case ChargeState::Unknown:     return "Measuring";
    case ChargeState::NoBattery:   return "No battery (USB)";
    case ChargeState::Discharging: return "On battery";
    case ChargeState::Charging:    return "Charging";
    case ChargeState::Full:        return "Charged";
  }
  return "";
}

void Power::setBacklight(int percent) { PowerHw::setBacklight(percent); }

bool Power::lowPower() { return g_lowPower.load(); }
bool Power::lowPowerAutomatic() { return g_lowPowerAuto.load(); }
bool Power::lastChangeAutomatic() { return g_lastAuto.load(); }

void Power::setLowPower(bool on) {
  BatteryMemory copy;
  {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (on == g_lowPower.load() && !g_lowPowerAuto.load()) return;
    setMode(on, false);
    g_lastAuto = false;
    g_est.userSetLowPower(on);
    copy = g_mem;
  }
  BESS_LOG("power", "Low Power Mode %s", on ? "on" : "off");
  save(copy);
}
