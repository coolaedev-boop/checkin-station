// Bluetooth options (Figma "Settings — Bluetooth options"): find a BLE barcode scanner
// and pick it. The saved scanner is the first row, with a tick while connected and Forget.
#include "Device.h"
#include "Scanner.h"
#include "Screens.h"
#include "Theme.h"
#include <stdio.h>

using namespace Theme;

namespace BluetoothScreen {
namespace {
// Landscape: 3 rows visible, Scan top right of the card. Portrait: 7 rows (two-line rows).
int32_t listH() { const int32_t n = portrait() ? 7 : 3; return n * listRowH() + (n - 1) * LIST_GAP; }

enum class Kind : uint8_t { Saved, Found, Empty };
struct Spec {
  Kind        kind;
  std::string address;
  size_t      found = 0;
  std::string name, info;
  bool        tick = false;
  bool sameShape(const Spec& o) const { return kind == o.kind && address == o.address && found == o.found; }
};

lv_obj_t*                g_list = nullptr;
lv_obj_t*                g_scan = nullptr;
lv_obj_t*                g_box = nullptr;
lv_obj_t*                g_boxTick = nullptr;
bool                     g_showAll = false;
bool                     g_searched = false;
std::vector<ScannerInfo> g_found, g_pending;     // rows index into g_found; new results wait in g_pending
bool                     g_hasPending = false;
std::vector<Spec>        g_rows;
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
  Haptics::play(g_showAll ? Haptics::Effect::ToggleOn : Haptics::Effect::ToggleOff);
  lv_obj_set_style_bg_color(g_box, color(g_showAll ? RED : WHITE), 0);
  lv_obj_set_style_border_color(g_box, color(g_showAll ? RED : BLACK), 0);
  setVisible(g_boxTick, g_showAll);
}

void onFound(lv_event_t* e) {
  const size_t i = reinterpret_cast<uintptr_t>(lv_event_get_user_data(e));
  if (i >= g_found.size()) return;
  Scanner::connect(g_found[i]);
  Chrome::toast("Connecting to " + g_found[i].name);
}

void onForget(lv_event_t*) {
  Scanner::forget();
  lv_async_call(syncLater, nullptr);              // this button's row may be rebuilt
}

std::vector<Spec> wanted(const ScannerStatus& s, const std::vector<ScannerInfo>& found) {
  std::vector<Spec> rows;
  if (s.hasSavedDevice) {
    const bool on = s.state == ScannerState::Connected;
    rows.push_back({Kind::Saved, "", 0, s.name,
                    on ? "Connected" : s.state == ScannerState::Connecting ? "Connecting..." : "Waiting for it to wake up", on});
  }
  for (size_t i = 0; i < found.size(); ++i) {
    if (s.hasSavedDevice && found[i].address == s.address) continue;
    char dbm[32];
    snprintf(dbm, sizeof(dbm), "Strength (%d dBm)", found[i].rssi);
    rows.push_back({Kind::Found, found[i].address, i, found[i].name, dbm, false});
  }
  if (rows.empty())
    rows.push_back({Kind::Empty, "", 0, g_searched ? "Nothing found. Is the scanner in BLE mode?" : "Tap Scan to look for scanners", "", false});
  return rows;
}

bool sameShape(const std::vector<Spec>& a, const std::vector<Spec>& b) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); ++i)
    if (!a[i].sameShape(b[i])) return false;
  return true;
}

// Same rows: relabel in place (safe under a finger). Different rows: rebuild, but never
// while a finger is down; tick() tries again every second.
void sync(const ScannerStatus& s, bool force) {
  std::vector<Spec> want = wanted(s, g_hasPending ? g_pending : g_found);
  if (!force && g_built && sameShape(want, g_rows) && lv_obj_get_child_count(g_list) == want.size()) {
    for (size_t i = 0; i < want.size(); ++i) {
      lv_obj_t* obj = lv_obj_get_child(g_list, static_cast<int32_t>(i));
      if (want[i].kind == Kind::Empty) setTextIfChanged(obj, want[i].name.c_str());
      else updateListRow(obj, want[i].name.c_str(), want[i].info.c_str(), want[i].tick);
    }
  } else {
    if (fingerDown()) return;
    const int32_t scrollY = g_built ? lv_obj_get_scroll_y(g_list) : 0;
    lv_obj_clean(g_list);
    for (const Spec& sp : want) {
      if (sp.kind == Kind::Empty) {
        text(g_list, sp.name.c_str(), F_REG_20, MUTED, 0, 0);
        continue;
      }
      lv_obj_t* r = listRow(g_list, sp.name.c_str(), sp.info.c_str(), sp.tick, sp.kind == Kind::Saved);
      if (sp.kind == Kind::Saved) button(r, Btn::Outline, "Forget", forgetX(), forgetY(), 116, 40, F_REG_20, onForget);
      else lv_obj_add_event_cb(r, onFound, LV_EVENT_CLICKED, reinterpret_cast<void*>(sp.found));
    }
    lv_obj_update_layout(g_list);
    lv_obj_scroll_to_y(g_list, scrollY, LV_ANIM_OFF);
    g_built = true;
  }
  g_rows = std::move(want);
  if (g_hasPending) {
    g_found.swap(g_pending);
    g_pending.clear();
    g_hasPending = false;
  }
}
}  // namespace

void build(lv_obj_t* scr) {
  const Box c = card();
  const int32_t X = c.x, Y = c.y;
  g_built = false;                                // fresh widgets (first build, or after a turn)
  g_rows.clear();
  text(scr, "Bluetooth Options", F_MED_32, INK, X + 28, Y + 22);
  g_scan = button(scr, Btn::Primary, "Scan", X + c.w - 206, Y + 18, 178, 52, F_REG_20, onScan);

  // "Show all Bluetooth Devices" checkbox (Figma 24x24; 32 here so the outline fits)
  lv_obj_t* toggle = plain(scr, X + 24, Y + 79, 400, 40);
  lv_obj_add_flag(toggle, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(toggle, onShowAll, LV_EVENT_CLICKED, nullptr);
  g_box = rect(toggle, 4, 4, 32, 32, WHITE, 8, BORDER, BLACK);
  g_boxTick = icon(g_box, &img_ic_check, 0, 0, WHITE);
  lv_obj_center(g_boxTick);
  setVisible(g_boxTick, g_showAll);
  lv_obj_set_style_bg_color(g_box, color(g_showAll ? RED : WHITE), 0);
  lv_obj_set_style_border_color(g_box, color(g_showAll ? RED : BLACK), 0);
  text(toggle, "Show all Bluetooth Devices", F_REG_20, MUTED, 48, 8);

  g_list = plain(scr, X + 28, Y + 134, listRowW(), listH());
  lv_obj_add_flag(g_list, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scroll_dir(g_list, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(g_list, LV_SCROLLBAR_MODE_OFF);
  lv_obj_set_flex_flow(g_list, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_row(g_list, LIST_GAP, 0);

  button(scr, Btn::Outline, "Back", X + 28, Y + (portrait() ? 830 : 376), 150, 40, F_REG_20, onBack);
  sync(Scanner::status(), true);
}

void onShow() {
  g_searched = false;
  sync(Scanner::status(), false);
}

void tick() {
  const ScannerStatus s = Scanner::status();
  setButtonText(g_scan, s.state == ScannerState::Discovering ? "Scanning" : "Scan");
  sync(s, false);
}

void refreshList() {
  g_pending    = Scanner::found();
  g_hasPending = true;
  sync(Scanner::status(), false);
}
}  // namespace BluetoothScreen
