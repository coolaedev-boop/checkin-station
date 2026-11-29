#pragma once
// ============================================================================
//  Device: chip health, battery, haptics and boot progress.
// ============================================================================
#include <stdint.h>

struct SystemMetrics {
  uint32_t    uptimeSec;
  uint32_t    heapFree;       // internal RAM free (bytes)
  uint32_t    heapMin;        // lowest it has been since boot
  uint32_t    heapMaxAlloc;
  uint32_t    heapTotal;
  uint32_t    psramFree;
  uint32_t    psramTotal;
  float       chipTempC;
  int8_t      wifiRssi;
  uint32_t    cpuMhz;
  const char* resetReason;
};

namespace Telemetry {
void          begin();
SystemMetrics read();
const char*   deviceId();       // 12-char hex ID from the MAC
}  // namespace Telemetry

namespace Power {
void begin();
int  batteryPercent();          // 0-100, or -1 while unknown (no battery, or not measured yet)
void setBacklight(int percent); // 0-100
}  // namespace Power

// DRV2605L + LRA (see cad/README.md, Haptics). Silent no-ops when the driver isn't fitted.
namespace Haptics {
enum class Effect : uint8_t {
  Tap,        // any button
  Tick,       // keypad key, tab, list row
  ToggleOn,
  ToggleOff,
  Success,    // signed in, checked in/out, scan accepted
  Error,      // wrong PIN, unknown barcode, can't do that
  PowerOn,    // boot finished
  Sleep,
};
void begin();
void play(Effect e);
bool present();
}  // namespace Haptics

// What the loading screen shows while the device starts.
namespace Boot {
struct Progress {
  uint8_t  percent;             // 0-100
  uint16_t photosDone, photosTotal;
  bool     finished;
};
Progress progress();
}  // namespace Boot
