// The battery is too low to start: like a phone, just an empty battery (a red sliver) on black,
// with a green bolt once a charger is plugged in. Drawn before the app loads; the firmware
// decides when to show it and what happens next (firmware/bess/main/main.cpp).
#include "Screens.h"
#include "Theme.h"

using namespace Theme;

namespace DeadBatteryScreen {
namespace {
lv_obj_t* g_screen = nullptr;
lv_obj_t* g_bolt = nullptr;
}

void show(bool charging) {
  if (!g_screen) {
    const int32_t W = lv_display_get_horizontal_resolution(nullptr), H = lv_display_get_vertical_resolution(nullptr);
    g_screen = lv_obj_create(nullptr);
    lv_obj_remove_style_all(g_screen);
    lv_obj_set_style_bg_color(g_screen, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(g_screen, LV_OPA_COVER, 0);
    // Tabler battery at 220 px: its body is x 55-156, y 82-138 inside
    const int32_t x = (W - 220) / 2, y = (H - 220) / 2;
    icon(g_screen, &img_ic_battery_big, x, y, 0x8C8C8C);
    rect(g_screen, x + 58, y + 86, 14, 48, RED, 4);
    g_bolt = icon(g_screen, &img_ic_bolt_big, x + 62, y + 62, CHARGING);
    lv_screen_load(g_screen);
  }
  setVisible(g_bolt, charging);
}

void close() {
  if (!g_screen) return;
  if (lv_screen_active() == g_screen) return;     // something else must be loaded first
  lv_obj_delete(g_screen);
  g_screen = nullptr;
}
}  // namespace DeadBatteryScreen
