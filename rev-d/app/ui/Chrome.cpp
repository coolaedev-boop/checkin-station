// Chrome: what stays put while screens change. The heavy art (gradient, wave, card,
// shadow, logo, gear) is one baked image; this file only places the live parts over it.
#include "Cloud.h"
#include "Config.h"
#include "Device.h"
#include "Network.h"
#include "Scanner.h"
#include "Screens.h"
#include "Session.h"
#include "Theme.h"
#include "layout.h"

using namespace Theme;

namespace Chrome {
namespace {
lv_obj_t* g_bg = nullptr;                // full-screen baked background
lv_obj_t* g_title = nullptr;             // "Check In" next to the red marker
lv_obj_t* g_status = nullptr;            // icons group (tap: the status panel)
lv_obj_t* g_icons[3] = {};               // Bluetooth, Wi-Fi, cloud
lv_obj_t* g_battery = nullptr;           // Tabler battery outline...
lv_obj_t* g_batteryFill = nullptr;       // ...the charge inside it...
lv_obj_t* g_boltHalo = nullptr;          // ...and the bolt while charging
lv_obj_t* g_bolt = nullptr;
lv_obj_t* g_panel = nullptr;             // status panel (backdrop over everything; tap anywhere closes)
lv_obj_t* g_rowTitle[4] = {};
lv_obj_t* g_rowDetail[4] = {};
lv_obj_t* g_rowIcon[4] = {};
lv_obj_t* g_session = nullptr;           // Name / Class / Project pill
lv_obj_t* g_values[3] = {};
lv_obj_t* g_blanks[3] = {};              // underline shown while a value is empty
lv_obj_t* g_tabs = nullptr;              // baked tab strip, one of three states
lv_obj_t* g_tabHits[3] = {};
lv_obj_t* g_gear = nullptr;
lv_obj_t* g_gearLabel = nullptr;
int8_t    g_okShown[3] = {-1, -1, -1};
int       g_batteryShown = INT32_MIN;

lv_obj_t*   g_toast = nullptr;
lv_obj_t*   g_toastText = nullptr;
lv_timer_t* g_toastTimer = nullptr;
lv_obj_t*   g_dialog = nullptr;
void (*g_onYes)() = nullptr;
struct { std::string title, body, no, yes; void (*onYes)() = nullptr; } g_lastConfirm;   // to show it again after a turn

lv_obj_t* hitZone(lv_obj_t* parent, int32_t x, int32_t y, int32_t w, int32_t h, lv_event_cb_t cb, uintptr_t user) {
  lv_obj_t* z = plain(parent, x, y, w, h);
  lv_obj_add_flag(z, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(z, cb, LV_EVENT_CLICKED, reinterpret_cast<void*>(user));
  lv_obj_add_event_cb(z, [](lv_event_t*) { Haptics::play(Haptics::Effect::Tick); }, LV_EVENT_PRESSED, nullptr);
  return z;
}

void onTab(lv_event_t* e) {
  switch (reinterpret_cast<uintptr_t>(lv_event_get_user_data(e))) {
    case 0: Nav::go(ScreenId::CheckIn); break;
    case 1: Nav::go(ScreenId::CheckOut); break;
    case 2: Nav::logOut(); break;
    case 3: Nav::go(ScreenId::Settings); break;
  }
}

void hideToastCb(lv_timer_t* t) {
  lv_obj_add_flag(g_toast, LV_OBJ_FLAG_HIDDEN);
  lv_timer_pause(t);
}
}  // namespace

void build(lv_obj_t* scr) {
  const bool    P = portrait();
  const int32_t W = screenW(), down = screenH() - 720;   // portrait: bottom-anchored parts move down this far
  for (int8_t& k : g_okShown) k = -1;                     // fresh widgets: restyle everything once
  g_batteryShown = INT32_MIN;

  g_bg = image(scr, Backgrounds::get(Bg::App), 0, 0);        // first: everything draws over it
  g_title = text(scr, "", F_REG_24, BLACK, 35, 10);

  // Session pill (Figma "Name, class and project", 832x40 r20 at 172,5). Portrait: its own
  // row under the top bar, full card width.
  g_session = P ? rect(scr, 24, 58, 672, 40, WHITE, 20) : rect(scr, 172, 5, 832, 40, WHITE, 20);
  const int32_t LX[2][3] = {{16, 320, 544}, {16, 318, 444}}, VX[2][3] = {{88, 386, 628}, {84, 380, 520}},
                VW[2][3] = {{206, 132, 184}, {226, 56, 140}};
  const char* names[3] = {"Name:", "Class:", "Project:"};
  for (int i = 0; i < 3; ++i) {
    text(g_session, names[i], F_REG_18, MUTED, LX[P][i], 8);
    g_blanks[i] = rect(g_session, VX[P][i], 29, VW[P][i], 1, LINE, 0);
    g_values[i] = text(g_session, "", F_MED_18, INK, VX[P][i], 8, VW[P][i]);
  }

  // Status: Bluetooth, Wi-Fi, cloud, battery (Figma positions from the right edge; masks have their own margins)
  // Icons only (the percentage is in the status panel): the battery moves up next to the cloud
  // and the group shifts right to sit centred in the pill. Tap: the status panel.
  constexpr int32_t SHIFT = 32;
  g_status = plain(scr, W - 250, 0, 250, 50);
  lv_obj_add_flag(g_status, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(g_status, [](lv_event_t*) { openStatusPanel(); }, LV_EVENT_CLICKED, nullptr);
  lv_obj_add_event_cb(g_status, [](lv_event_t*) { Haptics::play(Haptics::Effect::Tick); }, LV_EVENT_PRESSED, nullptr);
  g_icons[0] = icon(g_status, &img_ic_bluetooth, 1044 - 3 - 1030 + SHIFT, 13 - 3, BLACK);
  g_icons[1] = icon(g_status, &img_ic_wifi, 1066 - 1030 + SHIFT, 6, BLACK);
  g_icons[2] = icon(g_status, &img_ic_cloud, 1103 - 1030 + SHIFT, 6, BLACK);
  // Battery: Tabler outline (40 px: its body is x 10-28, y 15-25 inside), live fill, bolt
  constexpr int32_t BX = 1103 + 34 + 18 - 1030 + SHIFT, BY = 5;   // 18 px after the cloud
  g_battery     = icon(g_status, &img_ic_battery_t, BX, BY, BLACK);
  g_batteryFill = rect(g_status, BX + 10, BY + 15, 18, 10, BLACK, 1);
  g_boltHalo    = icon(g_status, &img_ic_bolt_halo, BX + 10, BY + 11, WHITE);
  g_bolt        = icon(g_status, &img_ic_bolt, BX + 10, BY + 11, INK);

  // Bottom tabs: a baked strip per state, with tap zones over the three tab shapes. Portrait:
  // the same tabs at 78% (make_assets.py TABS_SCALE_P), still on the bottom edge.
  (void)down;
  const int32_t k = P ? BESS_TABS_SCALE_P_PERCENT : 100, base = screenH();   // zones from the landscape ones, scaled
  auto zone = [&](int32_t x, int32_t y, int32_t w, int32_t h, uintptr_t id) {
    return hitZone(scr, x * k / 100, base - (720 - y) * k / 100, w * k / 100, h * k / 100, onTab, id);
  };
  g_tabs = image(scr, Backgrounds::get(Bg::TabsNone), 0, base - 200 * k / 100);
  g_tabHits[0] = zone(0, 560, 168, 160, 0);
  g_tabHits[1] = zone(168, 550, 178, 170, 1);
  g_tabHits[2] = zone(346, 575, 100, 145, 2);

  // Settings gear (circle and gear are baked; Figma "Group 8" at 963,629; portrait 414,1196,
  // make_assets.py GEAR_P)
  const int32_t gx = P ? BESS_GEAR_P_X : 963, gy = P ? BESS_GEAR_P_Y : 629;
  g_gear = hitZone(scr, gx - 8, gy - 8, 69, 85, onTab, 3);
  g_gearLabel = text(scr, "Settings", F_REG_13, BLACK, gx + 1, gy + 53);
}

void buildOverlay() {
  lv_obj_t* top = lv_layer_top();
  g_toast = lv_obj_create(top);
  lv_obj_remove_style_all(g_toast);
  lv_obj_remove_flag(g_toast, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_remove_flag(g_toast, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_size(g_toast, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
  lv_obj_set_style_bg_opa(g_toast, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(g_toast, 24, 0);
  lv_obj_set_style_pad_hor(g_toast, 28, 0);
  lv_obj_set_style_pad_ver(g_toast, 12, 0);
  lv_obj_add_flag(g_toast, LV_OBJ_FLAG_HIDDEN);
  g_toastText = text(g_toast, "", F_REG_22, WHITE, 0, 0);
  lv_obj_set_style_text_align(g_toastText, LV_TEXT_ALIGN_CENTER, 0);
  g_toastTimer = lv_timer_create(hideToastCb, 3000, nullptr);
  lv_timer_pause(g_toastTimer);
}

void destroyOverlay() {                  // before a rebuild for the other orientation
  closeStatusPanel();
  closeConfirm();
  if (g_toastTimer) lv_timer_delete(g_toastTimer);
  if (g_toast) lv_obj_delete(g_toast);
  g_toastTimer = nullptr;
  g_toast = g_toastText = nullptr;
}

void layout(ScreenId shown) {
  const bool signOn   = shown == ScreenId::SignOn;
  const bool settings = shown == ScreenId::Pin || shown == ScreenId::Settings ||
                        shown == ScreenId::Bluetooth || shown == ScreenId::Wifi;
  const lv_image_dsc_t* bg = Backgrounds::get(signOn ? Bg::SignIn : Bg::App);
  if (lv_image_get_src(g_bg) != bg) lv_image_set_src(g_bg, bg);

  setTextIfChanged(g_title, shown == ScreenId::CheckIn ? "Check In" : shown == ScreenId::CheckOut ? "Check Out"
                            : settings ? "Settings" : "");
  setVisible(g_title, !signOn);                       // the sign-in background has "Sign On" baked in
  setVisible(g_session, shown == ScreenId::CheckIn || shown == ScreenId::CheckOut);

  const lv_image_dsc_t* tabs = Backgrounds::get(shown == ScreenId::CheckIn ? Bg::TabsCheckIn
                                                : shown == ScreenId::CheckOut ? Bg::TabsCheckOut : Bg::TabsNone);
  if (lv_image_get_src(g_tabs) != tabs) lv_image_set_src(g_tabs, tabs);
  for (lv_obj_t* o : {g_tabs, g_tabHits[0], g_tabHits[1], g_tabHits[2], g_gear, g_gearLabel}) setVisible(o, !signOn);
  lv_obj_set_style_text_color(g_gearLabel, color(settings ? RED_LABEL : BLACK), 0);
  refreshSession();
}

void refreshSession() {
  const Session::Who& w = Session::who();
  const std::string* v[3] = {&w.name, &w.cls, &w.project};
  for (int i = 0; i < 3; ++i) {
    setTextIfChanged(g_values[i], v[i]->c_str());
    setVisible(g_blanks[i], v[i]->empty());
  }
}

void refreshStatus() {
  const ScannerStatus s = Scanner::status();
  const NetworkStatus n = Network::status();
  const CloudStatus   c = Cloud::status();
  const bool ok[3] = {s.state == ScannerState::Connected, n.state == NetworkState::Connected,
                      c.wifiConnected && (c.link == CloudLink::Ok || c.link == CloudLink::Rejected)};
  for (int i = 0; i < 3; ++i) {
    if (g_okShown[i] == ok[i]) continue;              // restyling redraws the icon: only on a change
    g_okShown[i] = ok[i];
    lv_obj_set_style_image_recolor(g_icons[i], color(ok[i] ? BLACK : STATUS_OFF), 0);
  }

  // Battery: the fill is the charge. Green with a bolt on charge (full when charged), amber in
  // Low Power Mode, a red sliver when critically low, grey outline with no reading (never "0%").
  // One key for everything shown: restyled (and redrawn) only when something changed.
  const BatteryStatus b = Power::battery();
  const bool charged = b.state == ChargeState::Full;
  const bool onCharge = b.state == ChargeState::Charging || charged;
  const int  pct = charged ? 100 : b.percent;
  const int  look = pct < 0 ? 4 : onCharge ? 1 : Power::lowPower() ? 2 : pct <= LOW_BATTERY_PERCENT ? 3 : 0;
  const int  key = (pct + 1) * 8 + look;
  if (key != g_batteryShown) {
    g_batteryShown = key;
    static const uint32_t TINTS[] = {BLACK, CHARGING, SAVER, RED, STATUS_OFF};
    lv_obj_set_style_image_recolor(g_battery, color(look == 4 ? STATUS_OFF : BLACK), 0);
    lv_obj_set_style_bg_color(g_batteryFill, color(TINTS[look]), 0);
    const int32_t w = pct < 0 ? 0 : look == 3 ? 3 : (18 * pct + 50) / 100;   // the red sliver stays visible
    lv_obj_set_width(g_batteryFill, w);
    setVisible(g_batteryFill, w > 0);
    setVisible(g_boltHalo, onCharge && !charged);
    setVisible(g_bolt, onCharge && !charged);
  }
  if (g_panel) refreshStatusPanel();
}

// ---- Status panel: a read-only glance at battery and links. Opens from the top-right icons;
// a tap anywhere closes it. Settings (behind the PIN) is still where things are changed.
namespace {
std::string ago(uint32_t sec) { return sec == UINT32_MAX ? "never" : formatDuration(sec) + " ago"; }

std::string about(uint32_t minutes) {          // "about 45 min", "about 1h 20m": rounded so it doesn't flicker
  if (minutes < 60) return "about " + std::to_string(minutes < 5 ? minutes : (minutes + 2) / 5 * 5) + " min";
  const uint32_t r = (minutes + 5) / 10 * 10;
  return "about " + std::to_string(r / 60) + "h" + (r % 60 ? " " + std::to_string(r % 60) + "m" : "");
}

void row(int i, const char* title, const std::string& detail, bool ok) {
  setTextIfChanged(g_rowTitle[i], title);
  setTextIfChanged(g_rowDetail[i], detail.c_str());
  lv_obj_set_style_image_recolor(g_rowIcon[i], color(ok ? INK : STATUS_OFF), 0);
}
}  // namespace

std::string batteryLine(const BatteryStatus& b) {
  std::string s;
  switch (b.state) {
    case ChargeState::Charging:
      s = "Charging · " + (b.minutesToFull == UINT32_MAX ? std::string("estimating...") : about(b.minutesToFull) + " to full");
      break;
    case ChargeState::Full:        s = "Charged"; break;
    case ChargeState::Discharging:
      s = (b.percent >= 0 && b.percent <= LOW_BATTERY_PERCENT ? "Low battery" : "On battery") + (b.minutesLeft == UINT32_MAX ? std::string() : " · " + about(b.minutesLeft) + " left");
      break;
    case ChargeState::NoBattery:   s = "No battery: running on USB"; break;
    case ChargeState::Unknown:     s = "Measuring"; break;
  }
  if (Power::lowPower()) s += " · Low Power Mode";
  return s;
}

void refreshStatusPanel() {
  if (!g_panel) return;
  const BatteryStatus b = Power::battery();
  const int pct = b.state == ChargeState::Full ? 100 : b.percent;
  row(0, pct < 0 ? "Battery" : ("Battery " + std::to_string(pct) + "%").c_str(), batteryLine(b),
      b.state != ChargeState::NoBattery && pct >= 0);

  const NetworkStatus n = Network::status();
  std::string wifi = n.state == NetworkState::Connected  ? n.ssid + " · " + std::to_string(n.rssi) + " dBm"
                   : n.state == NetworkState::Connecting ? "Connecting to " + n.ssid + "..."
                   : n.ssid.empty()                      ? std::string("Not set up")
                                                         : "Offline (" + n.ssid + ")";
  row(1, "Wi-Fi", wifi, n.state == NetworkState::Connected);

  const ScannerStatus sc = Scanner::status();
  std::string scan = sc.state == ScannerState::Connected   ? sc.name
                   : sc.state == ScannerState::Connecting  ? "Connecting to " + sc.name + "..."
                   : sc.state == ScannerState::Discovering ? std::string("Searching for scanners...")
                   : sc.hasSavedDevice                     ? "Disconnected (" + sc.name + ")"
                                                           : std::string("No scanner paired");
  row(2, "Scanner", scan, sc.state == ScannerState::Connected);

  const CloudStatus c = Cloud::status();
  std::string sheets;
  bool ok = false;
  if (c.link == CloudLink::NotSetUp)    sheets = "Not set up";
  else if (!c.wifiConnected)            sheets = "Waiting for Wi-Fi";
  else if (c.link == CloudLink::Ok) {
    ok = true;
    sheets = "Synced " + ago(c.lastSyncAgoSec);
    if (c.pendingEvents) sheets += " · " + std::to_string(c.pendingEvents) + " waiting to send";
  } else if (c.link == CloudLink::NetError || c.link == CloudLink::ServerError) {
    sheets = std::string("Can't reach ") + (USE_POWER_AUTOMATE ? "Excel (" : "the Sheet (") + Cloud::linkText(c.link) + ", HTTP " + std::to_string(c.lastHttpCode) + ")";
  } else {
    sheets = std::string(Cloud::backendName()) + ": " + Cloud::linkText(c.link);
  }
  row(3, Cloud::backendName(), sheets, ok);
}

void openStatusPanel() {
  if (g_panel) {                                   // the icons again: close
    closeStatusPanel();
    return;
  }
  const bool    P = portrait();
  const int32_t W = screenW(), pw = P ? W - 32 : 470, rowH = 78;
  g_panel = plain(lv_layer_top(), 0, 0, W, screenH());
  lv_obj_add_flag(g_panel, LV_OBJ_FLAG_CLICKABLE);                // a tap anywhere closes it
  lv_obj_add_event_cb(g_panel, [](lv_event_t*) { closeStatusPanel(); }, LV_EVENT_CLICKED, nullptr);
  lv_obj_t* card = rect(g_panel, W - 16 - pw, 54, pw, 4 * rowH + 20, WHITE, 20, 1, LINE);
  lv_obj_set_style_shadow_width(card, 32, 0);                    // like the app card's (Figma: 24 blur, y 8)
  lv_obj_set_style_shadow_offset_y(card, 8, 0);
  lv_obj_set_style_shadow_color(card, color(0x590514), 0);
  lv_obj_set_style_shadow_opa(card, LV_OPA_20, 0);
  static const lv_image_dsc_t* const ICONS[4] = {&img_ic_row_battery, &img_ic_row_wifi, &img_ic_row_bluetooth, &img_ic_row_cloud};
  for (int i = 0; i < 4; ++i) {
    const int32_t y = 10 + i * rowH;
    if (i) rect(card, 20, y, pw - 40, 1, LINE, 0);
    g_rowIcon[i]   = icon(card, ICONS[i], 22, y + (rowH - 30) / 2, INK);
    g_rowTitle[i]  = text(card, "", F_MED_22, INK, 68, y + 12, pw - 90);
    g_rowDetail[i] = text(card, "", F_REG_18, MUTED, 68, y + 42, pw - 90, LV_LABEL_LONG_MODE_DOTS);
  }
  refreshStatusPanel();
}

void closeStatusPanel() {
  if (!g_panel) return;
  lv_obj_delete_async(g_panel);                    // may be closing from its own click
  g_panel = nullptr;
}

bool statusPanelOpen() { return g_panel != nullptr; }

void toast(const std::string& msg, bool warning) {
  lv_label_set_text(g_toastText, msg.c_str());
  lv_point_t size;
  lv_text_get_size(&size, msg.c_str(), F_REG_22, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
  const int32_t maxW = portrait() ? 600 : 900;
  lv_obj_set_width(g_toastText, size.x < maxW ? size.x + 1 : maxW);
  lv_label_set_long_mode(g_toastText, LV_LABEL_LONG_MODE_WRAP);
  lv_obj_set_style_bg_color(g_toast, color(warning ? RED : INK), 0);
  lv_obj_remove_flag(g_toast, LV_OBJ_FLAG_HIDDEN);
  lv_obj_align(g_toast, LV_ALIGN_TOP_MID, 0, portrait() ? 108 : 58);   // portrait: under the session pill
  lv_timer_reset(g_toastTimer);
  lv_timer_resume(g_toastTimer);
  if (warning) Haptics::play(Haptics::Effect::Error);
}

void hideToast() {
  lv_obj_add_flag(g_toast, LV_OBJ_FLAG_HIDDEN);
  lv_timer_pause(g_toastTimer);
}

void confirm(const char* title, const std::string& body, const char* no, const char* yes, void (*onYes)()) {
  closeConfirm();
  g_lastConfirm = {title, body, no, yes, onYes};
  g_onYes = onYes;
  g_dialog = rect(lv_layer_top(), 0, 0, screenW(), screenH(), BLACK, 0);
  lv_obj_set_style_bg_opa(g_dialog, LV_OPA_40, 0);
  lv_obj_add_flag(g_dialog, LV_OBJ_FLAG_CLICKABLE);              // taps don't reach the screen underneath
  lv_obj_t* card = rect(g_dialog, (screenW() - 640) / 2, portrait() ? 480 : 200, 640, 280, WHITE, 28, 1, LINE);
  text(card, title, F_MED_32, INK, 36, 30);
  lv_obj_t* msg = text(card, body.c_str(), F_REG_22, MUTED, 36, 86, 568, LV_LABEL_LONG_MODE_WRAP);
  (void)msg;
  button(card, Btn::Outline, no, 36, 190, 260, 60, F_REG_22, [](lv_event_t*) { closeConfirm(); });
  button(card, Btn::Primary, yes, 342, 190, 260, 60, F_REG_22, [](lv_event_t*) {
    void (*cb)() = g_onYes;
    closeConfirm();
    if (cb) cb();
  });
}

bool confirmOpen() { return g_dialog != nullptr; }

void reshowConfirm() {
  const auto c = g_lastConfirm;
  confirm(c.title.c_str(), c.body, c.no.c_str(), c.yes.c_str(), c.onYes);
}

void closeConfirm() {
  if (!g_dialog) return;
  lv_obj_delete_async(g_dialog);
  g_dialog = nullptr;
  g_onYes  = nullptr;
}
}  // namespace Chrome
