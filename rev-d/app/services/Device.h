#pragma once
// ============================================================================
//  Device: chip health, battery, haptics and boot progress.
// ============================================================================
#include <stdint.h>

struct SystemMetrics {  // see Power::battery() for the battery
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

// What the battery is doing. The board has no charge-status line (the ETA6098's STAT pin
// only goes to a test point), so charging is read from the voltage trend.
enum class ChargeState : uint8_t {
  Unknown,        // still measuring (the first minute after boot)
  NoBattery,      // nothing on the battery socket: running on USB
  Discharging,    // on battery
  Charging,       // on USB, voltage climbing
  Full,           // on USB, held at the top of charge
};

struct BatteryStatus {
  ChargeState state;
  int         percent;          // 0-100, or -1 while unknown
  float       volts;            // filtered cell voltage, 0 while unknown
  int         healthPercent;    // estimated from wear (charge cycles), 0-100
  float       cycles;           // full charge cycles used, counted since this battery was first seen
  uint32_t    minutesLeft;      // estimated runtime on battery; UINT32_MAX while charging or unknown
  uint32_t    minutesToFull;    // charging: estimated time to full; UINT32_MAX while estimating or not charging; 0 when full
  uint32_t    hoursOnBattery;   // lifetime hours this device has run on battery
};

namespace Power {
void          begin();
int           batteryPercent();   // 0-100, or -1 while unknown (no battery, or not measured yet)
BatteryStatus battery();
const char*   stateText(ChargeState s);   // "Charging", "On battery", ...
void          setBacklight(int percent);  // 0-100

// Low Power Mode: dimmer screen that turns off sooner, 30 fps, Wi-Fi radio sleeps between
// packets, Sheets sync every 15 min, no bulk photo downloads, only essential haptics.
// Turns itself on at LOW_POWER_AUTO_PERCENT on battery, and off again once a charge
// passes LOW_POWER_AUTO_OFF_PERCENT if it was turned on that way. Remembered across restarts.
bool lowPower();
bool lowPowerAutomatic();         // on because the battery got low, not because someone chose it
bool lastChangeAutomatic();       // the last switch on or off was the battery's doing
void setLowPower(bool on);        // from Settings

// At power-on, before the screen: it shut itself down with an empty battery and hasn't had a
// charge since (volts as measured then, nothing big running). The firmware then shows the empty
// battery and sleeps until a charger comes, instead of starting.
bool mustStayOff(float volts);
}  // namespace Power

// Board side of Power (firmware: Device.cpp, simulator: sim_services.cpp).
namespace PowerHw {
constexpr uint32_t POLL_MS = 2000;
void  begin(void (*poll)());      // set up the battery ADC; call poll() every POLL_MS from a background task
float cellVolts();                // battery voltage (averaged reading x divider); < 0 if the read failed
void  setBacklight(int percent);
// The battery is empty: show the empty battery and turn off (firmware: sleeps, looking for a
// charger, and never returns). Called once, from the polling task, after everything is saved.
void  shutDownEmpty(float volts);
}  // namespace PowerHw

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

// Motion sensor for auto-rotate (optional, on the board's I2C bus): MPU-6050/6500 family at
// 0x68/0x69, LSM6DS3/DSO family or QMI8658 at 0x6A/0x6B. Feeds gravity to Rotation about
// 10 times a second. Without one, Auto keeps the last orientation and Settings picks one.
namespace Motion {
void        begin();
bool        present();
const char* chip();               // "MPU-6050", ... or "none"
}  // namespace Motion

// What the loading screen shows while the device starts.
namespace Boot {
struct Progress {
  uint8_t  percent;             // 0-100
  uint16_t photosDone, photosTotal;
  bool     finished;
};
Progress progress();
}  // namespace Boot
