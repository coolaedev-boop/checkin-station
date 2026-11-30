// ============================================================================
//  Ui: Sign On -> Check In <-> Check Out, plus Settings (PIN) -> Bluetooth / Wi-Fi.
//  Scans go to Check In (returns), or into the cart on Check Out. Nobody signed on:
//  the scan waits until someone signs on. SESSION_IDLE_MS without a touch or scan
//  signs out, so the next student's items never land under the last name.
// ============================================================================
#include "Ui.h"
#include "Config.h"
#include "Device.h"
#include "Inventory.h"
#include "Network.h"
#include "Platform.h"
#include "Scanner.h"
#include "Screens.h"
#include "Session.h"
#include "Theme.h"
#include <string>

namespace {
constexpr size_t   SCREEN_COUNT   = static_cast<size_t>(ScreenId::Count);
constexpr int      SCANS_PER_PASS = 4;            // a burst of scans is spread over passes
constexpr uint32_t SCAN_BUDGET_MS = 12;

lv_obj_t*   g_main = nullptr;
lv_obj_t*   g_screens[SCREEN_COUNT] = {};
ScreenId    g_current  = ScreenId::SignOn;
bool        g_ready    = false;           // loading screen finished
bool        g_unlocked = false;           // PIN entered; forgotten when Settings is left
int         g_backlight = -1;             // percent last set
lv_obj_t*   g_wakeShield = nullptr;       // over everything while the screen is off: the waking tap presses nothing
bool        g_lowPowerShown = false;
int         g_lowWarned = 101;            // lowest low-battery warning given this discharge
std::string g_heldScan;                   // scanned before anyone signed on
bool        g_stale[SCREEN_COUNT] = {};   // inventory changed while that screen was hidden

uint32_t g_seenInventoryRev = UINT32_MAX;
uint32_t g_seenFoundRev     = UINT32_MAX;
uint32_t g_seenNetworksRev  = UINT32_MAX;

bool isSettingsPage(ScreenId id) {
  return id == ScreenId::Pin || id == ScreenId::Settings || id == ScreenId::Bluetooth || id == ScreenId::Wifi;
}

void refreshIfStale(ScreenId id) {
  bool& stale = g_stale[static_cast<size_t>(id)];
  if (!stale) return;
  switch (id) {
    case ScreenId::SignOn:   SignOnScreen::refresh(); break;
    case ScreenId::CheckIn:  CheckInScreen::refresh(); break;
    case ScreenId::CheckOut: CheckOutScreen::refresh(); break;
    default: break;
  }
  stale = false;
}

void warnLowBattery();

void everySecond(lv_timer_t*) {
  if (!g_ready) return;
  Chrome::refreshStatus();
  warnLowBattery();
  switch (g_current) {
    case ScreenId::Settings:  SettingsScreen::tick(); break;
    case ScreenId::Bluetooth: BluetoothScreen::tick(); break;
    case ScreenId::Wifi:      WifiScreen::tick(); break;
    default: break;
  }
}

void handleScan(const std::string& code) {
  lv_display_trigger_activity(nullptr);           // a scan counts as activity for the idle timer
  if (!Session::active()) {
    g_heldScan = code;
    if (!isSettingsPage(g_current)) Nav::go(ScreenId::SignOn);
    Chrome::toast("Sign in first. Your item will be waiting.");
    return;
  }
  Chrome::closeConfirm();
  if (g_current == ScreenId::CheckOut) {
    CheckOutScreen::onScan(code);
    return;
  }
  if (g_current != ScreenId::CheckIn) Nav::go(ScreenId::CheckIn);
  CheckInScreen::onScan(code);
}

// Backlight by idle time: dim, and in Low Power Mode dimmer still and then off. The first
// touch or scan brings it straight back; while it's off a shield takes that first touch.
int backlightFor(uint32_t inactive) {
  if (!Power::lowPower()) return inactive >= SCREEN_DIM_MS ? BACKLIGHT_DIM_PERCENT : 100;
  if (inactive >= LOW_POWER_SCREEN_OFF_MS) return 0;
  return inactive >= LOW_POWER_DIM_MS ? LOW_POWER_DIM_PERCENT : LOW_POWER_BACKLIGHT;
}

void updatePower(uint32_t inactive) {
  const bool lowPower = Power::lowPower();
  if (lowPower != g_lowPowerShown) {              // frame rate, and say why if nobody chose it
    g_lowPowerShown = lowPower;
    lv_timer_t* refr = lv_display_get_refr_timer(lv_display_get_default());
    if (refr) lv_timer_set_period(refr, lowPower ? LOW_POWER_FRAME_MS : LV_DEF_REFR_PERIOD);
    if (Power::lastChangeAutomatic())
      Chrome::toast(lowPower ? "Battery low: Low Power Mode is on" : "Charged: Low Power Mode is off", lowPower);
    Chrome::refreshStatus();
    if (g_current == ScreenId::Settings) SettingsScreen::tick();
  }

  const int level = backlightFor(inactive);
  if (level != g_backlight) {
    g_backlight = level;
    Power::setBacklight(level);
    Theme::setVisible(g_wakeShield, level == 0);
  }
}

// Low battery: a warning at 10% and at 5%, once each per discharge
void warnLowBattery() {
  const BatteryStatus b = Power::battery();
  if (b.state == ChargeState::Charging || b.state == ChargeState::Full) g_lowWarned = 101;
  else if (b.state == ChargeState::Discharging && b.percent >= 0) {
    const int step = b.percent <= 5 ? 5 : b.percent <= LOW_BATTERY_PERCENT ? LOW_BATTERY_PERCENT : 101;
    if (step < g_lowWarned) {
      g_lowWarned = step;
      lv_display_trigger_activity(nullptr);       // light the screen so it's seen
      Chrome::toast(step == 5 ? "Battery at 5%: plug in now" : "Battery low: plug in soon", true);
    }
  }
}

void update(lv_timer_t*) {
  if (!g_ready) return;
  const uint32_t inactive = lv_display_get_inactive_time(nullptr);

  updatePower(inactive);

  const uint32_t start = Platform::millis();
  std::string code;
  for (int n = 0; n < SCANS_PER_PASS && Platform::millis() - start < SCAN_BUDGET_MS && Scanner::nextBarcode(code); ++n)
    handleScan(code);

  if (Session::active() && inactive >= SESSION_IDLE_MS)
    Nav::signOut(("Signed out after " + std::to_string(SESSION_IDLE_MS / 60000) + " minutes with no activity").c_str());

  const uint32_t invRev = Inventory::revision();
  if (invRev != g_seenInventoryRev) {             // sync, check-in, check-out, new project
    g_seenInventoryRev = invRev;
    const size_t dropped = Session::pruneCart();
    for (bool& s : g_stale) s = true;
    refreshIfStale(g_current);
    if (dropped) Chrome::toast(Theme::itemCount(dropped) + " left the cart: the Sheet says checked out", true);
  }

  const uint32_t foundRev = Scanner::foundRevision();
  if (foundRev != g_seenFoundRev) {
    g_seenFoundRev = foundRev;
    if (foundRev > 0 && g_current == ScreenId::Bluetooth) BluetoothScreen::refreshList();
  }

  const uint32_t netRev = Network::networksRevision();
  if (netRev != g_seenNetworksRev) {
    if (g_current != ScreenId::Wifi) g_seenNetworksRev = netRev;
    else if (WifiScreen::refreshList()) g_seenNetworksRev = netRev;
  }
}

void buildApp() {
  g_main = lv_obj_create(nullptr);
  lv_obj_remove_style_all(g_main);
  lv_obj_remove_flag(g_main, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_bg_color(g_main, lv_color_white(), 0);
  lv_obj_set_style_bg_opa(g_main, LV_OPA_COVER, 0);

  Chrome::build(g_main);
  for (size_t i = 0; i < SCREEN_COUNT; ++i) {
    g_screens[i] = Theme::plain(g_main, 0, 0, Theme::SCREEN_W, Theme::SCREEN_H);
    lv_obj_add_flag(g_screens[i], LV_OBJ_FLAG_HIDDEN);
  }
  // The screen containers aren't clickable, so taps reach the tabs and gear under them;
  // no screen draws into the tab area.
  SignOnScreen::build(g_screens[static_cast<size_t>(ScreenId::SignOn)]);
  CheckInScreen::build(g_screens[static_cast<size_t>(ScreenId::CheckIn)]);
  CheckOutScreen::build(g_screens[static_cast<size_t>(ScreenId::CheckOut)]);
  PinScreen::build(g_screens[static_cast<size_t>(ScreenId::Pin)]);
  SettingsScreen::build(g_screens[static_cast<size_t>(ScreenId::Settings)]);
  BluetoothScreen::build(g_screens[static_cast<size_t>(ScreenId::Bluetooth)]);
  WifiScreen::build(g_screens[static_cast<size_t>(ScreenId::Wifi)]);
  TextEntry::build(g_main);                       // last: covers everything while open
}

// Serial heartbeat while bringing up hardware: which screen is live and how many frames LVGL drew
uint32_t g_frames = 0, g_renderStart = 0, g_renderMs = 0, g_renderMax = 0, g_renders = 0;
void heartbeat(lv_timer_t*) {
  const Boot::Progress p = Boot::progress();
  BESS_LOG("ui", "alive: screen=%s frames=%lu render avg %lu ms max %lu ms (%lu) inactive=%lums",
           g_ready ? "app" : "loading", static_cast<unsigned long>(g_frames),
           static_cast<unsigned long>(g_renders ? g_renderMs / g_renders : 0), static_cast<unsigned long>(g_renderMax),
           static_cast<unsigned long>(g_renders), static_cast<unsigned long>(lv_display_get_inactive_time(nullptr)));
  g_renderMs = g_renderMax = g_renders = 0;
  (void)p;
}

void onPress(lv_event_t* e) {
  lv_point_t pt;
  lv_indev_get_point(lv_indev_active(), &pt);
  BESS_LOG("ui", "touch %s at %ld,%ld", lv_event_get_code(e) == LV_EVENT_PRESSED ? "down" : "up",
           static_cast<long>(pt.x), static_cast<long>(pt.y));
}

void buildWakeShield() {
  g_wakeShield = Theme::plain(lv_layer_top(), 0, 0, Theme::SCREEN_W, Theme::SCREEN_H);
  lv_obj_add_flag(g_wakeShield, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_flag(g_wakeShield, LV_OBJ_FLAG_HIDDEN);
}

void onLoaded() {
  BESS_LOG("ui", "loading done, showing Sign In");
  lv_screen_load(g_main);                         // instant: no screen animation
  g_ready = true;
  Nav::go(ScreenId::SignOn);
  Chrome::refreshStatus();
  Haptics::play(Haptics::Effect::PowerOn);
}
}  // namespace

// ---- Navigation -----------------------------------------------------------------
void Nav::go(ScreenId id) {
  if ((id == ScreenId::CheckIn || id == ScreenId::CheckOut) && !Session::active()) id = ScreenId::SignOn;
  if (isSettingsPage(id) && id != ScreenId::Pin && !g_unlocked) id = ScreenId::Pin;
  if (!isSettingsPage(id)) g_unlocked = false;    // PIN again next time
  if (TextEntry::isOpen()) TextEntry::close();
  Chrome::hideToast();
  for (size_t i = 0; i < SCREEN_COUNT; ++i) Theme::setVisible(g_screens[i], i == static_cast<size_t>(id));
  g_current = id;
  Chrome::layout(id);
  refreshIfStale(id);
  switch (id) {
    case ScreenId::CheckIn:   CheckInScreen::onShow(); break;
    case ScreenId::CheckOut:  CheckOutScreen::onShow(); break;
    case ScreenId::Pin:       PinScreen::onShow(); break;
    case ScreenId::Settings:  SettingsScreen::tick(); break;
    case ScreenId::Bluetooth: BluetoothScreen::onShow(); break;
    case ScreenId::Wifi:      WifiScreen::onShow(); break;
    default: break;
  }
}

ScreenId Nav::current() { return g_current; }

void Nav::back() { go(Session::active() ? ScreenId::CheckIn : ScreenId::SignOn); }

void Nav::unlockSettings() {
  g_unlocked = true;
  go(ScreenId::Settings);
}

void Nav::signedOn() {
  Haptics::play(Haptics::Effect::Success);
  go(ScreenId::CheckIn);
  if (!g_heldScan.empty()) {
    const std::string code = g_heldScan;
    g_heldScan.clear();
    CheckInScreen::onScan(code);
  }
}

void Nav::logOut() {
  if (!Session::active()) {
    go(ScreenId::SignOn);
    return;
  }
  const size_t waiting = Session::cart().size() + Session::returns().size();
  if (waiting == 0) {
    signOut(nullptr);
    return;
  }
  Chrome::confirm("Log out?", Theme::itemCount(waiting) + " in the cart or waiting to check in won't be saved.",
                  "Stay", "Log Out", [] { Nav::signOut(nullptr); });
}

void Nav::signOut(const char* toast) {
  Chrome::closeConfirm();
  Session::signOut();
  CheckInScreen::reset();
  SignOnScreen::reset();
  go(ScreenId::SignOn);
  if (toast) Chrome::toast(toast);
}

// ---- Public API ---------------------------------------------------------------------
void Ui::begin() {
  Theme::init();
  LoadingScreen::show(onLoaded);                  // on screen within one frame
  buildApp();                                     // built off-screen while the wave runs
  Chrome::buildOverlay();
  buildWakeShield();                              // last: above the overlay too
  lv_timer_create(update, 10, nullptr);
  lv_timer_create(everySecond, 1000, nullptr);
  lv_display_t* disp = lv_display_get_default();
  lv_display_add_event_cb(disp, [](lv_event_t*) { g_renderStart = Platform::millis(); }, LV_EVENT_RENDER_START, nullptr);
  lv_display_add_event_cb(disp, [](lv_event_t*) {
    ++g_frames;
    const uint32_t ms = Platform::millis() - g_renderStart;
    g_renderMs += ms;
    ++g_renders;
    if (ms > g_renderMax) g_renderMax = ms;
  }, LV_EVENT_RENDER_READY, nullptr);
  for (lv_indev_t* in = lv_indev_get_next(nullptr); in; in = lv_indev_get_next(in)) {
    lv_indev_add_event_cb(in, onPress, LV_EVENT_PRESSED, nullptr);
    lv_indev_add_event_cb(in, onPress, LV_EVENT_RELEASED, nullptr);
  }
  lv_timer_create(heartbeat, 2000, nullptr);
  BESS_LOG("ui", "built: %ux%u", unsigned(lv_display_get_horizontal_resolution(nullptr)),
           unsigned(lv_display_get_vertical_resolution(nullptr)));
}
