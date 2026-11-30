#include "Rotation.h"
#include "Platform.h"
#include <atomic>
#include <math.h>
#include <stdio.h>
#include <string>

Orientation OrientationDetector::update(float x, float y, float z, uint32_t nowMs) {
  const float plane = sqrtf(x * x + y * y), total = sqrtf(x * x + y * y + z * z);
  if (total <= 0.f || plane / total < MIN_TILT) {   // lying flat (or no reading): keep what's shown
    haveCandidate_ = false;
    return current_;
  }
  // The edge nearest "down": 0 deg = panel right (+x), 90 = bottom (+y), 180 = left, -90 = top
  const float deg = atan2f(y, x) * 180.f / float(M_PI);
  static const struct { float deg; Orientation o; } EDGES[] = {
    {0.f, Orientation::Landscape}, {90.f, Orientation::PortraitFlipped},
    {180.f, Orientation::LandscapeFlipped}, {-90.f, Orientation::Portrait}, {-180.f, Orientation::LandscapeFlipped}};
  Orientation nearest = current_;
  float       off = 360.f;
  for (const auto& e : EDGES) {
    const float d = fabsf(deg - e.deg);
    if (d < off) { off = d; nearest = e.o; }
  }
  if (nearest == current_ || off > CAPTURE_DEG) {   // where it is, or in the band between two
    haveCandidate_ = false;
    return current_;
  }
  if (!haveCandidate_ || candidate_ != nearest) {
    candidate_ = nearest;
    candidateSince_ = nowMs;
    haveCandidate_ = true;
  } else if (nowMs - candidateSince_ >= SETTLE_MS) {
    current_ = candidate_;
    haveCandidate_ = false;
  }
  return current_;
}

namespace {
struct Saved {
  static constexpr uint32_t MAGIC = 0x0217A7E1;
  uint32_t magic = MAGIC;
  uint8_t  mode = uint8_t(RotationMode::Auto);
  uint8_t  shown = uint8_t(Orientation::Landscape);
  uint8_t  pad[2] = {0, 0};
};

std::atomic<uint8_t> g_mode{uint8_t(RotationMode::Auto)};
std::atomic<uint8_t> g_shown{uint8_t(Orientation::Landscape)};
std::atomic<uint8_t> g_sensed{uint8_t(Orientation::Landscape)};
std::atomic<bool>    g_present{false};
OrientationDetector  g_detector(Orientation::Landscape);   // the Motion task's alone

std::string path() { return std::string(Platform::dataDir()) + "/rotation.bin"; }

void save() {
  Saved s;
  s.mode = g_mode.load();
  s.shown = g_shown.load();
  const std::string p = path(), tmp = p + ".tmp";
  FILE* f = fopen(tmp.c_str(), "wb");
  if (!f) return;
  const bool ok = fwrite(&s, 1, sizeof(s), f) == sizeof(s);
  fclose(f);
  if (ok) rename(tmp.c_str(), p.c_str());
}
}  // namespace

void Rotation::begin() {
  FILE* f = fopen(path().c_str(), "rb");
  if (!f) return;
  Saved s;
  if (fread(&s, 1, sizeof(s), f) == sizeof(s) && s.magic == Saved::MAGIC && s.mode < uint8_t(RotationMode::Count) &&
      s.shown <= uint8_t(Orientation::PortraitFlipped)) {
    g_mode = s.mode;
    g_shown = g_sensed = s.shown;
    g_detector.reset(Orientation(s.shown));
  }
  fclose(f);
}

RotationMode Rotation::mode() { return RotationMode(g_mode.load()); }

void Rotation::setMode(RotationMode m) {
  if (uint8_t(m) == g_mode.load()) return;
  g_mode = uint8_t(m);
  save();
}

Orientation Rotation::wanted() {
  switch (mode()) {
    case RotationMode::Landscape:        return Orientation::Landscape;
    case RotationMode::Portrait:         return Orientation::Portrait;
    case RotationMode::LandscapeFlipped: return Orientation::LandscapeFlipped;
    case RotationMode::PortraitFlipped:  return Orientation::PortraitFlipped;
    default: break;
  }
  return g_present.load() ? Orientation(g_sensed.load()) : shown();   // Auto without a sensor: stay put
}

Orientation Rotation::shown() { return Orientation(g_shown.load()); }

void Rotation::setShown(Orientation o) {
  if (uint8_t(o) == g_shown.load()) return;
  g_shown = uint8_t(o);
  save();
}

bool Rotation::sensorPresent() { return g_present.load(); }
void Rotation::setSensorPresent(bool present) { g_present = present; }

void Rotation::onDown(float x, float y, float z, uint32_t nowMs) {
  g_sensed = uint8_t(g_detector.update(x, y, z, nowMs));
}

const char* Rotation::modeName(RotationMode m) {
  switch (m) {
    case RotationMode::Auto:             return "Auto";
    case RotationMode::Landscape:        return "Landscape";
    case RotationMode::Portrait:         return "Portrait";
    case RotationMode::LandscapeFlipped: return "Landscape (flipped)";
    case RotationMode::PortraitFlipped:  return "Portrait (flipped)";
    default:                             return "";
  }
}

const char* Rotation::name(Orientation o) {
  switch (o) {
    case Orientation::Landscape:        return "Landscape";
    case Orientation::Portrait:         return "Portrait";
    case Orientation::LandscapeFlipped: return "Landscape (flipped)";
    case Orientation::PortraitFlipped:  return "Portrait (flipped)";
  }
  return "";
}
