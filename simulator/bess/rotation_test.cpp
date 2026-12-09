// Host test for core/Rotation.cpp: the orientation detector (gravity in, orientation out,
// no flicker) and the Auto/fixed modes. From repo root: make -C simulator/bess test
#include "Rotation.h"
#include "Platform.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string>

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

// "down" at an angle in the panel's plane (0 = panel right, 90 = panel bottom), tilted
// `tiltDeg` up from flat (90 = upright), plus a little noise.
struct Sample { float x, y, z; };
Sample down(float angleDeg, float tiltDeg = 80.f) {
  const float a = angleDeg * float(M_PI) / 180.f, t = tiltDeg * float(M_PI) / 180.f;
  auto n = [] { return (float(rand() % 2001) / 1000.f - 1.f) * 0.03f; };
  return {cosf(a) * sinf(t) + n(), sinf(a) * sinf(t) + n(), cosf(t) + n()};
}

// Feeds one angle at 10 Hz for `ms`; returns what was shown at the end and when it changed
Orientation hold(OrientationDetector& d, uint32_t& now, float angle, uint32_t ms, uint32_t* changedAt = nullptr,
                 float tilt = 80.f) {
  const Orientation start = d.current();
  Orientation o = start;
  for (uint32_t end = now + ms; now < end; now += 100) {
    const Sample s = down(angle, tilt);
    o = d.update(s.x, s.y, s.z, now);
    if (changedAt && o != start && !*changedAt) *changedAt = now;
  }
  return o;
}
}  // namespace

// Rotation.cpp saves its settings: give it a folder and a clock
const char* g_dir = ".";
const char* Platform::dataDir() { return g_dir; }
uint32_t    Platform::millis() { return 0; }

int main(int argc, char** argv) {
  if (argc > 1) g_dir = argv[1];
  srand(3);
  uint32_t now = 1000;
  OrientationDetector d(Orientation::Landscape);

  // Held in landscape (panel's right side down): stays
  CHECK(hold(d, now, 0, 2000) == Orientation::Landscape, "landscape");

  // Turned clockwise (panel's top down): portrait, after the settle time, not before
  uint32_t t0 = now, changed = 0;
  CHECK(hold(d, now, -90, 1000, &changed) == Orientation::Portrait, "portrait");
  CHECK(changed >= t0 + OrientationDetector::SETTLE_MS && changed <= t0 + OrientationDetector::SETTLE_MS + 200,
        "settled after %lu ms", (unsigned long)(changed - t0));

  // In the band between two edges (45 degrees): keeps what it shows
  CHECK(hold(d, now, -45, 3000) == Orientation::Portrait, "45 degrees keeps portrait");
  CHECK(hold(d, now, -35, 3000) == Orientation::Portrait, "35 degrees off landscape still portrait");
  CHECK(hold(d, now, -25, 1000) == Orientation::Landscape, "25 degrees off landscape: landscape");

  // A short wobble toward another edge doesn't turn it
  CHECK(hold(d, now, 90, 300) == Orientation::Landscape, "300 ms wobble");
  CHECK(hold(d, now, 0, 1000) == Orientation::Landscape, "back");

  // Lying flat (or nearly) never turns it, whatever the in-plane noise
  CHECK(hold(d, now, 90, 3000, nullptr, 12.f) == Orientation::Landscape, "flat");

  // Upside down and the wrap at 180 degrees
  CHECK(hold(d, now, 179, 1000) == Orientation::LandscapeFlipped, "flipped landscape");
  CHECK(hold(d, now, -179, 1000) == Orientation::LandscapeFlipped, "wraps at 180");
  CHECK(hold(d, now, 90, 1000) == Orientation::PortraitFlipped, "flipped portrait");

  // Modes: fixed ones ignore the sensor; Auto without a sensor stays where it is
  Rotation::setMode(RotationMode::Auto);
  Rotation::setShown(Orientation::Landscape);
  Rotation::setSensorPresent(false);
  for (int i = 0; i < 20; ++i) Rotation::onDown(0, -1, 0, 5000 + 100 * i);   // portrait
  CHECK(Rotation::wanted() == Orientation::Landscape, "auto without sensor stays");
  Rotation::setSensorPresent(true);
  CHECK(Rotation::wanted() == Orientation::Portrait, "auto follows the sensor");
  Rotation::setMode(RotationMode::Landscape);
  CHECK(Rotation::wanted() == Orientation::Landscape, "fixed landscape");
  Rotation::setMode(RotationMode::PortraitFlipped);
  CHECK(Rotation::wanted() == Orientation::PortraitFlipped, "fixed flipped portrait");

  // Saved across a restart
  Rotation::setShown(Orientation::PortraitFlipped);
  Rotation::setMode(RotationMode::Auto);
  Rotation::setSensorPresent(false);
  Rotation::setShown(Orientation::Portrait);
  Rotation::begin();
  CHECK(Rotation::mode() == RotationMode::Auto && Rotation::shown() == Orientation::Portrait, "saved");
  remove((std::string(g_dir) + "/rotation.bin").c_str());

  printf(g_failures ? "%d FAILED\n" : "rotation_test: all passed\n", g_failures);
  return g_failures ? 1 : 0;
}
