#pragma once
// ============================================================================
//  Display: turns the picture. The panel is 720 x 1280 portrait; the UI draws at
//  1280 x 720 in the landscape orientations and 720 x 1280 in the portrait ones.
//  Call on the LVGL thread. The touch panel is turned to match.
// ============================================================================
#include "Rotation.h"

namespace Display {
bool setOrientation(Orientation o);   // false if this display can't (the UI then stays as it is)
}
