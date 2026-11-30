// Full-screen text entry: a field, Show/Cancel/Done, and a keyboard in the same style as
// the PIN keypad (white keys, BORDER outline; Done and the shift keys in red).
// One button matrix draws all the keys, which is far cheaper than ~40 separate buttons.
#include "Device.h"
#include "Screens.h"
#include "Theme.h"
#include <string.h>

using namespace Theme;

namespace TextEntry {
namespace {
lv_obj_t* g_panel = nullptr;
lv_obj_t* g_title = nullptr;
lv_obj_t* g_field = nullptr;
lv_obj_t* g_hint = nullptr;
lv_obj_t* g_show = nullptr;
lv_obj_t* g_keys = nullptr;
size_t    g_maxLen = 64;
void (*g_onDone)(const std::string&) = nullptr;

enum class Mode : uint8_t { Lower, Upper, Symbols };
Mode g_mode = Mode::Lower;

// What's open, kept outside the widgets so it survives a rebuild when the screen turns
struct State {
  bool        open = false, secret = false, revealed = false;
  std::string title, placeholder, text, hint;
  size_t      maxLen = 64;
  void (*onDone)(const std::string&) = nullptr;
  Mode        mode = Mode::Lower;
} g_saved;
bool g_restore = false;

// Every key is plain text (Lexend has no keyboard symbols).
const char* const MAP_LOWER[] = {"q", "w", "e", "r", "t", "y", "u", "i", "o", "p", "Del", "\n",
                                 "a", "s", "d", "f", "g", "h", "j", "k", "l", "Done", "\n",
                                 "ABC", "z", "x", "c", "v", "b", "n", "m", ",", ".", "-", "\n",
                                 "123", "space", "_", "@", ""};
const char* const MAP_UPPER[] = {"Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", "Del", "\n",
                                 "A", "S", "D", "F", "G", "H", "J", "K", "L", "Done", "\n",
                                 "abc", "Z", "X", "C", "V", "B", "N", "M", ",", ".", "-", "\n",
                                 "123", "space", "_", "@", ""};
const char* const MAP_SYMBOLS[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "Del", "\n",
                                   "!", "#", "$", "%", "&", "*", "(", ")", "'", "Done", "\n",
                                   "abc", "/", "\\", ":", ";", "\"", "?", "+", "=", "~", "\n",
                                   "ABC", "space", "<", ">", ""};

bool isAction(const char* k) {
  return !strcmp(k, "Del") || !strcmp(k, "Done") || !strcmp(k, "ABC") || !strcmp(k, "abc") || !strcmp(k, "123");
}

void setMode(Mode m) {
  g_mode = m;
  const char* const* map = m == Mode::Lower ? MAP_LOWER : m == Mode::Upper ? MAP_UPPER : MAP_SYMBOLS;
  lv_buttonmatrix_set_map(g_keys, map);
  // Widths: letters 1 unit, Del/Done/shift 2, space 6
  for (uint32_t i = 0, k = 0; map[i][0] != '\0'; ++i) {
    if (!strcmp(map[i], "\n")) continue;
    const uint32_t w = !strcmp(map[i], "space") ? 6 : isAction(map[i]) ? 2 : 1;
    lv_buttonmatrix_set_button_width(g_keys, k, w);
    lv_buttonmatrix_set_button_ctrl(g_keys, k, LV_BUTTONMATRIX_CTRL_NO_REPEAT);
    if (isAction(map[i])) lv_buttonmatrix_set_button_ctrl(g_keys, k, LV_BUTTONMATRIX_CTRL_CHECKED);
    ++k;
  }
}

void submit() {
  const std::string value = lv_textarea_get_text(g_field);
  void (*cb)(const std::string&) = g_onDone;
  close();
  if (cb) cb(value);
}

void onKey(lv_event_t*) {
  const uint32_t id = lv_buttonmatrix_get_selected_button(g_keys);
  if (id == LV_BUTTONMATRIX_BUTTON_NONE) return;
  const char* k = lv_buttonmatrix_get_button_text(g_keys, id);
  if (!k) return;
  Haptics::play(Haptics::Effect::Tick);
  if (!strcmp(k, "Del"))        lv_textarea_delete_char(g_field);
  else if (!strcmp(k, "Done"))  submit();
  else if (!strcmp(k, "ABC"))   setMode(Mode::Upper);
  else if (!strcmp(k, "abc"))   setMode(Mode::Lower);
  else if (!strcmp(k, "123"))   setMode(Mode::Symbols);
  else if (strlen(lv_textarea_get_text(g_field)) < g_maxLen) {
    lv_textarea_add_text(g_field, !strcmp(k, "space") ? " " : k);
    if (g_mode == Mode::Upper) setMode(Mode::Lower);   // one capital, like a phone
  }
}

void onShow(lv_event_t*) {
  const bool hidden = lv_textarea_get_password_mode(g_field);
  lv_textarea_set_password_mode(g_field, !hidden);
  setButtonText(g_show, hidden ? "Hide" : "Show");
}
}  // namespace

void build(lv_obj_t* scr) {
  // Landscape: field and its buttons along the top, keys below. Portrait: field, then the
  // buttons under it, and the keys at the bottom of the screen like a phone's.
  const bool P = portrait();
  const int32_t W = screenW(), H = screenH();
  g_panel = rect(scr, 0, 0, W, H, WHITE, 0);
  lv_obj_add_flag(g_panel, LV_OBJ_FLAG_CLICKABLE);        // taps never reach the screens under it
  rect(g_panel, 0, 0, W, 8, RED, 0);
  const int32_t fx = P ? 36 : 72, fw = P ? 648 : 760;
  g_title = text(g_panel, "", F_MED_32, INK, fx, 36, fw);

  g_field = lv_textarea_create(g_panel);
  lv_obj_remove_style_all(g_field);
  lv_obj_set_pos(g_field, fx, 96);
  lv_obj_set_size(g_field, fw, 72);
  lv_textarea_set_one_line(g_field, true);
  lv_obj_set_style_bg_color(g_field, color(FIELD), 0);
  lv_obj_set_style_bg_opa(g_field, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(g_field, BORDER, 0);
  lv_obj_set_style_border_color(g_field, lv_color_black(), 0);
  lv_obj_set_style_radius(g_field, 12, 0);
  lv_obj_set_style_pad_hor(g_field, 20, 0);
  lv_obj_set_style_pad_ver(g_field, (72 - 2 * BORDER - lv_font_get_line_height(F_REG_24)) / 2, 0);
  lv_obj_set_style_text_font(g_field, F_REG_24, 0);
  lv_obj_set_style_text_color(g_field, color(INK), 0);
  lv_obj_set_style_text_color(g_field, color(HINT), LV_PART_TEXTAREA_PLACEHOLDER);
  lv_obj_set_style_bg_color(g_field, color(RED), LV_PART_CURSOR);
  lv_obj_set_style_bg_opa(g_field, LV_OPA_COVER, LV_PART_CURSOR);
  lv_obj_set_style_width(g_field, 3, LV_PART_CURSOR);
  lv_obj_add_state(g_field, LV_STATE_FOCUSED);           // shows the cursor

  const int32_t bx = P ? 36 : 856, by = P ? 184 : 102, bw = P ? 200 : 110, bdx = P ? 224 : 124;
  g_show = button(g_panel, Btn::Outline, "Show", bx, by, bw, 60, F_REG_22, onShow);
  button(g_panel, Btn::Outline, "Cancel", bx + bdx, by, bw, 60, F_REG_22, [](lv_event_t*) { close(); });
  button(g_panel, Btn::Primary, "Done", bx + 2 * bdx, by, bw, 60, F_REG_22, [](lv_event_t*) { submit(); });
  g_hint = text(g_panel, "", F_REG_20, RED, fx, P ? 262 : 180, P ? 648 : 900);

  g_keys = lv_buttonmatrix_create(g_panel);
  lv_obj_remove_style_all(g_keys);
  const int32_t ky = P ? 720 : 236, kx = P ? 16 : 40;
  lv_obj_set_pos(g_keys, kx, ky);
  lv_obj_set_size(g_keys, W - 2 * kx, H - ky - 24);
  lv_obj_set_style_pad_row(g_keys, P ? 12 : 14, 0);
  lv_obj_set_style_pad_column(g_keys, P ? 8 : 12, 0);
  lv_obj_set_style_bg_color(g_keys, lv_color_white(), LV_PART_ITEMS);
  lv_obj_set_style_bg_opa(g_keys, LV_OPA_COVER, LV_PART_ITEMS);
  lv_obj_set_style_border_width(g_keys, BORDER, LV_PART_ITEMS);
  lv_obj_set_style_border_color(g_keys, lv_color_black(), LV_PART_ITEMS);
  lv_obj_set_style_radius(g_keys, 10, LV_PART_ITEMS);
  lv_obj_set_style_text_font(g_keys, F_REG_24, LV_PART_ITEMS);
  lv_obj_set_style_text_color(g_keys, color(INK), LV_PART_ITEMS);
  lv_obj_set_style_bg_color(g_keys, color(PRESSED), LV_PART_ITEMS | LV_STATE_PRESSED);
  lv_obj_set_style_bg_color(g_keys, color(RED), LV_PART_ITEMS | LV_STATE_CHECKED);       // action keys
  lv_obj_set_style_border_width(g_keys, 0, LV_PART_ITEMS | LV_STATE_CHECKED);
  lv_obj_set_style_text_color(g_keys, lv_color_white(), LV_PART_ITEMS | LV_STATE_CHECKED);
  lv_obj_set_style_bg_color(g_keys, lv_color_darken(color(RED), LV_OPA_20), LV_PART_ITEMS | LV_STATE_CHECKED | LV_STATE_PRESSED);
  lv_obj_add_event_cb(g_keys, onKey, LV_EVENT_VALUE_CHANGED, nullptr);
  setMode(Mode::Lower);
  lv_obj_add_flag(g_panel, LV_OBJ_FLAG_HIDDEN);
}

void restoreAfterRebuild() {
  if (g_restore) {                                        // it was open when the screen turned
    g_restore = false;
    const State st = g_saved;
    open(st.title.c_str(), st.placeholder.c_str(), st.secret, st.maxLen, st.onDone);
    lv_textarea_set_text(g_field, st.text.c_str());
    lv_label_set_text(g_hint, st.hint.c_str());
    if (st.secret && st.revealed) onShow(nullptr);
    setMode(st.mode);
  }
}

void saveForRebuild() {
  g_restore = isOpen();
  if (!g_restore) return;
  g_saved.text     = lv_textarea_get_text(g_field);
  g_saved.hint     = lv_label_get_text(g_hint);
  g_saved.revealed = !lv_textarea_get_password_mode(g_field);
  g_saved.mode     = g_mode;
}

void open(const char* title, const char* placeholder, bool secret, size_t maxLen, void (*onDone)(const std::string&)) {
  g_saved.title       = title;
  g_saved.placeholder = placeholder;
  g_saved.secret      = secret;
  g_saved.maxLen      = maxLen;
  g_saved.onDone      = onDone;
  g_onDone = onDone;
  g_maxLen = maxLen;
  lv_label_set_text(g_title, title);
  lv_label_set_text(g_hint, "");
  lv_textarea_set_text(g_field, "");
  lv_textarea_set_placeholder_text(g_field, placeholder);
  lv_textarea_set_password_mode(g_field, secret);
  setVisible(g_show, secret);
  setButtonText(g_show, "Show");
  setMode(Mode::Lower);
  setVisible(g_panel, true);
}

bool isOpen() { return g_panel && !lv_obj_has_flag(g_panel, LV_OBJ_FLAG_HIDDEN); }

void close() { setVisible(g_panel, false); }

void setHint(const char* hint) { lv_label_set_text(g_hint, hint); }

void setText(const char* text) { lv_textarea_set_text(g_field, text); }
}  // namespace TextEntry
