// Settings (Figma "Settings — Overview"): scanner, Wi-Fi and Sheets rows, each with its
// button, and the telemetry panel. Refreshed once a second while showing.
#include "Cloud.h"
#include "Config.h"
#include "Device.h"
#include "Network.h"
#include "Scanner.h"
#include "Screens.h"
#include "Theme.h"
#include <stdio.h>

using namespace Theme;

namespace SettingsScreen {
namespace {
constexpr int32_t X = CARD_X, Y = CARD_Y;

struct Row {
  lv_obj_t* title;
  lv_obj_t* sub;
};
Row       g_rows[3];
lv_obj_t* g_metric[4] = {};

void onBluetooth(lv_event_t*) { Nav::go(ScreenId::Bluetooth); }
void onWifi(lv_event_t*) { Nav::go(ScreenId::Wifi); }
void onSync(lv_event_t*) {
  Cloud::requestSync();
  Chrome::toast("Syncing with the Sheet");
}

Row row(lv_obj_t* scr, int i, Btn kind, const char* label, lv_event_cb_t cb) {
  // Figma rows: 692x92 r18 at card (28, 84 + 104 i); button 252x48 at +418,+22
  lv_obj_t* r = rect(scr, X + 28, Y + 84 + 104 * i, 692, 92, ROW, 18);
  Row out;
  out.title = text(r, "", F_MED_24, INK, 22, 13, 380);
  out.sub   = text(r, "", F_REG_16, MUTED, 22, 48, 380, LV_LABEL_LONG_MODE_CLIP);
  button(r, kind, label, 418, 22, 252, 48, F_REG_22, cb);
  return out;
}
}  // namespace

void build(lv_obj_t* scr) {
  text(scr, "Settings", F_MED_32, INK, X + 28, Y + 22);
  g_rows[0] = row(scr, 0, Btn::Outline, "Bluetooth Options", onBluetooth);
  g_rows[1] = row(scr, 1, Btn::Outline, "WiFi Options", onWifi);
  g_rows[2] = row(scr, 2, Btn::Primary, "Force Sync", onSync);

  lv_obj_t* t = rect(scr, X + 748, Y + 28, 360, 376, ROW_SOFT, 20);   // "Telemetry"
  text(t, "Telemetry:", F_MED_26, INK, 24, 18);
  const char* labels[4] = {"RAM", "PSRAM", "Uptime", "CPU Temp (F)"};
  for (int i = 0; i < 4; ++i) {
    text(t, labels[i], F_REG_18, MUTED, 24, 68 + 74 * i);
    g_metric[i] = text(t, "", F_MED_18, INK, 24, 94 + 74 * i, 312);
  }
  text(t, BESS_VERSION, F_REG_13, MUTED, 24, 346);
}

void tick() {
  char buf[96];
  const ScannerStatus s = Scanner::status();
  setTextIfChanged(g_rows[0].title, s.hasSavedDevice || s.state == ScannerState::Connected ? s.name.c_str() : "No scanner");
  const char* scanner = "";
  switch (s.state) {
    case ScannerState::Connected:   scanner = "Connected"; break;
    case ScannerState::Connecting:  scanner = "Connecting..."; break;
    case ScannerState::Discovering: scanner = "Searching for scanners..."; break;
    case ScannerState::Idle:        scanner = s.hasSavedDevice ? "Waiting for it to wake up" : "Add one in Bluetooth Options"; break;
  }
  setTextIfChanged(g_rows[0].sub, scanner);

  const NetworkStatus n = Network::status();
  switch (n.state) {
    case NetworkState::Connected:  snprintf(buf, sizeof(buf), "Online (%d dBm)", n.rssi); break;
    case NetworkState::Connecting: snprintf(buf, sizeof(buf), "Connecting..."); break;
    case NetworkState::Offline:    snprintf(buf, sizeof(buf), "Offline"); break;
  }
  setTextIfChanged(g_rows[1].title, buf);
  setTextIfChanged(g_rows[1].sub, n.ssid.empty() ? "No network set" : n.ssid.c_str());

  const CloudStatus c = Cloud::status();
  if (c.link == CloudLink::NotSetUp)    snprintf(buf, sizeof(buf), "Sheets not set up");
  else if (!c.wifiConnected)            snprintf(buf, sizeof(buf), "Offline");
  else if (c.link == CloudLink::Ok)     snprintf(buf, sizeof(buf), "Connected");
  else if (c.link == CloudLink::NetError || c.link == CloudLink::ServerError)
    snprintf(buf, sizeof(buf), "Sheets: %s (HTTP %d)", Cloud::linkText(c.link), c.lastHttpCode);
  else                                  snprintf(buf, sizeof(buf), "Sheets: %s", Cloud::linkText(c.link));
  setTextIfChanged(g_rows[2].title, buf);
  const std::string synced = c.lastSyncAgoSec == UINT32_MAX ? "never" : formatDuration(c.lastSyncAgoSec) + " ago";
  snprintf(buf, sizeof(buf), "Synced: %s   Waiting: %lu%s", synced.c_str(), (unsigned long)c.pendingEvents,
           c.photosWaiting ? ("   Photos: " + std::to_string(c.photosWaiting)).c_str() : "");
  setTextIfChanged(g_rows[2].sub, buf);

  const SystemMetrics m = Telemetry::read();
  snprintf(buf, sizeof(buf), "%lu KB free (low %lu) / %lu KB", (unsigned long)(m.heapFree / 1024),
           (unsigned long)(m.heapMin / 1024), (unsigned long)(m.heapTotal / 1024));
  setTextIfChanged(g_metric[0], buf);
  snprintf(buf, sizeof(buf), "%lu KB free / %lu MB", (unsigned long)(m.psramFree / 1024),
           (unsigned long)(m.psramTotal / 1048576));
  setTextIfChanged(g_metric[1], buf);
  setTextIfChanged(g_metric[2], formatDuration(m.uptimeSec).c_str());
  snprintf(buf, sizeof(buf), "%.1fF", m.chipTempC * 9.0f / 5.0f + 32.0f);
  setTextIfChanged(g_metric[3], buf);
}
}  // namespace SettingsScreen
