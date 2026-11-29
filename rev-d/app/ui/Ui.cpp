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
bool        g_dimmed   = false;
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

void everySecond(lv_timer_t*) {
  if (!g_ready) return;
  Chrome::refreshStatus();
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

void update(lv_timer_t*) {
  if (!g_ready) return;
  const uint32_t inactive = lv_display_get_inactive_time(nullptr);

  // Backlight: dim when idle, full on the first touch or scan
  const bool dim = inactive >= SCREEN_DIM_MS;
  if (dim != g_dimmed) {
    g_dimmed = dim;
    Power::setBacklight(dim ? BACKLIGHT_DIM_PERCENT : 100);
  }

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

void onLoaded() {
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
  lv_timer_create(update, 10, nullptr);
  lv_timer_create(everySecond, 1000, nullptr);
}
