#pragma once
// ============================================================================
//  Theme: the AVTF B.E.S.T. v2026.2 look, from design/AVTF BESS OS.fig.
//  Landscape positions in the screens are the Figma coordinates (1280x720). Portrait
//  (720x1280) has no Figma frames: its layouts follow the same parts, stacked in one
//  column, and match the portrait art composed by tools/figma/make_assets.py.
//
//  One rule for edges, everywhere: outlined controls (anything white you can tap)
//  get a BORDER px black outline, filled red buttons get none, and cards/display
//  boxes keep a 1 px soft line. tools/figma/make_assets.py uses the same BORDER for
//  the baked tabs.
//
//  Speed: every object starts from lv_obj_remove_style_all() and shares a handful of
//  static styles, so there's no default-theme work and no press/focus transitions.
// ============================================================================
#include "lvgl.h"
#include "Backgrounds.h"
#include "Rotation.h"
#include "assets.h"
#include "fonts.h"
#include <string>
#include <vector>

namespace Theme {
// ---- Colors (Figma hex) ---------------------------------------------------------------
constexpr uint32_t RED        = 0xFF0A18;   // buttons, ticks, selected chip
constexpr uint32_t RED_PURE   = 0xFF0000;   // Continue, loading bar segments
constexpr uint32_t RED_DARK   = 0xB70000;   // loading pills' outline
constexpr uint32_t RED_LABEL  = 0xD90008;   // "Settings" under the gear while in Settings
constexpr uint32_t INK        = 0x291619;   // primary text
constexpr uint32_t INK_SIGNIN = 0x170F0F;
constexpr uint32_t MUTED      = 0x78696D;   // secondary text
constexpr uint32_t HINT       = 0x5E4A4A;   // dropdown placeholder
constexpr uint32_t CHEVRON    = 0x402626;
constexpr uint32_t LINE       = 0xEDDDE0;   // card edges, dividers
constexpr uint32_t ROW        = 0xFFF0F1;   // highlighted rows, image well
constexpr uint32_t ROW_SOFT   = 0xFFF7F8;   // other rows, description box
constexpr uint32_t FIELD      = 0xFFFBFB;   // chips and dropdowns
constexpr uint32_t PRESSED    = 0xFFE3E6;   // outlined control while pressed
constexpr uint32_t WHITE      = 0xFFFFFF;
constexpr uint32_t BLACK      = 0x000000;
constexpr uint32_t STATUS_OFF = 0xB9A9AC;   // status icon when that link is down
constexpr uint32_t CHARGING   = 0x1E9E4A;   // battery icon while charging or charged
constexpr uint32_t SAVER      = 0xE09A00;   // battery icon in Low Power Mode

constexpr int32_t BORDER = 5;               // every outlined control

// ---- Orientation: set before the screens are built (Ui rebuilds them on a turn) -------
void    setOrientation(Orientation o);
bool    portrait();
int32_t screenW();                          // 1280 or 720
int32_t screenH();
struct Box { int32_t x, y, w, h; };
Box     card();                             // the baked app card: 72,86 1136x432 or 24,112 672x938

inline lv_color_t color(uint32_t hex) { return lv_color_hex(hex); }

// ---- Fonts (Lexend) ----------------------------------------------------------------------
#define F_REG_13  (&lexend_regular_13)
#define F_REG_16  (&lexend_regular_16)
#define F_REG_18  (&lexend_regular_18)
#define F_REG_20  (&lexend_regular_20)
#define F_REG_21  (&lexend_regular_21)
#define F_REG_22  (&lexend_regular_22)
#define F_REG_24  (&lexend_regular_24)
#define F_MED_18  (&lexend_medium_18)
#define F_MED_22  (&lexend_medium_22)
#define F_MED_24  (&lexend_medium_24)
#define F_MED_26  (&lexend_medium_26)
#define F_MED_32  (&lexend_medium_32)
#define F_MED_36  (&lexend_medium_36)
#define F_SEMI_14 (&lexend_semibold_14)
#define F_SEMI_16 (&lexend_semibold_16)
#define F_SEMI_26 (&lexend_semibold_26)
#define F_SEMI_36 (&lexend_semibold_36)
#define F_BOLD_32 (&lexend_bold_32)
#define F_BOLD_40 (&lexend_bold_40)

void init();   // shared styles; call once before building anything

// ---- Building blocks -----------------------------------------------------------------------
lv_obj_t* plain(lv_obj_t* parent, int32_t x, int32_t y, int32_t w, int32_t h);   // invisible, not clickable
lv_obj_t* rect(lv_obj_t* parent, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t bg, int32_t radius,
               int32_t border = 0, uint32_t borderColor = BLACK);
// x, y: the Figma text box's top left (the baseline is corrected to match Figma).
lv_obj_t* text(lv_obj_t* parent, const char* s, const lv_font_t* font, uint32_t color, int32_t x, int32_t y,
               int32_t w = 0, lv_label_long_mode_t mode = LV_LABEL_LONG_MODE_DOTS);
lv_obj_t* icon(lv_obj_t* parent, const lv_image_dsc_t* src, int32_t x, int32_t y, uint32_t tint);   // A8 mask
lv_obj_t* image(lv_obj_t* parent, const void* src, int32_t x, int32_t y);

enum class Btn : uint8_t { Primary, Outline };
// Rounded button with a centred label (radius h/2 unless given). Haptic tap on press.
lv_obj_t* button(lv_obj_t* parent, Btn kind, const char* label, int32_t x, int32_t y, int32_t w, int32_t h,
                 const lv_font_t* font, lv_event_cb_t onClick, void* user = nullptr, int32_t radius = -1);
lv_obj_t* labelOf(lv_obj_t* button);
void      setButtonText(lv_obj_t* button, const char* s);

// Design dropdown: white field, black outline, chevron, placeholder as option 0.
lv_obj_t*   dropdown(lv_obj_t* parent, int32_t x, int32_t y, int32_t w, int32_t h);
std::string optionsText(const char* placeholder, const std::vector<std::string>& items);
void        setOptionsKeepPick(lv_obj_t* dd, const char* placeholder, const std::vector<std::string>& items);
std::string selectedText(lv_obj_t* dd);
void        styleDropdownValue(lv_obj_t* dd);       // placeholder grey, a pick in ink

// The item photo well (Figma "Item image display"; its frame is baked into nothing: drawn here).
struct PhotoWell {
  lv_obj_t*   img = nullptr;
  lv_obj_t*   placeholder = nullptr;
  std::string shown;                                 // barcode on display
  uint32_t    rev = 0;
};
PhotoWell photoWell(lv_obj_t* parent, int32_t x, int32_t y);   // x, y: the well's top left (381x352)
constexpr int32_t PHOTO_WELL_W = 381, PHOTO_WELL_H = 352;
void      showPhoto(PhotoWell& w, const std::string& barcode, bool known);
void      clearPhoto(PhotoWell& w);

// Settings list row (Figma "Bluetooth device 1" / "Network 1"): 1080x64 r14, name (+ red tick)
// at the left, info at x 402. Portrait: 616x84, info under the name. strong = the
// connected/saved one (darker row, medium weight). Children: 0 = name+tick group, 1 = info
// label. A Forget button can be added after, at forgetX(), forgetY().
lv_obj_t* listRow(lv_obj_t* list, const char* name, const char* info, bool tick, bool strong);
void      updateListRow(lv_obj_t* row, const char* name, const char* info, bool tick);
int32_t   listRowW();
int32_t   listRowH();
inline int32_t forgetX() { return listRowW() - 138; }
inline int32_t forgetY() { return (listRowH() - 40) / 2; }
constexpr int32_t LIST_GAP = 12;

// ---- Small helpers -----------------------------------------------------------------------------
void        setVisible(lv_obj_t* obj, bool on);      // no-op if already in that state (no redraw)
void        setEnabled(lv_obj_t* obj, bool on);
void        setTextIfChanged(lv_obj_t* label, const char* t);
bool        fingerDown();
std::string itemCount(size_t n);                     // "1 item", "3 items"
std::string formatDuration(uint32_t sec);            // "45s", "3m 2s", "2h 13m"
}  // namespace Theme
