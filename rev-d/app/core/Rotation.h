#pragma once
// ============================================================================
//  Rotation: which way up the screen is drawn. Settings picks Auto or a fixed
//  orientation; in Auto, an accelerometer (Motion, on the board side) feeds gravity
//  in and the screen follows the way the device is held, like a phone.
//
//  Axes are the panel's own: it's a 720 x 1280 portrait panel. Seen from the front in
//  that native position, +x points right, +y down, +z out of the glass toward you.
//  "down" is where gravity pulls (the accelerometer reads the opposite at rest).
//
//    Landscape         panel's right side down (the original Figma layout, 1280 x 720)
//    LandscapeFlipped  panel's left side down
//    Portrait          panel's top down (the device turned clockwise from Landscape)
//    PortraitFlipped   panel's bottom down (its native position)
// ============================================================================
#include <stdint.h>

enum class Orientation : uint8_t { Landscape, Portrait, LandscapeFlipped, PortraitFlipped };
enum class RotationMode : uint8_t { Auto, Landscape, Portrait, LandscapeFlipped, PortraitFlipped, Count };

inline bool isPortrait(Orientation o) { return o == Orientation::Portrait || o == Orientation::PortraitFlipped; }
// How the display draws each orientation on the panel (esp_lvgl_adapter rotation, degrees)
inline int panelAngle(Orientation o) {
  switch (o) {
    case Orientation::Landscape:        return 270;   // the board's header end at the top
    case Orientation::LandscapeFlipped: return 90;
    case Orientation::Portrait:         return 180;
    case Orientation::PortraitFlipped:  return 0;
  }
  return 270;
}

// Turns gravity samples into an orientation, without flicker: the device has to be clearly
// tilted (not lying flat), within 30 degrees of the new edge (so a 15 degree band either side
// of each 45 degree boundary keeps the current one), and held there for SETTLE_MS.
class OrientationDetector {
 public:
  static constexpr uint32_t SETTLE_MS = 400;
  static constexpr float    MIN_TILT = 0.42f;   // in-plane share of gravity: about 25 degrees off flat
  static constexpr float    CAPTURE_DEG = 30.f;

  explicit OrientationDetector(Orientation start) : current_(start), candidate_(start) {}
  // One sample of where "down" is, in panel axes (any units). Returns the orientation to show.
  Orientation update(float downX, float downY, float downZ, uint32_t nowMs);
  Orientation current() const { return current_; }
  void        reset(Orientation o) { current_ = candidate_ = o; }

 private:
  Orientation current_, candidate_;
  uint32_t    candidateSince_ = 0;
  bool        haveCandidate_ = false;
};

namespace Rotation {
void         begin();                      // the saved mode and last orientation
RotationMode mode();
void         setMode(RotationMode m);      // Settings; remembered
Orientation  wanted();                     // what the screen should show now
Orientation  shown();                      // what it shows
void         setShown(Orientation o);      // the UI applied it; remembered for the next boot
bool         sensorPresent();
// Motion task: gravity in panel axes, ~10 times a second. Thread-safe.
void         onDown(float x, float y, float z, uint32_t nowMs);
void         setSensorPresent(bool present);
const char*  modeName(RotationMode m);     // "Auto", "Landscape", ...
const char*  name(Orientation o);
}  // namespace Rotation
