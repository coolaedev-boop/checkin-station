// Wi-Fi options (Figma "Settings — WiFi options"): scan, tap a network to join (password
// on the full-screen keyboard), Forget the saved one. A new network is saved only after
// it connects (Network does that).
#include "Device.h"
#include "Network.h"
#include "Platform.h"
#include "Screens.h"
#include "Theme.h"
#include <stdio.h>

using namespace Theme;

namespace WifiScreen {
namespace {
// Landscape: 3 rows visible, Scan top right of the card. Portrait: 7 rows (two-line rows).
int32_t listH() { const int32_t n = portrait() ? 7 : 3; return n * listRowH() + (n - 1) * LIST_GAP; }

lv_obj_t*                g_list = nullptr;
lv_obj_t*                g_scan = nullptr;
lv_obj_t*                g_status = nullptr;
std::vector<WifiNetwork> g_items;              // what the rows were built from
std::string              g_listedOn;           // network shown with the tick
std::string              g_note;               // one-off message
std::string              g_confirmOpen;        // open network tapped once; a second tap joins
uint32_t                 g_confirmOpenMs = 0;
std::string              g_pwSsid;

void onBack(lv_event_t*) { Nav::go(ScreenId::Settings); }

void refreshStatus() {
  const NetworkStatus s = Network::status();
  char line[160] = "";
  const char* js = s.joinSsid.c_str();
  if (!g_note.empty()) snprintf(line, sizeof(line), "%s", g_note.c_str());
  else switch (s.join) {
    case JoinResult::Joining:       snprintf(line, sizeof(line), "Joining %s...", js); break;
    case JoinResult::Joined:        snprintf(line, sizeof(line), "Joined %s. Saved for next time.", js); break;
    case JoinResult::WrongPassword: snprintf(line, sizeof(line), "Couldn't join %s: wrong password?", js); break;
    case JoinResult::NotFound:      snprintf(line, sizeof(line), "Couldn't find %s", js); break;
    case JoinResult::Failed:        snprintf(line, sizeof(line), "Couldn't join %s", js); break;
    case JoinResult::None:
      if (s.state == NetworkState::Connecting) snprintf(line, sizeof(line), "Connecting to %s...", s.ssid.c_str());
      else if (s.state == NetworkState::Offline && !s.ssid.empty()) snprintf(line, sizeof(line), "Offline, retrying %s soon", s.ssid.c_str());
      else snprintf(line, sizeof(line), "Tap a network to join it");
      break;
  }
  setTextIfChanged(g_status, line);
  setButtonText(g_scan, s.scanning ? "Scanning" : "Scan");
}

void onPassword(const std::string& password) {
  if (password.size() < 8) {
    g_note = "Wi-Fi passwords are at least 8 characters";
    Haptics::play(Haptics::Effect::Error);
  } else {
    Network::join(g_pwSsid, password);
  }
  refreshStatus();
}

void onPicked(lv_event_t* e) {
  const size_t idx = reinterpret_cast<uintptr_t>(lv_event_get_user_data(e));
  if (idx >= g_items.size()) return;
  const WifiNetwork net = g_items[idx];
  g_note.clear();
  switch (net.security) {
    case WifiSecurity::Open:                    // two taps, so a stray tap can't switch networks
      if (g_confirmOpen == net.ssid && Platform::millis() - g_confirmOpenMs < 5000) {
        g_confirmOpen.clear();
        Network::join(net.ssid, "");
      } else {
        g_confirmOpen   = net.ssid;
        g_confirmOpenMs = Platform::millis();
        g_note = net.ssid + " has no password. Tap it again to join.";
      }
      break;
    case WifiSecurity::Password:
      g_pwSsid = net.ssid;
      TextEntry::open(("Password for " + net.ssid).c_str(), "Password", true, 64, onPassword);
      break;
    case WifiSecurity::Enterprise: g_note = net.ssid + " needs a username too. Not supported."; break;
    case WifiSecurity::Legacy:     g_note = net.ssid + " uses old security (WEP/WPA1). Not supported."; break;
  }
  refreshStatus();
}

void forgetLater(void*) { refreshList(); }

void onForget(lv_event_t*) {
  g_note.clear();
  Network::forget();
  refreshStatus();
  g_items.clear();                              // full rebuild: the Forget button goes away
  lv_async_call(forgetLater, nullptr);
}

void onScan(lv_event_t*) {
  g_note.clear();
  g_confirmOpen.clear();
  Network::scan();
  refreshStatus();
}

std::string infoText(const WifiNetwork& net) {
  char buf[64];
  const char* kind = net.security == WifiSecurity::Open ? ", open" : net.security == WifiSecurity::Enterprise ? ", needs username"
                   : net.security == WifiSecurity::Legacy ? ", old security" : "";
  snprintf(buf, sizeof(buf), "Strength (%d dBm)%s", net.rssi, kind);
  return buf;
}

bool sameRows(const std::vector<WifiNetwork>& a, const std::vector<WifiNetwork>& b) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); ++i)
    if (a[i].ssid != b[i].ssid || a[i].security != b[i].security) return false;
  return true;
}
}  // namespace

void build(lv_obj_t* scr) {
  const Box c = card();
  const int32_t X = c.x, Y = c.y;
  g_items.clear();                                // fresh widgets: the list is rebuilt on the next refresh
  g_listedOn = "\x01";
  text(scr, "WiFi Options", F_MED_32, INK, X + 28, Y + 22);
  g_scan   = button(scr, Btn::Primary, "Scan", X + c.w - 206, Y + 18, 178, 52, F_REG_20, onScan);
  g_status = text(scr, "", F_REG_20, MUTED, X + 28, Y + 86, c.w - 56);
  g_list = plain(scr, X + 28, Y + 134, listRowW(), listH());
  lv_obj_add_flag(g_list, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scroll_dir(g_list, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(g_list, LV_SCROLLBAR_MODE_OFF);
  lv_obj_set_flex_flow(g_list, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_row(g_list, LIST_GAP, 0);
  button(scr, Btn::Outline, "Back", X + 28, Y + (portrait() ? 830 : 376), 150, 40, F_REG_20, onBack);
}

void onShow() {
  g_note.clear();
  g_confirmOpen.clear();
  Network::scan();                              // fresh list every time it opens
  refreshStatus();
  refreshList();
}

void tick() {
  refreshStatus();
  const NetworkStatus n = Network::status();
  if ((n.state == NetworkState::Connected ? n.ssid : "") != g_listedOn) refreshList();   // move the tick
}

bool refreshList() {
  std::vector<WifiNetwork> fresh = Network::networks();
  const NetworkStatus      s     = Network::status();
  const std::string        on    = s.state == NetworkState::Connected ? s.ssid : "";
  if (!fresh.empty() && on == g_listedOn && sameRows(fresh, g_items) && lv_obj_get_child_count(g_list) == fresh.size()) {
    for (size_t i = 0; i < fresh.size(); ++i)   // same rows: just update the signal numbers
      updateListRow(lv_obj_get_child(g_list, static_cast<int32_t>(i)), fresh[i].ssid.c_str(), infoText(fresh[i]).c_str(),
                    fresh[i].ssid == on);
    g_items = std::move(fresh);
    return true;
  }
  if (fingerDown()) return false;               // rows never move under a tap
  const int32_t scrollY = lv_obj_get_scroll_y(g_list);
  g_items    = std::move(fresh);
  g_listedOn = on;
  lv_obj_clean(g_list);
  for (size_t i = 0; i < g_items.size(); ++i) {
    const WifiNetwork& net = g_items[i];
    const bool connected = net.ssid == on;
    lv_obj_t* r = listRow(g_list, net.ssid.c_str(), infoText(net).c_str(), connected, connected);
    lv_obj_add_event_cb(r, onPicked, LV_EVENT_CLICKED, reinterpret_cast<void*>(i));
    if (connected && s.hasSaved) button(r, Btn::Outline, "Forget", forgetX(), forgetY(), 116, 40, F_REG_20, onForget);
  }
  if (g_items.empty())
    text(g_list, s.scanning ? "Searching..." : "No networks found. Tap Scan to look again.", F_REG_20, MUTED, 0, 0);
  lv_obj_update_layout(g_list);
  lv_obj_scroll_to_y(g_list, scrollY, LV_ANIM_OFF);
  return true;
}
}  // namespace WifiScreen
