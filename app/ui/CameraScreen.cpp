// Camera scanning, laid out like a phone camera in the OS's own look: the live preview fills
// the screen, red corner brackets aim it, and a white sheet holds the shutter (a red button in
// a black-outlined white ring, like every control here) and what happened. The sheet is at the
// bottom in portrait and down the right side in landscape, where a thumb reaches it.
//
// Press Scan: the camera looks for a code for up to CAMERA_SCAN_WINDOW_MS. The first code goes
// into the same queue as the Bluetooth scanner, so Check In / Check Out handle it exactly as a
// scanner scan (toast, haptics, cart). The screen stays open for the next item until Done.
#include "Camera.h"
#include "CameraFeed.h"
#include "CameraView.h"
#include "Config.h"
#include "Device.h"
#include "Inventory.h"
#include "Rotation.h"
#include "Screens.h"
#include "Theme.h"
#include "src/lvgl_private.h"   // lv_image_cache_drop

using namespace Theme;

namespace CameraScreen {
namespace {
struct Layout {
  int32_t pw, ph;                       // preview (fills the screen outside the sheet)
  int32_t sheetX, sheetY, sheetW, sheetH;
  int32_t shutterCX, shutterCY;         // shutter centre
  int32_t statusX, statusY, statusW;
};
// Portrait 720x1280: preview 720x940 under the 64 px top bar, sheet from 980 (rounded top
// corners overlap the preview by 24). Landscape 1280x720: preview 1000x720, sheet from 980.
constexpr Layout PORTRAIT{720, 940, 0, 980, 720, 340, 360, 1150, 40, 1012, 640};
constexpr Layout LANDSCAPE{1000, 720, 980, 0, 340, 720, 1140, 440, 1010, 548, 250};
constexpr int32_t TOP_BAR = 64, RING = 132, SHUTTER = 104;

lv_obj_t*      g_panel = nullptr;
lv_obj_t*      g_img = nullptr;
lv_obj_t*      g_status = nullptr;
lv_obj_t*      g_shutter = nullptr;
lv_obj_t*      g_brackets[8] = {};
lv_timer_t*    g_timer = nullptr;
lv_image_dsc_t g_dsc{};
uint32_t       g_frameSeq = 0, g_stateSeq = 0;
bool           g_shown = false;            // a frame is on screen
bool           g_reopen = false;           // was open when the screen turned

const Layout& L() { return portrait() ? PORTRAIT : LANDSCAPE; }

void status(const char* text, uint32_t c) {
  setTextIfChanged(g_status, text);
  lv_obj_set_style_text_color(g_status, color(c), 0);
}

void tintBrackets(uint32_t c) {
  for (lv_obj_t* b : g_brackets) lv_obj_set_style_bg_color(b, color(c), 0);
}

void onShutter(lv_event_t*) {
  CameraFeed::scan();
  Haptics::play(Haptics::Effect::Tick);
}

void poll(lv_timer_t*) {
  if (const uint16_t* px = CameraFeed::acquire(g_frameSeq)) {
    lv_image_cache_drop(&g_dsc);
    g_dsc.data = reinterpret_cast<const uint8_t*>(px);
    if (!g_shown) {
      lv_image_set_src(g_img, &g_dsc);
      g_shown = true;
    } else {
      lv_obj_invalidate(g_img);
    }
  }
  uint32_t seq = 0;
  std::string code;
  const CameraFeed::ScanState st = CameraFeed::scanState(seq, code);
  if (seq == g_stateSeq) return;
  g_stateSeq = seq;
  setEnabled(g_shutter, st != CameraFeed::ScanState::Looking);
  switch (st) {
    case CameraFeed::ScanState::Looking:
      status("Looking...", MUTED);
      tintBrackets(WHITE);
      break;
    case CameraFeed::ScanState::Found: {
      Item item;
      const std::string what = Inventory::findItem(code, item) ? item.name : code;
      status(("Scanned " + what).c_str(), INK);
      tintBrackets(CHARGING);
      break;
    }
    case CameraFeed::ScanState::Missed:
      status("No barcode found. Hold it closer and steady, then Scan again.", RED);
      tintBrackets(RED);
      break;
    case CameraFeed::ScanState::Idle:
      status("Point at a barcode or QR code, then tap Scan", MUTED);
      tintBrackets(RED);
      break;
  }
}

// Phone-style corner brackets around the middle of the preview
void brackets(lv_obj_t* parent, int32_t cx, int32_t cy, int32_t w, int32_t h) {
  constexpr int32_t ARM = 56, T = BORDER + 2;
  const int32_t x0 = cx - w / 2, y0 = cy - h / 2, x1 = cx + w / 2, y1 = cy + h / 2;
  const int32_t corners[4][2] = {{x0, y0}, {x1, y0}, {x0, y1}, {x1, y1}};
  for (int i = 0; i < 4; ++i) {
    const int32_t x = corners[i][0], y = corners[i][1];
    const bool right = i & 1, bottom = i & 2;
    g_brackets[2 * i]     = rect(parent, right ? x - ARM : x, bottom ? y - T : y, ARM, T, RED, 3);
    g_brackets[2 * i + 1] = rect(parent, right ? x - T : x, bottom ? y - ARM : y, T, ARM, RED, 3);
  }
}
}  // namespace

void build(lv_obj_t* scr) {
  const bool    P = portrait();
  const Layout& l = L();
  const int32_t W = screenW(), H = screenH();
  const int32_t py = P ? TOP_BAR : 0;                    // preview top
  g_panel = rect(scr, 0, 0, W, H, BLACK, 0);
  lv_obj_add_flag(g_panel, LV_OBJ_FLAG_CLICKABLE);        // taps never reach the screens under it

  // Preview, then the aim
  g_img = image(g_panel, nullptr, 0, py);
  brackets(g_panel, l.pw / 2, py + l.ph / 2, P ? 520 : 560, P ? 360 : 340);

  // Top bar (portrait: across the top; landscape: the sheet's head): marker, title, Done
  if (P) rect(g_panel, 0, 0, W, TOP_BAR, WHITE, 0);
  lv_obj_t* sheet = rect(g_panel, l.sheetX, l.sheetY, l.sheetW, l.sheetH + 40, WHITE, 28);   // +40: no lower corners
  const int32_t tx = P ? 13 : l.sheetX + 30, ty = P ? 17 : 26;
  rect(g_panel, tx, ty, 8, 30, RED, 2);                   // the OS's red title marker
  text(g_panel, "Camera Scan", F_REG_24, BLACK, tx + 22, ty);
  button(g_panel, Btn::Outline, "Done", P ? W - 174 : l.sheetX + 40, P ? 8 : 640, P ? 150 : 260, 48, F_REG_22,
         [](lv_event_t*) { close(); });
  (void)sheet;

  // Shutter: red button in a black-outlined white ring
  rect(g_panel, l.shutterCX - RING / 2, l.shutterCY - RING / 2, RING, RING, WHITE, RING / 2, BORDER, BLACK);
  g_shutter = button(g_panel, Btn::Primary, "Scan", l.shutterCX - SHUTTER / 2, l.shutterCY - SHUTTER / 2, SHUTTER, SHUTTER,
                     F_MED_22, onShutter, nullptr, SHUTTER / 2);
  lv_obj_set_ext_click_area(g_shutter, (RING - SHUTTER) / 2);   // the ring counts as the button

  g_status = text(g_panel, "", F_REG_22, MUTED, l.statusX, l.statusY, l.statusW, LV_LABEL_LONG_MODE_WRAP);
  lv_obj_set_style_text_align(g_status, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_add_flag(g_panel, LV_OBJ_FLAG_HIDDEN);

  g_dsc = {};
  g_dsc.header.magic  = LV_IMAGE_HEADER_MAGIC;
  g_dsc.header.cf     = LV_COLOR_FORMAT_RGB565;
  g_dsc.header.w      = l.pw;
  g_dsc.header.h      = l.ph;
  g_dsc.header.stride = l.pw * 2;
  g_dsc.data_size     = l.pw * l.ph * 2;
  g_shown = false;
}

bool open() {
  if (!Camera::present()) return false;
  const Layout& l = L();
  const int rotation = CameraView::uprightRotation(CAMERA_ROTATION, panelAngle(Rotation::shown()));
  if (!Camera::open(l.pw, l.ph, rotation)) {
    Chrome::toast("The camera didn't start", true);
    return false;
  }
  g_frameSeq = 0;
  g_stateSeq = UINT32_MAX;                                // show the Idle prompt on the first poll
  setVisible(g_panel, true);
  if (!g_timer) g_timer = lv_timer_create(poll, 30, nullptr);
  poll(g_timer);
  return true;
}

bool isOpen() { return g_panel && !lv_obj_has_flag(g_panel, LV_OBJ_FLAG_HIDDEN); }

void close() {
  if (g_timer) lv_timer_delete(g_timer);
  g_timer = nullptr;
  Camera::close();                                        // stops the tasks, frees the frames
  if (g_img && g_shown) lv_image_set_src(g_img, nullptr);
  g_shown = false;
  if (g_panel) setVisible(g_panel, false);
}

void saveForRebuild() {
  g_reopen = isOpen();
  if (g_reopen) close();
}

void restoreAfterRebuild() {
  if (g_reopen) open();
  g_reopen = false;
}
}  // namespace CameraScreen
