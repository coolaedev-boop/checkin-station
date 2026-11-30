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
  // Landscape: heading and digit boxes left, keypad right (Figma "Settings — PIN entry").
  // Portrait: heading, boxes, then a larger keypad, all centred down the card.
  const bool P = portrait();
  const Box  c = card();
  const int32_t X = c.x, Y = c.y;
  if (P) {
    lv_obj_t* h = text(scr, "Enter PIN...", F_MED_36, INK, X, Y + 60, c.w);
    lv_obj_set_style_text_align(h, LV_TEXT_ALIGN_CENTER, 0);
  } else {
    text(scr, "Enter PIN...", F_MED_36, INK, X + 265, Y + 81);
  }
  const int32_t boxX = P ? X + (c.w - (106 * int32_t(PIN_LEN) - 17)) / 2 : X + 48, boxY = P ? Y + 150 : Y + 163;
  for (size_t i = 0; i < PIN_LEN; ++i) {
    g_boxes[i] = rect(scr, boxX + 106 * int32_t(i), boxY, 89, 106, ROW, 14, 1, LINE);
    g_dots[i]  = rect(g_boxes[i], 0, 0, 22, 22, INK, 11);
    lv_obj_center(g_dots[i]);
  }
  // Keypad: 100x80 keys at Figma (730 + 116c, 26 + 96r) in the card; portrait 150x96 keys
  static const char* const KEYS[12] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "", "0", "Del"};
  const int32_t kw = P ? 150 : 100, kh = P ? 96 : 80, dx = P ? 170 : 116, dy = P ? 112 : 96;
  const int32_t kx = P ? X + (c.w - (2 * dx + kw)) / 2 : X + 730, ky = P ? Y + 310 : Y + 26;
  for (int k = 0; k < 12; ++k) {
    if (!*KEYS[k]) continue;
    button(scr, Btn::Outline, KEYS[k], kx + dx * (k % 3), ky + dy * (k / 3), kw, kh, P ? F_MED_26 : F_REG_22, onKey,
           const_cast<char*>(KEYS[k]), 10);
  }
  showEntry();
}

void onShow() {
  g_entry.clear();
  showEntry();
}
}  // namespace PinScreen
