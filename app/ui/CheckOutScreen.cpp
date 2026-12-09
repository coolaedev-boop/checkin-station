// Check Out (Figma "Checkout"): the cart. Scans here add to it; tap a row to see its
// photo; Check Out borrows everything under the signed-on Class + Name + Project.
#include "Camera.h"
#include "Device.h"
#include "Inventory.h"
#include "Screens.h"
#include "Session.h"
#include "Theme.h"
#include <algorithm>

using namespace Theme;

namespace CheckOutScreen {
namespace {
constexpr int32_t ROW_H = 64, ROW_GAP = 12;                 // Figma "Item Name" rows, 76 px apart
int32_t rowW() { return portrait() ? 600 : 650; }

lv_obj_t*   g_list = nullptr;
lv_obj_t*   g_empty = nullptr;
lv_obj_t*   g_button = nullptr;
lv_obj_t*   g_camera = nullptr;               // only with a camera
PhotoWell   g_photo;
std::string g_preview;                        // barcode shown in the well
std::vector<std::string> g_built;             // "barcode|name" per row on screen
std::vector<std::string> g_rowCodes;
int         g_highlight = -1;
bool        g_rowsBuilt = false;

void rebuild();
void rebuildLater(void*) { rebuild(); }

int rowOf(const std::string& code) {
  for (size_t i = 0; i < g_rowCodes.size(); ++i)
    if (g_rowCodes[i] == code) return static_cast<int>(i);
  return -1;
}

void paintRow(int i, bool on) {               // the previewed row gets the red outline
  if (i < 0 || static_cast<uint32_t>(i) >= lv_obj_get_child_count(g_list)) return;
  lv_obj_t* row = lv_obj_get_child(g_list, i);
  lv_obj_set_style_outline_width(row, on ? BORDER : 0, 0);
}

void showPreview() {
  const std::vector<std::string>& cart = Session::cart();
  const int want = g_preview.empty() ? -1 : rowOf(g_preview);
  if (want != g_highlight) {
    paintRow(g_highlight, false);
    paintRow(want, true);
    g_highlight = want;
  }
  Item item;
  if (!g_preview.empty()) showPhoto(g_photo, g_preview, Inventory::findItem(g_preview, item));
  else                    clearPhoto(g_photo);
  setEnabled(g_button, !cart.empty());
  const bool cam = Camera::present();          // found at boot, after the screens were built
  setVisible(g_camera, cam);
  if (portrait()) lv_obj_set_width(g_button, cam ? 380 : 600);
  setButtonText(g_button, cart.size() > 1 ? ("Check Out (" + std::to_string(cart.size()) + ")").c_str() : "Check Out");
}

bool inCart(const std::string& code) {
  return std::find(Session::cart().begin(), Session::cart().end(), code) != Session::cart().end();
}

void onRow(lv_event_t* e) {
  const size_t i = reinterpret_cast<uintptr_t>(lv_event_get_user_data(e));
  if (i >= g_rowCodes.size() || !inCart(g_rowCodes[i])) return;
  g_preview = g_rowCodes[i];
  showPreview();
}

void onRemove(lv_event_t* e) {
  const size_t i = reinterpret_cast<uintptr_t>(lv_event_get_user_data(e));
  if (i >= g_rowCodes.size() || !inCart(g_rowCodes[i])) return;
  const std::string code = g_rowCodes[i];
  Session::removeFromCart(code);
  if (g_preview == code) g_preview.clear();
  lv_async_call(rebuildLater, nullptr);        // this button is inside the row being deleted
}

void onCheckOut(lv_event_t*) {
  const std::vector<std::string>& cart = Session::cart();
  if (cart.empty()) return;
  Item item;
  const std::string only = cart.size() == 1 && Inventory::findItem(cart[0], item) ? item.name : "";
  const Session::Result r = Session::checkOutCart();
  if (r.done == 0) {
    Chrome::toast("Those items are already checked out", true);
  } else {
    std::string msg = "Checked out " + (only.empty() ? itemCount(r.done) : only) + " to " + Session::who().name;
    if (r.failed) msg += " (" + std::to_string(r.failed) + " already out)";
    Haptics::play(Haptics::Effect::Success);
    Chrome::toast(msg);
  }
  g_preview.clear();
  rebuild();
}

void rebuild() {
  const std::vector<std::string>& cart = Session::cart();
  std::vector<std::string> wanted, names;
  for (const std::string& code : cart) {
    Item item;
    names.push_back(Inventory::findItem(code, item) ? item.name : code);
    wanted.push_back(code + "|" + names.back());
  }
  if (g_rowsBuilt && wanted == g_built) {     // same rows: keep them (no flicker, keeps scroll)
    showPreview();
    return;
  }
  g_rowsBuilt = true;
  g_built     = std::move(wanted);
  g_rowCodes  = cart;
  g_highlight = -1;
  lv_obj_clean(g_list);
  for (size_t i = 0; i < cart.size(); ++i) {
    lv_obj_t* row = lv_button_create(g_list);
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, rowW(), ROW_H);
    lv_obj_set_style_bg_color(row, color(ROW), 0);
    lv_obj_set_style_bg_color(row, color(PRESSED), LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(row, 14, 0);
    lv_obj_set_style_outline_color(row, color(RED), 0);
    lv_obj_set_style_outline_pad(row, -BORDER, 0);         // inside the row: text doesn't shift
    lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_add_event_cb(row, onRow, LV_EVENT_CLICKED, reinterpret_cast<void*>(i));
    lv_obj_add_event_cb(row, [](lv_event_t*) { Haptics::play(Haptics::Effect::Tick); }, LV_EVENT_PRESSED, nullptr);
    lv_obj_t* name = text(row, names[i].c_str(), F_REG_24, INK, 24, 0, rowW() - 170);
    lv_obj_align(name, LV_ALIGN_LEFT_MID, 24, 0);
    lv_obj_t* remove = button(row, Btn::Outline, "Remove", 0, 0, 116, 40, F_REG_20, onRemove, reinterpret_cast<void*>(i));
    lv_obj_align(remove, LV_ALIGN_RIGHT_MID, -12, 0);
    if (cart[i] == g_preview) {
      g_highlight = static_cast<int>(i);
      lv_obj_set_style_outline_width(row, BORDER, 0);
    }
  }
  setVisible(g_empty, cart.empty());
  showPreview();
}
}  // namespace

void build(lv_obj_t* scr) {
  // Landscape: list left, photo right (Figma "Checkout"). Portrait: photo on top, list under it.
  const bool P = portrait();
  const Box  c = card();
  const int32_t X = c.x, Y = c.y;
  g_rowsBuilt = false;                        // fresh widgets (first build, or after a turn)
  g_built.clear();
  g_highlight = -1;
  text(scr, "Checked Out Items", F_MED_32, INK, X + 36, Y + 30);
  // Landscape rows 100..316 in the card: three visible. Portrait: four. The rest scroll.
  const int32_t listY = P ? 470 : 100, rows = P ? 4 : 3;
  g_list = plain(scr, X + 36, Y + listY, rowW(), rows * ROW_H + (rows - 1) * ROW_GAP);
  lv_obj_add_flag(g_list, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scroll_dir(g_list, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(g_list, LV_SCROLLBAR_MODE_OFF);
  lv_obj_set_flex_flow(g_list, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_row(g_list, ROW_GAP, 0);
  g_empty = text(scr, "Scan the items you're borrowing. They'll line up here.", F_REG_24, MUTED, X + 36, Y + listY + 20,
                 rowW(), LV_LABEL_LONG_MODE_WRAP);
  g_photo  = P ? photoWell(scr, X + (c.w - PHOTO_WELL_W) / 2, Y + 90) : photoWell(scr, X + 727, Y + 35);
  g_button = P ? button(scr, Btn::Primary, "Check Out", X + 36, Y + 830, 600, 72, F_REG_22, onCheckOut)
               : button(scr, Btn::Primary, "Check Out", X + 47, Y + 341, 330, 64, F_REG_22, onCheckOut);
  auto cam = [](lv_event_t*) { CameraScreen::open(); };
  g_camera = P ? button(scr, Btn::Outline, "Camera", X + 436, Y + 830, 200, 72, F_REG_22, cam)
               : button(scr, Btn::Outline, "Camera", X + 397, Y + 341, 200, 64, F_REG_22, cam);
  rebuild();
}

void onShow() { rebuild(); }

void onScan(const std::string& barcode) {
  const Session::AddResult r = Session::addToCart(barcode);
  cartToast(r, barcode);
  if (r == Session::AddResult::Added || r == Session::AddResult::AlreadyInCart) g_preview = barcode;
  rebuild();
  if (r == Session::AddResult::Added) lv_obj_scroll_to_y(g_list, LV_COORD_MAX, LV_ANIM_OFF);   // newest is last
}

void refresh() {
  if (!g_preview.empty() && !inCart(g_preview)) g_preview.clear();
  rebuild();
}

void cartToast(Session::AddResult r, const std::string& barcode) {
  Item item;
  Inventory::findItem(barcode, item);
  switch (r) {
    case Session::AddResult::Added:
      Haptics::play(Haptics::Effect::Success);
      Chrome::toast("Added " + item.name);
      break;
    case Session::AddResult::AlreadyInCart: Chrome::toast(item.name + " is already in the cart"); break;
    case Session::AddResult::CheckedOut:
      Chrome::toast(item.name + " is checked out to " + (item.holder.empty() ? "someone" : item.holder) +
                    ". Return it on Check In first.", true);
      break;
    case Session::AddResult::Unknown: Chrome::toast("That barcode isn't in the Sheet, so it can't be borrowed", true); break;
  }
}
}  // namespace CheckOutScreen
