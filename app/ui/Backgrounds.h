#pragma once
// ============================================================================
//  Backgrounds: the baked full-screen art (made by tools/figma) is stored zlib-
//  compressed, about 20 KB a screen instead of 1.8 MB. The set for the orientation
//  on screen is inflated into PSRAM: about 4 MB, 50-150 ms, once at boot and again
//  on each turn of the screen. The descriptors stay at the same addresses; only
//  their pixels change, after everything showing them has been deleted.
// ============================================================================
#include "lvgl.h"

enum class Bg : uint8_t { App, SignIn, TabsCheckIn, TabsCheckOut, TabsNone, Count };

namespace Backgrounds {
// Switch to one orientation's set: describe() frees the other set and fills in the
// descriptors' headers (instant, LVGL thread), fill() inflates the pixels (any thread, as
// long as nothing showing them is on screen yet: the boot task does it behind the loading
// screen). prepare() is both, for turning the screen.
void                  describe(bool portrait);
bool                  fill();
bool                  prepare(bool portrait);
const lv_image_dsc_t* get(Bg b);
// The loading screen's background, inflated on demand and freed when it closes.
const lv_image_dsc_t* loading(bool portrait);
void                  releaseLoading();
}  // namespace Backgrounds
