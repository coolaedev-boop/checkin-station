// Check In (Figma "CheckIn"): every scan here is a return. It shows the item (name,
// barcode, description, photo) and lines it up; Check In returns everything lined up
// under the signed-on person. Borrowing happens on Check Out.
#include "Device.h"
#include "Inventory.h"
#include "Screens.h"
#include "Session.h"
#include "Theme.h"

using namespace Theme;

namespace CheckInScreen {
namespace {
constexpr int32_t X = CARD_X, Y = CARD_Y;   // card children: Figma "Item details" at 72,86

lv_obj_t*   g_name = nullptr;
lv_obj_t*   g_barcode = nullptr;
lv_obj_t*   g_desc = nullptr;
lv_obj_t*   g_button = nullptr;
PhotoWell   g_photo;
std::string g_shown;                         // barcode in the panel, empty before the first scan

void updateButton() {
  const size_t n = Session::returns().size();
  setEnabled(g_button, n > 0);
  setButtonText(g_button, n > 1 ? ("Check In (" + std::to_string(n) + ")").c_str() : "Check In");
}

void showItem(const std::string& barcode) {
  g_shown = barcode;
  Item item;
  const bool known = Inventory::findItem(barcode, item);
  setTextIfChanged(g_name, known ? item.name.c_str() : "Unknown item");
  setTextIfChanged(g_barcode, barcode.c_str());
  setTextIfChanged(g_desc, !known ? "This barcode isn't in the Sheet yet. Checking it in adds it."
                           : item.description.empty() ? "No description in the Sheet."
                                                      : item.description.c_str());
  showPhoto(g_photo, barcode, known);
}

void showNothing() {
  g_shown.clear();
  lv_label_set_text(g_name, "Scan an item");
  lv_label_set_text(g_barcode, "");
  lv_label_set_text(g_desc, "Scan anything you're bringing back. To borrow, go to Check Out.");
  clearPhoto(g_photo);
}

void onCheckIn(lv_event_t*) {
  const std::vector<std::string>& queued = Session::returns();
  if (queued.empty()) return;
  Item item;
  const std::string what = queued.size() == 1 ? (Inventory::findItem(queued[0], item) ? item.name : "Unknown item")
                                              : itemCount(queued.size());
  Session::checkInReturns();
  Haptics::play(Haptics::Effect::Success);
  Chrome::toast("Checked in " + what);
  updateButton();
}
}  // namespace

void build(lv_obj_t* scr) {
  g_name    = text(scr, "", F_MED_36, INK, X + 36, Y + 30, 650);
  g_barcode = text(scr, "", F_REG_20, MUTED, X + 36, Y + 86, 650);
  rect(scr, X + 36, Y + 130, 698, 1, LINE, 0);                          // "Detail divider"
  lv_obj_t* box = rect(scr, X + 36, Y + 156, 698, 200, ROW_SOFT, 18);   // "Description"
  g_desc = text(box, "", F_REG_24, MUTED, 24, 24, 650, LV_LABEL_LONG_MODE_WRAP);
  lv_obj_set_height(g_desc, 152);
  g_photo  = photoWell(scr);
  g_button = button(scr, Btn::Primary, "Check In", X + 47, Y + 341, 300, 64, F_REG_22, onCheckIn);
  reset();
}

void onShow() { updateButton(); }

void onScan(const std::string& barcode) {
  showItem(barcode);
  Item item;
  const bool known = Inventory::findItem(barcode, item);
  if (!Session::queueReturn(barcode)) {
    Chrome::toast("Already scanned. Tap Check In to return it.");
  } else if (!known) {
    Haptics::play(Haptics::Effect::Tick);
    Chrome::toast("Not in the Sheet yet. Checking it in adds it.");
  } else if (!item.checkedOut) {
    Haptics::play(Haptics::Effect::Tick);
    Chrome::toast(item.name + " is already checked in");
  } else {
    Haptics::play(Haptics::Effect::Success);
  }
  updateButton();
}

void refresh() {
  if (!g_shown.empty()) showItem(g_shown);   // a sync may have renamed it or added a photo
  updateButton();
}

void reset() {
  showNothing();
  updateButton();
}
}  // namespace CheckInScreen
