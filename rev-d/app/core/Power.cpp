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

namespace {
std::mutex        g_mutex;                       // the estimator and its memory
BatteryMemory     g_mem;
BatteryEstimator  g_est(g_mem);
std::atomic<bool> g_lowPower{false}, g_lowPowerAuto{false}, g_lastAuto{false};

std::string memoryPath() { return std::string(Platform::dataDir()) + "/battery.bin"; }

void load() {
  FILE* f = fopen(memoryPath().c_str(), "rb");
  if (!f) return;
  BatteryMemory m;
  if (fread(&m, 1, sizeof(m), f) == sizeof(m) && m.magic == BatteryMemory::MAGIC) g_mem = m;
  fclose(f);
}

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

void poll() {                                    // PowerHw calls this every POWER_POLL_MS
  const float volts = PowerHw::cellVolts();
  BatteryMemory copy;
  bool dirty;
  int  action;
  {
    std::lock_guard<std::mutex> lock(g_mutex);
    dirty  = g_est.update(Platform::millis(), volts, g_lowPower);
    action = g_est.autoLowPower(g_lowPower, g_lowPowerAuto);
    if (action) {
      setMode(action > 0, true);
      g_lastAuto = true;
      dirty = true;
    }
    copy = g_mem;
  }
  if (action) BESS_LOG("power", "Low Power Mode %s automatically", action > 0 ? "on" : "off");
  if (dirty) save(copy);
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
  }
  PowerHw::begin(poll);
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
