// Bluetooth Options: find the barcode scanner and connect to it.
// Figma frame "Settings Screen - Bluetooth Options" (1002:488). Rows 20 -> 28 px,
// Scan 21 -> 32 px, Back 21 -> 34 px, text 8 px -> 11-13 px.
#include "Chrome.h"
#include "Scanner.h"
#include "Screens.h"
#include "Theme.h"

using namespace Theme;

namespace BluetoothScreen {
namespace {
constexpr int32_t CARD_W = 468, LIST_Y = 44, ROW_H = 28;

// One line of the list, as data. The list is rebuilt only when the rows' structure changes
// (which devices, in which order, saved row / Forget pill / empty hint); a changed name,
// signal strength or connection state is written into the existing labels instead.
enum class RowKind : uint8_t { Saved, Found, Empty };
struct RowSpec {
  RowKind     kind;
  std::string address;      // Found rows: the device; matched against g_found[found]
  size_t      found = 0;    // Found rows: index into g_found, the tap callback's user data
  std::string label;        // left text (the whole text for Empty)
  std::string right;        // state or "-63 dBm"
  bool sameShape(const RowSpec& o) const { return kind == o.kind && address == o.address && found == o.found; }
};

lv_obj_t*                g_list = nullptr;
lv_obj_t*                g_scan = nullptr;
lv_obj_t*                g_showAllTick = nullptr;
bool                     g_showAll = false;
bool                     g_searched = false;     // a search has run since the screen opened
// g_found is what the rows on screen were built from: a row's tap callback holds an index
// into it, so it only changes together with the rows. A finished search lands in g_pending
// first and is moved over by sync() once that can't remap a row under a finger.
std::vector<ScannerInfo> g_found;
std::vector<ScannerInfo> g_pending;
bool                     g_hasPending = false;
std::vector<RowSpec>     g_rows;                 // what the list shows now, child i = g_rows[i]
bool                     g_built = false;

void sync(const ScannerStatus& s, bool force);
void syncLater(void*) { sync(Scanner::status(), false); }

void onBack(lv_event_t*) { Nav::go(ScreenId::Settings); }

void onScan(lv_event_t*) {
  g_searched = true;
  Scanner::discover(!g_showAll);
  tick();
}

void onShowAll(lv_event_t*) {
  g_showAll = !g_showAll;
  setVisible(g_showAllTick, g_showAll);
}

void onFound(lv_event_t* e) {
  const size_t i = reinterpret_cast<uintptr_t>(lv_event_get_user_data(e));
  if (i >= g_found.size()) return;
  Scanner::connect(g_found[i]);
  Chrome::toast("Connecting to " + g_found[i].name);
}

void onForget(lv_event_t*) {
  Scanner::forget();
  lv_async_call(syncLater, nullptr);                     // not now: this pill's row may be rebuilt
}

std::vector<RowSpec> wantedRows(const ScannerStatus& s, const std::vector<ScannerInfo>& found) {
  std::vector<RowSpec> rows;
  if (s.hasSavedDevice) {                  // the station's scanner first, found or not
    const bool connected = s.state == ScannerState::Connected;
    rows.push_back({RowKind::Saved, "", 0, connected ? s.name + "  " LV_SYMBOL_OK : s.name,
                    connected                                ? "Connected"
                    : s.state == ScannerState::Connecting    ? "Connecting..."
                                                             : "Waiting for it to wake up"});
  }
  for (size_t i = 0; i < found.size(); ++i) {
    if (s.hasSavedDevice && found[i].address == s.address) continue;
    char dbm[16];
    snprintf(dbm, sizeof(dbm), "%d dBm", found[i].rssi);
    rows.push_back({RowKind::Found, found[i].address, i, found[i].name, dbm});
  }
  if (rows.empty())
    rows.push_back({RowKind::Empty, "", 0,
                    g_searched ? "Nothing found. Is the scanner in BLE mode?" : "Tap Scan to look for scanners", ""});
  return rows;
}

lv_obj_t* row(const RowSpec& spec) {
  lv_obj_t* r = lv_button_create(g_list);
  lv_obj_remove_style_all(r);
  lv_obj_set_size(r, CARD_W, ROW_H);
  lv_obj_set_style_bg_color(r, color(LIST_DARK), 0);
  lv_obj_set_style_bg_opa(r, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(r, color(DARK_PILL), LV_STATE_PRESSED);
  lv_obj_set_style_border_side(r, LV_BORDER_SIDE_BOTTOM, 0);
  lv_obj_set_style_border_width(r, 1, 0);
  lv_obj_set_style_border_color(r, color(DARK_PILL), 0);
  textBox(r, spec.label.c_str(), F_BODY, WHITE, 13, 6, 240, LV_LABEL_LONG_DOT);   // child 0
  textBox(r, spec.right.c_str(), F_SMALL, MUTED, 260, 8, 120, LV_LABEL_LONG_DOT); // child 1
  if (spec.kind == RowKind::Saved) pill(r, "Forget", 390, 3, 64, 22, DARK_PILL, F_SMALL, onForget);
  return r;
}

bool sameShape(const std::vector<RowSpec>& a, const std::vector<RowSpec>& b) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); ++i)
    if (!a[i].sameShape(b[i])) return false;
  return true;
}

// Bring the list up to date with the scanner status `s` (read once by the caller) and any
// pending search results. Same rows: relabel in place, which keeps every row's callback
// pointing at the same device, so it's done even under a finger. Different rows: rebuilt,
// but never while a finger is down (tick() tries again every second).
void sync(const ScannerStatus& s, bool force) {
  const std::vector<ScannerInfo>& found = g_hasPending ? g_pending : g_found;
  std::vector<RowSpec> want = wantedRows(s, found);

  if (!force && g_built && sameShape(want, g_rows) && lv_obj_get_child_count(g_list) == want.size()) {
    for (size_t i = 0; i < want.size(); ++i) {
      lv_obj_t* obj = lv_obj_get_child(g_list, static_cast<int32_t>(i));
      if (want[i].kind == RowKind::Empty) {
        setTextIfChanged(obj, want[i].label.c_str());       // the hint is a bare label
      } else {
        setTextIfChanged(lv_obj_get_child(obj, 0), want[i].label.c_str());
        setTextIfChanged(lv_obj_get_child(obj, 1), want[i].right.c_str());
      }
    }
  } else {
    if (fingerDown()) return;                            // rows never move under a tap
    const int32_t scrollY = g_built ? lv_obj_get_scroll_y(g_list) : 0;
    lv_obj_clean(g_list);
    for (const RowSpec& spec : want) {
      if (spec.kind == RowKind::Empty) {
        text(g_list, spec.label.c_str(), F_BODY, WHITE, 13, 8);
        continue;
      }
      lv_obj_t* r = row(spec);
      if (spec.kind == RowKind::Found)
        lv_obj_add_event_cb(r, onFound, LV_EVENT_CLICKED, reinterpret_cast<void*>(spec.found));
    }
    lv_obj_update_layout(g_list);
    lv_obj_scroll_to_y(g_list, scrollY, LV_ANIM_OFF);   // stay where the user was
    g_built = true;
  }
  g_rows = std::move(want);
  if (g_hasPending) {                                    // the rows now index into these
    g_found.swap(g_pending);
    g_pending.clear();
    g_hasPending = false;
  }
}

void takeResults() {
  g_pending    = Scanner::found();
  g_hasPending = true;
}
}  // namespace

void build(lv_obj_t* scr) {
  breadcrumb(scr, &img_ic_bt, "Bluetooth Options", onBack);

  lv_obj_t* card = rect(scr, 6, 96, CARD_W, 128, CARD, 15);
  lv_obj_set_style_clip_corner(card, true, 0);
  rect(card, 13, 6, 262, 32, SCAN_BAR, 16);
  g_scan = pill(card, "Scan", 13, 6, 80, 32, DARK_PILL, F_BODY, onScan);

  lv_obj_t* showAll = plain(card, 96, 6, 179, 32);          // tick box + its words, one tap target
  lv_obj_add_flag(showAll, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(showAll, onShowAll, LV_EVENT_CLICKED, nullptr);
  lv_obj_t* box = rect(showAll, 4, 9, 14, 14, WHITE, 3);
  g_showAllTick = text(box, LV_SYMBOL_OK, F_SMALL, DARK_PILL, 0, 0);
  lv_obj_center(g_showAllTick);
  text(showAll, "Show all Bluetooth Devices", F_SMALL, WHITE, 23, 8);
  setVisible(g_showAllTick, false);

  g_list = plain(card, 0, LIST_Y, CARD_W, 128 - LIST_Y);
  lv_obj_set_style_bg_color(g_list, color(LIST_DARK), 0);
  lv_obj_set_style_bg_opa(g_list, LV_OPA_COVER, 0);
  lv_obj_add_flag(g_list, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scroll_dir(g_list, LV_DIR_VER);
  lv_obj_set_flex_flow(g_list, LV_FLEX_FLOW_COLUMN);

  pill(scr, "Back", 6, 232, 80, 34, DARK_PILL, F_BODY, onBack);
  sync(Scanner::status(), true);
}

void onShow() {
  takeResults();
  sync(Scanner::status(), false);
}

void tick() {
  const ScannerStatus s = Scanner::status();             // one read for the button and the rows
  setButtonText(g_scan, s.state == ScannerState::Discovering ? "Scanning" : "Scan");
  sync(s, false);
}

void refreshList() {
  takeResults();
  sync(Scanner::status(), false);                        // a finger down: tick() applies it later
}
}  // namespace BluetoothScreen
