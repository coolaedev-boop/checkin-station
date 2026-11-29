// Settings PIN (Figma "Settings — PIN entry"): six digit boxes and a keypad. Asked every
// time Settings opens. The empty slot right of 0 is Delete.
#include "Config.h"
#include "Device.h"
#include "Screens.h"
#include "Theme.h"
#include <string.h>

using namespace Theme;

namespace PinScreen {
namespace {
constexpr int32_t X = CARD_X, Y = CARD_Y;
constexpr size_t  PIN_LEN = 6;

lv_obj_t*   g_dots[PIN_LEN] = {};
lv_obj_t*   g_boxes[PIN_LEN] = {};
std::string g_entry;

void showEntry() {
  for (size_t i = 0; i < PIN_LEN; ++i) {
    setVisible(g_dots[i], i < g_entry.size());
    // the box being typed into gets the control outline
    lv_obj_set_style_border_width(g_boxes[i], i == g_entry.size() ? BORDER : 1, 0);
    lv_obj_set_style_border_color(g_boxes[i], color(i == g_entry.size() ? BLACK : LINE), 0);
  }
}

void onKey(lv_event_t* e) {
  const char* key = static_cast<const char*>(lv_event_get_user_data(e));
  if (strcmp(key, "Del") == 0) {
    if (!g_entry.empty()) g_entry.pop_back();
  } else if (g_entry.size() < PIN_LEN) {
    g_entry += key;
  }
  showEntry();
  if (g_entry.size() < PIN_LEN) return;
  const bool ok = g_entry == SETTINGS_PIN;
  g_entry.clear();
  showEntry();
  if (ok) {
    Haptics::play(Haptics::Effect::Success);
    Nav::unlockSettings();
  } else {
    Chrome::toast("Wrong PIN. Try again.", true);
  }
}
}  // namespace

void build(lv_obj_t* scr) {
  text(scr, "Enter PIN...", F_MED_36, INK, X + 265, Y + 81);
  for (size_t i = 0; i < PIN_LEN; ++i) {
    g_boxes[i] = rect(scr, X + 48 + 106 * int32_t(i), Y + 163, 89, 106, ROW, 14, 1, LINE);
    g_dots[i]  = rect(g_boxes[i], 0, 0, 22, 22, INK, 11);
    lv_obj_center(g_dots[i]);
  }
  // Keypad: 100x80 keys at Figma (730 + 116c, 26 + 96r) in the card
  static const char* const KEYS[12] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "", "0", "Del"};
  for (int k = 0; k < 12; ++k) {
    if (!*KEYS[k]) continue;
    lv_obj_t* b = button(scr, Btn::Outline, KEYS[k], X + 730 + 116 * (k % 3), Y + 26 + 96 * (k / 3), 100, 80,
                         F_REG_22, onKey, const_cast<char*>(KEYS[k]), 10);
    (void)b;
  }
  showEntry();
}

void onShow() {
  g_entry.clear();
  showEntry();
}
}  // namespace PinScreen
