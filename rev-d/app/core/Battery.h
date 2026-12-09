#pragma once
// ============================================================================
//  BatteryEstimator: turns cell-voltage samples into what Settings and the status
//  bar show (charge, charging or not, health, cycles, time left) and decides when
//  Low Power Mode turns itself on and off. No hardware and no files in here, so the
//  simulator and the unit test drive exactly the code the P4 runs.
//
//  Without a fuel gauge these are estimates:
//    percent      resting-voltage curve of a LiPo, read through a slow filter and only
//                 allowed to move one way (down on battery, up on charge), so load
//                 spikes and backlight changes don't make it jump around.
//    charging     the board has no charger status line: plugging in makes the cell
//                 voltage jump up, unplugging makes it drop, and a charge keeps climbing.
//    cycles       every percent used on battery is counted; 100 of them = one cycle.
//    health       wear from cycles: 100% new, 80% at BATTERY_RATED_CYCLES.
//    time left    learned from how fast the percent actually falls, separately for
//                 normal use and Low Power Mode, starting from a guess at the draw.
//    restarts     where it was (percent, resting voltage, charging or not) is saved, so after a
//                 restart it picks up at once; a charger's push on the cell since then means
//                 it's charging now. Plugging in USB restarts this board (see docs/hardware.md).
//    empty        on battery at 0% (START_MIN_VOLTS resting): time to shut down cleanly.
// ============================================================================
#include "Config.h"
#include "Device.h"
#include <stddef.h>
#include <stdint.h>

// What the device keeps about its battery across restarts (saved as a small file).
struct BatteryMemory {
  static constexpr uint32_t MAGIC    = 0xBA770004;
  static constexpr uint32_t MAGIC_V3 = 0xBA770003;   // older file: the fields up to chargeMinPerPercent
  uint32_t magic            = MAGIC;
  float    drainedPercent   = 0;          // every percent used on battery, added up
  float    minPerPercent[2] = {0, 0};     // learned drain: [normal, Low Power Mode]; 0 = not yet
  uint32_t secondsOnBattery = 0;
  uint8_t  lowPower         = 0;
  uint8_t  lowPowerAuto     = 0;          // turned on because the battery got low
  uint8_t  pad[2]           = {0, 0};
  float    chargeMinPerPercent = 0;       // learned charge speed below 80%; 0 = not yet
  // Last seen, for a restart
  float    lastRestVolts = 0;             // the cell's resting voltage (what it reads with no load or charger); 0 = unknown
  int8_t   lastPercent   = -1;
  uint8_t  lastState     = 0;             // ChargeState
  uint8_t  emptyShutdown = 0;             // shut itself down empty: starts again only once charged a little
  uint8_t  pad2          = 0;
};
constexpr size_t BATTERY_MEMORY_V3_SIZE = 28;   // sizeof the MAGIC_V3 layout

class BatteryEstimator {
 public:
  explicit BatteryEstimator(BatteryMemory& mem) : mem_(mem) {}

  // At power-on, before the first update(): carry on from the saved state (see "restarts" above)
  void resume(uint32_t nowMs, float cellVolts, bool lowPower);

  // One sample, every couple of seconds. cellVolts < 0 means the ADC read failed.
  // Returns true when the memory changed enough that it should be saved.
  bool update(uint32_t nowMs, float cellVolts, bool lowPower);

  // On battery and out of charge: save everything and shut down now (Power does)
  bool empty() const { return state_ == ChargeState::Discharging && lowRun_ >= 3; }
  // With an empty-battery shutdown on record (memory.emptyShutdown), may it start? Volts as
  // measured at power-on, nothing big running.
  static bool canStartAfterEmpty(const BatteryMemory& m, float volts) {
    return volts >= START_RESUME_VOLTS || (m.lastRestVolts > 0 && volts - m.lastRestVolts >= 0.06f);
  }

  BatteryStatus status(bool lowPower) const;

  // Low Power Mode: +1 turn it on (automatically), -1 turn it off (it came on
  // automatically and the battery is charged again), 0 leave it.
  int  autoLowPower(bool on, bool automatic);
  void userSetLowPower(bool on);           // someone flipped it in Settings: don't fight them

  static int   percentFor(float restingVolts);
  // At power-on, before anything big is running: is there enough to start? (no battery or
  // no reading: yes, it's running on USB)
  static bool  tooLowToStart(float volts) { return volts >= 2.5f && volts < START_MIN_VOLTS; }
  // A charger was plugged in since `before` (its push on the cell), or the cell recovered
  static bool  canStartNow(float before, float now) { return now >= START_RESUME_VOLTS || now - before >= 0.06f; }
  static float defaultMinPerPercent(bool lowPower);
  static float loadSagVolts(bool lowPower);   // how far below resting the cell reads while it powers us
  float chargeMinPerPercent() const;       // learned, or the first guess from Config.h

 private:
  static constexpr int HISTORY = 31;       // one filtered sample per 10 s: 5 minutes
  static constexpr int SLOW_HISTORY = 16;  // one per minute: 15 minutes, for a slow charger
  float delta(int back) const;             // fast-filtered volts now minus `back` slots ago; NAN if unknown
  bool  steadyClimb() const;               // 5-minute averages rising, twice running
  void  setState(ChargeState s);
  float restVolts(bool lowPower) const;     // the filtered reading as a resting voltage

  BatteryMemory& mem_;
  ChargeState    state_       = ChargeState::Unknown;
  float          fast_        = 0;          // ~8 s filter: trend detection
  float          slow_        = 0;          // ~60 s filter: the percent
  int            shown_       = -1;
  uint32_t       lastMs_      = 0;
  uint32_t       startMs_     = 0;          // when the current battery was first seen
  uint32_t       histMs_      = 0;
  float          hist_[HISTORY] = {};
  int            histCount_   = 0;
  int            histHead_    = 0;
  uint32_t       slowMs_      = 0;
  float          slowHist_[SLOW_HISTORY] = {};
  int            slowCount_   = 0;
  int            slowHead_    = 0;
  uint32_t       anchorMs_    = 0;          // drain-rate measurement: start time...
  int            anchorPct_   = -1;         // ...and percent
  bool           anchorLow_   = false;      // ...and mode
  uint32_t       chargeSince_ = 0;          // when this charge was seen to start...
  int            chargeFromPct_ = -1;       // ...and the percent it started from
  uint32_t       cvSince_ = 0;              // when the charger went to topping up (constant voltage); 0 = not yet
  uint32_t       unsavedMs_   = 0;          // battery time under a second, carried over
  uint32_t       savedSec_    = 0;          // secondsOnBattery at the last save
  bool           autoArmed_   = true;
  int            upRun_       = 0;          // samples in a row well above the filter: a charger
  int            downRun_     = 0;          // ...well below: unplugged
  int            lowRun_      = 0;          // samples in a row at empty
  int            savedPct_    = -2;         // lastPercent/lastState as last returned for saving
  ChargeState    savedState_  = ChargeState::Unknown;
};
