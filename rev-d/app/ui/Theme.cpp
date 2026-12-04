#include "Theme.h"
#include "layout.h"
#include "Device.h"
#include "Photos.h"
#include <stdio.h>
#include <string.h>

namespace Theme {
namespace {
bool       s_portrait = false;
lv_style_t s_primary, s_primaryPressed, s_outline, s_outlinePressed, s_disabled;
lv_style_t s_field, s_list, s_listSelected;

void hapticTap(lv_event_t*) { Haptics::play(Haptics::Effect::Tap); }

// Figma puts a text box's baseline one em (the font size) below its top; LVGL puts it at the
// tallest glyph. This is the difference, so labels placed at Figma coordinates line up.
int32_t baselineShift(const lv_font_t* f) {
  static const struct { const lv_font_t* font; int32_t size; } SIZES[] = {
    {F_REG_13, 13}, {F_REG_16, 16}, {F_REG_18, 18}, {F_REG_20, 20}, {F_REG_21, 21}, {F_REG_22, 22}, {F_REG_24, 24},
    {F_MED_18, 18}, {F_MED_22, 22}, {F_MED_24, 24}, {F_MED_26, 26}, {F_MED_32, 32}, {F_MED_36, 36},
    {F_SEMI_14, 14}, {F_SEMI_16, 16}, {F_SEMI_26, 26}, {F_SEMI_36, 36}, {F_BOLD_32, 32}, {F_BOLD_40, 40}};
  for (const auto& s : SIZES)
    if (s.font == f) return s.size - (f->line_height - f->base_line);
  return 0;
}

// Mix a color toward white (used for disabled red, so nothing needs a translucent layer).
lv_color_t washed(uint32_t hex, uint8_t towardWhite) { return lv_color_mix(lv_color_white(), color(hex), towardWhite); }
}  // namespace

void init() {
  lv_style_init(&s_primary);
  lv_style_set_bg_color(&s_primary, color(RED));
  lv_style_set_bg_opa(&s_primary, LV_OPA_COVER);
  lv_style_set_text_color(&s_primary, lv_color_white());

  lv_style_init(&s_primaryPressed);
  lv_style_set_bg_color(&s_primaryPressed, lv_color_darken(color(RED), LV_OPA_20));

  lv_style_init(&s_outline);
  lv_style_set_bg_color(&s_outline, lv_color_white());
  lv_style_set_bg_opa(&s_outline, LV_OPA_COVER);
  lv_style_set_border_width(&s_outline, BORDER);
  lv_style_set_border_color(&s_outline, lv_color_black());
  lv_style_set_text_color(&s_outline, color(INK));

  lv_style_init(&s_outlinePressed);
  lv_style_set_bg_color(&s_outlinePressed, color(PRESSED));

  // Disabled: washed-out colors, no opacity (a translucent object costs a layer blend)
  lv_style_init(&s_disabled);
  lv_style_set_bg_color(&s_disabled, washed(RED, 150));
  lv_style_set_border_color(&s_disabled, washed(BLACK, 190));
  lv_style_set_text_color(&s_disabled, washed(WHITE, 0));

  lv_style_init(&s_field);
  lv_style_set_bg_color(&s_field, color(FIELD));
  lv_style_set_bg_opa(&s_field, LV_OPA_COVER);
  lv_style_set_border_width(&s_field, BORDER);
  lv_style_set_border_color(&s_field, lv_color_black());
  lv_style_set_radius(&s_field, 12);
  lv_style_set_text_font(&s_field, F_REG_21);
  lv_style_set_text_color(&s_field, color(HINT));

  lv_style_init(&s_list);
  lv_style_set_bg_color(&s_list, lv_color_white());
  lv_style_set_bg_opa(&s_list, LV_OPA_COVER);
  lv_style_set_border_width(&s_list, BORDER);
  lv_style_set_border_color(&s_list, lv_color_black());
  lv_style_set_radius(&s_list, 12);
  lv_style_set_text_font(&s_list, F_REG_21);
  lv_style_set_text_color(&s_list, color(INK_SIGNIN));
  lv_style_set_text_line_space(&s_list, 22);
  lv_style_set_pad_all(&s_list, 14);
  lv_style_set_max_height(&s_list, 330);

  lv_style_init(&s_listSelected);
  lv_style_set_bg_color(&s_listSelected, color(ROW));
  lv_style_set_bg_opa(&s_listSelected, LV_OPA_COVER);
  lv_style_set_text_color(&s_listSelected, color(RED));
}

void    setOrientation(Orientation o) { s_portrait = isPortrait(o); }
bool    portrait() { return s_portrait; }
int32_t screenW() { return s_portrait ? 720 : 1280; }
int32_t screenH() { return s_portrait ? 1280 : 720; }
Box     card() {                                // the baked card: make_assets.py APP_CARD_P via layout.h
  return s_portrait ? Box{BESS_APP_CARD_P_X, BESS_APP_CARD_P_Y, BESS_APP_CARD_P_W, BESS_APP_CARD_P_H} : Box{72, 86, 1136, 432};
}
int32_t listRowW() { return s_portrait ? 616 : 1080; }
int32_t listRowH() { return s_portrait ? 84 : 64; }

lv_obj_t* plain(lv_obj_t* parent, int32_t x, int32_t y, int32_t w, int32_t h) {
  lv_obj_t* o = lv_obj_create(parent);
  lv_obj_remove_style_all(o);
  lv_obj_set_pos(o, x, y);
  lv_obj_set_size(o, w, h);
  lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
  return o;
}

lv_obj_t* rect(lv_obj_t* parent, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t bg, int32_t radius,
               int32_t border, uint32_t borderColor) {
  lv_obj_t* o = plain(parent, x, y, w, h);
  lv_obj_set_style_bg_color(o, color(bg), 0);
  lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(o, radius, 0);
  if (border) {
    lv_obj_set_style_border_width(o, border, 0);
    lv_obj_set_style_border_color(o, color(borderColor), 0);
  }
  return o;
}

lv_obj_t* text(lv_obj_t* parent, const char* s, const lv_font_t* font, uint32_t c, int32_t x, int32_t y, int32_t w,
               lv_label_long_mode_t mode) {
  lv_obj_t* l = lv_label_create(parent);
  lv_obj_remove_style_all(l);
  lv_obj_set_style_text_font(l, font, 0);
  lv_obj_set_style_text_color(l, color(c), 0);
  lv_obj_set_pos(l, x, y + baselineShift(font));
  if (w > 0) {
    lv_obj_set_width(l, w);
    lv_label_set_long_mode(l, mode);
  }
  lv_label_set_text(l, s);
  return l;
}

lv_obj_t* icon(lv_obj_t* parent, const lv_image_dsc_t* src, int32_t x, int32_t y, uint32_t tint) {
  lv_obj_t* i = image(parent, src, x, y);
  lv_obj_set_style_image_recolor(i, color(tint), 0);
  lv_obj_set_style_image_recolor_opa(i, LV_OPA_COVER, 0);
  return i;
}

lv_obj_t* image(lv_obj_t* parent, const void* src, int32_t x, int32_t y) {
  lv_obj_t* i = lv_image_create(parent);
  lv_obj_remove_style_all(i);
  lv_image_set_src(i, src);
  lv_obj_set_pos(i, x, y);
  lv_obj_remove_flag(i, LV_OBJ_FLAG_CLICKABLE);
  return i;
}

lv_obj_t* button(lv_obj_t* parent, Btn kind, const char* label, int32_t x, int32_t y, int32_t w, int32_t h,
                 const lv_font_t* font, lv_event_cb_t onClick, void* user, int32_t radius) {
  lv_obj_t* b = lv_button_create(parent);
  lv_obj_remove_style_all(b);
  lv_obj_set_pos(b, x, y);
  lv_obj_set_size(b, w, h);
  lv_obj_add_style(b, kind == Btn::Primary ? &s_primary : &s_outline, 0);
  lv_obj_add_style(b, kind == Btn::Primary ? &s_primaryPressed : &s_outlinePressed, LV_STATE_PRESSED);
  lv_obj_add_style(b, &s_disabled, LV_STATE_DISABLED);
  lv_obj_set_style_radius(b, radius >= 0 ? radius : h / 2, 0);
  lv_obj_set_style_text_font(b, font, 0);
  lv_obj_remove_flag(b, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
  lv_obj_set_ext_click_area(b, 6);
  lv_obj_add_event_cb(b, hapticTap, LV_EVENT_PRESSED, nullptr);
  if (onClick) lv_obj_add_event_cb(b, onClick, LV_EVENT_CLICKED, user);
  lv_obj_t* l = lv_label_create(b);
  lv_obj_remove_style_all(l);
  lv_label_set_text(l, label);
  lv_obj_center(l);
  return b;
}

lv_obj_t* labelOf(lv_obj_t* b) { return lv_obj_get_child(b, 0); }   // the label is always the first child

void setButtonText(lv_obj_t* b, const char* s) { setTextIfChanged(labelOf(b), s); }

lv_obj_t* dropdown(lv_obj_t* parent, int32_t x, int32_t y, int32_t w, int32_t h) {
  lv_obj_t* dd = lv_dropdown_create(parent);
  lv_obj_remove_style_all(dd);
  lv_obj_add_style(dd, &s_field, 0);
  lv_obj_add_style(dd, &s_disabled, LV_STATE_DISABLED);
  lv_obj_set_style_bg_color(dd, color(FIELD), LV_STATE_DISABLED);
  lv_obj_set_style_bg_color(dd, color(PRESSED), LV_STATE_PRESSED);
  lv_obj_set_pos(dd, x, y);
  lv_obj_set_size(dd, w, h);
  lv_obj_set_style_text_align(dd, LV_TEXT_ALIGN_LEFT, 0);
  lv_obj_set_style_pad_left(dd, 18, 0);
  lv_obj_set_style_pad_right(dd, 48, 0);
  lv_obj_set_style_pad_ver(dd, (h - lv_font_get_line_height(F_REG_21)) / 2, 0);
  lv_dropdown_set_symbol(dd, nullptr);
  lv_obj_add_event_cb(dd, [](lv_event_t*) { Haptics::play(Haptics::Effect::Tap); }, LV_EVENT_PRESSED, nullptr);
  // Chevron where Figma has it (16 px wide, 20 px in from the right edge; the mask has a
  // 2 px margin). Children sit in the content area, which ends BORDER + 48 px from the edge.
  lv_obj_t* chev = icon(dd, &img_ic_chevron, 0, 0, CHEVRON);
  lv_obj_align(chev, LV_ALIGN_RIGHT_MID, BORDER + 48 - 20 + 2, 0);
  lv_obj_t* list = lv_dropdown_get_list(dd);
  lv_obj_remove_style_all(list);
  lv_obj_add_style(list, &s_list, 0);
  lv_obj_add_style(list, &s_listSelected, LV_PART_SELECTED | LV_STATE_CHECKED);
  lv_obj_add_style(list, &s_listSelected, LV_PART_SELECTED | LV_STATE_PRESSED);
  return dd;
}

std::string optionsText(const char* placeholder, const std::vector<std::string>& items) {
  std::string s = placeholder;
  for (const std::string& i : items) s += "\n" + i;
  return s;
}

void setOptionsKeepPick(lv_obj_t* dd, const char* placeholder, const std::vector<std::string>& items) {
  const std::string was = lv_dropdown_get_selected(dd) > 0 ? selectedText(dd) : "";
  lv_dropdown_set_options(dd, optionsText(placeholder, items).c_str());
  for (size_t i = 0; i < items.size(); ++i)
    if (items[i] == was) lv_dropdown_set_selected(dd, static_cast<uint32_t>(i + 1));
  styleDropdownValue(dd);
}

std::string selectedText(lv_obj_t* dd) {
  char buf[128];
  lv_dropdown_get_selected_str(dd, buf, sizeof(buf));
  return buf;
}

void styleDropdownValue(lv_obj_t* dd) {
  lv_obj_set_style_text_color(dd, color(lv_dropdown_get_selected(dd) > 0 ? INK_SIGNIN : HINT), 0);
}

PhotoWell photoWell(lv_obj_t* parent, int32_t x, int32_t y) {
  // Figma: "Item image display" 381x352 r24 at card (727,35); "ImageDisplay" 353x324 r16 inside it.
  PhotoWell w;
  rect(parent, x, y, PHOTO_WELL_W, PHOTO_WELL_H, ROW, 24);
  lv_obj_t* frame = rect(parent, x + 14, y + 14, 353, 324, WHITE, 16, 1, LINE);
  w.img = image(parent, nullptr, x + 15, y + 15);
  w.placeholder = text(frame, "", F_REG_20, MUTED, 0, 0);
  lv_obj_center(w.placeholder);
  clearPhoto(w);
  return w;
}

void showPhoto(PhotoWell& w, const std::string& barcode, bool known) {
  const uint32_t rev = Photos::revision();
  if (barcode == w.shown && rev == w.rev && (lv_image_get_src(w.img) || !lv_obj_has_flag(w.placeholder, LV_OBJ_FLAG_HIDDEN)))
    return;                                          // already on screen: no redraw
  w.shown = barcode;
  w.rev   = rev;
  const lv_image_dsc_t* photo = known ? Photos::get(barcode) : nullptr;
  if (photo) {
    lv_image_set_src(w.img, photo);
    setVisible(w.img, true);
    setVisible(w.placeholder, false);
  } else {
    setVisible(w.img, false);
    lv_label_set_text(w.placeholder, known ? "No photo yet" : "Not in the Sheet");
    lv_obj_center(w.placeholder);
    setVisible(w.placeholder, true);
  }
}

void clearPhoto(PhotoWell& w) {
  w.shown.clear();
  setVisible(w.img, false);
  setVisible(w.placeholder, false);
  lv_image_set_src(w.img, nullptr);
}

lv_obj_t* listRow(lv_obj_t* list, const char* name, const char* info, bool tick, bool strong) {
  lv_obj_t* r = lv_button_create(list);
  lv_obj_remove_style_all(r);
  lv_obj_set_size(r, listRowW(), listRowH());
  lv_obj_set_style_bg_color(r, color(strong ? ROW : ROW_SOFT), 0);
  lv_obj_set_style_bg_color(r, color(PRESSED), LV_STATE_PRESSED);
  lv_obj_set_style_bg_opa(r, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(r, 14, 0);
  lv_obj_remove_flag(r, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
  lv_obj_add_event_cb(r, [](lv_event_t*) { Haptics::play(Haptics::Effect::Tick); }, LV_EVENT_PRESSED, nullptr);

  // Landscape: name (+ tick) then the info at x 402, both centred. Portrait: info under the name.
  const bool p = s_portrait;
  lv_obj_t* left = plain(r, 22, p ? 6 : 0, p ? 440 : 370, p ? 40 : listRowH());   // name, then the tick right after it
  lv_obj_set_flex_flow(left, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(left, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(left, 14, 0);
  lv_obj_t* n = text(left, name, strong ? F_MED_22 : F_REG_22, INK, 0, 0);
  lv_obj_set_style_max_width(n, p ? 390 : 320, 0);
  lv_label_set_long_mode(n, LV_LABEL_LONG_MODE_DOTS);
  lv_obj_t* t = icon(left, &img_ic_check, 0, 0, RED);
  setVisible(t, tick);
  lv_obj_t* i = text(r, info, F_REG_20, MUTED, p ? 22 : 402, p ? 46 : 0, p ? 440 : 520);
  if (!p) lv_obj_align(i, LV_ALIGN_LEFT_MID, 402, 0);
  return r;
}

void updateListRow(lv_obj_t* row, const char* name, const char* info, bool tick) {
  lv_obj_t* left = lv_obj_get_child(row, 0);
  setTextIfChanged(lv_obj_get_child(left, 0), name);
  setVisible(lv_obj_get_child(left, 1), tick);
  setTextIfChanged(lv_obj_get_child(row, 1), info);
}

void setVisible(lv_obj_t* obj, bool on) {
  if (lv_obj_has_flag(obj, LV_OBJ_FLAG_HIDDEN) != on) return;
  if (on) lv_obj_remove_flag(obj, LV_OBJ_FLAG_HIDDEN);
  else    lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
}

void setEnabled(lv_obj_t* obj, bool on) {
  if (lv_obj_has_state(obj, LV_STATE_DISABLED) != on) return;
  if (on) lv_obj_remove_state(obj, LV_STATE_DISABLED);
  else    lv_obj_add_state(obj, LV_STATE_DISABLED);
}

void setTextIfChanged(lv_obj_t* label, const char* t) {
  if (strcmp(lv_label_get_text(label), t) != 0) lv_label_set_text(label, t);
}

bool fingerDown() {
  for (lv_indev_t* in = lv_indev_get_next(nullptr); in; in = lv_indev_get_next(in))
    if (lv_indev_get_state(in) == LV_INDEV_STATE_PRESSED) return true;
  return false;
}

std::string itemCount(size_t n) { return n == 1 ? "1 item" : std::to_string(n) + " items"; }

std::string formatDuration(uint32_t sec) {
  char buf[24];
  if (sec < 60)          snprintf(buf, sizeof(buf), "%lus", (unsigned long)sec);
  else if (sec < 3600)   snprintf(buf, sizeof(buf), "%lum %lus", (unsigned long)(sec / 60), (unsigned long)(sec % 60));
  else if (sec < 86400)  snprintf(buf, sizeof(buf), "%luh %lum", (unsigned long)(sec / 3600), (unsigned long)(sec / 60 % 60));
  else                   snprintf(buf, sizeof(buf), "%lud %luh", (unsigned long)(sec / 86400), (unsigned long)(sec / 3600 % 24));
  return buf;
}
}  // namespace Theme
