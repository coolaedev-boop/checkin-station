#include "Battery.h"
#include "Config.h"
#include <math.h>

namespace {
constexpr float    NO_BATTERY_V    = 2.5f;     // below this nothing is on the socket
constexpr float    CHARGE_OFFSET_V = 0.10f;    // a charging cell reads this much above its resting voltage
constexpr float    FULL_V          = 4.15f;
constexpr float    JUMP_V          = 0.060f;   // plug in / unplug: this much within 30 s
constexpr float    CLIMB_5MIN_V    = 0.030f;   // a slow charge: this much over 5 minutes...
constexpr float    CLIMB_2MIN_V    = 0.008f;   // ...and still rising over the last 2
constexpr float    FALL_5MIN_V     = -0.020f;
constexpr float    FALL_2MIN_V     = -0.005f;
constexpr float    FLAT_2MIN_V     = 0.004f;
constexpr float    RAW_JUMP_V      = 0.080f;   // two readings in a row this far from the 8 s filter: plugged in / unplugged
constexpr float    STEADY_5MIN_V   = 0.004f;   // a slow charger (a computer's USB port): this much per 5 min, twice running
constexpr float    FULL_DROP_V     = 0.040f;   // charged and held flat by the charger: unplugged at this drop
constexpr float    BOOT_CHARGER_V  = 0.060f;   // at power-on, this much above the last resting voltage: on a charger
constexpr uint32_t SETTLE_MS       = 120000;   // Unknown until this long after the battery is seen
constexpr uint32_t SAVE_EVERY_MS   = 10 * 60 * 1000;
constexpr uint32_t CHARGE_SETTLE_MS = 3 * 60 * 1000;   // before saying how long a charge will take
// Charging, as phones show it: the cell voltage says little until the charger switches to
// topping up (constant voltage, at FULL_V), so until then the percent climbs with time from
// where it started, at the learned charge speed. Topping up takes about TOP_UP_MS and covers
// the last TOP_UP_FROM..100%. "Charged" is when it's done.
constexpr int      TOP_UP_FROM     = 85;
constexpr uint32_t TOP_UP_MS       = 35 * 60 * 1000;

float approach(float current, float target, uint32_t dtMs, float tauMs) {
  const float a = dtMs >= tauMs ? 1.f : float(dtMs) / tauMs;
  return current + (target - current) * a;
}
}  // namespace

int BatteryEstimator::percentFor(float v) {   // resting LiPo voltage -> charge, START_MIN_VOLTS empty, 4.2 V full
  static const float V[] = {START_MIN_VOLTS, 3.45f, 3.68f, 3.74f, 3.77f, 3.79f, 3.82f, 3.87f, 3.92f, 3.98f, 4.06f, 4.20f};
  static const int   P[] = {0, 5, 10, 20, 30, 40, 50, 60, 70, 80, 90, 100};
  if (v <= V[0]) return 0;
  for (int i = 1; i < 12; ++i)
    if (v < V[i]) return P[i - 1] + int((v - V[i - 1]) / (V[i] - V[i - 1]) * float(P[i] - P[i - 1]));
  return 100;
}

float BatteryEstimator::defaultMinPerPercent(bool lowPower) {   // until the real rate is learned
  const float wh = BATTERY_MAH * 3.7f / 1000.f;
  const float w  = (lowPower ? LOW_POWER_DRAW_MW : BATTERY_DRAW_MW) / 1000.f;
  return wh / w * 60.f / 100.f;
}

float BatteryEstimator::loadSagVolts(bool lowPower) {
  const float amps = (lowPower ? LOW_POWER_DRAW_MW : BATTERY_DRAW_MW) / 1000.f / 3.8f;
  return amps * BATTERY_IR_OHMS;
}

float BatteryEstimator::delta(int back) const {
  if (back >= histCount_) return NAN;
  const int now = (histHead_ - 1 + HISTORY) % HISTORY;
  const int then = (histHead_ - 1 - back + 2 * HISTORY) % HISTORY;
  return hist_[now] - hist_[then];
}

// A slow charger moves the cell only a few mV a minute, under the 5-minute test. On battery
// the voltage can only recover after the load drops (the screen going off), and that comes
// at once and then levels off; a charge keeps rising in every stretch.
// Averages over each 5 minutes, so a load that comes and goes (sync, the screen) cancels out.
bool BatteryEstimator::steadyClimb() const {
  if (slowCount_ < SLOW_HISTORY) return false;
  auto mean = [&](int from) {                   // the 5 one-minute samples from `from` back
    float sum = 0;
    for (int i = from; i < from + 5; ++i) sum += slowHist_[(slowHead_ - 1 - i + 2 * SLOW_HISTORY) % SLOW_HISTORY];
    return sum / 5.f;
  };
  const float now = mean(0), before = mean(5), first = mean(10);
  return now - before >= STEADY_5MIN_V && before - first >= STEADY_5MIN_V;
}

float BatteryEstimator::chargeMinPerPercent() const {
  return mem_.chargeMinPerPercent > 0 ? mem_.chargeMinPerPercent : float(BATTERY_MAH) / BATTERY_CHARGE_MA * 60.f / 100.f;
}

float BatteryEstimator::restVolts(bool lowPower) const {
  if (state_ == ChargeState::Charging) return slow_ - CHARGE_OFFSET_V;
  if (state_ == ChargeState::Full) return slow_;
  return slow_ + loadSagVolts(lowPower);
}

void BatteryEstimator::resume(uint32_t nowMs, float v, bool lowPower) {
  if (v < NO_BATTERY_V || mem_.lastPercent < 0 || mem_.lastRestVolts <= 0) return;   // nothing to go on: measure
  update(nowMs, v, lowPower);                   // the first sample: filters start here, state Unknown
  const int last = mem_.lastPercent > 100 ? 100 : mem_.lastPercent;
  if (v - mem_.lastRestVolts >= BOOT_CHARGER_V) {             // pushed up since: a charger
    setState(ChargeState::Charging);
    chargeFromPct_ = shown_ = last;
  } else if (ChargeState(mem_.lastState) == ChargeState::Full && v >= FULL_V - 0.03f) {
    setState(ChargeState::Full);
    shown_ = 100;
  } else {
    const int raw = percentFor(v + loadSagVolts(lowPower));
    if (raw - last <= 10 && last - raw <= 10) {                // same battery, about where it was
      setState(ChargeState::Discharging);
      shown_ = raw < last ? raw : last;
    }                                                          // else: changed while off: measure as usual
  }
}

void BatteryEstimator::setState(ChargeState s) {
  if (s == state_) return;
  if (s == ChargeState::Charging) {
    chargeSince_ = lastMs_;
    chargeFromPct_ = shown_;                    // where it was on battery (-1: unknown, worked out below)
    cvSince_ = 0;
  }
  state_ = s;
  slow_  = fast_;                               // the charger's push on the voltage comes and goes at once
  shown_ = -1;                                  // the percent starts over from the voltage
  anchorPct_ = -1;
}

bool BatteryEstimator::update(uint32_t nowMs, float v, bool lowPower) {
  if (v < 0) return false;                      // ADC failed this time
  const uint32_t dt = lastMs_ ? nowMs - lastMs_ : 0;
  lastMs_ = nowMs;

  if (v < NO_BATTERY_V) {
    state_ = ChargeState::NoBattery;
    fast_ = slow_ = 0;
    shown_ = -1;
    histCount_ = histHead_ = 0;
    anchorPct_ = -1;
    return false;
  }
  float step = 0, stepSlow = 0;                 // this reading against the filters: a plug in shows here first
  if (fast_ == 0) {                             // first sample of this battery
    fast_ = slow_ = v;
    state_ = ChargeState::Unknown;
    startMs_ = histMs_ = nowMs;
    histCount_ = histHead_ = 0;
    slowMs_ = nowMs;
    slowCount_ = slowHead_ = 0;
  } else {
    step  = v - fast_;
    stepSlow = v - slow_;
    fast_ = approach(fast_, v, dt, 8000.f);
    slow_ = approach(slow_, v, dt, 60000.f);
  }
  upRun_   = step >= RAW_JUMP_V ? upRun_ + 1 : 0;
  // charged, the charger holds the cell flat: a smaller drop below the slow filter is enough
  downRun_ = (state_ == ChargeState::Full ? stepSlow <= -FULL_DROP_V : step <= -RAW_JUMP_V) ? downRun_ + 1 : 0;
  const bool pluggedIn = upRun_ >= 2, unplugged = downRun_ >= 2;
  if (histCount_ == 0 || nowMs - histMs_ >= 10000) {
    histMs_ = nowMs;
    hist_[histHead_] = fast_;
    histHead_ = (histHead_ + 1) % HISTORY;
    if (histCount_ < HISTORY) ++histCount_;
  }

  if (slowCount_ == 0 || nowMs - slowMs_ >= 60000) {
    slowMs_ = nowMs;
    slowHist_[slowHead_] = slow_;                // the 60 s filter: noise would hide a few mV a minute
    slowHead_ = (slowHead_ + 1) % SLOW_HISTORY;
    if (slowCount_ < SLOW_HISTORY) ++slowCount_;
  }

  bool save = false;

  // ---- Charging or not, from the voltage trend ----------------------------------------
  const float d30 = delta(3), d2 = delta(12), d5 = delta(30);
  const bool  jumpUp = d30 >= JUMP_V, jumpDown = d30 <= -JUMP_V;
  const bool  climbing = d5 >= CLIMB_5MIN_V && d2 >= CLIMB_2MIN_V;
  const bool  falling = d5 <= FALL_5MIN_V && d2 <= FALL_2MIN_V;
  switch (state_) {
    case ChargeState::Unknown:
      if (jumpUp || climbing || pluggedIn) setState(ChargeState::Charging);
      else if (nowMs - startMs_ >= SETTLE_MS)
        setState(fast_ >= FULL_V && fabsf(d2) <= FLAT_2MIN_V ? ChargeState::Full : ChargeState::Discharging);
      break;
    case ChargeState::Discharging:
      if (jumpUp || climbing || pluggedIn || steadyClimb()) setState(ChargeState::Charging);
      break;
    case ChargeState::Charging:
      if (jumpDown || falling || unplugged) {
        setState(ChargeState::Discharging);
      } else {
        if (!cvSince_ && fast_ >= FULL_V) cvSince_ = nowMs;   // topping up now
        if (cvSince_ && nowMs - cvSince_ >= TOP_UP_MS) {
          // A whole charge seen: learn how fast it went before topping up
          const int pts = TOP_UP_FROM - chargeFromPct_;
          if (chargeFromPct_ >= 0 && pts >= 10 && cvSince_ > chargeSince_) {
            float mpp = float(cvSince_ - chargeSince_) / 60000.f / float(pts);
            mpp = mpp < 0.2f ? 0.2f : mpp > 30.f ? 30.f : mpp;
            float& learned = mem_.chargeMinPerPercent;
            learned = learned > 0 ? learned * 0.5f + mpp * 0.5f : mpp;
            save = true;
          }
          setState(ChargeState::Full);
        }
      }
      break;
    case ChargeState::Full:
      if (jumpDown || unplugged || (fast_ < FULL_V - 0.1f && falling)) setState(ChargeState::Discharging);
      else if (d2 >= CLIMB_2MIN_V && fast_ < FULL_V) setState(ChargeState::Charging);
      break;
    case ChargeState::NoBattery: break;
  }

  // ---- Percent: only moves one way at a time --------------------------------------------
  const int before = shown_;
  if (state_ == ChargeState::Full) {
    shown_ = 100;
  } else if (state_ == ChargeState::Charging) {
    if (chargeFromPct_ < 0) chargeFromPct_ = percentFor(slow_ - CHARGE_OFFSET_V);   // plugged in before we knew
    float expected = float(chargeFromPct_) + float(nowMs - chargeSince_) / 60000.f / chargeMinPerPercent();
    if (expected > TOP_UP_FROM + 5) expected = TOP_UP_FROM + 5;                // the voltage has to say it's topping up
    if (cvSince_) {
      const float topUp = TOP_UP_FROM + (99 - TOP_UP_FROM) * float(nowMs - cvSince_) / float(TOP_UP_MS);
      if (topUp > expected) expected = topUp;
    }
    const int pct = expected > 99 ? 99 : int(expected);
    if (pct > shown_) shown_ = pct;
  } else {
    // The curve is for a resting cell: a charging cell reads high, a loaded one reads low
    // (the draw through the pack's internal resistance, ~70 mV in normal use).
    const float rest = state_ == ChargeState::Charging ? slow_ - CHARGE_OFFSET_V : slow_ + loadSagVolts(lowPower);
    const int raw = percentFor(rest);
    if (shown_ < 0 || state_ == ChargeState::Unknown) shown_ = raw;
    else if (state_ == ChargeState::Discharging) shown_ = raw < shown_ ? raw : shown_;
  }

  // ---- Empty: 0% resting, or a reading under load that low, for three samples in a row ----
  const bool atEmpty = state_ == ChargeState::Discharging &&
                       (fast_ + loadSagVolts(lowPower) <= START_MIN_VOLTS || v < EMPTY_FLOOR_VOLTS);
  lowRun_ = atEmpty ? lowRun_ + 1 : 0;
  if (lowRun_ >= 3) shown_ = 0;
  if (mem_.emptyShutdown && (state_ == ChargeState::Charging || state_ == ChargeState::Full ||
                             (state_ == ChargeState::Discharging && restVolts(lowPower) >= START_RESUME_VOLTS))) {
    mem_.emptyShutdown = 0;                     // charged since: starts normally again
    save = true;
  }

  // ---- Last seen, for a restart ----------------------------------------------------------
  if ((state_ == ChargeState::Discharging || state_ == ChargeState::Charging || state_ == ChargeState::Full) &&
      shown_ >= 0 && (shown_ != savedPct_ || state_ != savedState_)) {
    savedPct_ = shown_;
    savedState_ = state_;
    mem_.lastPercent = int8_t(shown_);
    mem_.lastState = uint8_t(state_);
    mem_.lastRestVolts = restVolts(lowPower);
    save = true;
  }

  // ---- Wear, lifetime and drain rate (on battery only) ------------------------------------
  if (state_ == ChargeState::Discharging) {
    if (before >= 0 && shown_ < before) {
      mem_.drainedPercent += float(before - shown_);
      save = true;
    }
    unsavedMs_ += dt;                           // lifetime, in whole seconds
    if (unsavedMs_ >= 1000) {
      const uint32_t s = unsavedMs_ / 1000;
      mem_.secondsOnBattery += s;
      unsavedMs_ -= s * 1000;
    }
    if (anchorPct_ < 0 || anchorLow_ != lowPower || shown_ > anchorPct_) {
      anchorMs_ = nowMs;
      anchorPct_ = shown_;
      anchorLow_ = lowPower;
    } else if (anchorPct_ - shown_ >= 2) {      // two points gone: how long did that take?
      float mpp = float(nowMs - anchorMs_) / 60000.f / float(anchorPct_ - shown_);
      mpp = mpp < 0.3f ? 0.3f : mpp > 60.f ? 60.f : mpp;
      float& learned = mem_.minPerPercent[lowPower ? 1 : 0];
      learned = learned > 0 ? learned * 0.6f + mpp * 0.4f : mpp;
      anchorMs_ = nowMs;
      anchorPct_ = shown_;
      save = true;
    }
  } else {
    anchorPct_ = -1;
  }

  if (mem_.secondsOnBattery - savedSec_ >= SAVE_EVERY_MS / 1000) save = true;
  if (save) savedSec_ = mem_.secondsOnBattery;
  return save;
}

BatteryStatus BatteryEstimator::status(bool lowPower) const {
  BatteryStatus s{};
  s.state          = state_;
  s.percent        = shown_;
  s.volts          = state_ == ChargeState::NoBattery ? 0.f : slow_;
  s.cycles         = mem_.drainedPercent / 100.f;
  const float health = 100.f - 20.f * s.cycles / float(BATTERY_RATED_CYCLES);
  s.healthPercent  = health < 0 ? 0 : health > 100 ? 100 : int(lroundf(health));
  s.hoursOnBattery = mem_.secondsOnBattery / 3600;
  s.minutesLeft    = UINT32_MAX;
  if ((state_ == ChargeState::Discharging || state_ == ChargeState::Unknown) && shown_ >= 0) {
    const float learned = mem_.minPerPercent[lowPower ? 1 : 0];
    s.minutesLeft = uint32_t(float(shown_) * (learned > 0 ? learned : defaultMinPerPercent(lowPower)));
  }
  // To full: only once the charge has held a while (a plug-in jump settles first), so the
  // number shown means something; "estimating" before that.
  s.minutesToFull = UINT32_MAX;
  if (state_ == ChargeState::Full) s.minutesToFull = 0;
  else if (state_ == ChargeState::Charging && shown_ >= 0 && lastMs_ - chargeSince_ >= CHARGE_SETTLE_MS) {
    float ms = cvSince_ ? float(TOP_UP_MS) - float(lastMs_ - cvSince_)
                        : float(TOP_UP_FROM - (shown_ < TOP_UP_FROM ? shown_ : TOP_UP_FROM)) * chargeMinPerPercent() * 60000.f + TOP_UP_MS;
    s.minutesToFull = ms < 60000.f ? 1 : uint32_t(ms / 60000.f + 0.5f);
  }
  return s;
}

int BatteryEstimator::autoLowPower(bool on, bool automatic) {
  if (shown_ < 0) return 0;
  if (state_ == ChargeState::Discharging) {
    if (shown_ > LOW_POWER_AUTO_PERCENT + 5) autoArmed_ = true;
    if (!on && autoArmed_ && shown_ <= LOW_POWER_AUTO_PERCENT) {
      autoArmed_ = false;                        // once per discharge
      return +1;
    }
  } else if (state_ == ChargeState::Charging || state_ == ChargeState::Full) {
    autoArmed_ = true;
    if (on && automatic && shown_ >= LOW_POWER_AUTO_OFF_PERCENT) return -1;
  }
  return 0;
}

void BatteryEstimator::userSetLowPower(bool on) {
  if (!on) autoArmed_ = false;                   // turned off while low: stay off until it recovers
}
